#ifndef VIZ_H
#define VIZ_H
#include "avl.h"
#include "render.h"

#define VIZ_MAX_UNDO 64

// состо€ние визуализатора
typedef enum {
    VIZ_IDLE,                                    // ждЄм вставку
    VIZ_ANIMATING,                               // идЄт анимаци€ после вставки/поворота

    VIZ_DEL_HIGHLIGHT,                           // удаление: узел подсвечен, ждЄм
    VIZ_DEL_FLY,                                 // удаление: преемник летит на место удалЄнного
    VIZ_DEL_BLINK,                               // удаление: узел мигает перед исчезновением
    VIZ_DEL_DONE,                                // удаление: дерево перестраиваетс€ (финальна€ анимаци€)                          

    VIZ_SOL_PAUSE,                               // пауза между шагами
    VIZ_SOL_ANIM                                 // идЄт анимаци€ шага
} VizState;

// кнопки
typedef enum {
    VBTN_INSERT = 0, VBTN_RANDOM, VBTN_DELETE,
    VBTN_UNDO, VBTN_RESET,
    VBTN_COUNT
} VizButtonID;

typedef struct { float x, y, w, h; const char* label; } VizButton;

// лет€щий преемник при удалении
typedef struct {
    float  x, y;     // текущие координаты
    float  tx, ty;   // цель Ч куда летит
    int    key;      // ключ узла (дл€ отрисовки числа)
    int    active;   // 1 = сейчас летит, 0 = не активен
} FlyNode;

// состо€ние визуализатора
typedef struct {
    Node* tree;
    Node* selected;
    VizState   state;
    VizButton  buttons[VBTN_COUNT];
    char       input_buf[16];
    int        input_len;
    int        keys[256];
    int        key_count;
    char       message[256];
    int        hovered_btn;
    RotationHighlight highlight;

    int del_target_key;          // ключ удал€емого узла
    int del_succ_key;            // ключ преемника (если есть два ребЄнка)
    FlyNode fly;                 // лет€щий фантом преемника
    int del_has_succ;            // 1 = у удал€емого есть преемник, 0 = нет
    int del_phase_ms;            // таймер текущей фазы удалени€ (мс)
    int blink_count;             // сколько раз уже моргнул


    RotationStep sol_steps[128];
    int          sol_count;
    int          sol_current;
    int          sol_pause_ms;


    Node* undo_stack[VIZ_MAX_UNDO];
    int   undo_top;
} Viz;

extern Viz v;

void viz_init(int win_w, int win_h);
void viz_insert(int key);
void viz_insert_random(void);
void viz_delete_selected(void);
void viz_undo(void);
void viz_tick(int elapsed_ms);
void viz_reset(void);
void viz_select_node(float mx, float my);
int  viz_button_hit(VizButtonID id, float mx, float my);
void viz_draw_tree(int win_w, int win_h);
void viz_draw_ui(int win_w, int win_h);
void viz_click(float mx, float my);
void viz_key(unsigned char key);
#endif