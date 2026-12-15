#ifndef SPLAY_H
#define SPLAY_H

#include <stdarg.h>

// Узел splay-дерева (с поддержкой анимации)
typedef struct SplayNode {
    int key;
    struct SplayNode* left, * right;
    float x, y;             // текущие координаты для рендеринга
    float target_x, target_y; // целевые координаты для анимации
} SplayNode;

// Шаг решения — отдельная структура для splay, не конфликтует с AVL RotationStep
typedef struct {
    int  node_key;   // ключ узла, над которым выполняется поворот
    int  direction;  // +1 = правый поворот, -1 = левый
    char label[80];  // описание шага (например, "zig: rotate right 42")
} SplayStep;

// ------------------------------------------------------------
// Базовые утилиты
// ------------------------------------------------------------
SplayNode* splay_create_node(int key);
void       splay_free_tree(SplayNode* root);
SplayNode* splay_copy_tree(SplayNode* root);
int        splay_find_key(SplayNode* root, int key);  // проверка существования (возвращает 0/1)
SplayNode* splay_find_node(SplayNode* root, int key); // найти указатель на узел без splay
void       splay_collect_keys(SplayNode* root, int* arr, int* idx);
int        splay_is_valid_bst(SplayNode* root, int min, int max);
void splay_max_depth(SplayNode* root, int depth, int* max);

// ------------------------------------------------------------
// Координаты и анимация (аналог rb_assign_coords / rb_animate_step)
// ------------------------------------------------------------
void splay_assign_coords(SplayNode* root, int depth, int* counter);
void splay_animate_step(SplayNode* root);
int  splay_is_animating(SplayNode* root);
void splay_teleport_all(SplayNode* root);

// ------------------------------------------------------------
// Повороты публичные — принимают корень дерева и узел,
// возвращают новый корень дерева
// ------------------------------------------------------------
SplayNode* splay_rotate_left(SplayNode* root, SplayNode* x);
SplayNode* splay_rotate_right(SplayNode* root, SplayNode* y);

// ------------------------------------------------------------
// Основные операции (все возвращают новый корень)
// ------------------------------------------------------------
SplayNode* splay(SplayNode* root, int key);              // поднять key в корень
SplayNode* splay_insert(SplayNode* root, int key);       // вставка + splay
SplayNode* splay_insert_raw(SplayNode* root, int key);   // вставка без splay (для тренажёра)
SplayNode* splay_delete(SplayNode* root, int key);       // удаление + splay
SplayNode* splay_find(SplayNode* root, int key);         // поиск + splay

// ------------------------------------------------------------
// Solution — генерация шагов для поднятия ключа key в корень
// (без изменения переданного дерева). Шаги записываются в steps,
// количество — в *count. Возвращает число шагов.
// ------------------------------------------------------------
int compute_splay_steps(SplayNode* root, int target_key,
    SplayStep* steps, int* count);

// ------------------------------------------------------------
// Визуальный таймер (секундомер) для анимации балансировки
// ------------------------------------------------------------
extern int    g_vis_timer_active;
extern int    g_vis_timer_start;
extern double g_vis_timer_result_ms;

void splay_vis_timer_start(void);
void splay_vis_timer_stop(void);


// Профилирование
typedef struct {
    double    last_steps_ms;
    double    total_steps_ms;
    long long steps_count;
    long long total_steps_produced;
    long long total_parent_searches;
    int       last_tree_size;
    long long last_parent_searches;
} SplayProfileStats;

extern SplayProfileStats g_splay_stats;
double splay_profile_now_ms(void);

// Запуск стартового бенчмарка (без отрисовки)
void splay_run_startup_benchmark(void);

#endif
