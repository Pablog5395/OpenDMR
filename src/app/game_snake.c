/*
 * Copyright (C) 2026 OpenDMR contributors
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 * following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
 *    disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
 *    following disclaimer in the documentation and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote
 *    products derived from this software without specific prior written permission.
 *
 * 4. Use of this source code or binary releases for commercial purposes is strictly forbidden without the written
 *    permission of the copyright holder. This includes, without limitation, incorporation in a commercial product or
 *    incorporation into a product or project which allows commercial use.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDER AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * OpenDMR, screen: Snake game. Classic snake on a grid: arrow keys (or 2/4/6/8) turn the snake, food grows it and
 * makes it faster. Red (BACK) returns to the menu; Green (OK) also returns during play, and starts again after a game
 * over (as does any arrow). Drawn like Pac-Man: black playfield, the status and key bars, score and best, rounded
 * segments, an apple and a game over card. Written for this UI from the classic rules (no code from another firmware).
 */

#include <stdio.h>
#include "paint.h"
#include "framebuffer.h"
#include "widgets.h"
#include "fonts.h"
#include "sound.h"
#include "text.h"
#include "ui.h"
#include "game_snake.h"

#define GRID_W          20
#define GRID_H          12
#define CELL_W          11
#define CELL_H          16
#define GRID_X          ((FB_WIDTH - (GRID_W * CELL_W)) / 2)
#define GRID_Y          54
#define HUD_Y           36
#define INFO_Y          (GRID_Y + (GRID_H * CELL_H) + 8)
#define INITIAL_SPEED   220 // ms per step
#define MIN_SPEED       80
#define SPEED_STEP      8   // ms faster per apple
#define LEVEL_STEP      4   // apples per level

#define BOX_W           188
#define BOX_H           112
#define BOX_X           ((FB_WIDTH - BOX_W) / 2)
#define BOX_Y           (GRID_Y + (((GRID_H * CELL_H) - BOX_H) / 2))

enum {
    DIR_STOP = 0,
    DIR_UP,
    DIR_DOWN,
    DIR_LEFT,
    DIR_RIGHT
};

static const int8_t dir_x[5] = {0, 0, 0, -1, 1};
static const int8_t dir_y[5] = {0, -1, 1, 0, 0};

static uint16_t c_bg, c_wall, c_grid, c_body_a, c_body_b, c_head, c_eye, c_pupil;
static uint16_t c_apple, c_stem, c_leaf, c_text, c_dim, c_score, c_ready, c_card;

static int8_t head_x, head_y;
static int8_t snake_x[GRID_W * GRID_H];
static int8_t snake_y[GRID_W * GRID_H];
static uint8_t snake_len;
static uint8_t food_x, food_y;
static uint32_t score, best;
static uint32_t speed;
static uint32_t rng_state = 0x12345678u;
static int dir, next_dir;
static bool game_over, running;

static bool timer_tick(void);

static void fill(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t colour)
{
    paint_fill(x, y, w, h, colour, FB_ALPHA_OPAQUE);
}

// ---- colours ----

static void colours_init(void)
{
    c_bg = paint_rgb(0x000000);
    c_wall = paint_rgb(0x2128BE);
    c_grid = paint_rgb(0x161616);
    c_body_a = paint_rgb(0x00C853);
    c_body_b = paint_rgb(0x00A343);
    c_head = paint_rgb(0x69F0AE);
    c_eye = paint_rgb(0xFFFFFF);
    c_pupil = paint_rgb(0x003300);
    c_apple = paint_rgb(0xFF3B30);
    c_stem = paint_rgb(0x8B5A2B);
    c_leaf = paint_rgb(0x34C759);
    c_text = paint_rgb(0xFFFFFF);
    c_dim = paint_rgb(0x8E8E93);
    c_score = paint_rgb(0xFFCC00);
    c_ready = paint_rgb(0xFFE600);
    c_card = paint_rgb(0x1C1C1E);
}

// ---- the game ----

static uint32_t next_random(uint32_t n)
{
    rng_state = (rng_state * 1103515245u) + 12345u;
    return (rng_state >> 16) % n;
}

static void place_food(void)
{
    for (int tries = 0; tries < 200; tries++) {
        food_x = (uint8_t)next_random(GRID_W);
        food_y = (uint8_t)next_random(GRID_H);

        bool on_snake = false;
        for (int i = 0; i < snake_len; i++) {
            if ((snake_x[i] == (int8_t)food_x) && (snake_y[i] == (int8_t)food_y)) {
                on_snake = true;
                break;
            }
        }
        if (!on_snake) {
            return;
        }
    }
}

static void update_best(void)
{
    if (score > best) {
        best = score;
    }
}

static int level_now(void)
{
    int level = 1 + (int)((INITIAL_SPEED - speed) / (SPEED_STEP * LEVEL_STEP));
    return (level > 5) ? 5 : level;
}

static void reset_game(void)
{
    dir = next_dir = DIR_STOP;
    head_x = GRID_W / 2;
    head_y = GRID_H / 2;
    score = 0;
    game_over = false;
    running = false;
    snake_len = 3;
    speed = INITIAL_SPEED;

    for (int i = 0; i < snake_len; i++) {
        snake_x[i] = head_x - i;
        snake_y[i] = head_y;
    }

    place_food();
    ui_timer_stop();
}

static bool die(void)
{
    game_over = true;
    running = false;
    update_best();
    ui_timer_stop();
    sound_play(SOUND_ERROR);
    return true;
}

static int opposite(int direction)
{
    switch (direction) {
    case DIR_UP:
        return DIR_DOWN;
    case DIR_DOWN:
        return DIR_UP;
    case DIR_LEFT:
        return DIR_RIGHT;
    case DIR_RIGHT:
        return DIR_LEFT;
    default:
        return DIR_STOP;
    }
}

static bool timer_tick(void)
{
    if (game_over) {
        running = false;
        return false;
    }
    if (next_dir == DIR_STOP) {
        running = false; // waiting for the player to start
        return false;
    }

    dir = next_dir;

    int8_t nx = head_x + dir_x[dir];
    int8_t ny = head_y + dir_y[dir];

    if ((nx < 0) || (nx >= GRID_W) || (ny < 0) || (ny >= GRID_H)) {
        return die();
    }

    bool grows = ((nx == (int8_t)food_x) && (ny == (int8_t)food_y));
    int body = snake_len - (grows ? 0 : 1);

    for (int i = 0; i < body; i++) {
        if ((snake_x[i] == nx) && (snake_y[i] == ny)) {
            return die();
        }
    }

    int8_t tail_x = snake_x[snake_len - 1];
    int8_t tail_y = snake_y[snake_len - 1];

    for (int i = snake_len - 1; i > 0; i--) {
        snake_x[i] = snake_x[i - 1];
        snake_y[i] = snake_y[i - 1];
    }

    if (grows) {
        if (snake_len < (GRID_W * GRID_H)) {
            snake_x[snake_len] = tail_x;
            snake_y[snake_len] = tail_y;
            snake_len++;
        }
        score++;
        if (speed > MIN_SPEED) {
            speed = (speed >= (MIN_SPEED + SPEED_STEP)) ? (speed - SPEED_STEP) : MIN_SPEED;
        }
        update_best();
        sound_play(SOUND_ACK);
        place_food();
    }

    head_x = nx;
    head_y = ny;
    snake_x[0] = nx;
    snake_y[0] = ny;

    ui_timer_start(speed);
    return true;
}

// ---- drawing ----

static void draw_hud(void)
{
    char buffer[32];

    snprintf(buffer, sizeof(buffer), "%s %lu", text(TEXT_GAME_SCORE), (unsigned long)score);
    font_draw_text(WIDGET_MARGIN, HUD_Y, buffer, &font_roboto14, FONT_ALIGN_LEFT, c_score);

    snprintf(buffer, sizeof(buffer), "%s %lu", text(TEXT_GAME_BEST), (unsigned long)best);
    font_draw_text(FB_WIDTH - WIDGET_MARGIN, HUD_Y, buffer, &font_roboto14, FONT_ALIGN_RIGHT, c_dim);
}

static void draw_frame(void)
{
    const int32_t gw = GRID_W * CELL_W;
    const int32_t gh = GRID_H * CELL_H;

    paint_round_rect(GRID_X - 4, GRID_Y - 4, gw + 8, gh + 8, 10, c_wall, FB_ALPHA_OPAQUE);
    paint_round_rect(GRID_X, GRID_Y, gw, gh, 6, c_bg, FB_ALPHA_OPAQUE);

    for (int x = 1; x < GRID_W; x++) {
        fill(GRID_X + (x * CELL_W), GRID_Y + 2, 1, gh - 4, c_grid);
    }
    for (int y = 1; y < GRID_H; y++) {
        fill(GRID_X + 2, GRID_Y + (y * CELL_H), gw - 4, 1, c_grid);
    }
}

static void draw_apple(int32_t cx, int32_t cy)
{
    paint_round_rect(cx - 4, cy - 3, 8, 8, 4, c_apple, FB_ALPHA_OPAQUE);
    fill(cx, cy - 6, 1, 3, c_stem);
    fill(cx + 1, cy - 6, 3, 2, c_leaf);
}

static void draw_food(void)
{
    draw_apple(GRID_X + (food_x * CELL_W) + (CELL_W / 2), GRID_Y + (food_y * CELL_H) + (CELL_H / 2));
}

static void draw_eye(int32_t x, int32_t y, int32_t dx, int32_t dy)
{
    fill(x, y, 2, 2, c_eye);
    fill(x + ((dx > 0) ? 1 : 0), y + ((dy > 0) ? 1 : 0), 1, 1, c_pupil);
}

static void draw_head(int32_t x, int32_t y, int direction)
{
    paint_round_rect(x + 1, y + 1, CELL_W - 2, CELL_H - 2, 4, c_head, FB_ALPHA_OPAQUE);

    switch (direction) {
    case DIR_LEFT:
        draw_eye(x + 2, y + 4, -1, 0);
        draw_eye(x + 2, y + 10, -1, 0);
        break;
    case DIR_UP:
        draw_eye(x + 2, y + 2, 0, -1);
        draw_eye(x + 7, y + 2, 0, -1);
        break;
    case DIR_DOWN:
        draw_eye(x + 2, y + 11, 0, 1);
        draw_eye(x + 7, y + 11, 0, 1);
        break;
    default: // to the right, and while waiting
        draw_eye(x + 5, y + 4, 1, 0);
        draw_eye(x + 5, y + 10, 1, 0);
        break;
    }
}

static void draw_snake(void)
{
    for (int i = snake_len - 1; i > 0; i--) {
        int32_t px = GRID_X + (snake_x[i] * CELL_W);
        int32_t py = GRID_Y + (snake_y[i] * CELL_H);
        paint_round_rect(px + 1, py + 1, CELL_W - 2, CELL_H - 2, 4, (i & 1) ? c_body_a : c_body_b,
                         FB_ALPHA_OPAQUE);
    }

    draw_head(GRID_X + (head_x * CELL_W), GRID_Y + (head_y * CELL_H), dir);
}

static void draw_info(void)
{
    char buffer[24];

    paint_round_rect(WIDGET_MARGIN, INFO_Y + 1, 10, 10, 3, c_head, FB_ALPHA_OPAQUE);
    snprintf(buffer, sizeof(buffer), "%u", (unsigned)snake_len);
    font_draw_text(WIDGET_MARGIN + 14, INFO_Y, buffer, &font_roboto12, FONT_ALIGN_LEFT, c_dim);

    snprintf(buffer, sizeof(buffer), "%s %d", text(TEXT_GAME_LEVEL), level_now());
    font_draw_text(FB_WIDTH - WIDGET_MARGIN, INFO_Y, buffer, &font_roboto12, FONT_ALIGN_RIGHT, c_dim);
}

static void draw_ready(void)
{
    const int32_t centre = GRID_Y + ((GRID_H * CELL_H) / 2);

    paint_round_rect((FB_WIDTH / 2) - 58, centre - 17, 116, 34, 8, c_card, FB_ALPHA_OPAQUE);
    font_draw_text(FB_WIDTH / 2, centre - 10, text(TEXT_GAME_READY), &font_roboto20, FONT_ALIGN_CENTER, c_ready);
}

static void draw_game_over(void)
{
    char buffer[32];

    paint_round_rect(BOX_X - 2, BOX_Y - 2, BOX_W + 4, BOX_H + 4, 10, c_wall, FB_ALPHA_OPAQUE);
    paint_round_rect(BOX_X, BOX_Y, BOX_W, BOX_H, 8, c_card, FB_ALPHA_OPAQUE);

    font_draw_text(FB_WIDTH / 2, BOX_Y + 14, text(TEXT_GAME_OVER), &font_roboto20, FONT_ALIGN_CENTER, c_ready);

    snprintf(buffer, sizeof(buffer), "%s %lu", text(TEXT_GAME_SCORE), (unsigned long)score);
    font_draw_text(FB_WIDTH / 2, BOX_Y + 46, buffer, &font_roboto17, FONT_ALIGN_CENTER, c_text);
    font_draw_text(FB_WIDTH / 2, BOX_Y + 76, text(TEXT_GAME_RESTART), &font_roboto12, FONT_ALIGN_CENTER, c_dim);
}

static void draw(void)
{
    bars_status_t bar = {0};

    fill(0, 0, FB_WIDTH, FB_HEIGHT, c_bg);
    bars_draw_status(&bar);
    draw_hud();
    draw_frame();
    draw_snake();
    draw_food();
    draw_info();
    if (!game_over && (next_dir == DIR_STOP)) {
        draw_ready();
    }
    if (game_over) {
        draw_game_over();
    }
    bars_draw_keys(NULL, text(TEXT_UI_BACK));
}

// ---- the screen ----

static int key_dir(uint8_t key)
{
    switch (key) {
    case UI_KEY_UP:
    case UI_KEY_2:
        return DIR_UP;
    case UI_KEY_DOWN:
    case UI_KEY_8:
        return DIR_DOWN;
    case UI_KEY_LEFT:
    case UI_KEY_4:
        return DIR_LEFT;
    case UI_KEY_RIGHT:
    case UI_KEY_6:
        return DIR_RIGHT;
    default:
        return DIR_STOP;
    }
}

static bool handle(const ui_event_t *ev)
{
    if (ev->type == UI_EVENT_TIMER) {
        return timer_tick();
    }
    if (ev->type != UI_EVENT_KEY_PRESS) {
        return false;
    }

    if (ev->key == UI_KEY_RED) {
        sound_play(SOUND_KEY);
        ui_timer_stop();
        running = false;
        ui_pop();
        return true;
    }

    if (ev->key == UI_KEY_GREEN) {
        if (game_over) {
            reset_game();
            return true;
        }
        sound_play(SOUND_KEY);
        ui_timer_stop();
        running = false;
        ui_pop();
        return true;
    }

    int direction = key_dir(ev->key);
    if (direction == DIR_STOP) {
        return false;
    }
    if (game_over) {
        reset_game();
    }
    if ((dir != DIR_STOP) && (direction == opposite(dir))) {
        return true; // no turning back
    }
    if (dir == DIR_STOP) { // don't start on top of the body
        for (int i = 0; i < snake_len; i++) {
            if ((snake_x[i] == (head_x + dir_x[direction])) && (snake_y[i] == (head_y + dir_y[direction]))) {
                return true;
            }
        }
    }

    next_dir = direction;
    if (!running) {
        ui_timer_start(speed);
        running = true;
    }
    return true;
}

static void enter(void *arg)
{
    (void)arg;
    colours_init();
    reset_game();
}

static void leave(void)
{
    running = false;
    ui_timer_stop();
}

const ui_screen_t game_snake_screen = {
    .enter = enter,
    .leave = leave,
    .handle = handle,
    .draw = draw,
};
