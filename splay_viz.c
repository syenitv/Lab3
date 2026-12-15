#include "splay_viz.h"
#include "render.h"
#include "menu.h"
#include <GL/glut.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define SOL_PAUSE_MS  200
#define SOL_AFTER_MS  100
#define NODE_R_SV     22.0f
#define MAX_SPLAY_ROUNDS  100   // аварийный ограничитель

SplayViz sv;

// --- Переменные визуального таймера ---
int g_timer_start = 0;
int g_timer_active = 0;
double g_timer_result = 0.0;

/* -- Undo ------------------------------------------------ */

static void undo_clear(void) {
    int i;
    for (i = 0; i <= sv.undo_top; i++) {
        splay_free_tree(sv.undo_stack[i]);
        sv.undo_stack[i] = NULL;
    }
    sv.undo_top = 0;
}

static void undo_push(void) {
    if (sv.undo_top >= SPLAY_VIZ_MAX_UNDO) {
        splay_free_tree(sv.undo_stack[0]);
        memmove(sv.undo_stack, sv.undo_stack + 1,
            (SPLAY_VIZ_MAX_UNDO - 1) * sizeof(SplayNode*));
        sv.undo_top--;
    }
    sv.undo_stack[sv.undo_top++] = splay_copy_tree(sv.tree);
}

/* -- Координаты ------------------------------------------ */

static void splay_teleport_all(SplayNode* r) {
    if (!r) return;
    r->x = r->target_x; r->y = r->target_y;
    splay_teleport_all(r->left); splay_teleport_all(r->right);
}

static void assign_and_teleport(void) {
    int cnt = 0;
    splay_assign_coords(sv.tree, 0, &cnt);
    splay_teleport_all(sv.tree);
}

/* -- Применение одного шага к дереву -------------------- */

static void apply_splay_step(SplayStep* s) {
    SplayNode* n = splay_find_node(sv.tree, s->node_key);
    if (!n) return;

    if (s->direction > 0) {
        /* правый поворот */
        sv.tree = splay_rotate_right(sv.tree, n);
    }
    else {
        /* левый поворот */
        sv.tree = splay_rotate_left(sv.tree, n);
    }

    /* пересчитываем target — splay_animate_step подтянет x/y плавно */
    int cnt = 0; splay_assign_coords(sv.tree, 0, &cnt);
}

/* -- Запуск solution для splay_target ------------------- */

static int splay_round = 0;   // счётчик раундов догрузки (для защиты от зацикливания)

static void start_splay_solution(void) {
    if (!sv.tree || sv.splay_target < 0) {
        sv.state = SV_IDLE;
        return;
    }
    if (!splay_find_node(sv.tree, sv.splay_target)) {
        sv.state = SV_IDLE;
        strcpy(sv.message, "Node not found in tree.");
        return;
    }
    if (sv.tree->key == sv.splay_target) {
        sv.state = SV_IDLE;
        sprintf(sv.message, "%d is already at root.", sv.splay_target);
        return;
    }
    splay_round = 0;
    
    // --- ЗАМЕР ВРЕМЕНИ РАБОТЫ АЛГОРИТМА ---
    int start_time = glutGet(GLUT_ELAPSED_TIME);

    compute_splay_steps(sv.tree, sv.splay_target, sv.sol_steps, &sv.sol_count);

    int end_time = glutGet(GLUT_ELAPSED_TIME);
    printf("Время вычисления шагов: %d ms, Количество шагов: %d\n",
        end_time - start_time, sv.sol_count);


    // --- ЗАПУСК ТАЙМЕРА ---
    g_timer_start = glutGet(GLUT_ELAPSED_TIME);
    g_timer_active = 1;
    g_timer_result = 0.0;


    sv.sol_count = 0;
    compute_splay_steps(sv.tree, sv.splay_target, sv.sol_steps, &sv.sol_count);
    if (sv.sol_count == 0) { sv.state = SV_IDLE; return; }
    sv.sol_current = 0;
    sv.sol_pause_ms = 0;
    sprintf(sv.message, "[Step 1/%d] %s",
        sv.sol_count, sv.sol_steps[0].label);
    sv.state = SV_SOL_PAUSE;
}

/* -- Публичный API --------------------------------------- */


/* ------------------------------------------------------------
   Фиксированное демо-дерево
   ------------------------------------------------------------ */
static const int DEMO_KEYS[] = {
    50, 30, 70, 20, 40, 60, 80,
    10, 25, 35, 45, 55, 65, 75, 90 , 100, 105, 110, 115, 120, 130, 140, 150, 160, 170, 180, 190, 200, 210,	220,	230,	240,	250,	260,	270,	280,	290,	300,	310,	320,	330,	340,	350,	360,	370,	380,	390,	400,	410,	420,	430,	440,	450,	460,	470,	480,	490,	500,	510,	520,	940,	950,	960,	970,	980,	990,	1000,	1010,	1020,	1030,	1040,	1050

};
#define DEMO_KEY_COUNT ((int)(sizeof(DEMO_KEYS) / sizeof(DEMO_KEYS[0])))

/* Ключ, который будем поднимать в корень. Выбирайте «глубокий» узел —
   чтобы splay был длинным и наглядным. */
static const int DEMO_TARGET = 10;

/* Строит фиксированное BST (без splay) и запускает автоматическую
   балансировку — точно такую же, как при нажатии «Solution» в тренажёре. */
void splay_viz_load_fixed(void) {
    int i, cnt;

    /* 1. Полный сброс состояния визуализатора */
    undo_clear();
    splay_free_tree(sv.tree);
    sv.tree = NULL;
    sv.selected = NULL;
    sv.key_count = 0;
    sv.input_len = 0;
    sv.input_buf[0] = '\0';
    sv.sol_count = sv.sol_current = sv.sol_pause_ms = 0;

    /* 2. Построение вырожденного/заданного BST */
    for (i = 0; i < DEMO_KEY_COUNT; i++) {
        sv.tree = splay_insert_raw(sv.tree, DEMO_KEYS[i]);
        sv.keys[sv.key_count++] = DEMO_KEYS[i];
    }

    /* 3. Координаты + мгновенная установка (чтобы не было «прилёта» из 0,0) */
    cnt = 0;
    splay_assign_coords(sv.tree, 0, &cnt);
    splay_teleport_all(sv.tree);

    // 4. Запоминаем цель - узел, который будем поднимать (но не запускаем)
    sv.splay_target = DEMO_TARGET;

    // 5. Ничего не считаем и не запускаем! Просто ждем клика.
    sv.sol_count = 0;
    sv.sol_current = 0;
    sv.sol_pause_ms = 0;
    sv.state = SV_IDLE;

    // Сбрасываем таймер
    g_timer_active = 0;
    g_timer_result = 0.0;

    sprintf(sv.message, "Fixed tree loaded. Click a node to splay it to root.");
}


void splay_viz_init(int win_w, int win_h) {
    float bh = 34.0f, by = 10.0f, bx = 10.0f;
    (void)win_w; (void)win_h;
    undo_clear();
    splay_free_tree(sv.tree);
    sv.tree = sv.selected = NULL;
    sv.state = SV_IDLE;
    sv.key_count = sv.input_len = 0;
    sv.input_buf[0] = '\0';
    sv.hovered_btn = -1;
    sv.sol_count = sv.sol_current = sv.sol_pause_ms = 0;
    sv.splay_target = -1;
    strcpy(sv.message, "Insert a value. Click a node to splay it to root.");

    sv.buttons[SVBTN_INSERT] = (SplayVizButton){ bx, by, 85, bh, "Insert" }; bx += 93;
    sv.buttons[SVBTN_RANDOM] = (SplayVizButton){ bx, by, 85, bh, "Random" }; bx += 93;
    sv.buttons[SVBTN_DELETE] = (SplayVizButton){ bx, by, 75, bh, "Delete" }; bx += 83;
    sv.buttons[SVBTN_UNDO] = (SplayVizButton){ bx, by, 65, bh, "Undo" }; bx += 73;
    sv.buttons[SVBTN_RESET] = (SplayVizButton){ bx, by, 70, bh, "Reset" };
    splay_viz_load_fixed();
}

void splay_viz_insert(int key) {
    int i;
    if (sv.state != SV_IDLE) { strcpy(sv.message, "Wait for animation..."); return; }
    if (key <= 0 || key > 999) { strcpy(sv.message, "Enter 1..999"); return; }
    for (i = 0; i < sv.key_count; i++)
        if (sv.keys[i] == key) { strcpy(sv.message, "Key already exists!"); return; }
    if (sv.key_count >= 200) { strcpy(sv.message, "Tree full"); return; }

    undo_push();
    sv.keys[sv.key_count++] = key;

    assign_and_teleport();
    sv.tree = splay_insert_raw(sv.tree, key);

    { int cnt = 0; splay_assign_coords(sv.tree, 0, &cnt); }
    splay_teleport_all(sv.tree);

    sv.selected = NULL;
    sv.splay_target = key;
    sprintf(sv.message, "Inserted %d. Splaying to root...", key);
    start_splay_solution();
}

void splay_viz_insert_random(void) { splay_viz_insert(rand() % 98 + 1); }

void splay_viz_undo(void) {
    int i, arr[512], n = 0;
    if (sv.state != SV_IDLE) { strcpy(sv.message, "Wait for animation..."); return; }
    if (sv.undo_top == 0) { strcpy(sv.message, "Nothing to undo!");       return; }
    splay_free_tree(sv.tree);
    sv.tree = sv.undo_stack[--sv.undo_top];
    sv.undo_stack[sv.undo_top] = NULL;
    sv.selected = NULL;
    sv.key_count = 0;
    splay_collect_keys(sv.tree, arr, &n);
    for (i = 0; i < n && i < 256; i++) sv.keys[i] = arr[i];
    sv.key_count = n;
    sv.splay_target = -1;
    assign_and_teleport();
    strcpy(sv.message, "Undo!");
}

void splay_viz_reset(void) {
    undo_clear();
    splay_free_tree(sv.tree);
    sv.tree = sv.selected = NULL;
    sv.key_count = sv.input_len = 0;
    sv.input_buf[0] = '\0';
    sv.state = SV_IDLE;
    sv.hovered_btn = -1;
    sv.sol_count = sv.sol_current = sv.sol_pause_ms = 0;
    sv.splay_target = -1;

    g_timer_active = 0;
    g_timer_result = 0.0;

    strcpy(sv.message, "Insert a value. Click a node to splay it to root.");
}

void splay_viz_delete_selected(void) {
    int i, arr[512], n = 0;
    if (sv.state != SV_IDLE) { strcpy(sv.message, "Wait for animation..."); return; }
    if (!sv.selected) { strcpy(sv.message, "Select a node first!");  return; }

    int key = sv.selected->key;
    undo_push();
    sv.tree = splay_delete(sv.tree, key);
    sv.selected = NULL;
    sv.splay_target = -1;

    splay_collect_keys(sv.tree, arr, &n);
    for (i = 0; i < n && i < 256; i++) sv.keys[i] = arr[i];
    sv.key_count = n;

    assign_and_teleport();
    sprintf(sv.message, "Deleted %d.", key);
    sv.state = SV_IDLE;
}

/* -- Tick ------------------------------------------------ */

void splay_viz_tick(int elapsed_ms) {
    if (sv.tree)
        splay_animate_step(sv.tree);

    if (sv.state == SV_SOL_PAUSE) {
        sv.sol_pause_ms += elapsed_ms;
        if (sv.sol_pause_ms >= SOL_PAUSE_MS) {
            apply_splay_step(&sv.sol_steps[sv.sol_current]);
            sv.sol_pause_ms = 0;
            sv.state = SV_SOL_ANIM;
        }
        return;
    }

    if (sv.state == SV_SOL_ANIM) {
        if (!splay_is_animating(sv.tree)) {
            sv.sol_pause_ms += elapsed_ms;
            if (sv.sol_pause_ms >= SOL_AFTER_MS) {
                sv.sol_pause_ms = 0;
                sv.sol_current++;
                if (sv.sol_current >= sv.sol_count) {
                    /* Текущий пакет шагов исчерпан */
                    SplayNode* target = splay_find_node(sv.tree, sv.splay_target);
                    if (target && target != sv.tree) {
                        /* Генерируем следующий раунд шагов, если не зациклились */
                        if (++splay_round > MAX_SPLAY_ROUNDS) {
                            fprintf(stderr, "Splay stuck! Forcing finish.\n");
                            sv.state = SV_IDLE;
                            sv.splay_target = -1;
                            strcpy(sv.message, "Splay error (stuck)");

                            // --- ОСТАНОВКА ТАЙМЕРА ---
                            if (g_timer_active) {
                                g_timer_result = (double)(glutGet(GLUT_ELAPSED_TIME) - g_timer_start);
                                g_timer_active = 0;
                            }

                            return;
                        }
                        int extra_count = 0;
                        compute_splay_steps(sv.tree, sv.splay_target,
                            sv.sol_steps, &extra_count);
                        if (extra_count > 0) {
                            /* Добавляем свежие шаги поверх (перезаписываем массив) */
                            sv.sol_count = extra_count;
                            sv.sol_current = 0;
                            sv.sol_pause_ms = 0;
                            sprintf(sv.message, "[Step 1/%d] %s",
                                sv.sol_count, sv.sol_steps[0].label);
                            sv.state = SV_SOL_PAUSE;
                            return;
                        }
                        /* Если шагов нет, но узел не корень — что-то пошло не так */
                    }
                    /* Узел стал корнем или ошибка — завершаем */
                    splay_round = 0;
                    sv.state = SV_IDLE;
                    if (sv.tree)
                        sprintf(sv.message, "Done! %d is now at root.", sv.tree->key);
                    else
                        strcpy(sv.message, "Done!");


                    // --- ОСТАНОВКА ТАЙМЕРА ---
                    if (g_timer_active) {
                        g_timer_result = (double)(glutGet(GLUT_ELAPSED_TIME) - g_timer_start);
                        g_timer_active = 0;
                    }


                    sv.splay_target = -1;
                }
                else {
                    SplayStep* s = &sv.sol_steps[sv.sol_current];
                    sprintf(sv.message, "[Step %d/%d] %s",
                        sv.sol_current + 1, sv.sol_count, s->label);
                    sv.state = SV_SOL_PAUSE;
                }
            }
        }
        return;
    }
}

/* -- Выбор узла кликом - запуск splay ------------------- */

static SplayNode* node_at_sv(SplayNode* root, float mx, float my) {
    SplayNode* f; float dx, dy;
    if (!root) return NULL;
    dx = root->x - mx; dy = root->y - my;
    if (sqrtf(dx * dx + dy * dy) <= NODE_R_SV + 4) return root;
    f = node_at_sv(root->left, mx, my);
    return f ? f : node_at_sv(root->right, mx, my);
}

void splay_viz_select_node(float mx, float my) {
    SplayNode* f = node_at_sv(sv.tree, mx, my);
    if (!f) return;
    if (sv.state != SV_IDLE) { strcpy(sv.message, "Wait for animation..."); return; }

    sv.selected = f;
    sv.splay_target = f->key;
    undo_push();
    sprintf(sv.message, "Splaying %d to root...", f->key);
    start_splay_solution();
}

int splay_viz_button_hit(SplayVizButtonID id, float mx, float my) {
    SplayVizButton* b = &sv.buttons[id];
    return mx >= b->x && mx <= b->x + b->w &&
        my >= b->y && my <= b->y + b->h;
}

/* -- Отрисовка ------------------------------------------- */

void splay_viz_draw_tree(int win_w, int win_h) {
    (void)win_w; (void)win_h;
    render_splay_tree(sv.tree, sv.selected, 1, sv.splay_target);
}

void splay_viz_draw_ui(int win_w, int win_h) {
    int i, anim = (sv.state != SV_IDLE);
    char buf[128];

    for (i = 0; i < SVBTN_COUNT; i++) {
        int act = anim ? 0 : 1;
        if (i == SVBTN_UNDO && sv.undo_top == 0) act = 0;
        draw_button(sv.buttons[i].x, sv.buttons[i].y,
            sv.buttons[i].w, sv.buttons[i].h,
            sv.buttons[i].label, act, 0);
    }

    draw_button((float)win_w - 90, 500, 80, 34, "< Menu", !anim, 0);

    /* поле ввода */
    glColor3f(0.22f, 0.22f, 0.26f);
    glBegin(GL_QUADS);
    glVertex2f(10, 54); glVertex2f(200, 54);
    glVertex2f(200, 78); glVertex2f(10, 78);
    glEnd();
    glColor3f(0.5f, 0.5f, 0.55f); glLineWidth(1.0f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(10, 54); glVertex2f(200, 54);
    glVertex2f(200, 78); glVertex2f(10, 78);
    glEnd();
    glColor3f(1.0f, 1.0f, 1.0f);
    sprintf(buf, "Input: %s_", sv.input_buf);
    draw_text(16, 62, buf);

    /* легенда */
    draw_legend((float)win_w - 210, 170);

    glColor3f(0.22f, 0.82f, 0.38f);
    draw_text((float)win_w - 210, 120, "* green = splay target");
    glColor3f(0.95f, 0.65f, 0.15f);
    draw_text((float)win_w - 210, 105, "* orange = selected");

    glColor3f(0.38f, 0.38f, 0.45f);
    draw_text((float)win_w - 260, (float)win_h - 14,
        "Click node to splay | RMB drag: pan | Scroll: zoom");

    // --- Отрисовка таймера ---
    if (g_timer_active) {
        int now = glutGet(GLUT_ELAPSED_TIME);
        double cur = (double)(now - g_timer_start);
        glColor3f(1.0f, 0.8f, 0.2f); // Желтый цвет (идет процесс)
        sprintf(buf, "Balance time: %.0f ms ...", cur);
        draw_text(10, (float)win_h - 36, buf);
    }
    else if (g_timer_result > 0.0) {
        glColor3f(0.4f, 1.0f, 0.4f); // Зеленый цвет (завершено)
        sprintf(buf, "Balance time: %.0f ms (Done)", g_timer_result);
        draw_text(10, (float)win_h - 36, buf);
    }
 

    if (anim) glColor3f(0.4f, 0.85f, 1.0f);
    else      glColor3f(0.88f, 0.88f, 0.7f);
    draw_text(10, (float)win_h - 16, sv.message);

    glColor3f(0.45f, 0.45f, 0.5f);
    sprintf(buf, "Nodes: %d", sv.key_count);
    draw_text((float)win_w - 90, 30, buf);
}

/* -- Клавиатура ------------------------------------------ */

void splay_viz_key(unsigned char key) {
    if (sv.state != SV_IDLE) return;
    if (key >= '0' && key <= '9') {
        if (sv.input_len < 5) {
            sv.input_buf[sv.input_len++] = key;
            sv.input_buf[sv.input_len] = '\0';
        }
    }
    else if (key == 8 && sv.input_len > 0) {
        sv.input_buf[--sv.input_len] = '\0';
    }
    else if (key == 13 && sv.input_len > 0) {
        splay_viz_insert(atoi(sv.input_buf));
        sv.input_len = 0; sv.input_buf[0] = '\0';
    }
    else if (key == 27) {
        sv.selected = NULL;
    }
    else if (key == 'z' || key == 'Z') {
        splay_viz_undo();
    }
}

