#pragma once
#ifndef RB_VIZ_H
#define RB_VIZ_H

#include "rbtree.h"
#include "render.h"

#define RB_VIZ_MAX_UNDO 64

typedef enum {
    RB_VIZ_IDLE,
    RB_VIZ_ANIMATING,   /* после вставки: дерево само балансируется, анимируем движение */
    RB_VIZ_SOL_PAUSE,   /* пауза перед шагом solution */
    RB_VIZ_SOL_ANIM     /* ждём завершения анимации шага */
} RBVizState;

typedef enum {
    RVBTN_INSERT = 0, RVBTN_RANDOM, RVBTN_DELETE, RVBTN_UNDO, RVBTN_RESET,
    RVBTN_COUNT
} RBVizButtonID;

typedef struct { float x, y, w, h; const char* label; } RBVizButton;

typedef struct {
    RBNode* tree;
    RBNode* selected;
    RBVizState state;
    RBVizButton buttons[RVBTN_COUNT];
    char input_buf[16];
    int  input_len;
    int  keys[256];
    int  key_count;
    char message[256];
    int  hovered_btn;

    /* solution */
    RBStep sol_steps[128];
    int    sol_count;
    int    sol_current;
    int    sol_pause_ms;

    /* undo */
    RBNode* undo_stack[RB_VIZ_MAX_UNDO];
    int     undo_top;
} RBViz;

extern RBViz rv;

void rb_viz_init(int win_w, int win_h);
void rb_viz_insert(int key);
void rb_viz_insert_random(void);
void rb_viz_undo(void);
void rb_viz_reset(void);
void rb_viz_delete_selected(void);
void rb_viz_tick(int elapsed_ms);
void rb_viz_select_node(float mx, float my);
int  rb_viz_button_hit(RBVizButtonID id, float mx, float my);
void rb_viz_draw_tree(int win_w, int win_h);
void rb_viz_draw_ui(int win_w, int win_h);
void rb_viz_key(unsigned char key);
#endif