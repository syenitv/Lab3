#include "splay.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <GL/glut.h> 
#include <time.h>
#ifdef _WIN32
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>
#endif
#define SPLAY_USE_OPTIMIZED 0   // 1 — быстрая версия, 0 — исходная
#define SPLAY_MAX_STACK 2048

SplayProfileStats g_splay_stats = { 0 };

double splay_profile_now_ms(void) {
#ifdef _WIN32
    static LARGE_INTEGER freq = { 0 };
    LARGE_INTEGER now;
    if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart * 1000.0 / (double)freq.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1000000.0;
#endif
}

// ------------------------------------------------------------
// Вспомогательные функции
// ------------------------------------------------------------
SplayNode* splay_create_node(int key) {
    SplayNode* n = (SplayNode*)malloc(sizeof(SplayNode));
    if (!n) { printf("Memory error\n"); exit(1); }
    n->key = key;
    n->left = n->right = NULL;
    n->x = n->y = n->target_x = n->target_y = 0.0f;
    return n;
}

void splay_free_tree(SplayNode* root) {
    if (!root) return;
    SplayNode* stack[SPLAY_MAX_STACK];
    int top = 0;
    stack[top++] = root;
    while (top > 0) {
        SplayNode* n = stack[--top];
        if (n->left)  stack[top++] = n->left;
        if (n->right) stack[top++] = n->right;
        free(n);
    }
}

SplayNode* splay_copy_tree(SplayNode* root) {
    if (!root) return NULL;

    typedef struct {
        SplayNode* src;
        SplayNode* dst;
    } CopyFrame;

    SplayNode* new_root = splay_create_node(root->key);
    new_root->x = root->x;
    new_root->y = root->y;
    new_root->target_x = root->target_x;
    new_root->target_y = root->target_y;

    CopyFrame stack[SPLAY_MAX_STACK];
    int top = 0;
    stack[top++] = (CopyFrame){ root, new_root };

    while (top > 0) {
        CopyFrame f = stack[--top];

        if (f.src->left) {
            SplayNode* nl = splay_create_node(f.src->left->key);
            nl->x = f.src->left->x;
            nl->y = f.src->left->y;
            nl->target_x = f.src->left->target_x;
            nl->target_y = f.src->left->target_y;
            f.dst->left = nl;
            stack[top++] = (CopyFrame){ f.src->left, nl };
        }

        if (f.src->right) {
            SplayNode* nr = splay_create_node(f.src->right->key);
            nr->x = f.src->right->x;
            nr->y = f.src->right->y;
            nr->target_x = f.src->right->target_x;
            nr->target_y = f.src->right->target_y;
            f.dst->right = nr;
            stack[top++] = (CopyFrame){ f.src->right, nr };
        }
    }

    return new_root;
}

int splay_find_key(SplayNode* root, int key) {
    while (root) {
        if (key == root->key) return 1;
        root = (key < root->key) ? root->left : root->right;
    }
    return 0;
}

SplayNode* splay_find_node(SplayNode* root, int key) {
    while (root) {
        if (key == root->key) return root;
        root = (key < root->key) ? root->left : root->right;
    }
    return NULL;
}

void splay_max_depth(SplayNode* root, int depth, int* max) {
    if (!root) return;

    typedef struct {
        SplayNode* n;
        int d;
    } DepthFrame;

    DepthFrame stack[SPLAY_MAX_STACK];
    int top = 0;
    stack[top++] = (DepthFrame){ root, depth };

    while (top > 0) {
        DepthFrame f = stack[--top];
        if (f.d > *max) *max = f.d;
        if (f.n->right) stack[top++] = (DepthFrame){ f.n->right, f.d + 1 };
        if (f.n->left)  stack[top++] = (DepthFrame){ f.n->left,  f.d + 1 };
    }
}

// ------------------------------------------------------------
// Вспомогательные обходы
// ------------------------------------------------------------
void splay_collect_keys(SplayNode* root, int* arr, int* idx) {
    if (!root) return;
    SplayNode* stack[SPLAY_MAX_STACK];
    int top = 0;
    stack[top++] = root;

    while (top > 0) {
        SplayNode* n = stack[--top];
        arr[(*idx)++] = n->key;
        if (n->right) stack[top++] = n->right;
        if (n->left)  stack[top++] = n->left;
    }
}

int splay_is_valid_bst(SplayNode* root, int min, int max) {
    if (!root) return 1;

    typedef struct {
        SplayNode* n;
        int mn;
        int mx;
    } BstFrame;

    BstFrame stack[SPLAY_MAX_STACK];
    int top = 0;
    stack[top++] = (BstFrame){ root, min, max };

    while (top > 0) {
        BstFrame f = stack[--top];
        if (!f.n) continue;
        if (f.n->key <= f.mn || f.n->key >= f.mx) return 0;

        if (f.n->right) stack[top++] = (BstFrame){ f.n->right, f.n->key, f.mx };
        if (f.n->left)  stack[top++] = (BstFrame){ f.n->left,  f.mn, f.n->key };
    }

    return 1;
}

// ------------------------------------------------------------
// Координаты и анимация
// ------------------------------------------------------------
#define SP_H_GAP      46.0f
#define SP_V_GAP      60.0f
#define SP_TOP_Y     520.0f
#define SP_LEFT_X     50.0f
#define SP_ANIM_SPEED  0.18f

void splay_assign_coords(SplayNode* root, int depth, int* counter) {
    if (!root) return;
    splay_assign_coords(root->left, depth + 1, counter);
    root->target_x = SP_LEFT_X + (*counter) * SP_H_GAP;
    root->target_y = SP_TOP_Y - depth * SP_V_GAP;
    (*counter)++;
    splay_assign_coords(root->right, depth + 1, counter);
}

void splay_animate_step(SplayNode* root) {
    if (!root) return;

    SplayNode* stack[SPLAY_MAX_STACK];
    int top = 0;
    stack[top++] = root;

    while (top > 0) {
        SplayNode* n = stack[--top];

        float dx = n->target_x - n->x;
        float dy = n->target_y - n->y;

        if (dx > 1.0f || dx < -1.0f)
            n->x += dx * SP_ANIM_SPEED;
        else
            n->x = n->target_x;

        if (dy > 1.0f || dy < -1.0f)
            n->y += dy * SP_ANIM_SPEED;
        else
            n->y = n->target_y;

        if (n->right) stack[top++] = n->right;
        if (n->left)  stack[top++] = n->left;
    }
}

int splay_is_animating(SplayNode* root) {
    if (!root) return 0;

    SplayNode* stack[SPLAY_MAX_STACK];
    int top = 0;
    stack[top++] = root;

    while (top > 0) {
        SplayNode* n = stack[--top];

        float dx = n->x - n->target_x;
        if (dx > 1.0f || dx < -1.0f) return 1;

        float dy = n->y - n->target_y;
        if (dy > 1.0f || dy < -1.0f) return 1;

        if (n->right) stack[top++] = n->right;
        if (n->left)  stack[top++] = n->left;
    }

    return 0;
}

void splay_teleport_all(SplayNode* root) {
    if (!root) return;
    root->x = root->target_x;
    root->y = root->target_y;
    splay_teleport_all(root->left);
    splay_teleport_all(root->right);
}



// ------------------------------------------------------------
// Внутренние повороты (локальные, без изменения родителя)
// ------------------------------------------------------------
static SplayNode* rotate_right(SplayNode* y) {
    SplayNode* x = y->left;
    y->left = x->right;
    x->right = y;
    return x;
}

static SplayNode* rotate_left(SplayNode* x) {
    SplayNode* y = x->right;
    x->right = y->left;
    y->left = x;
    return y;
}

// Поиск родителя для публичных поворотов
static SplayNode* find_parent(SplayNode* root, SplayNode* target, SplayNode** parent) {
    if (!root) return NULL;
    if (root->left == target || root->right == target) {
        *parent = root;
        return target;
    }

    SplayNode* stack[SPLAY_MAX_STACK];
    int top = 0;
    stack[top++] = root;

    while (top > 0) {
        SplayNode* n = stack[--top];
        if (n->left == target || n->right == target) {
            *parent = n;
            return target;
        }
        if (n->right) stack[top++] = n->right;
        if (n->left)  stack[top++] = n->left;
    }

    return NULL;
}

// Публичные повороты (подшивают результат к родителю)
SplayNode* splay_rotate_left(SplayNode* root, SplayNode* x) {
    SplayNode* parent = NULL;
    SplayNode* nr;
    if (!x || !x->right) return root;
    find_parent(root, x, &parent);
    nr = rotate_left(x);
    if (!parent)               root = nr;
    else if (parent->left == x)  parent->left = nr;
    else                         parent->right = nr;
    return root;
}

SplayNode* splay_rotate_right(SplayNode* root, SplayNode* y) {
    SplayNode* parent = NULL;
    SplayNode* nr;
    if (!y || !y->left) return root;
    find_parent(root, y, &parent);
    nr = rotate_right(y);
    if (!parent)               root = nr;
    else if (parent->left == y)  parent->left = nr;
    else                         parent->right = nr;
    return root;
}

// ------------------------------------------------------------
// Операция splay (top‑down) – поднимает узел с ключом key в корень
// ------------------------------------------------------------
SplayNode* splay(SplayNode* root, int key) {
    if (!root) return NULL;

    SplayNode dummy;
    dummy.left = dummy.right = NULL;
    SplayNode* left_tree = &dummy, * right_tree = &dummy;
    SplayNode* cur = root;

    while (cur) {
        if (key < cur->key) {
            if (!cur->left) break;
            if (key < cur->left->key) {
                cur = rotate_right(cur);
            }
            SplayNode* temp = cur->left;
            cur->left = right_tree->left;
            right_tree->left = cur;
            right_tree = cur;
            cur = temp;
        }
        else if (key > cur->key) {
            if (!cur->right) break;
            if (key > cur->right->key) {
                cur = rotate_left(cur);
            }
            SplayNode* temp = cur->right;
            cur->right = left_tree->right;
            left_tree->right = cur;
            left_tree = cur;
            cur = temp;
        }
        else {
            break;
        }
    }

    left_tree->right = cur->left;
    right_tree->left = cur->right;
    cur->left = dummy.right;
    cur->right = dummy.left;
    return cur;
}

// ------------------------------------------------------------
// Вставка + splay
// ------------------------------------------------------------
SplayNode* splay_insert(SplayNode* root, int key) {
    if (!root) return splay_create_node(key);
    root = splay(root, key);
    if (root->key == key) return root;

    SplayNode* new_node = splay_create_node(key);
    if (key < root->key) {
        new_node->right = root;
        new_node->left = root->left;
        root->left = NULL;
    }
    else {
        new_node->left = root;
        new_node->right = root->right;
        root->right = NULL;
    }
    return new_node;
}

// ------------------------------------------------------------
// Вставка без splay (чистый BST)
// ------------------------------------------------------------
SplayNode* splay_insert_raw(SplayNode* root, int key) {
    SplayNode* cur = root;
    SplayNode* parent = NULL;
    SplayNode* new_node;
    if (!root) return splay_create_node(key);
    while (cur) {
        parent = cur;
        if (key < cur->key) cur = cur->left;
        else if (key > cur->key) cur = cur->right;
        else return root;
    }
    new_node = splay_create_node(key);
    if (key < parent->key) parent->left = new_node;
    else                   parent->right = new_node;
    return root;
}

// ------------------------------------------------------------
// Удаление + splay
// ------------------------------------------------------------
SplayNode* splay_delete(SplayNode* root, int key) {
    if (!root) return NULL;
    root = splay(root, key);
    if (root->key != key) return root;

    SplayNode* left_sub = root->left;
    SplayNode* right_sub = root->right;
    free(root);

    if (!left_sub)  return right_sub;
    if (!right_sub) return left_sub;

    SplayNode* max_node = left_sub;
    while (max_node->right) max_node = max_node->right;
    left_sub = splay(left_sub, max_node->key);
    left_sub->right = right_sub;
    return left_sub;
}

// ------------------------------------------------------------
// Поиск + splay
// ------------------------------------------------------------
SplayNode* splay_find(SplayNode* root, int key) {
    if (!root) return NULL;
    return splay(root, key);
}

// ------------------------------------------------------------
// Вспомогательная: путь от корня до ключа (возвращает длину)
// ------------------------------------------------------------
static int splay_get_path(SplayNode* root, int key, SplayNode** path, int max_path) {
    int len = 0;
    SplayNode* cur = root;
    while (cur) {
        if (len >= max_path) break;
        path[len++] = cur;
        if (key < cur->key)
            cur = cur->left;
        else if (key > cur->key)
            cur = cur->right;
        else
            break;
    }
    if (cur == NULL || cur->key != key) return 0;
    return len;
}


// --- БЫСТРЫЕ ПОВОРОТЫ (без find_parent) ---

static void do_zig(SplayNode** root_ptr, SplayNode* p, SplayNode* x, int x_left) {
    if (x_left) {
        p->left = x->right;
        x->right = p;
    }
    else {
        p->right = x->left;
        x->left = p;
    }
    *root_ptr = x;
}

static void do_zig_zig(SplayNode** root_ptr, SplayNode* gp, SplayNode* g, SplayNode* p, SplayNode* x, int left_side) {
    if (left_side) { // Лево-лево (два правых)
        p->left = x->right;
        g->left = p->right;
        x->right = p;
        p->right = g;
    }
    else {         // Право-право (два левых)
        p->right = x->left;
        g->right = p->left;
        x->left = p;
        p->left = g;
    }
    if (gp) {
        if (gp->left == g) gp->left = x;
        else gp->right = x;
    }
    else {
        *root_ptr = x;
    }
}

static void do_zig_zag(SplayNode** root_ptr, SplayNode* gp, SplayNode* g, SplayNode* p, SplayNode* x, int p_left, int x_left) {
    if (p_left && !x_left) { // Лево-право
        p->right = x->left;
        g->left = x->right;
        x->left = p;
        x->right = g;
    }
    else {                 // Право-лево
        p->left = x->right;
        g->right = x->left;
        x->right = p;
        x->left = g;
    }
    if (gp) {
        if (gp->left == g) gp->left = x;
        else gp->right = x;
    }
    else {
        *root_ptr = x;
    }
}

#if SPLAY_USE_OPTIMIZED

int compute_splay_steps(SplayNode* root, int key, SplayStep* steps, int* count) {
    *count = 0;
    if (!root) return 0;

    double t_start = splay_profile_now_ms();
    long long parent_searches_before = g_splay_stats.total_parent_searches;

    SplayNode* sim = splay_copy_tree(root);
    SplayNode* path[SPLAY_MAX_STACK];
    int len = splay_get_path(sim, key, path, SPLAY_MAX_STACK);

    if (len < 2) {
        splay_free_tree(sim);
        double elapsed = splay_profile_now_ms() - t_start;
        g_splay_stats.last_steps_ms = elapsed;
        g_splay_stats.total_steps_ms += elapsed;
        g_splay_stats.steps_count++;
        g_splay_stats.last_parent_searches =
            g_splay_stats.total_parent_searches - parent_searches_before;
        return 0;
    }

    int c = 0;              /* локальный счётчик — нет алиасинга с steps */
    int idx = len - 1;

    while (idx > 0) {
        SplayNode* x = path[idx];
        SplayNode* p = path[idx - 1];

        if (idx == 1) {
            int x_left = (p->left == x);
            int dir = x_left ? 1 : -1;

            SplayStep* s = &steps[c++];
            s->node_key = p->key;
            s->direction = dir;
            strcpy(s->label, dir == 1 ? "Zig (right)" : "Zig (left)");

            do_zig(&sim, p, x, x_left);
            idx = 0;
        }
        else {
            SplayNode* g = path[idx - 2];
            SplayNode* gp = (idx >= 3) ? path[idx - 3] : NULL;
            int p_left = (g->left == p);
            int x_left = (p->left == x);

            if (p_left == x_left) {
                int dir = p_left ? 1 : -1;

                SplayStep* s1 = &steps[c++];
                s1->node_key = g->key;
                s1->direction = dir;
                strcpy(s1->label, dir == 1 ? "Zig-zig (1/2) right"
                    : "Zig-zig (1/2) left");

                SplayStep* s2 = &steps[c++];
                s2->node_key = p->key;
                s2->direction = dir;
                strcpy(s2->label, dir == 1 ? "Zig-zig (2/2) right"
                    : "Zig-zig (2/2) left");

                do_zig_zig(&sim, gp, g, p, x, p_left);
            }
            else {
                int dir1 = x_left ? 1 : -1;
                int dir2 = p_left ? 1 : -1;

                SplayStep* s1 = &steps[c++];
                s1->node_key = p->key;
                s1->direction = dir1;
                strcpy(s1->label, dir1 == 1 ? "Zig-zag (1/2) right"
                    : "Zig-zag (1/2) left");

                SplayStep* s2 = &steps[c++];
                s2->node_key = g->key;
                s2->direction = dir2;
                strcpy(s2->label, dir2 == 1 ? "Zig-zag (2/2) right"
                    : "Zig-zag (2/2) left");

                do_zig_zag(&sim, gp, g, p, x, p_left, x_left);
            }

            path[idx - 2] = x;
            idx -= 2;
        }
    }

    *count = c;             /* записываем счётчик один раз в конце */
    splay_free_tree(sim);

    double elapsed = splay_profile_now_ms() - t_start;
    g_splay_stats.last_steps_ms = elapsed;
    g_splay_stats.total_steps_ms += elapsed;
    g_splay_stats.steps_count++;
    g_splay_stats.total_steps_produced += *count;
    g_splay_stats.last_tree_size = 0;
    g_splay_stats.last_parent_searches =
        g_splay_stats.total_parent_searches - parent_searches_before;

    return *count;
}

#else

int compute_splay_steps(SplayNode* root, int key, SplayStep* steps, int* count) {
    *count = 0;
    if (!root) return 0;

    SplayNode* sim = splay_copy_tree(root);
    SplayNode* target = splay_find_node(sim, key);
    if (!target) {
        splay_free_tree(sim);
        return 0;
    }

    while (target != sim) {
        SplayNode* path[2048];
        int len = splay_get_path(sim, key, path, 2048);
        if (len < 2) break;

        SplayNode* x = path[len - 1];
        SplayNode* p = path[len - 2];
        SplayNode* g = (len > 2) ? path[len - 3] : NULL;

        if (g == NULL) {
            SplayStep step;
            step.node_key = p->key;
            if (p->left == x) {
                step.direction = 1;
                strcpy(step.label, "Zig (right)");
            }
            else {
                step.direction = -1;
                strcpy(step.label, "Zig (left)");
            }
            steps[(*count)++] = step;

            if (step.direction == 1)
                sim = splay_rotate_right(sim, p);
            else
                sim = splay_rotate_left(sim, p);
        }
        else if (p->left == x && g->left == p) {
            SplayStep step1, step2;
            step1.node_key = g->key; step1.direction = 1;
            strcpy(step1.label, "Zig-zig (1/2) right");
            step2.node_key = p->key; step2.direction = 1;
            strcpy(step2.label, "Zig-zig (2/2) right");
            steps[(*count)++] = step1;
            steps[(*count)++] = step2;

            sim = splay_rotate_right(sim, g);
            sim = splay_rotate_right(sim, p);
        }
        else if (p->right == x && g->right == p) {
            SplayStep step1, step2;
            step1.node_key = g->key; step1.direction = -1;
            strcpy(step1.label, "Zig-zig (1/2) left");
            step2.node_key = p->key; step2.direction = -1;
            strcpy(step2.label, "Zig-zig (2/2) left");
            steps[(*count)++] = step1;
            steps[(*count)++] = step2;

            sim = splay_rotate_left(sim, g);
            sim = splay_rotate_left(sim, p);
        }
        else if (p->left == x && g->right == p) {
            SplayStep step1, step2;
            step1.node_key = p->key; step1.direction = 1;
            strcpy(step1.label, "Zig-zag (1/2) right");
            step2.node_key = g->key; step2.direction = -1;
            strcpy(step2.label, "Zig-zag (2/2) left");
            steps[(*count)++] = step1;
            steps[(*count)++] = step2;

            sim = splay_rotate_right(sim, p);
            sim = splay_rotate_left(sim, g);
        }
        else if (p->right == x && g->left == p) {
            SplayStep step1, step2;
            step1.node_key = p->key; step1.direction = -1;
            strcpy(step1.label, "Zig-zag (1/2) right");
            step2.node_key = g->key; step2.direction = 1;
            strcpy(step2.label, "Zig-zag (2/2) left");
            steps[(*count)++] = step1;
            steps[(*count)++] = step2;

            sim = splay_rotate_left(sim, p);
            sim = splay_rotate_right(sim, g);
        }

        target = splay_find_node(sim, key);
    }

    splay_free_tree(sim);
    return *count;
}

#endif

// Глобальные переменные таймера
int    g_vis_timer_active = 0;
int    g_vis_timer_start = 0;
double g_vis_timer_result_ms = 0.0;

// Запуск таймера (вызывать, когда начинается балансировка)
void splay_vis_timer_start(void) {
    g_vis_timer_start = glutGet(GLUT_ELAPSED_TIME);
    g_vis_timer_active = 1;
    g_vis_timer_result_ms = 0.0; // Сбрасываем прошлый результат
}

// Остановка таймера (вызывать, когда дерево перестало двигаться)
void splay_vis_timer_stop(void) {
    if (g_vis_timer_active) {
        int now = glutGet(GLUT_ELAPSED_TIME);
        g_vis_timer_result_ms = (double)(now - g_vis_timer_start);
        g_vis_timer_active = 0;
    }
}


static void bench_shuffle(int* arr, int n) {
    for (int i = n - 1; i > 0; i--) {
        int j = rand() % (i + 1);
        int t = arr[i]; arr[i] = arr[j]; arr[j] = t;
    }
}

static SplayNode* bench_build_tree(int n, int mode) {
    int* keys = (int*)malloc(sizeof(int) * n);
    for (int i = 0; i < n; i++) keys[i] = i + 1;

    if (mode == 0) {
        bench_shuffle(keys, n);          /* случайные ключи */
    }
    else if (mode == 2) {
        for (int i = 0; i < n / 2; i++) { /* обратный порядок */
            int t = keys[i]; keys[i] = keys[n - 1 - i]; keys[n - 1 - i] = t;
        }
    }
    /* mode == 1 — уже отсортировано по возрастанию */

    SplayNode* tree = NULL;
    for (int i = 0; i < n; i++)
        tree = splay_insert_raw(tree, keys[i]);

    free(keys);
    return tree;
}

static void bench_one_case(int n, int mode, const char* mode_name, FILE* csv) {
    SplayNode* tree = bench_build_tree(n, mode);

    /* Цель splay: в вырожденном дереве берём самый глубокий лист */
    int target = (mode == 1) ? n : (mode == 2 ? 1 : n);

    int repeats = (n <= 500) ? 10 : (n <= 1000 ? 5 : 3);
    SplayStep* steps = (SplayStep*)malloc(sizeof(SplayStep) * (2 * n + 16));

    /* --- 1. Замер compute_splay_steps (то, что использует визуализатор) --- */
    double t0 = splay_profile_now_ms();
    int cnt = 0;
    for (int r = 0; r < repeats; r++)
        compute_splay_steps(tree, target, steps, &cnt);
    double t_steps = (splay_profile_now_ms() - t0) / repeats;

    /* --- 2. Замер только copy + free (накладные расходы) --- */
    t0 = splay_profile_now_ms();
    for (int r = 0; r < repeats; r++) {
        SplayNode* cp = splay_copy_tree(tree);
        splay_free_tree(cp);
    }
    double t_copy = (splay_profile_now_ms() - t0) / repeats;

    /* --- 3. Замер чистого top-down splay() (без копирования) --- */
    t0 = splay_profile_now_ms();
    for (int r = 0; r < repeats; r++) {
        SplayNode* cp = splay_copy_tree(tree);
        (void)splay(cp, target);
        splay_free_tree(cp);
    }
    double t_splay = (splay_profile_now_ms() - t0) / repeats - t_copy;
    if (t_splay < 0) t_splay = 0;

    printf("N=%4d | %-8s | steps=%4d | compute: %8.4f ms | copy+free: %8.4f ms | pure splay: %8.4f ms\n",
        n, mode_name, cnt, t_steps, t_copy, t_splay);

    if (csv) {
        fprintf(csv, "%d,%s,%d,%.6f,%.6f,%.6f\n",
            n, mode_name, cnt, t_steps, t_copy, t_splay);
        fflush(csv);
    }

    free(steps);
    splay_free_tree(tree);
}

void splay_run_startup_benchmark(void) {
    static const int sizes[] = { 100, 300, 500, 1000, 1500 };
    int nsizes = (int)(sizeof(sizes) / sizeof(sizes[0]));

    printf("\n----------------------SPLAY----------------------------\n\n");
    printf("N      | Mode     | Steps      | compute_steps_ms     | copy_free_ms           | pure_splay_ms\n");
    printf("---------------------------------------------------------\n");

    FILE* csv = fopen("splay_benchmark.csv", "r");
    if (csv) {
        fprintf(csv, "N,Mode,Steps,compute_steps_ms,copy_free_ms,pure_splay_ms\n");
    }

    for (int i = 0; i < nsizes; i++) {
        bench_one_case(sizes[i], 0, "random", csv);
        bench_one_case(sizes[i], 1, "sorted", csv);
        bench_one_case(sizes[i], 2, "reverse", csv);
    }

    if (csv) fclose(csv);
}
