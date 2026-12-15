#include <GL/glut.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "avl.h"
#include "render.h"
#include "game.h"
#include "viz.h"
#include "rb_viz.h"
#include "splay_viz.h"
#include "menu.h"
#include "splay.h"
#include <time.h>

#define WIN_W 900
#define WIN_H 600
#define ZOOM_MIN 0.2f
#define ZOOM_MAX 4.0f

static int last_time = 0;
//глобальное состояние камеры
static float cam_x = 0.0f;
static float cam_y = 0.0f;
static float cam_zoom = 1.0f;
static int panning = 0;
static int pan_last_x = 0;
static int pan_last_y = 0;

#define IS_TRAINER_SCREEN() (g_screen == APP_TRAINER || g_screen == APP_RB_TRAINER || g_screen == APP_SPLAY_TRAINER)
#define IS_VIZ_SCREEN() (g_screen == APP_VISUALIZER || g_screen == APP_RB_VISUALIZER || g_screen == APP_SPLAY_VISUALIZER)

//пересчёт координат кликов при сдвигах
static void screen_to_world(int sx, int sy, float* wx, float* wy) {
    float fy = (float)(WIN_H - sy);
    *wx = (sx - WIN_W * 0.5f) / cam_zoom - cam_x + WIN_W * 0.5f;
    *wy = (fy - WIN_H * 0.5f) / cam_zoom - cam_y + WIN_H * 0.5f;
}
static void push_camera(void) {
    glPushMatrix();
    glTranslatef(WIN_W * 0.5f + cam_x * cam_zoom, WIN_H * 0.5f + cam_y * cam_zoom, 0.0f);
    glScalef(cam_zoom, cam_zoom, 1.0f);
    glTranslatef(-WIN_W * 0.5f, -WIN_H * 0.5f, 0.0f);
}
static void pop_camera(void) { glPopMatrix(); }
static void reset_camera(void) { cam_x = 0; cam_y = 0; cam_zoom = 1.0f; }

// =============================================
// Таймер для всех анимаций
// =============================================
void timer_cb(int val) {
    int now = glutGet(GLUT_ELAPSED_TIME);             //текущее время в мс
    int elapsed = now - last_time; last_time = now;   //сколько прошло с прошлого кадра
    if (elapsed > 100) elapsed = 100;

    if (IS_TRAINER_SCREEN()) {
        if (g.state == STATE_SOLUTION_PAUSE || g.state == STATE_SOLUTION_ANIM) {
            // обновляем координаты и анимируем активное дерево
            if (g_tree_type == TREE_RB) {
                rb_assign_coords(g.rb_tree, 0, &(int){0});
                rb_animate_step(g.rb_tree);
            }
            else if (g_tree_type == TREE_SPLAY) {
                int cnt = 0; splay_assign_coords(g.splay_tree, 0, &cnt);
                splay_animate_step(g.splay_tree);
            }
            else {
                int cnt = 0; assign_coords(g.player_tree, 0, &cnt);
                animate_step(g.player_tree);
            }
            game_solution_tick(elapsed);
        }
        if (g.state == STATE_ANIMATING) {
            if (g_tree_type == TREE_RB) {
                rb_assign_coords(g.rb_tree, 0, &(int){0});
                rb_animate_step(g.rb_tree);
                if (!rb_is_animating(g.rb_tree)) g.state = STATE_BALANCING;
            }
            else if (g_tree_type == TREE_SPLAY) {
                int cnt = 0; splay_assign_coords(g.splay_tree, 0, &cnt);
                splay_animate_step(g.splay_tree);
                if (!splay_is_animating(g.splay_tree)) g.state = STATE_BALANCING;
            }
            else {
                // AVL
                int cnt = 0; assign_coords(g.player_tree, 0, &cnt);
                animate_step(g.player_tree);
                if (!is_animating(g.player_tree)) g.state = STATE_BALANCING;
            }
        }
    }

    if (IS_VIZ_SCREEN()) {
        if (g_screen == APP_RB_VISUALIZER)
            rb_viz_tick(elapsed);
        else if (g_screen == APP_SPLAY_VISUALIZER)
            splay_viz_tick(elapsed);
        else if (v.state != VIZ_IDLE)
            viz_tick(elapsed);
    }

    glutPostRedisplay();
    glutTimerFunc(16, timer_cb, 0); (void)val;
}

// =============================================
// Определители состояний
// смотрят, можно ли сделать то ли иное действие
// или нужна ли та или иная кнопка
// =============================================
static int insert_ok(void) { return g.state == STATE_IDLE || g.state == STATE_WIN; }
static int rotate_ok(void) {
    if (g.state != STATE_BALANCING && g.state != STATE_FAIL) return 0;
    if (g_tree_type == TREE_SPLAY) return g.splay_selected != NULL;
    if (g_tree_type == TREE_RB)    return g.rb_selected != NULL;
    return g.selected != NULL;
}
static int solution_ok(void) {
    if (g.state != STATE_BALANCING && g.state != STATE_FAIL) return 0;
    if (g_tree_type == TREE_SPLAY) return g.splay_tree != NULL;
    if (g_tree_type == TREE_RB)    return g.rb_tree != NULL;
    return g.player_tree != NULL;
}
static int hint_ok(void) { return g.state == STATE_BALANCING || g.state == STATE_FAIL; }
static int undo_ok(void) { return g.state == STATE_BALANCING && g.undo_top > 0; }
static int check_ok(void) { return solution_ok(); }
static int blocked(void) {
    return g.state == STATE_ANIMATING ||
        g.state == STATE_SOLUTION_PAUSE ||
        g.state == STATE_SOLUTION_ANIM ||
        g.state == STATE_GAME_OVER;
}

// =============================================
// Отрисовка экрана проигрыша
// =============================================
static void draw_game_over(void) {
    char buf[128];
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0, 0, 0, 0.75f);
    glBegin(GL_QUADS);
    glVertex2f(0, 0); glVertex2f(WIN_W, 0); glVertex2f(WIN_W, WIN_H); glVertex2f(0, WIN_H);
    glEnd();
    glDisable(GL_BLEND);
    glColor3f(0.16f, 0.10f, 0.10f);
    glBegin(GL_QUADS);
    glVertex2f(270, 190); glVertex2f(630, 190); glVertex2f(630, 430); glVertex2f(270, 430);
    glEnd();
    glColor3f(0.80f, 0.20f, 0.20f); glLineWidth(2.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(270, 190); glVertex2f(630, 190); glVertex2f(630, 430); glVertex2f(270, 430);
    glEnd();
    glColor3f(1.0f, 0.30f, 0.30f);
    {
        float tw = (float)strlen("G A M E  O V E R") * 8.0f;
        draw_text(450 - tw * 0.5f, 375, "G A M E  O V E R");
    }
    glColor3f(0.90f, 0.90f, 0.50f);
    sprintf(buf, "Final score: %d", g.score);      draw_text(340, 330, buf);
    sprintf(buf, "Nodes inserted: %d", g.key_count);  draw_text(325, 305, buf);
    draw_button(295, 235, 145, 38, "Play Again", 1, 0);
    draw_button(460, 235, 145, 38, "Main Menu", 1, 0);
}

// =============================================
// Отрисовка тренажёра
// =============================================
static void draw_trainer(void) {
    int i, active, hovered;
    char buf[128]; float prev_t;

    glClearColor(0.14f, 0.14f, 0.17f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_LINE_SMOOTH); glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);

    // отрисовывка нужного дерево в мировых координатах (с учётом камеры)
    push_camera();
    if (g_tree_type == TREE_RB) {
        rb_assign_coords(g.rb_tree, 0, &(int){0});
        render_rb_tree(g.rb_tree, g.rb_selected, g.hint_active);
    }
    else if (g_tree_type == TREE_SPLAY) {
        int cnt = 0; splay_assign_coords(g.splay_tree, 0, &cnt);
        render_splay_tree(g.splay_tree, g.splay_selected, g.hint_active, g.splay_target_key);
    }
    else {
        int cnt = 0; assign_coords(g.player_tree, 0, &cnt);
        render_tree_hint(g.player_tree, g.selected, &g.highlight, g.hint_active);
    }
    pop_camera();

    // кнопки
    for (i = 0; i < BTN_COUNT; i++) {
        if (g.challenge_mode && (i == BTN_INSERT || i == BTN_RANDOM || i == BTN_RESET)) continue;
        if (i == BTN_RECOLOR && g_tree_type != TREE_RB) continue;

        active = 1; hovered = (g.hovered_btn == i);
        if (blocked()) { active = (i == BTN_RESET) ? 1 : 0; } //(blocked() значит, что идёт анимация
        else {
            switch (i) {
            case BTN_INSERT: case BTN_RANDOM: active = insert_ok(); break;
            case BTN_ROT_LEFT: case BTN_ROT_RIGHT: active = rotate_ok(); break;
            case BTN_CHECK:  active = check_ok(); break;
            case BTN_HINT:   active = hint_ok();
                if (g.hint_active && active) hovered = 1; break;
            case BTN_UNDO:   active = undo_ok(); break;
            case BTN_ANSWER: active = solution_ok(); break;
            case BTN_RESET:  active = 1; break;
            case BTN_RECOLOR: active = rotate_ok(); break;
            }
        }
        draw_button(g.buttons[i].x, g.buttons[i].y,
            g.buttons[i].w, g.buttons[i].h,
            g.buttons[i].label, active, hovered);
    }

    //кнопка меню
    draw_button((float)WIN_W - 90, 500, 80, 34, "< Menu", !blocked(), 0);

    //кнопка next только в челендже после победы
    if (g.challenge_mode && g.state == STATE_WIN)
        draw_button(WIN_W - 200, 10, 100, 34, "Next", 1, 0);

    // крутящиеся кружки (превью поворота)
    if ((g.selected || g.splay_selected || g.rb_selected) &&
        (g.hovered_btn == BTN_ROT_LEFT || g.hovered_btn == BTN_ROT_RIGHT)) {
        float bx = g.buttons[g.hovered_btn].x;
        float btop = g.buttons[g.hovered_btn].y + g.buttons[g.hovered_btn].h + 6.0f;
        prev_t = fmodf((float)glutGet(GLUT_ELAPSED_TIME) / 1000.0f, 2.0f) / 2.0f;
        draw_rotation_preview(bx, btop, g.hovered_btn == BTN_ROT_LEFT ? -1 : 1, prev_t);
    }

    // легенда поворота — только для AVL
    if (g_tree_type != TREE_SPLAY && g_tree_type != TREE_RB &&
        (g.highlight.pivot || g.highlight.new_root || g.highlight.child))
        draw_legend(WIN_W - 178.0f, 120.0f);

    // подсказки в hint-режиме — разные для каждого типа дерева
    if (g.hint_active) {
        if (g_tree_type == TREE_SPLAY) {
            glColor3f(0.22f, 0.82f, 0.38f); draw_text(WIN_W - 270, 120, "* green = splay target");
            glColor3f(0.95f, 0.65f, 0.15f); draw_text(WIN_W - 270, 105, "* orange = selected");
        }
        else if (g_tree_type == TREE_RB) {
            glColor3f(0.75f, 0.15f, 0.15f); draw_text(WIN_W - 270, 120, "* red = RED node");
            glColor3f(0.95f, 0.55f, 0.05f); draw_text(WIN_W - 270, 105, "* orange = violation");
        }
        else {
            // AVL: цвет по баланс-фактору + высота
            glColor3f(0.22f, 0.72f, 0.38f); draw_text(WIN_W - 270, 120, "* green = balanced");
            glColor3f(0.85f, 0.25f, 0.25f); draw_text(WIN_W - 270, 105, "* red = unbalanced");
            glColor3f(0.95f, 0.95f, 0.60f); draw_text(WIN_W - 270, 90, "* h# = node height");
        }
    }

    //поле ввода для тренажёра
    if (!g.challenge_mode) {
        glColor3f(0.22f, 0.22f, 0.26f);
        glBegin(GL_QUADS);
        glVertex2f(10, 54); glVertex2f(200, 54); glVertex2f(200, 78); glVertex2f(10, 78);
        glEnd();
        glColor3f(0.5f, 0.5f, 0.55f); glLineWidth(1.0f);
        glBegin(GL_LINE_LOOP);
        glVertex2f(10, 54); glVertex2f(200, 54); glVertex2f(200, 78); glVertex2f(10, 78);
        glEnd();
        glColor3f(1.0f, 1.0f, 1.0f);
        sprintf(buf, "Input: %s_", g.input_buf); draw_text(16, 62, buf);
    }

    glColor3f(0.38f, 0.38f, 0.45f);
    draw_text(WIN_W - 290, WIN_H - 30, "RMB drag: pan | Scroll: zoom | Space: reset view");

    // цвет сообщения зависит от состояния игры
    if (g.state == STATE_WIN) glColor3f(0.3f, 1.0f, 0.4f);
    else if (g.state == STATE_FAIL) glColor3f(1.0f, 0.5f, 0.3f);
    else if (g.state == STATE_SOLUTION_PAUSE || g.state == STATE_SOLUTION_ANIM)
        glColor3f(0.4f, 0.85f, 1.0f);
    else glColor3f(0.88f, 0.88f, 0.7f);
    draw_text(10, WIN_H - 16, g.message);

    glColor3f(0.45f, 0.45f, 0.55f);
    sprintf(buf, "x%.2f", cam_zoom); draw_text(WIN_W - 52, WIN_H - 16, buf);

    draw_hud(g.lives, g.score, g.moves);

    if (g.state == STATE_GAME_OVER) draw_game_over();
}

// =============================================
// Дисплей
// рисует интерфейс для визуализаторов и 
// тренажёра
// =============================================
void display(void) {
    if (g_screen == APP_MENU) { menu_draw(WIN_W, WIN_H);        glutSwapBuffers(); return; }
    if (g_screen == APP_MODE_SELECT) { mode_select_draw(WIN_W, WIN_H); glutSwapBuffers(); return; }
    if (g_screen == APP_TREE_SELECT) { tree_select_draw(WIN_W, WIN_H); glutSwapBuffers(); return; }

    if (IS_VIZ_SCREEN()) {
        glClearColor(0.14f, 0.14f, 0.17f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        glEnable(GL_LINE_SMOOTH); glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);

        if (g_screen == APP_RB_VISUALIZER) {
            push_camera();
            rb_viz_draw_tree(WIN_W, WIN_H);
            pop_camera();
            rb_viz_draw_ui(WIN_W, WIN_H);
        }
        else if (g_screen == APP_SPLAY_VISUALIZER) {
            push_camera();
            splay_viz_draw_tree(WIN_W, WIN_H);
            pop_camera();
            splay_viz_draw_ui(WIN_W, WIN_H);
        }
        else {
            if (v.state == VIZ_SOL_ANIM || v.state == VIZ_ANIMATING || v.state == VIZ_DEL_DONE)
                animate_step(v.tree);
            { int cnt = 0; assign_coords(v.tree, 0, &cnt); }
            push_camera();
            viz_draw_tree(WIN_W, WIN_H);
            pop_camera();
            viz_draw_ui(WIN_W, WIN_H);
        }
        glutSwapBuffers();
        return;
    }

    if (IS_TRAINER_SCREEN()) {
        draw_trainer();
        glutSwapBuffers();
        return;
    }
}

void reshape(int w, int h) { setup_projection(w, h); }

//чтобы обрабатывать двойные клики
static int last_click_time = 0, last_click_x = 0, last_click_y = 0;

// =============================================
// Обработка действий мышью
// =============================================
void mouse_click(int btn, int state, int x, int y) {
    float wx, wy;                                    //получаем от glut левый верхний угол
    float mx = (float)x, my = (float)(WIN_H - y);    //переделываем в левый нижний для opengl

    if (btn == GLUT_RIGHT_BUTTON) {
        if (state == GLUT_DOWN) { panning = 1; pan_last_x = x; pan_last_y = y; }
        else panning = 0;
        return;
    }

    if (btn == 3 || btn == 4) {
        if (IS_TRAINER_SCREEN() || IS_VIZ_SCREEN()) {
            float factor = (btn == 3) ? 1.12f : (1.0f / 1.12f);
            float wx0, wy0; screen_to_world(x, y, &wx0, &wy0);
            cam_zoom *= factor;
            if (cam_zoom < ZOOM_MIN) cam_zoom = ZOOM_MIN;
            if (cam_zoom > ZOOM_MAX) cam_zoom = ZOOM_MAX;
            {
                float wx1, wy1; screen_to_world(x, y, &wx1, &wy1);
                cam_x += (wx1 - wx0); cam_y += (wy1 - wy0);
            }
        }
        return;
    }
    if (btn != GLUT_LEFT_BUTTON) return;

    //двойной клик
    if (state == GLUT_DOWN) {
        int now = glutGet(GLUT_ELAPSED_TIME);
        if (now - last_click_time < 350 &&
            abs(x - last_click_x) < 8 && abs(y - last_click_y) < 8) {
            reset_camera(); last_click_time = 0; return;
        }
        last_click_time = now; last_click_x = x; last_click_y = y;
    }
    if (state != GLUT_DOWN) return;

    if (g_screen == APP_MENU) { menu_click(mx, my, WIN_W, WIN_H); reset_camera(); return; }
    if (g_screen == APP_MODE_SELECT) { mode_select_click(mx, my, WIN_W, WIN_H); return; }
    if (g_screen == APP_TREE_SELECT) { tree_select_click(mx, my, WIN_W, WIN_H); return; }

    //визуализаторы
    if (g_screen == APP_RB_VISUALIZER) {
        if (rv.state != RB_VIZ_IDLE) return;
        // кнопка "< Menu"
        if (mx >= WIN_W - 90 && mx <= WIN_W - 10 && my >= 500 && my <= 534) {
            g_screen = APP_MODE_SELECT; return;
        }
        screen_to_world(x, y, &wx, &wy);
        if (rb_viz_button_hit(RVBTN_INSERT, mx, my) && rv.input_len > 0)
        {
            rb_viz_insert(atoi(rv.input_buf)); rv.input_len = 0; rv.input_buf[0] = '\0';
        }
        else if (rb_viz_button_hit(RVBTN_RANDOM, mx, my)) rb_viz_insert_random();
        else if (rb_viz_button_hit(RVBTN_DELETE, mx, my)) rb_viz_delete_selected();
        else if (rb_viz_button_hit(RVBTN_UNDO, mx, my)) rb_viz_undo();
        else if (rb_viz_button_hit(RVBTN_RESET, mx, my)) rb_viz_reset();
        else rb_viz_select_node(wx, wy);
        return;
    }
    if (g_screen == APP_SPLAY_VISUALIZER) {
        if (sv.state != SV_IDLE) return;
        if (mx >= WIN_W - 90 && mx <= WIN_W - 10 && my >= 500 && my <= 534) {
            g_screen = APP_MODE_SELECT; return;
        }
        screen_to_world(x, y, &wx, &wy);
        if (splay_viz_button_hit(SVBTN_INSERT, mx, my) && sv.input_len > 0)
        {
            splay_viz_insert(atoi(sv.input_buf)); sv.input_len = 0; sv.input_buf[0] = '\0';
        }
        else if (splay_viz_button_hit(SVBTN_RANDOM, mx, my)) splay_viz_insert_random();
        else if (splay_viz_button_hit(SVBTN_DELETE, mx, my)) splay_viz_delete_selected();
        else if (splay_viz_button_hit(SVBTN_UNDO, mx, my)) splay_viz_undo();
        else if (splay_viz_button_hit(SVBTN_RESET, mx, my)) splay_viz_reset();
        else splay_viz_select_node(wx, wy);
        return;
    }
    if (IS_VIZ_SCREEN()) {
        if (v.state != VIZ_IDLE) return;
        // кнопка "< Menu"
        if (mx >= WIN_W - 90 && mx <= WIN_W - 10 && my >= 500 && my <= 534) {
            g_screen = APP_MODE_SELECT; return;
        }
        screen_to_world(x, y, &wx, &wy);
        if (viz_button_hit(VBTN_INSERT, mx, my) && v.input_len > 0)
        {
            viz_insert(atoi(v.input_buf)); v.input_len = 0; v.input_buf[0] = '\0';
        }
        else if (viz_button_hit(VBTN_RANDOM, mx, my)) viz_insert_random();
        else if (viz_button_hit(VBTN_DELETE, mx, my)) viz_delete_selected();
        else if (viz_button_hit(VBTN_UNDO, mx, my)) viz_undo();
        else if (viz_button_hit(VBTN_RESET, mx, my)) viz_reset();
        else viz_select_node(wx, wy);
        return;
    }

    //тренажёр
    if (IS_TRAINER_SCREEN()) {
        if (mx >= WIN_W - 90 && mx <= WIN_W - 10 && my >= 500 && my <= 534 && !blocked()) {
            g_screen = APP_MODE_SELECT; return;
        }
        if (g.state == STATE_GAME_OVER) {
            if (mx >= 295 && mx <= 440 && my >= 235 && my <= 273) game_play_again();
            if (mx >= 460 && mx <= 605 && my >= 235 && my <= 273) g_screen = APP_MODE_SELECT;
            return;
        }
        //кнопка next
        if (g.challenge_mode && g.state == STATE_WIN) {
            if (mx >= WIN_W - 200 && mx <= WIN_W - 100 && my >= 10 && my <= 44) {
                game_next_challenge(); return;
            }
        }
        if (blocked()) return;

        if (!g.challenge_mode && button_hit(BTN_INSERT, mx, my) && g.input_len > 0)
        {
            game_insert(atoi(g.input_buf)); g.input_len = 0; g.input_buf[0] = '\0';
        }
        else if (!g.challenge_mode && button_hit(BTN_RANDOM, mx, my)) game_insert_random();
        else if (button_hit(BTN_ROT_LEFT, mx, my)) game_rotate_left_selected();
        else if (button_hit(BTN_ROT_RIGHT, mx, my)) game_rotate_right_selected();
        else if (button_hit(BTN_RECOLOR, mx, my)) game_recolor_selected();
        else if (button_hit(BTN_CHECK, mx, my)) game_check();
        else if (button_hit(BTN_HINT, mx, my)) game_toggle_hint();
        else if (button_hit(BTN_UNDO, mx, my)) game_undo();
        else if (button_hit(BTN_ANSWER, mx, my)) game_start_solution();
        else if (!g.challenge_mode && button_hit(BTN_RESET, mx, my)) game_reset();
        else {
            screen_to_world(x, y, &wx, &wy);
            game_select_node(wx, wy);
        }
        return;
    }
}

void mouse_move_passive(int x, int y) {
    if (!IS_TRAINER_SCREEN()) return;
    {
        int prev = g.hovered_btn;
        float mx = (float)x, my = (float)(WIN_H - y);
        if (button_hit(BTN_ROT_LEFT, mx, my)) g.hovered_btn = BTN_ROT_LEFT;
        else if (button_hit(BTN_ROT_RIGHT, mx, my)) g.hovered_btn = BTN_ROT_RIGHT;
        else g.hovered_btn = -1;
        if (g.hovered_btn != prev) game_update_highlight();
    }
}

void mouse_drag(int x, int y) {
    if (panning && (IS_TRAINER_SCREEN() || IS_VIZ_SCREEN())) {
        cam_x += (x - pan_last_x) / cam_zoom;
        cam_y -= (y - pan_last_y) / cam_zoom;
        pan_last_x = x; pan_last_y = y;
    }
}

// =============================================
// Клавиатура
// =============================================
void keyboard(unsigned char key, int x, int y) {
    (void)x; (void)y;

    if (g_screen == APP_RB_VISUALIZER) { rb_viz_key(key); return; }
    if (g_screen == APP_SPLAY_VISUALIZER) { splay_viz_key(key); return; }
    if (IS_VIZ_SCREEN()) { viz_key(key); return; }

    if (!IS_TRAINER_SCREEN()) return;
    if (blocked() && g.state != STATE_GAME_OVER) return;

    if (!g.challenge_mode) {
        if (key >= '0' && key <= '9') {
            if (g.input_len < 5) { g.input_buf[g.input_len++] = key; g.input_buf[g.input_len] = '\0'; }
            return;
        }
        // Backspace удаляет последний символ
        if (key == 8 && g.input_len > 0) { g.input_buf[--g.input_len] = '\0'; return; }
        // Enter вставляет число в дерево
        if (key == 13 && g.input_len > 0) {
            game_insert(atoi(g.input_buf)); g.input_len = 0; g.input_buf[0] = '\0'; return;
        }
    }

    //горячие клавиши
    else if (key == ' ')               reset_camera();
    else if (key == 'z' || key == 'Z') game_undo();
    else if (key == 'h' || key == 'H') game_toggle_hint();
}

// =============================================
// Main
// =============================================
int main(int argc, char** argv) {
    glutInit(&argc, argv);
    int test_sizes[] = { 10000, 50000, 100000, 150000 };
    int num_tests = 4;
    int runs_per_test = 3;
    for (int t = 0; t < num_tests; t++) {
        int N = test_sizes[t];
        double total_insert_time = 0.0;
        double total_search_time = 0.0;
        double total_delete_time = 0.0;
        for (int r = 0; r < runs_per_test; r++) {
            int* keys = (int*)malloc(N * sizeof(int));
            for (int i = 0; i < N; i++) keys[i] = i;
            for (int i = N - 1; i > 0; i--) {
                int j = rand() % (i + 1);
                int temp = keys[i]; keys[i] = keys[j]; keys[j] = temp;
            }
            RBNode* bench_root = NULL;
            volatile RBNode* dummy = NULL;
            clock_t start, end;
            start = clock();
            for (int i = 0; i < N; i++) bench_root = rb_insert(bench_root, keys[i]);
            end = clock();
            total_insert_time += (double)(end - start) / CLOCKS_PER_SEC;
            start = clock();
            for (int i = 0; i < N; i++) dummy = rb_find_node(bench_root, keys[i]);
            end = clock();
            total_search_time += (double)(end - start) / CLOCKS_PER_SEC;
            start = clock();
            for (int i = 0; i < N; i++) bench_root = rb_delete(bench_root, keys[i]);
            end = clock();
            total_delete_time += (double)(end - start) / CLOCKS_PER_SEC;
            rb_free_tree(bench_root);
            free(keys);
        }
        printf("N=%d | Insert: %.5f | Search: %.5f | Delete: %.5f\n", N, total_insert_time / runs_per_test, total_search_time / runs_per_test, total_delete_time / runs_per_test);
    }
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(WIN_W, WIN_H);
    glutCreateWindow("Tree Learn");
    setup_projection(WIN_W, WIN_H);
    last_time = glutGet(GLUT_ELAPSED_TIME);
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutMouseFunc(mouse_click);
    glutPassiveMotionFunc(mouse_move_passive);
    glutMotionFunc(mouse_drag);
    glutKeyboardFunc(keyboard);
    glutTimerFunc(16, timer_cb, 0);

    splay_run_startup_benchmark();

    glutMainLoop();
    return 0;
}
