#include "avl.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

// === ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ ===
int node_height(Node* n) { return n ? n->height : 0; } 
int max_int(int a, int b) { return (a > b) ? a : b; }
void update_height(Node* n) {
    if (!n) return;
    n->height = 1 + max_int(node_height(n->left), node_height(n->right));
}
int get_balance(Node* n) {
    if (!n) return 0;
    return node_height(n->left) - node_height(n->right);
}

// === АВЛ-ДЕРЕВО ===
Node* create_node(int key) {
    Node* n = (Node*)malloc(sizeof(Node));
    if (!n) { printf("Memory error\n"); exit(1); }
    n->key = key; n->left = n->right = NULL; n->height = 1;
    n->x = n->y = n->target_x = n->target_y = 0.0f;
    return n;
}
Node* rotate_right(Node* y) {
    Node* x = y->left; Node* T2 = x->right;
    x->right = y; y->left = T2;
    update_height(y); update_height(x); return x;
}
Node* rotate_left(Node* x) {
    Node* y = x->right; Node* T2 = y->left;
    y->left = x; x->right = T2;
    update_height(x); update_height(y); return y;
}
Node* bst_insert(Node* root, int key) {
    if (!root) return create_node(key);
    if (key < root->key) root->left = bst_insert(root->left, key);
    else if (key > root->key) root->right = bst_insert(root->right, key);
    root->height = 1 + max_int(node_height(root->left), node_height(root->right));
    return root;
}
Node* avl_insert(Node* root, int key) {
    int bf;
    if (!root) return create_node(key);
    if (key < root->key) root->left = avl_insert(root->left, key);
    else if (key > root->key) root->right = avl_insert(root->right, key);
    update_height(root); bf = get_balance(root);
    if (bf > 1) { if (get_balance(root->left) < 0) root->left = rotate_left(root->left);  return rotate_right(root); }
    if (bf < -1) { if (get_balance(root->right) > 0) root->right = rotate_right(root->right); return rotate_left(root); }
    return root;
}

Node* find_min(Node* node) { while (node && node->left) node = node->left; return node; }

static Node* _delete(Node* root, int key, int avl) {
    int bf; Node* mn; Node* temp;
    if (!root) return NULL;
    if (key < root->key) root->left = _delete(root->left, key, avl);
    else if (key > root->key) root->right = _delete(root->right, key, avl);
    else {
        if (!root->left || !root->right) {
            temp = root->left ? root->left : root->right;
            free(root); return temp;
        }
        mn = find_min(root->right);
        root->key = mn->key;
        root->right = _delete(root->right, mn->key, avl);
    }
    update_height(root);
    if (!avl) return root;
    bf = get_balance(root);
    if (bf > 1) { if (get_balance(root->left) < 0) root->left = rotate_left(root->left);  return rotate_right(root); }
    if (bf < -1) { if (get_balance(root->right) > 0) root->right = rotate_right(root->right); return rotate_left(root); }
    return root;
}
Node* avl_delete(Node* root, int key) { return _delete(root, key, 1); }
Node* bst_delete(Node* root, int key) { return _delete(root, key, 0); }

Node* find_node_by_key(Node* root, int key) {
    if (!root) return NULL;
    if (key == root->key) return root;
    if (key < root->key) return find_node_by_key(root->left, key);
    return                       find_node_by_key(root->right, key);
}

void free_tree(Node* root) {
    if (!root) return;
    free_tree(root->left); free_tree(root->right); free(root);
}
// ПРОВЕРКА ДЕРЕВА
int is_balanced(Node* root) {
    int bf;
    if (!root) return 1;
    bf = get_balance(root);
    if (bf > 1 || bf < -1) return 0;
    return is_balanced(root->left) && is_balanced(root->right);
}
int is_valid_bst(Node* root, int min, int max) {
    if (!root) return 1;
    if (root->key <= min || root->key >= max) return 0;
    return is_valid_bst(root->left, min, root->key) && is_valid_bst(root->right, root->key, max);
}
//

//PRE-ORDER обход, используется для симуляции дерева в compute_solution_steps()
void collect_keys(Node* root, int* arr, int* idx) {
    if (!root) return;
    arr[(*idx)++] = root->key;
    collect_keys(root->left, arr, idx);
    collect_keys(root->right, arr, idx);
}

// === СИМУЛЯЦИЯ ДЕРЕВА ===
// создание копии дерева + сохранеие координат узла, чтобы UNDO мог корректно вернуть узлы на место
Node* copy_tree(Node* root) {
    Node* n;
    if (!root) return NULL;
    n = create_node(root->key);
    n->height = root->height;
    n->x = root->x; n->y = root->y;
    n->target_x = root->target_x; n->target_y = root->target_y;
    n->left = copy_tree(root->left);
    n->right = copy_tree(root->right);
    return n;
}

static Node* sim_rotate_left(Node* x) {
    Node* y = x->right; Node* T2 = y->left;
    y->left = x; x->right = T2;
    update_height(x); update_height(y); return y;
}
static Node* sim_rotate_right(Node* y) {
    Node* x = y->left; Node* T2 = x->right;
    x->right = y; y->left = T2;
    update_height(y); update_height(x); return x;
}
static Node* sim_apply(Node* root, int key, int dir) {
    if (!root) return NULL;
    if (root->key == key) return (dir == -1) ? sim_rotate_left(root) : sim_rotate_right(root);
    if (key < root->key) root->left = sim_apply(root->left, key, dir);
    else                 root->right = sim_apply(root->right, key, dir);
    update_height(root); return root;
}
static void push_step(RotationStep* steps, int* count, int key, int dir, const char* label) {
    steps[*count].node_key = key;
    steps[*count].direction = dir;
    strncpy(steps[*count].label, label, 79); steps[*count].label[79] = '\0';
    (*count)++;
}
static int fix_one(Node* root, Node** sim, RotationStep* steps, int* count) {
    int bf, cbf; Node* cur;
    if (!root) return 0;
    if (fix_one(root->left, sim, steps, count)) return 1;
    if (fix_one(root->right, sim, steps, count)) return 1;
    cur = find_node_by_key(*sim, root->key);
    if (!cur) return 0;
    bf = get_balance(cur);
    if (bf >= -1 && bf <= 1) return 0;
    if (bf > 1) {
        if (!cur->left) return 0;
        cbf = get_balance(cur->left);
        if (cbf < 0) {
            char lbl[80]; snprintf(lbl, 80, "LR step 1/2: rotate LEFT node %d", cur->left->key);
            push_step(steps, count, cur->left->key, -1, lbl);
            *sim = sim_apply(*sim, cur->left->key, -1);
        }
        {
            char lbl[80]; snprintf(lbl, 80, "%s: rotate RIGHT node %d", cbf < 0 ? "LR step 2/2" : "LL", root->key);
            push_step(steps, count, root->key, +1, lbl); *sim = sim_apply(*sim, root->key, +1);
        }
    }
    else {
        if (!cur->right) return 0;
        cbf = get_balance(cur->right);
        if (cbf > 0) {
            char lbl[80]; snprintf(lbl, 80, "RL step 1/2: rotate RIGHT node %d", cur->right->key);
            push_step(steps, count, cur->right->key, +1, lbl);
            *sim = sim_apply(*sim, cur->right->key, +1);
        }
        {
            char lbl[80]; snprintf(lbl, 80, "%s: rotate LEFT node %d", cbf > 0 ? "RL step 2/2" : "RR", root->key);
            push_step(steps, count, root->key, -1, lbl); *sim = sim_apply(*sim, root->key, -1);
        }
    }
    return 1;
}
// основная функция вычисления решения для симуляции
int compute_solution_steps(Node* root, RotationStep* steps, int* count) {
    Node* sim = NULL; int keys[512]; int n = 0, i; *count = 0;
    if (!root) return 0;
    collect_keys(root, keys, &n);
    for (i = 0;i < n;i++) sim = bst_insert(sim, keys[i]);
    { int iter = 0; while (!is_balanced(sim) && iter < 256) { fix_one(root, &sim, steps, count);iter++; } }
    free_tree(sim); return *count;
}