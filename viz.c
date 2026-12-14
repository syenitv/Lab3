#include "viz.h"
#include "avl.h"
#include "render.h"
#include "menu.h"
#include <GL/glut.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include <limits.h>

#define ANIM_SPEED      0.07f
#define SOL_PAUSE_MS    700
#define SOL_AFTER_MS    400
#define DEL_HL_MS       800
#define DEL_FLY_SPEED   0.06f
#define DEL_DONE_MS     450
#define BLINK_HALF_MS   220
#define BLINK_TOTAL     5
#define NODE_R_VIZ      22.0f

Viz v;

static void fix_h(Node* r) { if (!r)return;fix_h(r->left);fix_h(r->right);update_height(r); }
static void teleport_all(Node* r) {
    if (!r)return;r->x = r->target_x;r->y = r->target_y;
    teleport_all(r->left);teleport_all(r->right);
}
static void undo_clear(void) {
    int i;
    for (i = 0;i < v.undo_top;i++) { free_tree(v.undo_stack[i]);v.undo_stack[i] = NULL; }
    v.undo_top = 0;
}
static void undo_push(void) {
    if (v.undo_top >= VIZ_MAX_UNDO) {
        free_tree(v.undo_stack[0]);
        memmove(v.undo_stack, v.undo_stack + 1, (VIZ_MAX_UNDO - 1) * sizeof(Node*));
        v.undo_top--;
    }
    v.undo_stack[v.undo_top++] = copy_tree(v.tree);
}
static Node* find_parent_of(Node* root, Node* tgt, Node** par) {
    if (!root)return NULL;
    if (root->left == tgt || root->right == tgt) { *par = root;return tgt; }
    { Node* r = find_parent_of(root->left, tgt, par);if (r)return r; }
    return find_parent_of(root->right, tgt, par);
}
static void assign_and_teleport(void) {
    int cnt = 0;assign_coords(v.tree, 0, &cnt);teleport_all(v.tree);
}

static void start_solution(void) {
    RotationStep* s; Node* pivot;
    if (!v.tree || is_balanced(v.tree)) {
        v.state = VIZ_IDLE;strcpy(v.message, "Tree is balanced.");return;
    }
    compute_solution_steps(v.tree, v.sol_steps, &v.sol_count);
    if (v.sol_count == 0) { v.state = VIZ_IDLE;return; }
    v.sol_current = 0;
    s = &v.sol_steps[0];
    pivot = find_node_by_key(v.tree, s->node_key);
    v.highlight.pivot = pivot;
    if (pivot) {
        v.highlight.new_root = (s->direction == -1) ? pivot->right : pivot->left;
        v.highlight.child = v.highlight.new_root ?
            (s->direction == -1 ? v.highlight.new_root->left : v.highlight.new_root->right) : NULL;
    }
    sprintf(v.message, "[Step 1/%d] %s", v.sol_count, s->label);
    v.sol_pause_ms = 0;v.state = VIZ_SOL_PAUSE;
}

void viz_init(int win_w, int win_h) {
    float bh = 34, by = 10, bx = 10;
    (void)win_w;(void)win_h;
    undo_clear();free_tree(v.tree);
    v.tree = v.selected = NULL;
    v.state = VIZ_IDLE;
    v.key_count = v.input_len = 0;v.input_buf[0] = '\0';
    v.hovered_btn = -1;
    v.sol_count = v.sol_current = v.sol_pause_ms = 0;
    v.del_target_key = v.del_succ_key = v.del_has_succ = v.del_phase_ms = v.blink_count = 0;
    v.fly.active = 0;
    v.highlight.pivot = v.highlight.new_root = v.highlight.child = NULL;
    strcpy(v.message, "Insert a value to visualize AVL balancing");
    v.buttons[VBTN_INSERT] = (VizButton){ bx,by,85,bh,"Insert" };  bx += 93;
    v.buttons[VBTN_RANDOM] = (VizButton){ bx,by,85,bh,"Random" };  bx += 93;
    v.buttons[VBTN_DELETE] = (VizButton){ bx,by,90,bh,"Delete" };  bx += 98;
    v.buttons[VBTN_UNDO] = (VizButton){ bx,by,65,bh,"Undo" };    bx += 73;
    v.buttons[VBTN_RESET] = (VizButton){ bx,by,70,bh,"Reset" };
}

void viz_insert(int key) {
    int i;
    if (v.state != VIZ_IDLE) { strcpy(v.message, "Wait for animation...");return; }
    if (key <= 0 || key > 999) { strcpy(v.message, "Enter 1..999");return; }
    for (i = 0;i < v.key_count;i++)
        if (v.keys[i] == key) { strcpy(v.message, "Key already exists!");return; }
    if (v.key_count >= 200) { strcpy(v.message, "Tree full");return; }
    undo_push();
    v.keys[v.key_count++] = key;
    v.tree = bst_insert(v.tree, key);
    fix_h(v.tree);
    assign_and_teleport();
    v.selected = NULL;
    v.highlight.pivot = v.highlight.new_root = v.highlight.child = NULL;
    sprintf(v.message, "Inserted %d. %s", key,
        is_balanced(v.tree) ? "Already balanced." : "Balancing...");
    start_solution();
}
void viz_insert_random(void) { viz_insert(rand() % 98 + 1); }

void viz_delete_selected(void) {
    Node* tgt; Node* succ;
    if (v.state != VIZ_IDLE) { strcpy(v.message, "Wait for animation...");return; }
    if (!v.selected) { strcpy(v.message, "Click a node to select it, then Delete.");return; }
    undo_push();
    tgt = v.selected;
    v.del_target_key = tgt->key;
    v.selected = NULL;
    if (tgt->left && tgt->right) {
        succ = find_min(tgt->right);
        v.del_has_succ = 1;
        v.del_succ_key = succ->key;
        v.fly.x = succ->x;v.fly.y = succ->y;
        v.fly.tx = tgt->x;v.fly.ty = tgt->y;
        v.fly.key = succ->key;v.fly.active = 0;
        sprintf(v.message, "Delete %d: successor is %d - watch it fly!",
            v.del_target_key, v.del_succ_key);
    }
    else {
        v.del_has_succ = 0;
        sprintf(v.message, "Delete %d...", v.del_target_key);
    }
    v.del_phase_ms = 0;v.blink_count = 0;
    v.state = VIZ_DEL_HIGHLIGHT;
}

void viz_undo(void) {
    int i, arr[512], n = 0;
    if (v.state != VIZ_IDLE) { strcpy(v.message, "Wait for animation...");return; }
    if (v.undo_top == 0) { strcpy(v.message, "Nothing to undo!");return; }
    free_tree(v.tree);
    v.tree = v.undo_stack[--v.undo_top];
    v.undo_stack[v.undo_top] = NULL;
    v.selected = NULL;v.key_count = 0;
    collect_keys(v.tree, arr, &n);
    for (i = 0;i < n && i < 256;i++) v.keys[i] = arr[i];
    v.key_count = n;
    fix_h(v.tree);assign_and_teleport();
    v.highlight.pivot = v.highlight.new_root = v.highlight.child = NULL;
    v.fly.active = 0;
    strcpy(v.message, "Undo!");
}

void viz_reset(void) {
    undo_clear();free_tree(v.tree);
    v.tree = v.selected = NULL;
    v.key_count = v.input_len = 0;v.input_buf[0] = '\0';
    v.state = VIZ_IDLE;v.hovered_btn = -1;
    v.sol_count = v.sol_current = v.sol_pause_ms = 0;
    v.del_phase_ms = v.blink_count = 0;v.fly.active = 0;
    v.highlight.pivot = v.highlight.new_root = v.highlight.child = NULL;
    strcpy(v.message, "Insert a value to visualize AVL balancing");
}

static void apply_rot(int key, int dir) {
    Node* sel = find_node_by_key(v.tree, key);
    Node* par = NULL;Node* nr;
    if (!sel)return;
    find_parent_of(v.tree, sel, &par);
    nr = (dir == -1) ? rotate_left(sel) : rotate_right(sel);
    if (!par)           v.tree = nr;
    else if (par->left == sel) par->left = nr;
    else                    par->right = nr;
    fix_h(v.tree);
}

void viz_tick(int elapsed_ms) {
    RotationStep* s;

    if (v.state == VIZ_DEL_HIGHLIGHT) {
        v.del_phase_ms += elapsed_ms;
        if (v.del_phase_ms >= DEL_HL_MS) {
            v.del_phase_ms = 0;
            if (v.del_has_succ) { v.fly.active = 1;v.state = VIZ_DEL_FLY; }
            else               v.state = VIZ_DEL_BLINK;
        }
        return;
    }
    if (v.state == VIZ_DEL_FLY) {
        if (v.fly.active) {
            float dx = v.fly.tx - v.fly.x, dy = v.fly.ty - v.fly.y;
            v.fly.x += dx * DEL_FLY_SPEED * 3.0f;
            v.fly.y += dy * DEL_FLY_SPEED * 3.0f;
            if (fabsf(dx) < 2.0f && fabsf(dy) < 2.0f) {
                int i, j;
                v.fly.active = 0;
                for (i = 0;i < v.key_count;i++)
                    if (v.keys[i] == v.del_target_key) {
                        for (j = i;j < v.key_count - 1;j++) v.keys[j] = v.keys[j + 1];
                        v.key_count--;break;
                    }
                v.tree = avl_delete(v.tree, v.del_target_key);
                fix_h(v.tree);
                { int cnt = 0;assign_coords(v.tree, 0, &cnt); }
                v.del_phase_ms = 0;
                sprintf(v.message, "%d replaced by %d. Rebalancing...",
                    v.del_target_key, v.del_succ_key);
                v.state = VIZ_DEL_DONE;
            }
        }
        return;
    }
    if (v.state == VIZ_DEL_BLINK) {
        v.del_phase_ms += elapsed_ms;
        if (v.del_phase_ms >= BLINK_HALF_MS) {
            v.del_phase_ms = 0;v.blink_count++;
            if (v.blink_count >= BLINK_TOTAL) {
                int i, j;
                for (i = 0;i < v.key_count;i++)
                    if (v.keys[i] == v.del_target_key) {
                        for (j = i;j < v.key_count - 1;j++) v.keys[j] = v.keys[j + 1];
                        v.key_count--;break;
                    }
                v.tree = avl_delete(v.tree, v.del_target_key);
                fix_h(v.tree);
                { int cnt = 0;assign_coords(v.tree, 0, &cnt); }
                v.del_phase_ms = 0;v.state = VIZ_DEL_DONE;
                strcpy(v.message, "Node removed. Rebalancing...");
            }
        }
        return;
    }
    if (v.state == VIZ_DEL_DONE) {
        animate_step(v.tree);
        v.del_phase_ms += elapsed_ms;
        if (v.del_phase_ms >= DEL_DONE_MS && !is_animating(v.tree)) {
            v.highlight.pivot = v.highlight.new_root = v.highlight.child = NULL;
            v.del_phase_ms = 0;
            start_solution();
        }
        return;
    }
    if (v.state == VIZ_SOL_PAUSE) {
        v.sol_pause_ms += elapsed_ms;
        if (v.sol_pause_ms >= SOL_PAUSE_MS) {
            s = &v.sol_steps[v.sol_current];
            apply_rot(s->node_key, s->direction);
            { int cnt = 0;assign_coords(v.tree, 0, &cnt); }
            v.sol_pause_ms = 0;v.state = VIZ_SOL_ANIM;
        }
        return;
    }
    if (v.state == VIZ_SOL_ANIM) {
        if (!is_animating(v.tree)) {
            v.sol_pause_ms += elapsed_ms;
            if (v.sol_pause_ms >= SOL_AFTER_MS) {
                v.sol_pause_ms = 0;v.sol_current++;
                if (v.sol_current >= v.sol_count) {
                    v.highlight.pivot = v.highlight.new_root = v.highlight.child = NULL;
                    v.state = VIZ_IDLE;strcpy(v.message, "Balanced!");
                }
                else {
                    Node* pivot;
                    s = &v.sol_steps[v.sol_current];
                    pivot = find_node_by_key(v.tree, s->node_key);
                    v.highlight.pivot = pivot;
                    if (pivot) {
                        v.highlight.new_root = (s->direction == -1) ? pivot->right : pivot->left;
                        v.highlight.child = v.highlight.new_root ?
                            (s->direction == -1 ? v.highlight.new_root->left
                                : v.highlight.new_root->right) : NULL;
                    }
                    sprintf(v.message, "[Step %d/%d] %s", v.sol_current + 1, v.sol_count, s->label);
                    v.state = VIZ_SOL_PAUSE;
                }
            }
        }
        return;
    }
}

static Node* node_at_viz(Node* root, float mx, float my) {
    Node* f;float dx, dy;
    if (!root)return NULL;
    dx = root->x - mx;dy = root->y - my;
    if (sqrtf(dx * dx + dy * dy) <= NODE_R_VIZ + 4)return root;
    f = node_at_viz(root->left, mx, my);
    return f ? f : node_at_viz(root->right, mx, my);
}
void viz_select_node(float mx, float my) {
    Node* f = node_at_viz(v.tree, mx, my);
    if (f) {
        v.selected = f;
        sprintf(v.message, "Selected %d  bf=%d  h=%d", f->key, get_balance(f), f->height);
    }
}
int viz_button_hit(VizButtonID id, float mx, float my) {
    VizButton* b = &v.buttons[id];
    return mx >= b->x && mx <= b->x + b->w && my >= b->y && my <= b->y + b->h;
}

static void draw_dashed_arrow(float x1, float y1, float x2, float y2) {
    float dx = x2 - x1, dy = y2 - y1;
    float len = sqrtf(dx * dx + dy * dy);
    float nx = dx / len, ny = dy / len;
    float seg = 10.0f, t = 0; int on = 1;
    glColor3f(0.95f, 0.75f, 0.20f);glLineWidth(1.5f);
    glBegin(GL_LINES);
    while (t < len - seg) {
        if (on) { glVertex2f(x1 + nx * t, y1 + ny * t);glVertex2f(x1 + nx * (t + seg), y1 + ny * (t + seg)); }
        t += seg;on = !on;
    }
    glEnd();
    {
        float ax = x2 - nx * 10, ay = y2 - ny * 10, px = -ny, py = nx;
        glColor3f(0.95f, 0.75f, 0.20f);
        glBegin(GL_TRIANGLES);
        glVertex2f(x2, y2);
        glVertex2f(ax + px * 5, ay + py * 5);
        glVertex2f(ax - px * 5, ay - py * 5);
        glEnd();
    }
}

void viz_draw_tree(int win_w, int win_h) {
    (void)win_w; (void)win_h;
    int blink_show = (v.state == VIZ_DEL_BLINK) ? (v.blink_count % 2 == 0) : 1;
    int t_ms = glutGet(GLUT_ELAPSED_TIME);
    RotationHighlight hl2 = v.highlight;
    Node* hide = NULL;

    if (v.state == VIZ_DEL_BLINK && !blink_show)
        hide = find_node_by_key(v.tree, v.del_target_key);

    if (v.state == VIZ_DEL_HIGHLIGHT || v.state == VIZ_DEL_FLY) {
        hl2.pivot = find_node_by_key(v.tree, v.del_target_key);
        hl2.new_root = v.del_has_succ ? find_node_by_key(v.tree, v.del_succ_key) : NULL;
        hl2.child = NULL;
    }

    render_tree_hint(v.tree, v.selected, &hl2, 1);

    if (hide) {
        int j; float a;
        glColor3f(0.14f, 0.14f, 0.17f);
        glBegin(GL_TRIANGLE_FAN); glVertex2f(hide->x, hide->y);
        for (j = 0; j <= 24; j++) {
            a = 2 * 3.14159265f * j / 24;
            glVertex2f(hide->x + NODE_R_VIZ * 1.25f * cosf(a),
                hide->y + NODE_R_VIZ * 1.25f * sinf(a));
        }
        glEnd();
    }

    if (v.state == VIZ_DEL_HIGHLIGHT && v.del_has_succ) {
        Node* s2 = find_node_by_key(v.tree, v.del_succ_key);
        Node* d = find_node_by_key(v.tree, v.del_target_key);
        if (s2 && d) draw_dashed_arrow(s2->x, s2->y, d->x, d->y);
    }

    if (v.state == VIZ_DEL_FLY && v.fly.active) {
        float pulse = 0.7f + 0.3f * sinf(t_ms * 0.015f);
        int j; float a;
        glColor3f(0.55f, 0.85f, 0.35f);
        glBegin(GL_TRIANGLE_FAN); glVertex2f(v.fly.x, v.fly.y);
        for (j = 0; j <= 24; j++) {
            a = 2 * 3.14159265f * j / 24;
            glVertex2f(v.fly.x + NODE_R_VIZ * pulse * cosf(a),
                v.fly.y + NODE_R_VIZ * pulse * sinf(a));
        }
        glEnd();
        glColor3f(1.0f, 1.0f, 1.0f);
        {
            char nb[8]; sprintf(nb, "%d", v.fly.key);
            float tw = (float)strlen(nb) * 8.0f;
            draw_text(v.fly.x - tw * 0.5f + 1, v.fly.y - 6, nb);
        }
    }
    (void)t_ms;
}

void viz_draw_ui(int win_w, int win_h) {
    int i; int anim = (v.state != VIZ_IDLE); char buf[128];

    for (i = 0; i < VBTN_COUNT; i++) {
        int act = anim ? 0 : 1;
        if (i == VBTN_DELETE && !v.selected) act = 0;
        if (i == VBTN_UNDO && v.undo_top == 0) act = 0;
        draw_button(v.buttons[i].x, v.buttons[i].y,
            v.buttons[i].w, v.buttons[i].h,
            v.buttons[i].label, act, 0);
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
    sprintf(buf, "Input: %s_", v.input_buf); draw_text(16, 62, buf);

    glColor3f(0.22f, 0.72f, 0.38f);
    draw_text((float)win_w - 210, 120, "* green = balanced (bf in [-1,1])");
    glColor3f(0.85f, 0.25f, 0.25f);
    draw_text((float)win_w - 210, 105, "* red   = unbalanced");
    glColor3f(0.95f, 0.95f, 0.60f);
    draw_text((float)win_w - 210, 90, "* h# = height");

    if (v.highlight.pivot || v.highlight.new_root || v.highlight.child)
        draw_legend((float)win_w - 210, 170);

    glColor3f(0.38f, 0.38f, 0.45f);
    draw_text((float)win_w - 260, (float)win_h - 14,
        "RMB drag: pan  |  Scroll: zoom");

    if (anim) glColor3f(0.4f, 0.85f, 1.0f);
    else      glColor3f(0.88f, 0.88f, 0.7f);
    draw_text(10, (float)win_h - 16, v.message);

    glColor3f(0.45f, 0.45f, 0.5f);
    sprintf(buf, "Nodes: %d", v.key_count);
    draw_text((float)win_w - 90, 30, buf);
}

void viz_click(float mx, float my) {
    int anim = (v.state != VIZ_IDLE);
    if (anim)return;
    if (mx >= 810 && mx <= 890 && my >= 10 && my <= 44) { g_screen = APP_MODE_SELECT;return; }
    if (viz_button_hit(VBTN_INSERT, mx, my) && v.input_len > 0)
    {
        viz_insert(atoi(v.input_buf));v.input_len = 0;v.input_buf[0] = '\0';
    }
    else if (viz_button_hit(VBTN_RANDOM, mx, my)) viz_insert_random();
    else if (viz_button_hit(VBTN_DELETE, mx, my)) viz_delete_selected();
    else if (viz_button_hit(VBTN_UNDO, mx, my)) viz_undo();
    else if (viz_button_hit(VBTN_RESET, mx, my)) viz_reset();
    else viz_select_node(mx, my);
}

void viz_key(unsigned char key) {
    if (v.state != VIZ_IDLE)return;
    if (key >= '0' && key <= '9') {
        if (v.input_len < 5) { v.input_buf[v.input_len++] = key;v.input_buf[v.input_len] = '\0'; }
    }
    else if (key == 8 && v.input_len > 0) {
        v.input_buf[--v.input_len] = '\0';
    }
    else if (key == 13 && v.input_len > 0) {
        viz_insert(atoi(v.input_buf));v.input_len = 0;v.input_buf[0] = '\0';
    }
    else if (key == 27) {
        v.selected = NULL;
    }
    else if (key == 'z' || key == 'Z') {
        viz_undo();
    }
}