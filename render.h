#ifndef RENDER_H
#define RENDER_H
#include "avl.h"
#include "rbtree.h"
#include "splay.h"

// подсветка узлов при повороте: pivot (вращаемый), new_root (новый корень), child (переносимый ребЄнок)
typedef struct { Node* pivot; Node* new_root; Node* child; } RotationHighlight;

void setup_projection(int w, int h);

// AVL/BST координаты и анимаци€
void assign_coords(Node* root, int depth, int* counter);
void animate_step(Node* root);
int  is_animating(Node* root);

// AVL/BST рендер
void render_tree(Node* root, Node* sel, RotationHighlight* hl);
void render_tree_hint(Node* root, Node* sel, RotationHighlight* hl, int hint_mode);

// RB рендер (координаты/анимаци€ определены в rbtree.c)
void render_rb_tree(RBNode* root, RBNode* sel, int hint_mode);

// Splay рендер Ч отдельна€ функци€, т.к. SplayNode не имеет пол€ height
// target_key Ч ключ узла, который нужно подн€ть (подсвечиваетс€ в hint-режиме)
void render_splay_tree(SplayNode* root, SplayNode* sel, int hint_mode, int target_key);

// UI-элементы
void draw_button(float x, float y, float w, float h, const char* label, int active, int hovered);
void draw_text(float x, float y, const char* s);
void draw_hud(int lives, int score, int moves);
void draw_legend(float x, float y);
void draw_rotation_preview(float x, float y, int dir, float t);

#endif