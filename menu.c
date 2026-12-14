#include "menu.h"
#include "render.h"
#include "game.h"
#include "viz.h"
#include "rb_viz.h"
#include "splay_viz.h"
#include <GL/glut.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>

AppScreen g_screen = APP_MENU;
AppMode   g_mode = MODE_TRAINER;
TreeType  g_tree_type = TREE_AVL;

// =============================================
// Рисование
// =============================================

static void draw_rect(float x, float y, float w, float h, float r, float g, float b) {
    glColor3f(r, g, b);
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x + w, y);
    glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}
static void draw_rect_outline(float x, float y, float w, float h, float r, float g, float b, float lw) {
    glColor3f(r, g, b); glLineWidth(lw);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y); glVertex2f(x + w, y);
    glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}
static void draw_centered(float cx, float cy, const char* s) {
    float tw = (float)strlen(s) * 8.0f;
    draw_text(cx - tw * 0.5f, cy - 6.0f, s);
}

static void big_btn(float x, float y, float w, float h, const char* label, int hov, int avail) {
    float br = avail ? (hov ? 0.45f : 0.28f) : 0.20f;
    float bg = avail ? (hov ? 0.65f : 0.45f) : 0.20f;
    float bb = avail ? (hov ? 0.95f : 0.72f) : 0.22f;
    draw_rect(x, y, w, h, br, bg, bb);
    draw_rect_outline(x, y, w, h, 0.12f, 0.12f, 0.14f, 1.2f);
    if (avail) glColor3f(1.0f, 1.0f, 1.0f); else glColor3f(0.45f, 0.45f, 0.48f);
    draw_centered(x + w * 0.5f, y + h * 0.5f, label);
}

static int in_box(float mx, float my, float x, float y, float w, float h) {
    return mx >= x && mx <= x + w && my >= y && my <= y + h;
}
//декорации для начального экрана
static void draw_deco_tree(float cx, float cy, float scale) {
    float pos[7][2] = { {0,0},{-2,1},{2,1},{-3,2},{-1,2},{1,2},{3,2} };
    int edges[6][2] = { {0,1},{0,2},{1,3},{1,4},{2,5},{2,6} };
    int i;
    glColor3f(0.22f, 0.28f, 0.35f); glLineWidth(1.5f);
    for (i = 0; i < 6; i++) {
        float ax = cx + pos[edges[i][0]][0] * scale * 30;
        float ay = cy + pos[edges[i][0]][1] * scale * 30;
        float bx = cx + pos[edges[i][1]][0] * scale * 30;
        float by_ = cy + pos[edges[i][1]][1] * scale * 30;
        glBegin(GL_LINES); glVertex2f(ax, ay); glVertex2f(bx, by_); glEnd();
    }
    for (i = 0; i < 7; i++) {
        float nx = cx + pos[i][0] * scale * 30;
        float ny = cy + pos[i][1] * scale * 30;
        glColor3f(0.18f, 0.32f, 0.42f);
        {
            int j; float a;
            glBegin(GL_TRIANGLE_FAN); glVertex2f(nx, ny);
            for (j = 0; j <= 20; j++) {
                a = 2 * 3.14159f * j / 20;
                glVertex2f(nx + 12 * scale * cosf(a), ny + 12 * scale * sinf(a));
            }
            glEnd();
        }
    }
}

// =============================================
// Главное меню
// =============================================
void menu_draw(int win_w, int win_h) {
    float cx = (float)win_w * 0.5f;
    float cy = (float)win_h * 0.5f;
    int t = glutGet(GLUT_ELAPSED_TIME);
    float pulse = 0.5f + 0.5f * sinf(t * 0.002f);

    glClearColor(0.10f, 0.10f, 0.13f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    draw_deco_tree(cx - 300, cy - 60, 1.0f);
    draw_deco_tree(cx + 300, cy - 60, 1.0f);
    draw_deco_tree(cx, cy - 180, 0.6f);

    glColor3f(0.45f + pulse * 0.25f, 0.75f, 0.95f);
    draw_centered(cx, cy + 155, "A V L  T R E E  T R A I N E R");
    glColor3f(0.50f, 0.50f, 0.55f);
    draw_centered(cx, cy + 130, "Learn and visualize AVL tree balancing");

    big_btn(cx - 100, cy + 50, 200, 50, "S T A R T", 0, 1);

    glColor3f(0.30f, 0.30f, 0.35f);
    draw_text(10, 10, "v1.0 | AVL Tree Trainer");
}

void menu_click(float mx, float my, int win_w, int win_h) {
    float cx = (float)win_w * 0.5f;
    float cy = (float)win_h * 0.5f;
    if (in_box(mx, my, cx - 100, cy + 50, 200, 50))
        g_screen = APP_MODE_SELECT;
}

// =============================================
// Выбор режима
// =============================================
void mode_select_draw(int win_w, int win_h) {
    float cx = (float)win_w * 0.5f;
    float cy = (float)win_h * 0.5f;

    glClearColor(0.10f, 0.10f, 0.13f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glColor3f(0.75f, 0.85f, 0.95f);
    draw_centered(cx, cy + 160, "Choose Mode");

    big_btn(cx - 310, cy + 40, 180, 80, "Trainer", 0, 1);
    glColor3f(0.60f, 0.60f, 0.65f);
    draw_centered(cx - 220, cy + 20, "Balance trees yourself");
    draw_centered(cx - 220, cy + 6, "Score points, keep lives");

    big_btn(cx - 90, cy + 40, 180, 80, "Challenge", 0, 1);
    glColor3f(0.60f, 0.60f, 0.65f);
    draw_centered(cx, cy + 20, "Fix a given tree");
    draw_centered(cx, cy + 6, "Earn stars, climb levels");

    big_btn(cx + 110, cy + 40, 180, 80, "Visualizer", 0, 1);
    glColor3f(0.60f, 0.60f, 0.65f);
    draw_centered(cx + 200, cy + 20, "Watch tree balance itself");
    draw_centered(cx + 200, cy + 6, "Insert & delete nodes");

    big_btn(cx - 40, cy - 60, 80, 34, "< Back", 0, 1);
}

void mode_select_click(float mx, float my, int win_w, int win_h) {
    float cx = (float)win_w * 0.5f;
    float cy = (float)win_h * 0.5f;
    if (in_box(mx, my, cx - 310, cy + 40, 180, 80)) { g_mode = MODE_TRAINER;    g_screen = APP_TREE_SELECT; }
    if (in_box(mx, my, cx - 90, cy + 40, 180, 80)) { g_mode = MODE_CHALLENGE;  g_screen = APP_TREE_SELECT; }
    if (in_box(mx, my, cx + 110, cy + 40, 180, 80)) { g_mode = MODE_VISUALIZER; g_screen = APP_TREE_SELECT; }
    if (in_box(mx, my, cx - 40, cy - 60, 80, 34)) g_screen = APP_MENU;
}

// =============================================
// Выбор режима
// =============================================
static const char* tree_names[TREE_COUNT] = { "AVL Tree", "Red-Black", "Splay Tree" };
static const char* tree_desc[TREE_COUNT] = {
    "Balance with rotations",
    "Fix colors & rotations",
    "Splay node to root"
};
static int tree_avail[TREE_COUNT] = { 1, 1, 1 };

static AppScreen resolve_screen(TreeType t, AppMode m) {
    if (m == MODE_VISUALIZER) {
        if (t == TREE_AVL)   return APP_VISUALIZER;
        if (t == TREE_RB)    return APP_RB_VISUALIZER;
        if (t == TREE_SPLAY) return APP_SPLAY_VISUALIZER;
    }
    else {
        if (t == TREE_AVL)   return APP_TRAINER;
        if (t == TREE_RB)    return APP_RB_TRAINER;
        if (t == TREE_SPLAY) return APP_SPLAY_TRAINER;
    }
    return APP_TRAINER;
}

void tree_select_draw(int win_w, int win_h) {
    float cx = (float)win_w * 0.5f;
    float cy = (float)win_h * 0.5f;
    int i;
    float bw = 160, bh = 60, gap = 20;
    float total = TREE_COUNT * (bw + gap) - gap;
    float startx = cx - total * 0.5f;

    glClearColor(0.10f, 0.10f, 0.13f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    glColor3f(0.75f, 0.85f, 0.95f);
    draw_centered(cx, cy + 160, "Choose Tree Type");

    glColor3f(0.50f, 0.50f, 0.55f);
    {
        const char* mode_str =
            g_mode == MODE_TRAINER ? "Mode: Trainer" :
            g_mode == MODE_CHALLENGE ? "Mode: Challenge" :
            "Mode: Visualizer";
        draw_centered(cx, cy + 135, mode_str);
    }

    for (i = 0; i < TREE_COUNT; i++) {
        float bx = startx + i * (bw + gap);
        big_btn(bx, cy + 40, bw, bh, tree_names[i], 0, tree_avail[i]);
        glColor3f(0.55f, 0.55f, 0.60f);
        draw_centered(bx + bw * 0.5f, cy + 26, tree_desc[i]);
    }

    big_btn(cx - 40, cy - 40, 80, 34, "< Back", 0, 1);
}

void tree_select_click(float mx, float my, int win_w, int win_h) {
    float cx = (float)win_w * 0.5f;
    float cy = (float)win_h * 0.5f;
    int i;
    float bw = 160, bh = 60, gap = 20;
    float total = TREE_COUNT * (bw + gap) - gap;
    float startx = cx - total * 0.5f;

    if (in_box(mx, my, cx - 40, cy - 40, 80, 34)) { g_screen = APP_MODE_SELECT; return; }

    for (i = 0; i < TREE_COUNT; i++) {
        float bx = startx + i * (bw + gap);
        if (!tree_avail[i]) continue;
        if (in_box(mx, my, bx, cy + 40, bw, bh)) {
            g_tree_type = (TreeType)i;
            g_screen = resolve_screen(g_tree_type, g_mode);

            // инициализируем нужный модуль
            if (g_mode == MODE_VISUALIZER) {
                if (g_tree_type == TREE_RB)
                    rb_viz_init(win_w, win_h);
                else if (g_tree_type == TREE_SPLAY)
                    splay_viz_init(win_w, win_h);
                else
                    viz_init(win_w, win_h);
            }
            else {
                game_init(win_w, win_h);
                if (g_mode == MODE_CHALLENGE)
                    game_gen_challenge();
            }
            return;
        }
    }
}