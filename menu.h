#ifndef MENU_H
#define MENU_H

// экраны приложени€ Ч каждое дерево имеет отдельный тренажЄр и визуализатор
typedef enum {
    APP_MENU,
    APP_MODE_SELECT,
    APP_TREE_SELECT,
    APP_TRAINER,           // AVL тренажЄр (+ challenge через g.challenge_mode)
    APP_VISUALIZER,        // AVL визуализатор
    APP_RB_TRAINER,        // RB тренажЄр  (+ challenge через g.challenge_mode)
    APP_RB_VISUALIZER,     // RB визуализатор
    APP_SPLAY_TRAINER,     // Splay тренажЄр (+ challenge через g.challenge_mode)
    APP_SPLAY_VISUALIZER,  // Splay визуализатор
} AppScreen;

// режим игры Ч challenge не отдельный экран, а флаг внутри тренажЄра
typedef enum {
    MODE_TRAINER,
    MODE_CHALLENGE,   // запускает тренажЄр с g.challenge_mode = 1
    MODE_VISUALIZER,
} AppMode;

// тип дерева
typedef enum {
    TREE_AVL = 0,
    TREE_RB,
    TREE_SPLAY,
    TREE_COUNT
} TreeType;

extern AppScreen g_screen;
extern AppMode   g_mode;
extern TreeType  g_tree_type;

void menu_draw(int win_w, int win_h);
void menu_click(float mx, float my, int win_w, int win_h);

void mode_select_draw(int win_w, int win_h);
void mode_select_click(float mx, float my, int win_w, int win_h);

void tree_select_draw(int win_w, int win_h);
void tree_select_click(float mx, float my, int win_w, int win_h);

#endif