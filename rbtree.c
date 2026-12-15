#include "rbtree.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define RB_POOL_SIZE 300000
static RBNode  rb_pool[RB_POOL_SIZE];
static int     rb_pool_next = 0;
static RBNode* rb_free_list = NULL;

/* ??????????????????????????????????????????????????????
   Предикаты цвета
?????????????????????????????????????????????????????? */
int rb_is_red(RBNode* n) { return n && n->color == RB_RED; }
int rb_is_black(RBNode* n) { return !n || n->color == RB_BLACK; }

/* ??????????????????????????????????????????????????????
   Создание / освобождение / копирование
?????????????????????????????????????????????????????? */
RBNode* rb_create_node(int key) {
    RBNode* n;
    if (rb_free_list) {
        n = rb_free_list;
        rb_free_list = n->parent;
    }
    else if (rb_pool_next < RB_POOL_SIZE) {
        n = &rb_pool[rb_pool_next++];
    }
    else {
        printf("RB pool exhausted!\n");
        exit(1);
    }
    n->key = key;
    n->left = n->right = n->parent = NULL;
    n->color = RB_RED;
    n->x = n->y = n->target_x = n->target_y = 0.0f;
    return n;
}

void rb_free_node(RBNode* n) {
    if (!n) return;
    n->parent = rb_free_list;
    rb_free_list = n;
}

void rb_free_tree(RBNode* root) {
    if (!root) return;
    rb_free_tree(root->left);
    rb_free_tree(root->right);
    rb_free_node(root);
}

RBNode* rb_copy_tree(RBNode* root) {
    RBNode* n;
    if (!root) return NULL;
    n = rb_create_node(root->key);
    n->color = root->color;
    n->x = root->x;
    n->y = root->y;
    n->target_x = root->target_x;
    n->target_y = root->target_y;
    n->left = rb_copy_tree(root->left);
    n->right = rb_copy_tree(root->right);
    if (n->left)  n->left->parent = n;
    if (n->right) n->right->parent = n;
    return n;
}

/* ??????????????????????????????????????????????????????
   Координаты и анимация
?????????????????????????????????????????????????????? */
#define RB_H_GAP  46.0f
#define RB_V_GAP  60.0f
#define RB_TOP_Y  520.0f
#define RB_LEFT_X 50.0f
#define RB_ANIM_SPEED 0.18f

void rb_assign_coords(RBNode* root, int depth, int* counter) {
    if (!root) return;
    rb_assign_coords(root->left, depth + 1, counter);
    root->target_x = RB_LEFT_X + (*counter) * RB_H_GAP;
    root->target_y = RB_TOP_Y - depth * RB_V_GAP;
    (*counter)++;
    rb_assign_coords(root->right, depth + 1, counter);
}

void rb_animate_step(RBNode* root) {
    if (!root) return;
    root->x += (root->target_x - root->x) * RB_ANIM_SPEED;
    root->y += (root->target_y - root->y) * RB_ANIM_SPEED;
    rb_animate_step(root->left);
    rb_animate_step(root->right);
}

int rb_is_animating(RBNode* root) {
    if (!root) return 0;
    if (fabsf(root->x - root->target_x) > 1.0f ||
        fabsf(root->y - root->target_y) > 1.0f) return 1;
    return rb_is_animating(root->left) || rb_is_animating(root->right);
}

/* ??????????????????????????????????????????????????????
   Внутренние повороты
?????????????????????????????????????????????????????? */
static RBNode* rotate_left_rb(RBNode* root, RBNode* x) {
    RBNode* y = x->right;
    x->right = y->left;
    if (y->left) y->left->parent = x;
    y->parent = x->parent;
    if (!x->parent)                root = y;
    else if (x == x->parent->left) x->parent->left = y;
    else                           x->parent->right = y;
    y->left = x;
    x->parent = y;
    return root;
}

static RBNode* rotate_right_rb(RBNode* root, RBNode* y) {
    RBNode* x = y->left;
    y->left = x->right;
    if (x->right) x->right->parent = y;
    x->parent = y->parent;
    if (!y->parent)                root = x;
    else if (y == y->parent->left) y->parent->left = x;
    else                           y->parent->right = x;
    x->right = y;
    y->parent = x;
    return root;
}

/* ??????????????????????????????????????????????????????
   Вставка
?????????????????????????????????????????????????????? */
static RBNode* fix_insert(RBNode* root, RBNode* z) {
    RBNode* uncle;
    while (z != root && rb_is_red(z->parent)) {
        if (z->parent == z->parent->parent->left) {
            uncle = z->parent->parent->right;
            if (rb_is_red(uncle)) {
                z->parent->color = RB_BLACK;
                uncle->color = RB_BLACK;
                z->parent->parent->color = RB_RED;
                z = z->parent->parent;
            }
            else {
                if (z == z->parent->right) {
                    z = z->parent;
                    root = rotate_left_rb(root, z);
                }
                z->parent->color = RB_BLACK;
                z->parent->parent->color = RB_RED;
                root = rotate_right_rb(root, z->parent->parent);
            }
        }
        else {
            uncle = z->parent->parent->left;
            if (rb_is_red(uncle)) {
                z->parent->color = RB_BLACK;
                uncle->color = RB_BLACK;
                z->parent->parent->color = RB_RED;
                z = z->parent->parent;
            }
            else {
                if (z == z->parent->left) {
                    z = z->parent;
                    root = rotate_right_rb(root, z);
                }
                z->parent->color = RB_BLACK;
                z->parent->parent->color = RB_RED;
                root = rotate_left_rb(root, z->parent->parent);
            }
        }
    }
    root->color = RB_BLACK;
    return root;
}

RBNode* rb_insert(RBNode* root, int key) {
    RBNode* z = rb_create_node(key);
    RBNode* y = NULL;
    RBNode* x = root;
    while (x) {
        y = x;
        if (key < x->key) x = x->left;
        else if (key > x->key) x = x->right;
        else { rb_free_node(z); return root; }
    }
    z->parent = y;
    if (!y) root = z;
    else if (z->key < y->key) y->left = z;
    else y->right = z;
    return fix_insert(root, z);
}

/* Вставка без балансировки — только BST + покраска в красный */
RBNode* rb_insert_raw(RBNode* root, int key) {
    RBNode* z = rb_create_node(key);  /* создаётся красным */
    RBNode* y = NULL;
    RBNode* x = root;
    while (x) {
        y = x;
        if (key < x->key)       x = x->left;
        else if (key > x->key)  x = x->right;
        else { rb_free_node(z); return root; }
    }
    z->parent = y;
    if (!y)              root = z;
    else if (z->key < y->key) y->left = z;
    else                      y->right = z;
    return root;
}

/* ??????????????????????????????????????????????????????
   Удаление
?????????????????????????????????????????????????????? */
static RBNode* find_min_rb(RBNode* node) {
    while (node && node->left) node = node->left;
    return node;
}

static RBNode* rb_transplant(RBNode* root, RBNode* u, RBNode* v) {
    if (!u->parent) root = v;
    else if (u == u->parent->left) u->parent->left = v;
    else u->parent->right = v;
    if (v) v->parent = u->parent;
    return root;
}

static RBNode* fix_delete(RBNode* root, RBNode* x, RBNode* x_parent) {
    RBNode* w;
    while (x != root && rb_is_black(x)) {
        if (x == x_parent->left) {
            w = x_parent->right;
            if (rb_is_red(w)) {
                w->color = RB_BLACK;
                x_parent->color = RB_RED;
                root = rotate_left_rb(root, x_parent);
                w = x_parent->right;
            }
            if (rb_is_black(w->left) && rb_is_black(w->right)) {
                w->color = RB_RED;
                x = x_parent;
                x_parent = x->parent;
            }
            else {
                if (rb_is_black(w->right)) {
                    if (w->left) w->left->color = RB_BLACK;
                    w->color = RB_RED;
                    root = rotate_right_rb(root, w);
                    w = x_parent->right;
                }
                w->color = x_parent->color;
                x_parent->color = RB_BLACK;
                if (w->right) w->right->color = RB_BLACK;
                root = rotate_left_rb(root, x_parent);
                x = root;
                break;
            }
        }
        else {
            w = x_parent->left;
            if (rb_is_red(w)) {
                w->color = RB_BLACK;
                x_parent->color = RB_RED;
                root = rotate_right_rb(root, x_parent);
                w = x_parent->left;
            }
            if (rb_is_black(w->right) && rb_is_black(w->left)) {
                w->color = RB_RED;
                x = x_parent;
                x_parent = x->parent;
            }
            else {
                if (rb_is_black(w->left)) {
                    if (w->right) w->right->color = RB_BLACK;
                    w->color = RB_RED;
                    root = rotate_left_rb(root, w);
                    w = x_parent->left;
                }
                w->color = x_parent->color;
                x_parent->color = RB_BLACK;
                if (w->left) w->left->color = RB_BLACK;
                root = rotate_right_rb(root, x_parent);
                x = root;
                break;
            }
        }
    }
    if (x) x->color = RB_BLACK;
    return root;
}

RBNode* rb_delete(RBNode* root, int key) {
    RBNode* z = rb_find_node(root, key);
    RBNode* y;
    RBNode* x;
    RBNode* x_parent;
    RBColor y_orig;
    if (!z) return root;
    y = z;
    x = NULL;
    x_parent = NULL;
    y_orig = y->color;
    if (!z->left) {
        x = z->right;
        x_parent = z->parent;
        root = rb_transplant(root, z, z->right);
    }
    else if (!z->right) {
        x = z->left;
        x_parent = z->parent;
        root = rb_transplant(root, z, z->left);
    }
    else {
        y = find_min_rb(z->right);
        y_orig = y->color;
        x = y->right;
        if (y->parent == z) {
            if (x) x->parent = y;
            x_parent = y;
        }
        else {
            root = rb_transplant(root, y, y->right);
            y->right = z->right;
            y->right->parent = y;
            x_parent = y->parent;
        }
        root = rb_transplant(root, z, y);
        y->left = z->left;
        y->left->parent = y;
        y->color = z->color;
    }
    rb_free_node(z);
    if (y_orig == RB_BLACK)
        root = fix_delete(root, x, x_parent);
    return root;
}

/* ??????????????????????????????????????????????????????
   Поиск / обход
?????????????????????????????????????????????????????? */
RBNode* rb_find_node(RBNode* root, int key) {
    if (!root) return NULL;
    if (key == root->key) return root;
    else if (key < root->key) return rb_find_node(root->left, key);
    else return rb_find_node(root->right, key);
}

void rb_collect_keys(RBNode* root, int* arr, int* idx) {
    if (!root) return;
    rb_collect_keys(root->left, arr, idx);
    arr[(*idx)++] = root->key;
    rb_collect_keys(root->right, arr, idx);
}

/* ??????????????????????????????????????????????????????
   Валидация
?????????????????????????????????????????????????????? */
static int no_red_red(RBNode* root) {
    if (!root) return 1;
    if (rb_is_red(root) && (rb_is_red(root->left) || rb_is_red(root->right))) return 0;
    return no_red_red(root->left) && no_red_red(root->right);
}

static int check_black_height(RBNode* root, int* bh) {
    int left_bh, right_bh;
    if (!root) { *bh = 1; return 1; }
    if (!check_black_height(root->left, &left_bh)) return 0;
    if (!check_black_height(root->right, &right_bh)) return 0;
    if (left_bh != right_bh) return 0;
    *bh = left_bh + (rb_is_black(root) ? 1 : 0);
    return 1;
}

int rb_is_valid(RBNode* root) {
    int bh;
    if (!root) return 1;
    if (rb_is_red(root)) return 0;
    if (!no_red_red(root)) return 0;
    return check_black_height(root, &bh);
}

int rb_is_balanced_black(RBNode* root) {
    int bh;
    return check_black_height(root, &bh);
}

/* ??????????????????????????????????????????????????????
   Solution steps
?????????????????????????????????????????????????????? */
static void push_rb_step(RBStep* steps, int* count,
    int key, int action, int new_color,
    const char* label) {
    if (*count >= 128) return;
    steps[*count].node_key = key;
    steps[*count].action = action;
    steps[*count].new_color = new_color;
    steps[*count].direction = (action == RB_STEP_ROT_LEFT) ? -1 :
        (action == RB_STEP_ROT_RIGHT) ? 1 : 0;
    strncpy(steps[*count].label, label, 79);
    steps[*count].label[79] = '\0';
    (*count)++;
}

static void fix_violations(RBNode* sim, RBNode* n, RBStep* steps, int* count) {
    char lbl[80];
    if (!n) return;

    if (!n->parent && rb_is_red(n)) {
        snprintf(lbl, 80, "Root %d is RED -> recolor to BLACK", n->key);
        push_rb_step(steps, count, n->key, RB_STEP_RECOLOR, RB_BLACK, lbl);
        n->color = RB_BLACK;
        return;
    }

    if (rb_is_red(n) && rb_is_red(n->parent)) {
        RBNode* parent = n->parent;
        RBNode* gp = parent ? parent->parent : NULL;
        RBNode* uncle = NULL;
        if (gp) uncle = (parent == gp->left) ? gp->right : gp->left;

        if (rb_is_red(uncle)) {
            snprintf(lbl, 80, "Red-Red at %d: recolor parent %d BLACK", n->key, parent->key);
            push_rb_step(steps, count, parent->key, RB_STEP_RECOLOR, RB_BLACK, lbl);
            parent->color = RB_BLACK;

            snprintf(lbl, 80, "Red-Red at %d: recolor uncle %d BLACK", n->key, uncle->key);
            push_rb_step(steps, count, uncle->key, RB_STEP_RECOLOR, RB_BLACK, lbl);
            uncle->color = RB_BLACK;

            if (gp->parent) {
                snprintf(lbl, 80, "Red-Red at %d: recolor grandparent %d RED", n->key, gp->key);
                push_rb_step(steps, count, gp->key, RB_STEP_RECOLOR, RB_RED, lbl);
                gp->color = RB_RED;
            }
        }
        else if (gp) {
            if (parent == gp->left && n == parent->right) {
                snprintf(lbl, 80, "Red-Red at %d: Left-rotate parent %d", n->key, parent->key);
                push_rb_step(steps, count, parent->key, RB_STEP_ROT_LEFT, 0, lbl);
                sim = rotate_left_rb(sim, parent);

                snprintf(lbl, 80, "Red-Red: Right-rotate grandparent %d", gp->key);
                push_rb_step(steps, count, gp->key, RB_STEP_ROT_RIGHT, 0, lbl);
                sim = rotate_right_rb(sim, gp);

                {
                    snprintf(lbl, 80, "Recolor %d BLACK after rotation", n->key);
                    push_rb_step(steps, count, n->key, RB_STEP_RECOLOR, RB_BLACK, lbl);
                    n->color = RB_BLACK;
                }
                snprintf(lbl, 80, "Recolor %d RED after rotation", gp->key);
                push_rb_step(steps, count, gp->key, RB_STEP_RECOLOR, RB_RED, lbl);
            }
            else if (parent == gp->right && n == parent->left) {
                snprintf(lbl, 80, "Red-Red at %d: Right-rotate parent %d", n->key, parent->key);
                push_rb_step(steps, count, parent->key, RB_STEP_ROT_RIGHT, 0, lbl);
                sim = rotate_right_rb(sim, parent);

                snprintf(lbl, 80, "Red-Red: Left-rotate grandparent %d", gp->key);
                push_rb_step(steps, count, gp->key, RB_STEP_ROT_LEFT, 0, lbl);
                sim = rotate_left_rb(sim, gp);

                {
                    snprintf(lbl, 80, "Recolor %d BLACK after rotation", n->key);
                    push_rb_step(steps, count, n->key, RB_STEP_RECOLOR, RB_BLACK, lbl);
                    n->color = RB_BLACK;
                }
                snprintf(lbl, 80, "Recolor %d RED after rotation", gp->key);
                push_rb_step(steps, count, gp->key, RB_STEP_RECOLOR, RB_RED, lbl);
            }
            else if (parent == gp->left) {
                snprintf(lbl, 80, "Red-Red: Right-rotate grandparent %d", gp->key);
                push_rb_step(steps, count, gp->key, RB_STEP_ROT_RIGHT, 0, lbl);
                sim = rotate_right_rb(sim, gp);

                snprintf(lbl, 80, "Recolor %d BLACK", parent->key);
                push_rb_step(steps, count, parent->key, RB_STEP_RECOLOR, RB_BLACK, lbl);
                parent->color = RB_BLACK;

                snprintf(lbl, 80, "Recolor %d RED", gp->key);
                push_rb_step(steps, count, gp->key, RB_STEP_RECOLOR, RB_RED, lbl);
            }
            else {
                snprintf(lbl, 80, "Red-Red: Left-rotate grandparent %d", gp->key);
                push_rb_step(steps, count, gp->key, RB_STEP_ROT_LEFT, 0, lbl);
                sim = rotate_left_rb(sim, gp);

                snprintf(lbl, 80, "Recolor %d BLACK", parent->key);
                push_rb_step(steps, count, parent->key, RB_STEP_RECOLOR, RB_BLACK, lbl);
                parent->color = RB_BLACK;

                snprintf(lbl, 80, "Recolor %d RED", gp->key);
                push_rb_step(steps, count, gp->key, RB_STEP_RECOLOR, RB_RED, lbl);
            }
        }
    }

    fix_violations(sim, n->left, steps, count);
    fix_violations(sim, n->right, steps, count);
}

int rb_compute_solution_steps(RBNode* root, RBStep* steps, int* count) {
    RBNode* sim;
    *count = 0;
    if (!root) return 0;

    if (rb_is_valid(root)) {
        push_rb_step(steps, count, -1, RB_STEP_RECOLOR, 0,
            "Tree is already a valid Red-Black tree!");
        return *count;
    }

    sim = rb_copy_tree(root);
    fix_violations(sim, sim, steps, count);

    if (sim && rb_is_red(sim)) {
        char lbl[80];
        snprintf(lbl, 80, "Ensure root %d is BLACK", sim->key);
        push_rb_step(steps, count, sim->key, RB_STEP_RECOLOR, RB_BLACK, lbl);
    }

    rb_free_tree(sim);
    return *count;
}

/* ??????????????????????????????????????????????????????
   Публичные повороты для игрока
   Один аргумент — вращаемый узел; parent-указатели обновляются внутри.
   Возвращают новый корень поддерева (то, что было дочерним узлом).
?????????????????????????????????????????????????????? */

// Левый поворот вокруг x: правый ребёнок x становится новым корнем поддерева
RBNode* rb_rotate_left(RBNode* x) {
    RBNode* y = x->right;
    if (!y) return x;          // нечего вращать — правого ребёнка нет
    x->right = y->left;
    if (y->left) y->left->parent = x;
    y->parent = x->parent;
    if (x->parent) {
        if (x == x->parent->left) x->parent->left = y;
        else                      x->parent->right = y;
    }
    y->left = x;
    x->parent = y;
    return y;                  // y — новый корень поддерева
}

// Правый поворот вокруг y: левый ребёнок y становится новым корнем поддерева
RBNode* rb_rotate_right(RBNode* y) {
    RBNode* x = y->left;
    if (!x) return y;          // нечего вращать — левого ребёнка нет
    y->left = x->right;
    if (x->right) x->right->parent = y;
    x->parent = y->parent;
    if (y->parent) {
        if (y == y->parent->left) y->parent->left = x;
        else                      y->parent->right = x;
    }
    x->right = y;
    y->parent = x;
    return x;                  // x — новый корень поддерева
}