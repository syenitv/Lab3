#ifndef GAME_H
#define GAME_H
#include "render.h"

#define MAX_SOLUTION_STEPS 128
#define MAX_UNDO 64

typedef enum {
    STATE_IDLE,             // ждём вставки узла
    STATE_BALANCING,        // узел вставлен, игрок балансирует
    STATE_ANIMATING,        // идёт анимация поворота
    STATE_SOLUTION_PAUSE,   // пауза между шагами автосолюшна
    STATE_SOLUTION_ANIM,    // идёт анимация шага солюшна
    STATE_WIN,              // игрок сбалансировал верно
    STATE_FAIL,             // игрок ошибся (неверный Check)
    STATE_GAME_OVER,        // жизни кончились
} GameState;

// это кнопки чтобы к ним по имени обращаться
typedef enum {
    BTN_INSERT = 0, BTN_RANDOM,
    BTN_ROT_LEFT, BTN_ROT_RIGHT,
    BTN_RECOLOR,
    BTN_CHECK, BTN_HINT, BTN_UNDO,
    BTN_ANSWER, BTN_RESET,
    BTN_COUNT
} ButtonID;

// это одна кнопка: позиция левого нижнего угла, ширина, высота, текст на кнопке
typedef struct { float x, y, w, h; const char* label; } Button;

// по сути состояние игры, где хранится всё
typedef struct {
    Node* player_tree;           // AVL дерево игрока
    Node* selected;              // выделенный узел AVL (клик мышью)
    Node* undo_stack[MAX_UNDO];  // стек состояний AVL дерева для отмены (64 уровня)

    RBNode* rb_tree;               // то же самое, но с rb
    RBNode* rb_selected;
    RBNode* rb_undo_stack[MAX_UNDO]; // RB

    SplayNode* splay_tree;                  // splay-дерево игрока
    SplayNode* splay_selected;              // выделенный узел splay (клик мышью)
    SplayNode* splay_undo_stack[MAX_UNDO];  // стек состояний splay для отмены
    int        splay_target_key;            // ключ узла, который надо поднять в корень

    int undo_top;   // вершина стека (общая для всех режимов)

    GameState state;            // текущее состояние
    Button    buttons[BTN_COUNT]; // массив всех кнопок

    int  lives, score, moves;
    char input_buf[16];  // буфер ввода числа с клавиатуры
    int  input_len;      // длина текущего ввода
    int  keys[256];      // все вставленные ключи (для challenge)
    int  key_count;      // сколько ключей вставлено
    char message[256];   // строка сообщения
    int  hovered_btn;    // индекс кнопки под курсором (-1 если нет)

    RotationHighlight highlight;  // подсветка узлов поворота

    int hint_active;       // включён ли режим подсказки
    int hint_penalty_given; // флаг данного штрафа за подсказку

    RotationStep solution_steps[MAX_SOLUTION_STEPS];     // шаги автосолюшна (AVL)
    RBStep       rb_solution_steps[MAX_SOLUTION_STEPS];  // шаги автосолюшна (RB)
    SplayStep    splay_sol_steps[MAX_SOLUTION_STEPS];    // шаги автосолюшна (Splay)
    int solution_count;    // сколько шагов всего
    int solution_current;  // какой шаг сейчас воспроизводится
    int solution_pause_ms; // таймер паузы между шагами (мс)

    int challenge_mode;       // 0 = обычный тренажёр, 1 = challenge
    int challenge_diff;       // автоматически определяемая сложность дерева 1=Easy, 2=Medium, 3=Hard
    int challenge_base_score; // базовые очки (зависят от сложности дерева)
} Game;

extern Game g;

void game_init(int win_w, int win_h);
void game_insert(int key);
void game_insert_random(void);
void game_rotate_left_selected(void);
void game_rotate_right_selected(void);
void game_recolor_selected(void);
void game_toggle_hint(void);
void game_undo(void);
void game_check(void);
void game_start_solution(void);
void game_solution_tick(int elapsed_ms);
void game_reset(void);
void game_play_again(void);
void game_select_node(float mx, float my);
void game_update_highlight(void);
int  button_hit(ButtonID id, float mx, float my);
void game_gen_challenge(void);
void game_next_challenge(void);
#endif