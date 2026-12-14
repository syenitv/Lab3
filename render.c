#include "render.h"
#include "rbtree.h"
#include "splay.h"
#include <GL/glut.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

//Сценарий воспроизведения анимаций:
// 1. Изменили структуру дерева (insert / rotate / delete)
// 2. assign_coords(root, 0, &counter) — пересчитали target_x/target_y
// 3. state = STATE_ANIMATING — включили режим анимации
// 4. Каждый кадр: animate_step() двигает x/y → target_x/target_y
// 5. is_animating() вернул 0 — анимация завершена, переходим дальше
// Для RB дерева — те же шаги, но через rb_assign_coords / rb_animate_step / rb_is_animating

// настройка системы координат OpenGL
void setup_projection(int w, int h) {
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glOrtho(0, w, 0, h, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glViewport(0, 0, w, h);
}

// геометрия дерева на экране
#define H_GAP  46.0f // горизонтальный отступ между узлами
#define V_GAP  60.0f // вертикальный отступ между уровнями
#define TOP_Y 520.0f // Y-координата корня
#define LEFT_X 50.0f // отступ от левого края

// in-order обход (лево -> текущий -> право) чтобы записать цели анимации
void assign_coords(Node* root, int depth, int* counter) {
    if (!root) return;
    assign_coords(root->left, depth + 1, counter);
    root->target_x = LEFT_X + (*counter) * H_GAP;
    root->target_y = TOP_Y - depth * V_GAP;
    (*counter)++;
    assign_coords(root->right, depth + 1, counter);
}

// по сути это расчёт кадров: каждый кадр двигает узел на 18% оставшегося расстояния до цели.
// это экспоненциальное затухание — в начале движение быстрое, потом плавно замедляется.
#define ANIM_SPEED 0.18f
void animate_step(Node* root) {
    if (!root) return;
    root->x += (root->target_x - root->x) * ANIM_SPEED;
    root->y += (root->target_y - root->y) * ANIM_SPEED;
    animate_step(root->left); animate_step(root->right);
}

// проверка: закончилась ли анимация, если расстояние меньше пикселя, считаем что узел уже на месте
// используется для перехода между состояниями
int is_animating(Node* root) {
    if (!root) return 0;
    if (fabsf(root->x - root->target_x) > 1.0f || fabsf(root->y - root->target_y) > 1.0f) return 1;
    return is_animating(root->left) || is_animating(root->right);
}

// рисует окружность из 24 треугольников из центра
// флаг fill - нужна заливка или нет
static void draw_circle(float cx, float cy, float r, int fill) {
    int i; float a;
    glBegin(fill ? GL_TRIANGLE_FAN : GL_LINE_LOOP);
    if (fill) glVertex2f(cx, cy);
    for (i = 0; i <= 24; i++) {
        a = 2.0f * 3.14159265f * i / 24;
        glVertex2f(cx + r * cosf(a), cy + r * sinf(a));
    }
    glEnd();
}

// =============================================
// Отрисовка деревьев
// =============================================

// подсветка в обычном режиме: все узлы серые, выделенный немного светлее
// роли поворота подсвечены цветом
static void color_normal(Node* n, Node* sel, RotationHighlight* hl) {
    if (hl) {
        if (n == hl->pivot) { glColor3f(0.95f, 0.65f, 0.15f); return; }
        if (n == hl->new_root) { glColor3f(0.55f, 0.85f, 0.35f); return; }
        if (n == hl->child) { glColor3f(0.55f, 0.65f, 0.95f); return; }
    }
    if (n == sel) glColor3f(0.70f, 0.70f, 0.75f);
    else          glColor3f(0.42f, 0.42f, 0.46f);
}
// режим подсказки: цвет зависит от баланс-фактора, который считается прям в функции без get_balance
static void color_hint(Node* n, Node* sel, RotationHighlight* hl) {
    int bf;
    if (hl) {
        if (n == hl->pivot) { glColor3f(0.95f, 0.65f, 0.15f); return; }
        if (n == hl->new_root) { glColor3f(0.55f, 0.85f, 0.35f); return; }
        if (n == hl->child) { glColor3f(0.55f, 0.65f, 0.95f); return; }
    }
    if (n == sel) { glColor3f(0.85f, 0.85f, 0.35f); return; }
    bf = (n->left ? n->left->height : 0) - (n->right ? n->right->height : 0);
    if (bf > 1 || bf < -1) glColor3f(0.85f, 0.25f, 0.25f);
    else                   glColor3f(0.22f, 0.72f, 0.38f);
}

#define NODE_R 18.0f
// рисует один узел: закрашенный круг - контур - текст с ключом
// в hint-режиме ещё и высота h1, h2 и т.д. правее и выше узла.
static void draw_node(Node* n, Node* sel, RotationHighlight* hl, int hint) {
    char buf[16];
    float cx = n->x, cy = n->y;
    if (hint) color_hint(n, sel, hl);
    else      color_normal(n, sel, hl);
    draw_circle(cx, cy, NODE_R, 1);
    if (n == sel) { glColor3f(1.0f, 1.0f, 0.3f); glLineWidth(2.5f); }
    else { glColor3f(0.15f, 0.15f, 0.18f); glLineWidth(1.2f); }
    draw_circle(cx, cy, NODE_R, 0);
    glColor3f(1.0f, 1.0f, 1.0f);
    sprintf(buf, "%d", n->key);
    { int len = (int)strlen(buf); draw_text(cx - len * 4.0f + 1.0f, cy - 5.0f, buf); }
    if (hint) {
        glColor3f(0.95f, 0.95f, 0.6f);
        sprintf(buf, "h%d", n->height);
        draw_text(cx + NODE_R + 3.0f, cy + NODE_R - 4.0f, buf);
    }
}

// сначала все рёбра всего дерева, потом все узлы поверх них.
// линия идёт не от центра к центру, а от нижней точки родителя (y - NODE_R)
// до верхней точки ребёнка (y + NODE_R) — чтобы ребро не перекрывалось кругом узла.
static void render_nodes(Node* root, Node* sel, RotationHighlight* hl, int hint) {
    if (!root) return;
    if (root->left) {
        glColor3f(0.35f, 0.35f, 0.40f); glLineWidth(1.5f);
        glBegin(GL_LINES);
        glVertex2f(root->x, root->y - NODE_R);
        glVertex2f(root->left->x, root->left->y + NODE_R);
        glEnd();
    }
    if (root->right) {
        glColor3f(0.35f, 0.35f, 0.40f); glLineWidth(1.5f);
        glBegin(GL_LINES);
        glVertex2f(root->x, root->y - NODE_R);
        glVertex2f(root->right->x, root->right->y + NODE_R);
        glEnd();
    }
    render_nodes(root->left, sel, hl, hint);
    render_nodes(root->right, sel, hl, hint);
    draw_node(root, sel, hl, hint);
}

void render_tree(Node* root, Node* sel, RotationHighlight* hl) {
    render_nodes(root, sel, hl, 0);
}
void render_tree_hint(Node* root, Node* sel, RotationHighlight* hl, int hint_mode) {
    render_nodes(root, sel, hl, hint_mode);
}

// цвет заливки RB-узла: настоящий красный/тёмный
// выделенный узел получает жёлтый контур вместо тёмного.
// в hint-режиме нарушители (красный-красный) получают яркую обводку.
static void rb_color_fill(RBNode* n, RBNode* sel, int hint) {
    if (rb_is_red(n)) {
        // RED узел: насыщенный красный, чуть темнее если выбран
        if (n == sel) glColor3f(0.90f, 0.20f, 0.20f);
        else          glColor3f(0.75f, 0.15f, 0.15f);
    }
    else {
        // BLACK узел: тёмно-серый (не чисто чёрный — чтобы был виден контур)
        if (n == sel) glColor3f(0.30f, 0.30f, 0.34f);
        else          glColor3f(0.18f, 0.18f, 0.22f);
    }
    // в hint-режиме подсвечиваем нарушение красный-красный оранжевым
    if (hint && rb_is_red(n) &&
        (rb_is_red(n->left) || rb_is_red(n->right))) {
        glColor3f(0.95f, 0.55f, 0.05f);
    }
}

// рисует один RB-узел: заливка по цвету → контур → ключ → метка цвета в hint-режиме.
// контур выделенного узла — жёлтый и толще, остального — светло-серый.
static void draw_rb_node(RBNode* n, RBNode* sel, int hint) {
    char buf[16];
    float cx = n->x, cy = n->y;
    rb_color_fill(n, sel, hint);
    draw_circle(cx, cy, NODE_R, 1);
    // контур: жёлтый для выбранного, иначе светло-серый
    if (n == sel) { glColor3f(1.0f, 1.0f, 0.3f); glLineWidth(2.5f); }
    else { glColor3f(0.55f, 0.55f, 0.60f); glLineWidth(1.2f); }
    draw_circle(cx, cy, NODE_R, 0);
    // ключ всегда белый — хорошо читается и на красном, и на чёрном фоне
    glColor3f(1.0f, 1.0f, 1.0f);
    sprintf(buf, "%d", n->key);
    { int len = (int)strlen(buf); draw_text(cx - len * 4.0f + 1.0f, cy - 5.0f, buf); }
    // в hint-режиме: метка "R" или "B" правее узла, чтобы сразу видеть цвет
    if (hint) {
        glColor3f(0.95f, 0.95f, 0.6f);
        draw_text(cx + NODE_R + 3.0f, cy + NODE_R - 4.0f,
            rb_is_red(n) ? "R" : "B");
    }
}

// структура обхода та же, что в render_nodes для AVL:
// сначала рёбра рекурсивно, потом узлы поверх — чтобы рёбра не перекрывали круги.
// цвет рёбер чуть светлее чем в AVL — на фоне тёмных узлов лучше видно.
static void render_rb_nodes(RBNode* root, RBNode* sel, int hint) {
    if (!root) return;
    if (root->left) {
        glColor3f(0.45f, 0.45f, 0.50f); glLineWidth(1.5f);
        glBegin(GL_LINES);
        glVertex2f(root->x, root->y - NODE_R);
        glVertex2f(root->left->x, root->left->y + NODE_R);
        glEnd();
    }
    if (root->right) {
        glColor3f(0.45f, 0.45f, 0.50f); glLineWidth(1.5f);
        glBegin(GL_LINES);
        glVertex2f(root->x, root->y - NODE_R);
        glVertex2f(root->right->x, root->right->y + NODE_R);
        glEnd();
    }
    render_rb_nodes(root->left, sel, hint);
    render_rb_nodes(root->right, sel, hint);
    draw_rb_node(root, sel, hint);
}

void render_rb_tree(RBNode* root, RBNode* sel, int hint_mode) {
    render_rb_nodes(root, sel, hint_mode);
}

// =============================================
// Элементы интерфейса
// =============================================

void draw_text(float x, float y, const char* s) {
    glRasterPos2f(x, y);
    while (*s) glutBitmapCharacter(GLUT_BITMAP_8_BY_13, (unsigned char)*s++);
}

// 3 состояния кнопки — цвет меняется. Текст центрируется по формуле:
// горизонтально ((ширина - ширина_текста) / 2), вертикально ((высота - 13) / 2)
// 13 — высота шрифта
void draw_button(float x, float y, float w, float h, const char* label, int active, int hovered) {
    float r, g, b;
    if (!active) { r = 0.25f; g = 0.25f; b = 0.28f; }
    else if (hovered) { r = 0.40f; g = 0.60f; b = 0.90f; }
    else { r = 0.28f; g = 0.42f; b = 0.65f; }
    glColor3f(r, g, b);
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
    glColor3f(0.15f, 0.15f, 0.18f); glLineWidth(1.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
    if (active) glColor3f(1.0f, 1.0f, 1.0f); else glColor3f(0.55f, 0.55f, 0.58f);
    { float tw = (float)strlen(label) * 8.0f; draw_text(x + (w - tw) * 0.5f, y + (h - 13.0f) * 0.5f, label); }
}

// верхняя панель с жизнями, счётом и тп
void draw_hud(int lives, int score, int moves) {
    char buf[64]; int i;
    glColor3f(0.95f, 0.30f, 0.30f);
    for (i = 0; i < lives; i++) draw_text(10.0f + i * 18.0f, 570.0f, "<3");
    glColor3f(0.85f, 0.85f, 0.35f);
    sprintf(buf, "Score: %d", score); draw_text(80.0f, 570.0f, buf);
    glColor3f(0.65f, 0.85f, 0.95f);
    sprintf(buf, "Moves: %d", moves); draw_text(200.0f, 570.0f, buf);
}

// 3 цветных кружочка с подписями — те же цвета что в color_normal/color_hint
void draw_legend(float x, float y) {
    float r = 8.0f;
    glColor3f(0.95f, 0.65f, 0.15f); draw_circle(x, y, r, 1);
    glColor3f(1.0f, 1.0f, 1.0f);    draw_text(x + 12.0f, y - 5.0f, "pivot");
    glColor3f(0.55f, 0.85f, 0.35f); draw_circle(x, y - 20.0f, r, 1);
    glColor3f(1.0f, 1.0f, 1.0f);    draw_text(x + 12.0f, y - 25.0f, "new root");
    glColor3f(0.55f, 0.65f, 0.95f); draw_circle(x, y - 40.0f, r, 1);
    glColor3f(1.0f, 1.0f, 1.0f);    draw_text(x + 12.0f, y - 45.0f, "moved child");
}

// легенда для RB режима: красный кружок = RED узел, тёмный = BLACK узел,
// оранжевый = нарушение (два красных подряд) в hint-режиме
void draw_rb_legend(float x, float y) {
    float r = 8.0f;
    glColor3f(0.75f, 0.15f, 0.15f); draw_circle(x, y, r, 1);
    glColor3f(1.0f, 1.0f, 1.0f);    draw_text(x + 12.0f, y - 5.0f, "RED node");
    glColor3f(0.18f, 0.18f, 0.22f); draw_circle(x, y - 20.0f, r, 1);
    glColor3f(0.55f, 0.55f, 0.60f); draw_circle(x, y - 20.0f, r, 0); /* контур */
    glColor3f(1.0f, 1.0f, 1.0f);    draw_text(x + 12.0f, y - 25.0f, "BLACK node");
    glColor3f(0.95f, 0.55f, 0.05f); draw_circle(x, y - 40.0f, r, 1);
    glColor3f(1.0f, 1.0f, 1.0f);    draw_text(x + 12.0f, y - 45.0f, "violation (hint)");
}

// анимация из трёх кружков при наведении на кнопки поворота
// t — время от 0 до 1 (из fmodf в main.c),
// dir — направление (-1 или +1)
// angle = dir * t * π — new_root проходит полукруг за одну итерацию.
// 1.57f — это π/2, начальное смещение чтобы кружок стартовал сверху.
// offs = 18 — радиус орбиты вращения.
void draw_rotation_preview(float x, float y, int dir, float t) {
    float cx = x + 30.0f, cy = y + 30.0f, offs = 18.0f;
    float angle = (float)dir * (t * 3.14159f);
    float px = cx + offs * cosf(angle + 1.57f) * dir;
    float py = cy + offs * sinf(angle + 1.57f);
    glColor3f(0.95f, 0.65f, 0.15f); draw_circle(cx, cy, 6.0f, 1);
    glColor3f(0.55f, 0.85f, 0.35f); draw_circle(px, py, 5.0f, 1);
    glColor3f(0.55f, 0.65f, 0.95f); draw_circle(cx - offs * (float)dir, cy - 10.0f, 4.0f, 1);
    (void)t;
}

// =============================================
// Отрисовка splay
// =============================================

static void color_splay_node(SplayNode* n, SplayNode* sel, int hint, int is_target) {
    if (hint && is_target) {
        // зелёный — цель: именно этот узел нужно поднять в корень
        glColor3f(0.22f, 0.82f, 0.38f); return;
    }
    if (n == sel) glColor3f(0.95f, 0.65f, 0.15f); // выбранный — оранжевый (как pivot в AVL)
    else          glColor3f(0.30f, 0.42f, 0.60f);  // обычный — синеватый, отличается от AVL-серого
}

static void render_splay_nodes(SplayNode* root, SplayNode* sel, int hint, int target_key) {
    if (!root) return;
    // рёбра — те же что у AVL: от нижней точки родителя до верхней точки ребёнка
    if (root->left) {
        glColor3f(0.35f, 0.35f, 0.40f); glLineWidth(1.5f);
        glBegin(GL_LINES);
        glVertex2f(root->x, root->y - NODE_R);
        glVertex2f(root->left->x, root->left->y + NODE_R);
        glEnd();
    }
    if (root->right) {
        glColor3f(0.35f, 0.35f, 0.40f); glLineWidth(1.5f);
        glBegin(GL_LINES);
        glVertex2f(root->x, root->y - NODE_R);
        glVertex2f(root->right->x, root->right->y + NODE_R);
        glEnd();
    }
    render_splay_nodes(root->left, sel, hint, target_key);
    render_splay_nodes(root->right, sel, hint, target_key);

    // рисуем сам узел
    color_splay_node(root, sel, hint, root->key == target_key);
    draw_circle(root->x, root->y, NODE_R, 1);
    // контур: жёлтый для выбранного, иначе тёмный
    if (root == sel) { glColor3f(1.0f, 1.0f, 0.3f); glLineWidth(2.5f); }
    else { glColor3f(0.15f, 0.15f, 0.18f); glLineWidth(1.2f); }
    draw_circle(root->x, root->y, NODE_R, 0);
    // ключ — всегда белый
    glColor3f(1.0f, 1.0f, 1.0f);
    {
        char buf[16]; sprintf(buf, "%d", root->key);
        int len = (int)strlen(buf);
        draw_text(root->x - len * 4.0f + 1.0f, root->y - 5.0f, buf);
    }
}

void render_splay_tree(SplayNode* root, SplayNode* sel, int hint_mode, int target_key) {
    render_splay_nodes(root, sel, hint_mode, target_key);
}