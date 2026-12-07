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
 * OpenDMR, screen: Snake game. Classic snake on a grid; arrow keys change
 * direction, food grows the snake and speeds it up. Green (OK) or Red (BACK)
 * returns to the menu. Reimplemented from scratch for the OpenDMR UI framework
 * (no GPL code copied; the Snake concept is public domain).
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "util.h"
#include "widgets.h"
#include "draw.h"
#include "fonts.h"
#include "list_screen.h"
#include "sound.h"
#include "game_snake.h"

#define GRID_W          20
#define GRID_H          12
#define BLOCK_W         (FB_WIDTH / GRID_W)   // 12 px
#define BLOCK_H         ((FB_HEIGHT - 60) / GRID_H) // 21 px
#define GRID_X          ((FB_WIDTH - (GRID_W * BLOCK_W)) / 2)
#define GRID_Y          16
#define SCORE_Y         (GRID_Y + (GRID_H * BLOCK_H) + 8)
#define INITIAL_SPEED   220  // ms per step
#define MIN_SPEED       80
#define SPEED_STEP      8    // ms faster per food

typedef enum {
    DIR_STOP,
    DIR_UP,
    DIR_DOWN,
    DIR_LEFT,
    DIR_RIGHT
} dir_t;

static dir_t dir = DIR_STOP;
static dir_t next_dir = DIR_STOP;
static int8_t head_x = GRID_W / 2;
static int8_t head_y = GRID_H / 2;
static uint8_t score = 0;
static bool game_over = false;
static uint8_t food_x, food_y;
static uint8_t snake_len = 3;
static int8_t snake_x[GRID_W * GRID_H];
static int8_t snake_y[GRID_W * GRID_H];
static uint32_t speed = INITIAL_SPEED;

// Simple LCG for food placement (no need for rand())
static uint32_t rng_state = 0x12345678;
static uint32_t rng_next(void)
{
    rng_state = (rng_state * 1103515245U) + 12345U;
    return (rng_state >> 16) & 0x7FFF;
}

static void place_food(void)
{
    bool on_snake;
    int tries = 0;

    do {
        on_snake = false;
        food_x = (uint8_t)(rng_next() % GRID_W);
        food_y = (uint8_t)(rng_next() % GRID_H);
        for (int i = 0; i < snake_len; i++) {
            if (snake_x[i] == (int8_t)food_x && snake_y[i] == (int8_t)food_y) {
                on_snake = true;
                break;
            }
        }
        tries++;
    } while (on_snake && tries < 200);
}

static void reset_game(void)
{
    dir = DIR_STOP;
    next_dir = DIR_STOP;
    head_x = GRID_W / 2;
    head_y = GRID_H / 2;
    score = 0;
    game_over = false;
    snake_len = 3;
    speed = INITIAL_SPEED;

    // Initial snake: horizontal, head at center
    for (int i = 0; i < snake_len; i++) {
        snake_x[i] = head_x - i;
        snake_y[i] = head_y;
    }
    place_food();
}

static void enter(void *arg)
{
    (void)arg;
    reset_game();
    ui_timer_start(speed);
}

static bool handle(const ui_event_t *ev)
{
    if (ev->type == UI_EVENT_KEY_PRESS) {
        if ((ev->key == UI_KEY_GREEN) || (ev->key == UI_KEY_RED)) {
            sound_play(SOUND_KEY);
            ui_timer_stop();
            ui_pop();
            return true;
        }
        if (game_over) {
            // Any arrow restarts
            reset_game();
            ui_timer_start(speed);
            return true;
        }
        // Buffer direction change (applied on next tick to prevent 180-degree turns)
        switch (ev->key) {
            case UI_KEY_UP:
                if (dir != DIR_DOWN) next_dir = DIR_UP;
                break;
            case UI_KEY_DOWN:
                if (dir != DIR_UP) next_dir = DIR_DOWN;
                break;
            case UI_KEY_LEFT:
                if (dir != DIR_RIGHT) next_dir = DIR_LEFT;
                break;
            case UI_KEY_RIGHT:
                if (dir != DIR_LEFT) next_dir = DIR_RIGHT;
                break;
        }
        return true;
    }

    if (ev->type == UI_EVENT_TIMER) {
        if (game_over) {
            return false; // stop timer, wait for key
        }

        dir = next_dir;

        int8_t nx = head_x;
        int8_t ny = head_y;
        switch (dir) {
            case DIR_UP:    ny--; break;
            case DIR_DOWN:  ny++; break;
            case DIR_LEFT:  nx--; break;
            case DIR_RIGHT: nx++; break;
            default: break;
        }

        // Wall collision
        if (nx < 0 || nx >= GRID_W || ny < 0 || ny >= GRID_H) {
            game_over = true;
            sound_play(SOUND_ERROR);
            return true;
        }

        // Self collision
        for (int i = 0; i < snake_len; i++) {
            if (snake_x[i] == nx && snake_y[i] == ny) {
                game_over = true;
                sound_play(SOUND_ERROR);
                return true;
            }
        }

        bool ate = (nx == (int8_t)food_x && ny == (int8_t)food_y);

        // Shift body
        if (ate) {
            if (snake_len < (GRID_W * GRID_H)) {
                snake_x[snake_len] = snake_x[snake_len - 1];
                snake_y[snake_len] = snake_y[snake_len - 1];
                snake_len++;
            }
            score++;
            if (speed > MIN_SPEED) {
                speed -= SPEED_STEP;
            }
            sound_play(SOUND_ACK);
            place_food();
        } else {
            for (int i = snake_len - 1; i > 0; i--) {
                snake_x[i] = snake_x[i - 1];
                snake_y[i] = snake_y[i - 1];
            }
        }

        head_x = nx;
        head_y = ny;
        snake_x[0] = head_x;
        snake_y[0] = head_y;

        ui_timer_start(speed);
        return true;
    }

    return false;
}

static void draw(void)
{
    // Background
    draw_fill_rect(0, 0, FB_WIDTH, FB_HEIGHT, THEME_COLOUR_BACKGROUND);

    // Grid border
    int32_t gx = GRID_X;
    int32_t gy = GRID_Y;
    int32_t gw = GRID_W * BLOCK_W;
    int32_t gh = GRID_H * BLOCK_H;
    draw_fill_rect(gx, gy, gw, gh, THEME_COLOUR_BACKGROUND);
    // Border lines
    draw_hline(gx, gy, gw, THEME_COLOUR_LINE);
    draw_hline(gx, gy + gh, gw, THEME_COLOUR_LINE);
    // Vertical borders (simplified: just left and right)
    for (int32_t i = 0; i <= gh; i += 4) {
        draw_fill_rect(gx, gy + i, 1, 2, THEME_COLOUR_LINE);
        draw_fill_rect(gx + gw - 1, gy + i, 1, 2, THEME_COLOUR_LINE);
    }

    // Snake
    for (int i = 0; i < snake_len; i++) {
        int32_t px = gx + snake_x[i] * BLOCK_W;
        int32_t py = gy + snake_y[i] * BLOCK_H;
        theme_colour_t col = (i == 0) ? THEME_COLOUR_ACCENT : THEME_COLOUR_TEXT;
        draw_fill_rect(px + 1, py + 1, BLOCK_W - 2, BLOCK_H - 2, col);
    }

    // Food
    if (!game_over) {
        int32_t fx = gx + food_x * BLOCK_W + BLOCK_W / 2;
        int32_t fy = gy + food_y * BLOCK_H + BLOCK_H / 2;
        draw_fill_circle(fx, fy, 4 * 4, THEME_COLOUR_WARNING);
    }

    // Score
    char buf[16];
    snprintf(buf, sizeof(buf), "Score: %u", score);
    draw_text(gx, SCORE_Y, buf, &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT);

    if (game_over) {
        const char *msg = "GAME OVER";
        int32_t tw = font_text_width(&font_roboto20, msg);
        draw_text((FB_WIDTH - tw) / 2, gy + gh / 2 - 10, msg, &font_roboto20, FONT_ALIGN_LEFT,
                  THEME_COLOUR_WARNING);
        const char *hint = "Arrow: restart";
        tw = font_text_width(&font_roboto17, hint);
        draw_text((FB_WIDTH - tw) / 2, gy + gh / 2 + 16, hint, &font_roboto17, FONT_ALIGN_LEFT,
                  THEME_COLOUR_TEXT_DIM);
    }

    draw_text(WIDGET_MARGIN, FB_HEIGHT - 24, text(TEXT_UI_BACK), &font_roboto17, FONT_ALIGN_LEFT,
              THEME_COLOUR_TEXT_LABEL);
}

const ui_screen_t game_snake_screen = {
    .enter = enter,
    .handle = handle,
    .draw = draw,
};