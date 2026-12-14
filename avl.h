#ifndef AVL_H
#define AVL_H
#include <limits.h>я

// узел дерева, но помимо базовых характеристик - текущие координаты и цели анимации для рендера
typedef struct Node {
    int key;
    struct Node* left;
    struct Node* right;
    int height;
    float x, y;
    float target_x, target_y;
} Node;

// один шаг рещения: compute_solution_steps заполняет этот массив, 
// а game_solution_tick читает и воспроизводит
typedef struct {
    int  node_key;
    int  direction;
    char label[80];

} RotationStep;

int   node_height(Node* n);
int   max_int(int a, int b);
void  update_height(Node* n);
int   get_balance(Node* n);
Node* create_node(int key);
Node* rotate_right(Node* y);
Node* rotate_left(Node* x);
Node* bst_insert(Node* root, int key);
Node* avl_insert(Node* root, int key);
Node* find_min(Node* node);
Node* avl_delete(Node* root, int key);
Node* bst_delete(Node* root, int key);
int   is_balanced(Node* root);
int   is_valid_bst(Node* root, int min, int max);
void  collect_keys(Node* root, int* arr, int* idx);
void  free_tree(Node* root);
Node* copy_tree(Node* root);
Node* find_node_by_key(Node* root, int key);
int   compute_solution_steps(Node* root, RotationStep* steps, int* count);
#endif