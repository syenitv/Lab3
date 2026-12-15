#ifndef RBTREE_H
#define RBTREE_H

#define RB_STEP_RECOLOR   0
#define RB_STEP_ROT_LEFT  1
#define RB_STEP_ROT_RIGHT 2

typedef enum { RB_RED = 0, RB_BLACK = 1 } RBColor;

typedef struct RBNode {
    struct RBNode* left;
    struct RBNode* right;
    struct RBNode* parent;
    float x, y;
    float target_x, target_y;
    int key;
    unsigned char color;
} RBNode;

typedef struct {
    int  node_key;
    int  action;     /* RB_STEP_RECOLOR / RB_STEP_ROT_LEFT / RB_STEP_ROT_RIGHT */
    int  new_color;  /* RB_RED или RB_BLACK, только для RECOLOR */
    int  direction;  /* -1 = left, +1 = right, 0 = recolor */
    char label[80];
} RBStep;

/* Предикаты */
static inline int rb_is_red(RBNode* n) { return n && n->color == RB_RED; }
static inline int rb_is_black(RBNode* n) { return !n || n->color == RB_BLACK; }

/* Создание / освобождение / копирование */
RBNode* rb_create_node(int key);
void    rb_free_tree(RBNode* root);
void    rb_free_node(RBNode* n);
RBNode* rb_copy_tree(RBNode* root);
RBNode* rb_insert_raw(RBNode* root, int key);

/* Координаты и анимация */
void rb_assign_coords(RBNode* root, int depth, int* counter);
void rb_animate_step(RBNode* root);
int  rb_is_animating(RBNode* root);

/* Вставка / удаление / поиск */
RBNode* rb_insert(RBNode* root, int key);
RBNode* rb_delete(RBNode* root, int key);
RBNode* rb_find_node(RBNode* root, int key);

/* Валидация */
int rb_is_valid(RBNode* root);
int rb_is_balanced_black(RBNode* root);

/* Обход */
void rb_collect_keys(RBNode* root, int* arr, int* idx);

/* Solution */
int rb_compute_solution_steps(RBNode* root, RBStep* steps, int* count);

#endif