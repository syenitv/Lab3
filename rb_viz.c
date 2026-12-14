#include "rb_viz.h"
#include "render.h"
#include "menu.h"
#include <GL/glut.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define SOL_PAUSE_MS  800
#define SOL_AFTER_MS  400
#define NODE_R_RV     22.0f

RBViz rv;

/* -- Undo ------------------------------------------------ */

static void undo_clear(void) {
    int i;
    for (i = 0; i < rv.undo_top; i++) {
        rb_free_tree(rv.undo_stack[i]);
        rv.undo_stack[i] = NULL;
    }
    rv.undo_top = 0;
}

static void undo_push(void) {
    if (rv.undo_top >= RB_VIZ_MAX_UNDO) {
        rb_free_tree(rv.undo_stack[0]);
        memmove(rv.undo_stack, rv.undo_stack + 1,
            (RB_VIZ_MAX_UNDO - 1) * sizeof(RBNode*));
        rv.undo_top--;
    }
    rv.undo_stack[rv.undo_top++] = rb_copy_tree(rv.tree);
}

/* --  оординаты ------------------------------------------ */

static void rb_teleport_all(RBNode* r) {
    if (!r) return;
    r->x = r->target_x; r->y = r->target_y;
    rb_teleport_all(r->left); rb_teleport_all(r->right);
}

static void assign_and_teleport(void) {
    int cnt = 0;
    rb_assign_coords(rv.tree, 0, &cnt);
    rb_teleport_all(rv.tree);
}

/* -- Solution -------------------------------------------- */

static void apply_rb_step_viz(RBStep* s) {
    RBNode* n = rb_find_node(rv.tree, s->node_key);
    int cnt;
    if (!n) return;

    if (s->action == RB_STEP_RECOLOR) {
        n->color = (RBColor)s->new_color;
        /* после перекраски пересчитываем координаты и телепортируем Ч
           структура не мен€лась, анимировать нечего */
        cnt = 0; rb_assign_coords(rv.tree, 0, &cnt);
    }
    else {
        RBNode* par = n->parent;
        RBNode* nr;
        if (s->action == RB_STEP_ROT_LEFT) {
            if (!n->right) return;
            nr = n->right;
            n->right = nr->left;
            if (nr->left) nr->left->parent = n;
            nr->parent = par;
            if (!par)              rv.tree = nr;
            else if (par->left == n) par->left = nr;
            else                   par->right = nr;
            nr->left = n; n->parent = nr;
        }
        else {
            if (!n->left) return;
            nr = n->left;
            n->left = nr->right;
            if (nr->right) nr->right->parent = n;
            nr->parent = par;
            if (!par)              rv.tree = nr;
            else if (par->left == n) par->left = nr;
            else                   par->right = nr;
            nr->right = n; n->parent = nr;
        }
        /* пересчитываем target Ч rb_animate_step подт€нет x/y плавно */
        cnt = 0; rb_assign_coords(rv.tree, 0, &cnt);
    }
}

static void start_solution(void) {
    if (!rv.tree || rb_is_valid(rv.tree)) {
        rv.state = RB_VIZ_IDLE;
        strcpy(rv.message, "Tree is a valid Red-Black tree.");
        return;
    }
    rb_compute_solution_steps(rv.tree, rv.sol_steps, &rv.sol_count);
    if (rv.sol_count == 0) { rv.state = RB_VIZ_IDLE; return; }
    rv.sol_current = 0;
    rv.sol_pause_ms = 0;
    sprintf(rv.message, "[Step 1/%d] %s",
        rv.sol_count, rv.sol_steps[0].label);
    rv.state = RB_VIZ_SOL_PAUSE;
}

/* -- ѕубличный API --------------------------------------- */

void rb_viz_init(int win_w, int win_h) {
    float bh = 34.0f, by = 10.0f, bx = 10.0f;
    (void)win_w; (void)win_h;
    undo_clear();
    rb_free_tree(rv.tree);
    rv.tree = rv.selected = NULL;
    rv.state = RB_VIZ_IDLE;
    rv.key_count = rv.input_len = 0;
    rv.input_buf[0] = '\0';
    rv.hovered_btn = -1;
    rv.sol_count = rv.sol_current = rv.sol_pause_ms = 0;
    strcpy(rv.message, "Insert a value to visualize RB-tree balancing");

    rv.buttons[RVBTN_INSERT] = (RBVizButton){ bx, by, 85, bh, "Insert" }; bx += 93;
    rv.buttons[RVBTN_RANDOM] = (RBVizButton){ bx, by, 85, bh, "Random" }; bx += 93;
    rv.buttons[RVBTN_DELETE] = (RBVizButton){ bx, by, 75, bh, "Delete" }; bx += 83;
    rv.buttons[RVBTN_UNDO] = (RBVizButton){ bx, by, 65, bh, "Undo" }; bx += 73;
    rv.buttons[RVBTN_RESET] = (RBVizButton){ bx, by, 70, bh, "Reset" };
}

void rb_viz_insert(int key) {
    int i;
    if (rv.state != RB_VIZ_IDLE) { strcpy(rv.message, "Wait for animation..."); return; }
    if (key <= 0 || key > 999) { strcpy(rv.message, "Enter 1..999"); return; }
    for (i = 0; i < rv.key_count; i++)
        if (rv.keys[i] == key) { strcpy(rv.message, "Key already exists!"); return; }
    if (rv.key_count >= 200) { strcpy(rv.message, "Tree full"); return; }

    undo_push();
    rv.keys[rv.key_count++] = key;

    /* 1. —начала телепортируем уже существующие узлы на свежие позиции
          (структура ещЄ не изменилась, просто убеждаемс€ что все на местах) */
    assign_and_teleport();

    /* 2. BST-вставка без балансировки Ч новый узел по€вл€етс€ на своЄм
          месте в дереве, его x/y = 0 (из rb_create_node),
          target_x/target_y будут выставлены ниже */
    rv.tree = rb_insert_raw(rv.tree, key);

    assign_and_teleport();
    /* 3. ѕересчитываем target дл€ всего дерева включа€ новый узел,
          но x/y нового узла Ќ≈ трогаем Ч он приплывЄт с позиции 0,0 */
    { int cnt = 0; rb_assign_coords(rv.tree, 0, &cnt); }

    rv.selected = NULL;
    rv.sol_pause_ms = 0;
    sprintf(rv.message, "Inserted %d. Balancing...", key);
    rv.state = RB_VIZ_ANIMATING;
}

void rb_viz_insert_random(void) { rb_viz_insert(rand() % 98 + 1); }

void rb_viz_undo(void) {
    int i, arr[512], n = 0;
    if (rv.state != RB_VIZ_IDLE) { strcpy(rv.message, "Wait for animation..."); return; }
    if (rv.undo_top == 0) { strcpy(rv.message, "Nothing to undo!");       return; }
    rb_free_tree(rv.tree);
    rv.tree = rv.undo_stack[--rv.undo_top];
    rv.undo_stack[rv.undo_top] = NULL;
    rv.selected = NULL;
    rv.key_count = 0;
    rb_collect_keys(rv.tree, arr, &n);
    for (i = 0; i < n && i < 256; i++) rv.keys[i] = arr[i];
    rv.key_count = n;
    assign_and_teleport();
    strcpy(rv.message, "Undo!");
}

void rb_viz_reset(void) {
    undo_clear();
    rb_free_tree(rv.tree);
    rv.tree = rv.selected = NULL;
    rv.key_count = rv.input_len = 0;
    rv.input_buf[0] = '\0';
    rv.state = RB_VIZ_IDLE;
    rv.hovered_btn = -1;
    rv.sol_count = rv.sol_current = rv.sol_pause_ms = 0;
    strcpy(rv.message, "Insert a value to visualize RB-tree balancing");
}

void rb_viz_delete_selected(void) {
    int i, arr[512], n = 0;
    if (rv.state != RB_VIZ_IDLE) { strcpy(rv.message, "Wait for animation..."); return; }
    if (!rv.selected) { strcpy(rv.message, "Select a node first!");  return; }

    int key = rv.selected->key;
    undo_push();
    rv.tree = rb_delete(rv.tree, key);
    rv.selected = NULL;

    rb_collect_keys(rv.tree, arr, &n);
    for (i = 0; i < n && i < 256; i++) rv.keys[i] = arr[i];
    rv.key_count = n;

    assign_and_teleport();
    sprintf(rv.message, "Deleted %d.", key);
    rv.state = RB_VIZ_IDLE;
}

/* -- “ик ------------------------------------------------ */

void rb_viz_tick(int elapsed_ms) {
    /* анимаци€ движени€ узлов Ч каждый кадр */
    if (rv.tree)
        rb_animate_step(rv.tree);

    if (rv.state == RB_VIZ_ANIMATING) {
        /* ждЄм пока новый узел доплывЄт до своего BST-места */
        rv.sol_pause_ms += elapsed_ms;
        if (rv.sol_pause_ms >= 600 && !rb_is_animating(rv.tree)) {
            rv.sol_pause_ms = 0;
            /* телепортируем всЄ Ч дальше будут анимироватьс€ только повороты */
            assign_and_teleport();
            start_solution();
        }
        return;
    }

    if (rv.state == RB_VIZ_SOL_PAUSE) {
        rv.sol_pause_ms += elapsed_ms;
        if (rv.sol_pause_ms >= SOL_PAUSE_MS) {
            RBStep* s = &rv.sol_steps[rv.sol_current];
            apply_rb_step_viz(s);
            rv.sol_pause_ms = 0;
            rv.state = RB_VIZ_SOL_ANIM;
        }
        return;
    }

    if (rv.state == RB_VIZ_SOL_ANIM) {
        RBStep* prev = &rv.sol_steps[rv.sol_current];
        /* перекраска мгновенна€, поворот Ч ждЄм анимацию */
        int done = (prev->action == RB_STEP_RECOLOR)
            ? 1
            : !rb_is_animating(rv.tree);
        if (done) {
            rv.sol_pause_ms += elapsed_ms;
            if (rv.sol_pause_ms >= SOL_AFTER_MS) {
                rv.sol_pause_ms = 0;
                rv.sol_current++;
                if (rv.sol_current >= rv.sol_count) {
                    rv.state = RB_VIZ_IDLE;
                    strcpy(rv.message, "Balanced! Valid Red-Black tree.");
                }
                else {
                    RBStep* s = &rv.sol_steps[rv.sol_current];
                    sprintf(rv.message, "[Step %d/%d] %s",
                        rv.sol_current + 1, rv.sol_count, s->label);
                    rv.state = RB_VIZ_SOL_PAUSE;
                }
            }
        }
    }
}

/* -- ¬ыбор узла кликом ----------------------------------- */

static RBNode* node_at_rv(RBNode* root, float mx, float my) {
    RBNode* f; float dx, dy;
    if (!root) return NULL;
    dx = root->x - mx; dy = root->y - my;
    if (sqrtf(dx * dx + dy * dy) <= NODE_R_RV + 4) return root;
    f = node_at_rv(root->left, mx, my);
    return f ? f : node_at_rv(root->right, mx, my);
}

void rb_viz_select_node(float mx, float my) {
    RBNode* f = node_at_rv(rv.tree, mx, my);
    if (f) {
        rv.selected = f;
        sprintf(rv.message, "Selected %d  color=%s",
            f->key, rb_is_red(f) ? "RED" : "BLACK");
    }
}

int rb_viz_button_hit(RBVizButtonID id, float mx, float my) {
    RBVizButton* b = &rv.buttons[id];
    return mx >= b->x && mx <= b->x + b->w &&
        my >= b->y && my <= b->y + b->h;
}

/* -- ќтрисовка ------------------------------------------- */

void rb_viz_draw_tree(int win_w, int win_h) {
    (void)win_w; (void)win_h;
    render_rb_tree(rv.tree, rv.selected, 1);
}

void rb_viz_draw_ui(int win_w, int win_h) {
    int i, anim = (rv.state != RB_VIZ_IDLE);
    char buf[128];

    for (i = 0; i < RVBTN_COUNT; i++) {
        int act = anim ? 0 : 1;
        if (i == RVBTN_UNDO && rv.undo_top == 0) act = 0;
        draw_button(rv.buttons[i].x, rv.buttons[i].y,
            rv.buttons[i].w, rv.buttons[i].h,
            rv.buttons[i].label, act, 0);
    }

    draw_button((float)win_w - 90, 500, 80, 34, "< Menu", !anim, 0);

    glColor3f(0.22f, 0.22f, 0.26f);
    glBegin(GL_QUADS);
    glVertex2f(10, 54); glVertex2f(200, 54);
    glVertex2f(200, 78); glVertex2f(10, 78);
    glEnd();
    glColor3f(0.5f, 0.5f, 0.55f); glLineWidth(1.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(10, 54); glVertex2f(200, 54);
    glVertex2f(200, 78); glVertex2f(10, 78);
    glEnd();
    glColor3f(1.0f, 1.0f, 1.0f);
    sprintf(buf, "Input: %s_", rv.input_buf);
    draw_text(16, 62, buf);

    glColor3f(0.75f, 0.15f, 0.15f);
    draw_text((float)win_w - 210, 120, "* R = red node");
    glColor3f(0.45f, 0.45f, 0.55f);
    draw_text((float)win_w - 210, 105, "* B = black node");
    glColor3f(0.95f, 0.55f, 0.05f);
    draw_text((float)win_w - 210, 90, "* orange = red-red violation");

    glColor3f(0.38f, 0.38f, 0.45f);
    draw_text((float)win_w - 260, (float)win_h - 14,
        "RMB drag: pan | Scroll: zoom");

    if (anim) glColor3f(0.4f, 0.85f, 1.0f);
    else      glColor3f(0.88f, 0.88f, 0.7f);
    draw_text(10, (float)win_h - 16, rv.message);

    glColor3f(0.45f, 0.45f, 0.5f);
    sprintf(buf, "Nodes: %d", rv.key_count);
    draw_text((float)win_w - 90, 30, buf);
}

/* --  лавиатура ------------------------------------------ */

void rb_viz_key(unsigned char key) {
    if (rv.state != RB_VIZ_IDLE) return;
    if (key >= '0' && key <= '9') {
        if (rv.input_len < 5) {
            rv.input_buf[rv.input_len++] = key;
            rv.input_buf[rv.input_len] = '\0';
        }
    }
    else if (key == 8 && rv.input_len > 0) {
        rv.input_buf[--rv.input_len] = '\0';
    }
    else if (key == 13 && rv.input_len > 0) {
        rb_viz_insert(atoi(rv.input_buf));
        rv.input_len = 0; rv.input_buf[0] = '\0';
    }
    else if (key == 27) {
        rv.selected = NULL;
    }
    else if (key == 'z' || key == 'Z') {
        rb_viz_undo();
    }
}