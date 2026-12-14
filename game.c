#include "game.h"
#include "avl.h"
#include "rbtree.h"
#include "render.h"
#include "menu.h"   // из меню приходит выбор дерева игроеом
#include "splay.h"

#include <GL/glut.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <limits.h>

#define NODE_RADIUS  22.0f
#define PAUSE_BEFORE 420   // пауза перед пременением шага авторешения для подсветки (в мс)
#define PAUSE_AFTER  220   // пауза поле шага
#define HINT_PENALTY 80    // штраф за подсказку

Game g;

// индикатор выбранного дерева
#define IS_RB() (g_tree_type == TREE_RB)
#define IS_SPLAY() (g_tree_type == TREE_SPLAY)

// =============================================
// Вспомогательные функции
// =============================================

static void fix_heights(Node* root) {
    if (!root) return;
    fix_heights(root->left); fix_heights(root->right); update_height(root);
}

// поиск родителя узла
static Node* find_parent_of(Node* root, Node* target, Node** parent) {
    if (!root) return NULL;
    if (root->left == target || root->right == target) { *parent = root; return target; }
    { Node* r = find_parent_of(root->left, target, parent); if (r) return r; }
    return find_parent_of(root->right, target, parent);
}

// мгновенный телепорт всего дерева без анимации (вариации для всех трёх деревьев)
static void teleport_all(Node* root) {
    if (!root) return;
    root->x = root->target_x; root->y = root->target_y;
    teleport_all(root->left); teleport_all(root->right);
}

static void rb_teleport_all(RBNode* n) {
    if (!n) return;
    n->x = n->target_x; n->y = n->target_y;
    rb_teleport_all(n->left); rb_teleport_all(n->right);
}


// BST вставка в rb-дерево без поворотов и исправления цветов
static RBNode* rb_insert_raw(RBNode* root, int key) {
    RBNode* z = rb_create_node(key);
    RBNode* y = NULL; RBNode* x = root;
    while (x) {
        y = x;
        if (key < x->key) x = x->left;
        else if (key > x->key) x = x->right;
        else { free(z); return root; }
    }
    z->parent = y;
    if (!y) root = z;
    else if (z->key < y->key) y->left = z;
    else y->right = z;
    if (!z->parent) z->color = RB_BLACK;
    return root;
}

// =============================================
// Всё для кнопки отмены
// =============================================

//освобождение стека изменений в дереве
static void undo_clear(void) {
    int i;
    if (IS_RB()) {
        for (i = 0; i < g.undo_top; i++) { rb_free_tree(g.rb_undo_stack[i]); g.rb_undo_stack[i] = NULL; }
    }
    else if (IS_SPLAY()) {
        for (i = 0; i < g.undo_top; i++) { splay_free_tree(g.splay_undo_stack[i]); g.splay_undo_stack[i] = NULL; }
    }
    else {
        for (i = 0; i < g.undo_top; i++) { free_tree(g.undo_stack[i]); g.undo_stack[i] = NULL; }
    }
    g.undo_top = 0;
}

//запись состояния дерева в стек
static void undo_push(void) {
    if (IS_RB()) {
        if (g.undo_top >= MAX_UNDO) { rb_free_tree(g.rb_undo_stack[0]); memmove(g.rb_undo_stack, g.rb_undo_stack + 1, (MAX_UNDO - 1) * sizeof(RBNode*)); g.undo_top--; }
        g.rb_undo_stack[g.undo_top++] = rb_copy_tree(g.rb_tree);
    }
    else if (IS_SPLAY()) {
        if (g.undo_top >= MAX_UNDO) { splay_free_tree(g.splay_undo_stack[0]); memmove(g.splay_undo_stack, g.splay_undo_stack + 1, (MAX_UNDO - 1) * sizeof(SplayNode*)); g.undo_top--; }
        g.splay_undo_stack[g.undo_top++] = splay_copy_tree(g.splay_tree);
    }
    else {
        if (g.undo_top >= MAX_UNDO) { free_tree(g.undo_stack[0]); memmove(g.undo_stack, g.undo_stack + 1, (MAX_UNDO - 1) * sizeof(Node*)); g.undo_top--; }
        g.undo_stack[g.undo_top++] = copy_tree(g.player_tree);
    }
}

// =============================================
// Инициализация структуры игры
// =============================================
void game_init(int win_w, int win_h) {
    float bh = 34.0f, by = 10.0f, bx = 10.0f;
    (void)win_w; (void)win_h;
    srand((unsigned)time(NULL));
    g.player_tree = g.selected = NULL;
    g.rb_tree = g.rb_selected = NULL;
    g.state = STATE_IDLE;
    g.key_count = g.input_len = g.moves = 0;
    g.input_buf[0] = '\0'; g.lives = 3; g.score = 0; g.hovered_btn = -1;
    g.hint_active = 0; g.hint_penalty_given = 0;
    g.solution_count = g.solution_current = g.solution_pause_ms = 0;
    g.highlight.pivot = g.highlight.new_root = g.highlight.child = NULL;
    g.undo_top = 0;
    g.challenge_mode = 0; g.challenge_diff = 1; g.challenge_base_score = 100;
    strcpy(g.message, "Insert a number or press Random to start");
    g.buttons[BTN_INSERT] = (Button){ bx, by,  75, bh, "Insert" };   bx += 80;
    g.buttons[BTN_RANDOM] = (Button){ bx, by,  75, bh, "Random" };   bx += 80;
    g.buttons[BTN_ROT_LEFT] = (Button){ bx, by, 90, bh, "<- Rot L" }; bx += 95;
    g.buttons[BTN_ROT_RIGHT] = (Button){ bx, by, 90, bh, "Rot R ->" }; bx += 95;
    g.buttons[BTN_RECOLOR] = (Button){ bx, by, 90, bh, "Recolor" };  bx += 95;
    g.buttons[BTN_CHECK] = (Button){ bx, by,  65, bh, "Check" };    bx += 70;
    g.buttons[BTN_HINT] = (Button){ bx, by,  55, bh, "Hint" };     bx += 60;
    g.buttons[BTN_UNDO] = (Button){ bx, by,  55, bh, "Undo" };     bx += 60;
    g.buttons[BTN_ANSWER] = (Button){ bx, by,  85, bh, "Solution" }; bx += 90;
    g.buttons[BTN_RESET] = (Button){ bx, by,  60, bh, "Reset" };
}

// =============================================
// Обновление подсветки узлов при наведении на
// кнопки поворота (работает только для avl
// =============================================
void game_update_highlight(void) {
    Node* sel = g.selected;
    g.highlight.pivot = g.highlight.new_root = g.highlight.child = NULL;
    if (!sel || IS_RB()) return;
    if (g.hovered_btn == BTN_ROT_LEFT && sel->right) {
        g.highlight.pivot = sel; g.highlight.new_root = sel->right;
        g.highlight.child = sel->right->left;
    }
    else if (g.hovered_btn == BTN_ROT_RIGHT && sel->left) {
        g.highlight.pivot = sel; g.highlight.new_root = sel->left;
        g.highlight.child = sel->left->right;
    }
}

// =============================================
// Вставка ключа в активное дерево (для всех типов)
// =============================================
void game_insert(int key) {
    int i, cnt;
    if (g.state == STATE_BALANCING || g.state == STATE_FAIL) {
        strcpy(g.message, "Finish balancing first, then press Check!"); return;
    }
    if (g.state == STATE_ANIMATING ||
        g.state == STATE_SOLUTION_PAUSE || g.state == STATE_SOLUTION_ANIM) {
        strcpy(g.message, "Wait for animation..."); return;
    }
    if (key <= 0 || key > 999) { strcpy(g.message, "Enter 1..999"); return; }
    for (i = 0; i < g.key_count; i++)
        if (g.keys[i] == key) { strcpy(g.message, "Key already exists!"); return; }
    if (g.key_count >= 200) { strcpy(g.message, "Tree full (200 nodes)"); return; }
    g.keys[g.key_count++] = key;
    //вставка в деревья без баланса
    if (IS_RB()) {
        g.rb_tree = rb_insert_raw(g.rb_tree, key);
        cnt = 0; rb_assign_coords(g.rb_tree, 0, &cnt);
        rb_teleport_all(g.rb_tree);
        g.rb_selected = NULL;
    }
    else if (IS_SPLAY()) {
        g.splay_tree = splay_insert_raw(g.splay_tree, key);
        g.splay_target_key = key;
        { int cnt = 0; splay_assign_coords(g.splay_tree, 0, &cnt); }
        splay_teleport_all(g.splay_tree);
        g.splay_selected = NULL;
    }
    else {
        g.player_tree = bst_insert(g.player_tree, key);
        fix_heights(g.player_tree);
        cnt = 0; assign_coords(g.player_tree, 0, &cnt);
        teleport_all(g.player_tree);
        g.selected = NULL;
    }
    //сброс всех нужных состояний + очистка стека
    g.moves = 0; g.hint_active = 0; g.hint_penalty_given = 0;
    g.highlight.pivot = g.highlight.new_root = g.highlight.child = NULL;
    undo_clear();
    //переход в состояние ожидания балансировки
    g.state = STATE_BALANCING;

    if (IS_RB()) {
        sprintf(g.message, "Added %d. Fix the RB tree, then press Check!", key);
    }
    else if (IS_SPLAY()) {
        sprintf(g.message, "Added %d. Splay it to the root!", key);
    }
    else {
        sprintf(g.message, "Added %d. Balance the tree, then press Check!", key);
    }
    
}


// =============================================
// Повороты
// =============================================

// единая функция для поворота всех типов деревьев
static void do_rotation(int dir) {
    int cnt;
    //проверка на состояние игры
    if (g.state != STATE_BALANCING && g.state != STATE_FAIL) {
        strcpy(g.message, "You can only rotate during balancing!"); return;
    }
    if (IS_RB()) {
        RBNode* sel = g.rb_selected;
        RBNode* nr;
        if (!sel) { strcpy(g.message, "Select a node first!"); return; }
        if (dir == -1 && !sel->right) { strcpy(g.message, "No right child"); return; }
        if (dir == 1 && !sel->left) { strcpy(g.message, "No left child");  return; }
        undo_push(); g.moves++;
        if (dir == -1) rb_rotate_left(sel);
        else           rb_rotate_right(sel);
        { RBNode* t = sel; while (t->parent) t = t->parent; g.rb_tree = t; }
        g.rb_selected = sel;
        cnt = 0; rb_assign_coords(g.rb_tree, 0, &cnt);
        rb_teleport_all(g.rb_tree);
        g.state = STATE_BALANCING;
        sprintf(g.message, "%s rotation (move %d)", dir == -1 ? "Left" : "Right", g.moves);
        return;
    }
    if (IS_SPLAY()) {
        SplayNode* sel = g.splay_selected;
        if (!sel) { strcpy(g.message, "Select a node first!"); return; }
        undo_push(); g.moves++;
        if (dir == -1) g.splay_tree = splay_rotate_left(g.splay_tree, sel);
        else           g.splay_tree = splay_rotate_right(g.splay_tree, sel);
        g.splay_selected = sel;
        { int cnt = 0; splay_assign_coords(g.splay_tree, 0, &cnt); }
        splay_teleport_all(g.splay_tree);
        g.state = STATE_BALANCING;
        sprintf(g.message, "%s rotation (move %d). Root=%d",
            dir == -1 ? "Left" : "Right", g.moves, g.splay_tree ? g.splay_tree->key : -1);
        return;
    }
    // авл
    {
        Node* sel = g.selected; Node* parent = NULL; Node* nr;
        if (!sel) { strcpy(g.message, "Select a node first!"); return; }
        if (dir == -1 && !sel->right) { strcpy(g.message, "No right child"); return; }
        if (dir == 1 && !sel->left) { strcpy(g.message, "No left child");  return; }
        if (g.hint_active) g.hint_active = 0;
        undo_push(); g.moves++;
        find_parent_of(g.player_tree, sel, &parent);
        nr = (dir == -1) ? rotate_left(sel) : rotate_right(sel);
        if (!parent) g.player_tree = nr;
        else if (parent->left == sel) parent->left = nr;
        else parent->right = nr;
        g.selected = nr;
        fix_heights(g.player_tree);
        cnt = 0; assign_coords(g.player_tree, 0, &cnt);
        teleport_all(g.player_tree);
        g.highlight.pivot = g.highlight.new_root = g.highlight.child = NULL;
        g.state = STATE_BALANCING;
        sprintf(g.message, "%s rotation (move %d)", dir == -1 ? "Left" : "Right", g.moves);
    }
}
//по сути нам из структуры game сразу приходят и выделенная
//вершина, и какое это дерево, а в функцию остаётся передать
//только направление
void game_rotate_left_selected(void) { do_rotation(-1); }
void game_rotate_right_selected(void) { do_rotation(1); }

// =============================================
// Перекраска только для RB-tree
// =============================================
void game_recolor_selected(void) {
    if (!IS_RB()) { strcpy(g.message, "Recolor only in RB mode!"); return; }
    if (g.state != STATE_BALANCING && g.state != STATE_FAIL) {
        strcpy(g.message, "You can only recolor during balancing!"); return;
    }
    if (!g.rb_selected) { strcpy(g.message, "Select a node first!"); return; }
    undo_push(); g.moves++;
    g.rb_selected->color = rb_is_red(g.rb_selected) ? RB_BLACK : RB_RED;
    sprintf(g.message, "Recolored node %d -> %s (move %d)",
        g.rb_selected->key,
        rb_is_red(g.rb_selected) ? "RED" : "BLACK",
        g.moves);
}

// =============================================
// Подсказка
// =============================================

void game_toggle_hint(void) {
    if (g.state != STATE_BALANCING && g.state != STATE_FAIL) {
        strcpy(g.message, "Hint is only available during balancing!"); return;
    }
    g.hint_active = !g.hint_active;
    if (g.hint_active && !g.hint_penalty_given) {
        g.score -= HINT_PENALTY; if (g.score < 0) g.score = 0;
        g.hint_penalty_given = 1;
        if (IS_RB())
            sprintf(g.message, "Hint ON (-%d pts). RED nodes highlighted", HINT_PENALTY);
        else
            sprintf(g.message, "Hint ON (-%d pts). Green=balanced, Red=unbalanced, h=height", HINT_PENALTY);
    }
    else if (!g.hint_active) {
        strcpy(g.message, "Hint OFF");
    }
    else {
        strcpy(g.message, IS_RB() ? "Hint ON. RED nodes highlighted"
            : "Hint ON. Green=balanced, Red=unbalanced, h=height");
    }
}

// =============================================
// Работа со стеком undo
// =============================================
void game_undo(void) {
    int cnt;
    if (g.state != STATE_BALANCING) {
        strcpy(g.message, "Undo only available during balancing!"); return;
    }
    if (g.undo_top == 0) { strcpy(g.message, "Nothing to undo!"); return; }
    if (IS_RB()) {
        rb_free_tree(g.rb_tree);
        g.rb_tree = g.rb_undo_stack[--g.undo_top];
        g.rb_undo_stack[g.undo_top] = NULL;
        g.rb_selected = NULL;
        cnt = 0; rb_assign_coords(g.rb_tree, 0, &cnt);
        rb_teleport_all(g.rb_tree);
    }
    else if (IS_SPLAY()) {
        splay_free_tree(g.splay_tree);
        g.splay_tree = g.splay_undo_stack[--g.undo_top];
        g.splay_undo_stack[g.undo_top] = NULL;
        g.splay_selected = NULL;
        { int cnt = 0; splay_assign_coords(g.splay_tree, 0, &cnt); }
        splay_teleport_all(g.splay_tree);
    }
    else {
        free_tree(g.player_tree);
        g.player_tree = g.undo_stack[--g.undo_top];
        g.undo_stack[g.undo_top] = NULL;
        g.selected = NULL;
        fix_heights(g.player_tree);
        cnt = 0; assign_coords(g.player_tree, 0, &cnt);
        teleport_all(g.player_tree);
        g.highlight.pivot = g.highlight.new_root = g.highlight.child = NULL;
    }
    if (g.moves > 0) g.moves--;
    sprintf(g.message, "Undo! Moves: %d", g.moves);
}

// =============================================
// Проверка правильности дерева
// =============================================
void game_check(void) {
    int bonus, ok;
    if (g.state != STATE_BALANCING && g.state != STATE_FAIL) {
        strcpy(g.message, "Nothing to check right now."); return;
    }
    if (IS_RB()) {
        if (!g.rb_tree) { strcpy(g.message, "Tree is empty!"); return; }
        ok = rb_is_valid(g.rb_tree);
    }
    else if (IS_SPLAY()) {
        if (!g.splay_tree) { strcpy(g.message, "Tree is empty!"); return; }
        ok = (g.splay_tree->key == g.splay_target_key);
    }
    else {
        if (!g.player_tree) { strcpy(g.message, "Tree is empty!"); return; }
        ok = is_balanced(g.player_tree) && is_valid_bst(g.player_tree, INT_MIN, INT_MAX);
    }
    if (ok) {
        if (g.challenge_mode) {
            bonus = g.challenge_base_score - (g.moves > 2 ? (g.moves - 2) * 50 : 0);
            if (bonus < 0) bonus = 0;
            g.score += g.challenge_base_score + bonus;
            g.state = STATE_WIN;
            sprintf(g.message, "[%s] Correct! +%d pts (moves: %d). Press Next!",
                g.challenge_diff == 1 ? "Easy" : g.challenge_diff == 2 ? "Medium" : "Hard",
                g.challenge_base_score + bonus, g.moves);
        }
        else {
            bonus = 200 - (g.moves > 2 ? (g.moves - 2) * 40 : 0);
            if (bonus < 0) bonus = 0;
            g.score += 100 + bonus;
            g.state = STATE_WIN;
            sprintf(g.message, "Correct! +%d pts (moves: %d). Insert next node!", 100 + bonus, g.moves);
        }
        undo_clear(); g.hint_active = 0;
    }
    else {
        g.lives--;
        if (g.lives <= 0) {
            g.lives = 0; g.state = STATE_GAME_OVER;
            sprintf(g.message, "GAME OVER! Final score: %d", g.score);
        }
        else {
            g.state = STATE_FAIL;
            sprintf(g.message, IS_RB()
                ? "Not valid! %d lives left. Keep trying or use Solution."
                : "Not balanced! %d lives left. Keep trying or use Solution.",
                g.lives);
        }
    }
}

// =============================================
// Блок авторешения
// =============================================

static void apply_rb_step(RBStep* s) {
    RBNode* n = rb_find_node(g.rb_tree, s->node_key);
    int cnt;
    if (!n) return;
    if (s->action == RB_STEP_RECOLOR) {
        n->color = (RBColor)s->new_color;
    }
    else {
        RBNode* par = n->parent; RBNode* nr;
        if (s->action == RB_STEP_ROT_LEFT) {
            if (!n->right) return;
            nr = n->right;
            n->right = nr->left;
            if (nr->left) nr->left->parent = n;
            nr->parent = par;
            if (!par) g.rb_tree = nr;
            else if (par->left == n) par->left = nr; else par->right = nr;
            nr->left = n; n->parent = nr;
        }
        else {
            if (!n->left) return;
            nr = n->left;
            n->left = nr->right;
            if (nr->right) nr->right->parent = n;
            nr->parent = par;
            if (!par) g.rb_tree = nr;
            else if (par->left == n) par->left = nr; else par->right = nr;
            nr->right = n; n->parent = nr;
        }
        //пересчёт координат target_x, target_y
        cnt = 0; rb_assign_coords(g.rb_tree, 0, &cnt);
    }
}
// АВЛ: поиск узла по ключу, его родителя, применение поворота, пересчёт высот
// используется только в game_solution_tick
static void apply_rotation_by_key(int node_key, int dir) {
    Node* sel = find_node_by_key(g.player_tree, node_key);
    Node* parent = NULL; Node* nr;
    if (!sel) return;
    find_parent_of(g.player_tree, sel, &parent);
    nr = (dir == -1) ? rotate_left(sel) : rotate_right(sel);
    if (!parent) g.player_tree = nr;
    else if (parent->left == sel) parent->left = nr;
    else parent->right = nr;
    fix_heights(g.player_tree);
}

// логика автоматического решения
//(Штраф −150 очков и −1 жизнь)
void game_start_solution(void) {
    if (g.state != STATE_BALANCING && g.state != STATE_FAIL) {
        strcpy(g.message, "Nothing to solve right now."); return;
    }
    g.score -= 150; if (g.score < 0) g.score = 0;
    g.lives--;      if (g.lives <= 0) { g.lives = 0; g.state = STATE_GAME_OVER; return; }

    if (IS_RB()) {
        if (!g.rb_tree) { strcpy(g.message, "Tree is empty!"); return; }
        rb_compute_solution_steps(g.rb_tree, g.rb_solution_steps, &g.solution_count);
        if (g.solution_count == 0) { strcpy(g.message, "Already valid! Press Check."); return; }
        g.solution_current = 0;
        sprintf(g.message, "[RB Step 1/%d] %s", g.solution_count, g.rb_solution_steps[0].label);
        g.solution_pause_ms = 0;
        g.state = STATE_SOLUTION_PAUSE;
        return;
    }
    else if (IS_SPLAY()) {
        if (!g.splay_tree) { strcpy(g.message, "Tree is empty!"); return; }
        compute_splay_steps(g.splay_tree, g.splay_target_key,
            g.splay_sol_steps, &g.solution_count);
        if (g.solution_count == 0) { strcpy(g.message, "Already at root!"); return; }
        g.solution_current = 0;
        sprintf(g.message, "[Splay Step 1/%d]", g.solution_count);
        g.solution_pause_ms = 0;
        g.state = STATE_SOLUTION_PAUSE;
        return;
    }
    //авл
    if (!g.player_tree) { strcpy(g.message, "Tree is empty!"); return; }
    if (is_balanced(g.player_tree)) { strcpy(g.message, "Already balanced! Press Check."); return; }
    compute_solution_steps(g.player_tree, g.solution_steps, &g.solution_count);
    if (g.solution_count == 0) { strcpy(g.message, "No steps needed."); return; }
    g.solution_current = 0;
    {
        RotationStep* s = &g.solution_steps[0];
        Node* pivot = find_node_by_key(g.player_tree, s->node_key);
        g.highlight.pivot = pivot;
        if (pivot) {
            g.highlight.new_root = (s->direction == -1) ? pivot->right : pivot->left;
            g.highlight.child = g.highlight.new_root ?
                (s->direction == -1 ? g.highlight.new_root->left
                    : g.highlight.new_root->right) : NULL;
        }
        sprintf(g.message, "[Step 1/%d] %s", g.solution_count, s->label);
    }
    g.solution_pause_ms = 0;
    g.state = STATE_SOLUTION_PAUSE;
}

//вызывается каждый кадр из timer_cb
//управляет логикой авто-решения
//вызывает шаги из массива, пересчитывает координаты
void game_solution_tick(int elapsed_ms) {
    int cnt;

    if (IS_RB()) {
        if (g.state == STATE_SOLUTION_PAUSE) {
            g.solution_pause_ms += elapsed_ms;
            if (g.solution_pause_ms >= PAUSE_BEFORE) {
                RBStep* s = &g.rb_solution_steps[g.solution_current];
                apply_rb_step(s);
                g.solution_pause_ms = 0;
                g.state = STATE_SOLUTION_ANIM;
            }
        }
        else if (g.state == STATE_SOLUTION_ANIM) {
            RBStep* prev = &g.rb_solution_steps[g.solution_current];
            int anim_done = (prev->action == RB_STEP_RECOLOR) ? 1 : !rb_is_animating(g.rb_tree);
            if (anim_done) {
                g.solution_pause_ms += elapsed_ms;
                if (g.solution_pause_ms >= PAUSE_AFTER) {
                    g.solution_pause_ms = 0;
                    g.solution_current++;
                    if (g.solution_current >= g.solution_count) {
                        g.state = STATE_WIN;
                        sprintf(g.message, g.challenge_mode ?
                            "RB fixed by Solution! Press Next." :
                            "RB tree is valid! Insert next node.");
                    }
                    else {
                        RBStep* s = &g.rb_solution_steps[g.solution_current];
                        sprintf(g.message, "[RB Step %d/%d] %s",
                            g.solution_current + 1, g.solution_count, s->label);
                        g.state = STATE_SOLUTION_PAUSE;
                    }
                }
            }
        }
        return;
    }
    if (IS_SPLAY()) {
        if (g.state == STATE_SOLUTION_PAUSE) {
            g.solution_pause_ms += elapsed_ms;
            if (g.solution_pause_ms >= PAUSE_BEFORE) {
                SplayStep* s = &g.splay_sol_steps[g.solution_current];
                SplayNode* sel = splay_find_node(g.splay_tree, s->node_key);
                if (!sel) {
                    g.state = STATE_BALANCING;
                    strcpy(g.message, "Solution error: node not found. Try manually.");
                    return;
                }
                if (s->direction == -1) g.splay_tree = splay_rotate_left(g.splay_tree, sel);
                else                    g.splay_tree = splay_rotate_right(g.splay_tree, sel);
                { int cnt = 0; splay_assign_coords(g.splay_tree, 0, &cnt); }
                g.solution_pause_ms = 0; g.state = STATE_SOLUTION_ANIM;
            }
        }
        else if (g.state == STATE_SOLUTION_ANIM) {
            if (!splay_is_animating(g.splay_tree)) {
                g.solution_pause_ms += elapsed_ms;
                if (g.solution_pause_ms >= PAUSE_AFTER) {
                    g.solution_pause_ms = 0; g.solution_current++;
                    if (g.solution_current >= g.solution_count) {
                        if (g.splay_tree && g.splay_tree->key == g.splay_target_key) {
                            g.state = STATE_WIN;
                            strcpy(g.message, g.challenge_mode ?
                                "Splay done! Press Next." : "Splay done! Insert next node.");
                        }
                        else {
                            g.state = STATE_BALANCING;
                            strcpy(g.message, "Solution incomplete. Try manually.");
                        }
                    }
                    else {
                        sprintf(g.message, "[Splay Step %d/%d]",
                            g.solution_current + 1, g.solution_count);
                        g.state = STATE_SOLUTION_PAUSE;
                    }
                }
            }
        }
        return;
    }

 //авл
    {
        RotationStep* s;
        if (g.state == STATE_SOLUTION_PAUSE) {
            g.solution_pause_ms += elapsed_ms;
            if (g.solution_pause_ms >= PAUSE_BEFORE) {
                s = &g.solution_steps[g.solution_current];
                apply_rotation_by_key(s->node_key, s->direction);
                cnt = 0; assign_coords(g.player_tree, 0, &cnt);
                g.solution_pause_ms = 0;
                g.state = STATE_SOLUTION_ANIM;
            }
            return;
        }
        if (g.state == STATE_SOLUTION_ANIM) {
            if (!is_animating(g.player_tree)) {
                g.solution_pause_ms += elapsed_ms;
                if (g.solution_pause_ms >= PAUSE_AFTER) {
                    g.solution_pause_ms = 0;
                    g.solution_current++;
                    if (g.solution_current >= g.solution_count) {
                        g.highlight.pivot = g.highlight.new_root = g.highlight.child = NULL;
                        g.state = STATE_WIN;
                        sprintf(g.message, g.challenge_mode ?
                            "Balanced by Solution! Press Next." :
                            "Balanced by Solution! (%d steps) Insert next node.",
                            g.solution_count);
                    }
                    else {
                        s = &g.solution_steps[g.solution_current];
                        {
                            Node* pivot = find_node_by_key(g.player_tree, s->node_key);
                            g.highlight.pivot = pivot;
                            if (pivot) {
                                g.highlight.new_root = (s->direction == -1) ? pivot->right : pivot->left;
                                g.highlight.child = g.highlight.new_root ?
                                    (s->direction == -1 ? g.highlight.new_root->left
                                        : g.highlight.new_root->right) : NULL;
                            }
                        }
                        sprintf(g.message, "[Step %d/%d] %s",
                            g.solution_current + 1, g.solution_count, s->label);
                        g.state = STATE_SOLUTION_PAUSE;
                    }
                }
            }
        }
    }
}

// =============================================
// Ресет и play again
// =============================================
void game_reset(void) {
    int i;
    for (i = 0; i < g.undo_top; i++) {
        free_tree(g.undo_stack[i]);           
        g.undo_stack[i] = NULL;
        rb_free_tree(g.rb_undo_stack[i]);     
        g.rb_undo_stack[i] = NULL;
        splay_free_tree(g.splay_undo_stack[i]); 
        g.splay_undo_stack[i] = NULL;
    }
    g.undo_top = 0;
    free_tree(g.player_tree);   g.player_tree = g.selected = NULL;
    rb_free_tree(g.rb_tree);    g.rb_tree = g.rb_selected = NULL;
    splay_free_tree(g.splay_tree); g.splay_tree = g.splay_selected = NULL;
    g.key_count = g.input_len = g.moves = 0; g.input_buf[0] = '\0';
    g.state = STATE_IDLE; g.hovered_btn = -1;
    g.hint_active = 0; g.hint_penalty_given = 0;
    g.solution_count = g.solution_current = g.solution_pause_ms = 0;
    g.highlight.pivot = g.highlight.new_root = g.highlight.child = NULL;
    g.lives = 3; g.score = 0;
    g.challenge_mode = 0; g.challenge_diff = 1; g.challenge_base_score = 100;
    strcpy(g.message, "Insert a number or press Random to start");
}

void game_play_again(void) {
    if (g.state == STATE_GAME_OVER) {
        int ch = g.challenge_mode;
        game_reset();
        if (ch) { g.challenge_mode = 1; game_gen_challenge(); }
        g.lives = 3; g.score = 0;
    }
    else if (g.challenge_mode) {
        game_next_challenge();
    }
    else {
        game_reset();
    }
}

// =============================================
// Выбор узла мышью
// =============================================
static Node* node_at_avl(Node* root, float mx, float my) {
    Node* f; float dx, dy;
    if (!root) return NULL;
    dx = root->x - mx; dy = root->y - my;
    if (sqrtf(dx * dx + dy * dy) <= NODE_RADIUS + 4.0f) return root;
    f = node_at_avl(root->left, mx, my);
    return f ? f : node_at_avl(root->right, mx, my);
}
static RBNode* node_at_rb(RBNode* root, float mx, float my) {
    RBNode* f; float dx, dy;
    if (!root) return NULL;
    dx = root->x - mx; dy = root->y - my;
    if (sqrtf(dx * dx + dy * dy) <= NODE_RADIUS + 4.0f) return root;
    f = node_at_rb(root->left, mx, my);
    return f ? f : node_at_rb(root->right, mx, my);
}
static SplayNode* node_at_splay(SplayNode* r, float mx, float my) {
    SplayNode* f; float dx, dy;
    if (!r) return NULL;
    dx = r->x - mx; dy = r->y - my;
    if (sqrtf(dx * dx + dy * dy) <= NODE_RADIUS + 4.0f) return r;
    f = node_at_splay(r->left, mx, my);
    return f ? f : node_at_splay(r->right, mx, my);
}
void game_select_node(float mx, float my) {
    if (IS_RB()) {
        RBNode* f = node_at_rb(g.rb_tree, mx, my);
        if (f) {
            g.rb_selected = f;
            sprintf(g.message, "Node %d [%s]", f->key, rb_is_red(f) ? "RED" : "BLACK");
        }
    }
    else if (IS_SPLAY()) {
        SplayNode* f = node_at_splay(g.splay_tree, mx, my);
        if (f) {
            g.splay_selected = f;
            sprintf(g.message, "Selected %d. Splay target: %d", f->key, g.splay_target_key);
        }
    }
    else {
        Node* f = node_at_avl(g.player_tree, mx, my);
        if (f) {
            g.selected = f;
            sprintf(g.message, "Node %d bf=%d h=%d", f->key, get_balance(f), f->height);
            game_update_highlight();
        }
    }
}
//проверка попадания по кнопке (используется в main)
int button_hit(ButtonID id, float mx, float my) {
    Button* b = &g.buttons[id];
    return mx >= b->x && mx <= b->x + b->w && my >= b->y && my <= b->y + b->h;
}

// =============================================
// Режим челенджа
// =============================================
void game_insert_random(void) { game_insert(rand() % 98 + 1); }

static int count_imbalanced_avl(Node* root) {
    int bf;
    if (!root) return 0;
    bf = get_balance(root);
    return (bf > 1 || bf < -1 ? 1 : 0) + count_imbalanced_avl(root->left) + count_imbalanced_avl(root->right);
}
static int count_rb_violations(RBNode* root) {
    int count = 0;
    RBNode* stack[512]; int top = 0;
    if (root && rb_is_red(root)) count++;
    stack[top++] = root;
    while (top > 0) {
        RBNode* n = stack[--top];
        if (!n) continue;
        if (rb_is_red(n)) {
            if (rb_is_red(n->left))  count++;
            if (rb_is_red(n->right)) count++;
        }
        stack[top++] = n->left;
        stack[top++] = n->right;
    }
    if (!rb_is_balanced_black(root)) count++;
    return count;
}
static void rb_break_tree(RBNode* root, int target) {
    RBNode* nodes[512]; int n = 0;
    RBNode* stack[512]; int top = 0;
    int attempts = 0;
    stack[top++] = root;
    while (top > 0) {
        RBNode* nd = stack[--top];
        if (!nd) continue;
        nodes[n++] = nd;
        stack[top++] = nd->left;
        stack[top++] = nd->right;
    }
    while (count_rb_violations(root) < target && attempts < 200) {
        int idx = rand() % n;
        RBNode* nd = nodes[idx];
        if (!nd->parent) { attempts++; continue; }
        nd->color = rb_is_red(nd) ? RB_BLACK : RB_RED;
        attempts++;
    }
}

static int calc_difficulty(int n) { return n <= 1 ? 1 : n <= 3 ? 2 : 3; }
static int base_score_for_diff(int d) { return d == 1 ? 100 : d == 2 ? 250 : 500; }

void game_gen_challenge(void) {
    int pool[98], i, j, tmp, pick;
    int imbal, diff;
    int node_count = 6 + rand() % 11;

    for (i = 0; i < 98; i++) pool[i] = i + 1;
    do {
        for (i = 97; i > 0; i--) {
            j = rand() % (i + 1);
            tmp = pool[i]; pool[i] = pool[j]; pool[j] = tmp;
        }
        free_tree(g.player_tree);       g.player_tree = NULL;
        rb_free_tree(g.rb_tree);        g.rb_tree = NULL;
        splay_free_tree(g.splay_tree);  g.splay_tree = NULL;
        g.key_count = 0;

        for (pick = 0; pick < node_count; pick++) {
            if (IS_RB())
                g.rb_tree = rb_insert(g.rb_tree, pool[pick]);
            else if (IS_SPLAY())
                g.splay_tree = splay_insert_raw(g.splay_tree, pool[pick]);
            else
                g.player_tree = bst_insert(g.player_tree, pool[pick]);
            g.keys[g.key_count++] = pool[pick];
        }
        if (!IS_RB() && !IS_SPLAY()) fix_heights(g.player_tree);

        if (IS_RB()) {
            int target = (node_count <= 7) ? 1 : (node_count <= 10) ? 2 : 3;
            rb_break_tree(g.rb_tree, target);
            imbal = count_rb_violations(g.rb_tree);
        }
        else if (IS_SPLAY()) {
            int r;
            for (r = 0; r < 3; r++) {
                int idx = rand() % node_count;
                g.splay_tree = splay(g.splay_tree, pool[idx]);
            }
            int max_depth = 0;
            splay_max_depth(g.splay_tree, 0, &max_depth);
            if (max_depth > node_count / 2 + 3) continue;
            imbal = 1;
        }
        else {
            imbal = count_imbalanced_avl(g.player_tree);
        }
    } while (imbal < 1);

    if (IS_SPLAY()) {
        int cnt = 0; splay_assign_coords(g.splay_tree, 0, &cnt);
        splay_teleport_all(g.splay_tree); g.splay_selected = NULL;
    }
    else if (IS_RB()) {
        int cnt = 0; rb_assign_coords(g.rb_tree, 0, &cnt);
        rb_teleport_all(g.rb_tree); g.rb_selected = NULL;
    }
    else {
        int cnt = 0; assign_coords(g.player_tree, 0, &cnt);
        teleport_all(g.player_tree); g.selected = NULL;
    }

    g.moves = 0; g.hint_active = 0; g.hint_penalty_given = 0;
    g.highlight.pivot = g.highlight.new_root = g.highlight.child = NULL;
    undo_clear();

    diff = calc_difficulty(imbal);
    g.challenge_mode = 1;
    g.challenge_diff = diff;
    g.challenge_base_score = base_score_for_diff(diff);
    g.state = STATE_BALANCING;

    if (IS_SPLAY()) {
        g.splay_target_key = pool[rand() % node_count];
        sprintf(g.message, "[%s] Splay %d to root! (%d nodes) +%d pts",
            diff == 1 ? "Easy" : diff == 2 ? "Medium" : "Hard",
            g.splay_target_key, node_count, g.challenge_base_score);
    }
    else {
        sprintf(g.message, "[%s] Fix the tree! (%d nodes, %d violations) +%d pts",
            diff == 1 ? "Easy" : diff == 2 ? "Medium" : "Hard",
            node_count, imbal, g.challenge_base_score);
    }
}

void game_next_challenge(void) {
    int lives = g.lives, score = g.score;
    game_gen_challenge();
    g.lives = lives; g.score = score;
}