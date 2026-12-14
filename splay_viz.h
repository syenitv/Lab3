#pragma once
#ifndef SPLAY_VIZ_H
#define SPLAY_VIZ_H

#include "splay.h"
#include "render.h"

#define SPLAY_VIZ_MAX_UNDO 64
#define SPLAY_VIZ_MAX_STEPS 256

typedef enum {
    SV_IDLE,
    SV_SOL_PAUSE,
    SV_SOL_ANIM
} SplayVizState;

typedef enum {
    SVBTN_INSERT = 0, SVBTN_RANDOM, SVBTN_DELETE,
    SVBTN_UNDO, SVBTN_RESET,
    SVBTN_COUNT
} SplayVizButtonID;

typedef struct { float x, y, w, h; const char* label; } SplayVizButton;

typedef struct {
    SplayNode* tree;
    SplayNode* selected;
    SplayVizState   state;
    SplayVizButton  buttons[SVBTN_COUNT];
    char            input_buf[16];
    int             input_len;
    int             keys[256];
    int             key_count;
    char            message[256];
    int             hovered_btn;

    /* целевой ключ текущей splay-операции */
    int             splay_target;

    /* шаги решения */
    SplayStep sol_steps[256];
    int             sol_count;
    int             sol_current;
    int             sol_pause_ms;

    SplayNode* undo_stack[SPLAY_VIZ_MAX_UNDO];
    int             undo_top;
} SplayViz;

extern SplayViz sv;

void splay_viz_init(int win_w, int win_h);
void splay_viz_insert(int key);
void splay_viz_insert_random(void);
void splay_viz_delete_selected(void);
void splay_viz_undo(void);
void splay_viz_reset(void);
void splay_viz_tick(int elapsed_ms);
void splay_viz_select_node(float mx, float my);
int  splay_viz_button_hit(SplayVizButtonID id, float mx, float my);
void splay_viz_draw_tree(int win_w, int win_h);
void splay_viz_draw_ui(int win_w, int win_h);
void splay_viz_key(unsigned char key);

#endif