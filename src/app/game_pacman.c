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
 * OpenDMR, screen: Pac-Man. Written for the OpenDMR UI framework from the classic rules (dots, power pellets, three
 * ghosts chasing, frightened ghosts, lives, levels); no code taken from another firmware. Arrow keys steer, Green (OK)
 * restarts after a game over and Red (BACK) returns to the menu. The maze is the familiar 19 x 21 one, drawn as a
 * mirror image (each row's left half is enough).
 */

#include <stdio.h>
#include "paint.h"
#include "framebuffer.h"
#include "widgets.h"
#include "fonts.h"
#include "sound.h"
#include "systime.h"
#include "text.h"
#include "ui.h"
#include "game_pacman.h"

#define COLS            19
#define ROWS            21
#define TILE            10
#define GHOSTS          3
#define PAC_START_X     9
#define PAC_START_Y     15
#define HOUSE_X         9
#define HOUSE_Y         9
#define FRIGHT_MOVES    40      // ghost moves a power pellet lasts
#define MAX_STEP_MS     3       // moves caught up per timer event (a late timer)
#define READY_MS        1200
#define RESPAWN_MS      900

#define HUD_Y           36
#define MAZE_X          ((FB_WIDTH - (COLS * TILE)) / 2)
#define MAZE_Y          54
#define LIVES_Y         (MAZE_Y + (ROWS * TILE) + 2)

#define BOX_X           26
#define BOX_Y           118
#define BOX_W           188
#define BOX_H           112

enum {
    DIR_UP = 0,
    DIR_RIGHT,
    DIR_DOWN,
    DIR_LEFT,
    DIR_NONE
};

enum {
    ST_READY = 0,
    ST_PLAY,
    ST_DYING,
    ST_OVER
};

// The maze: '#' a wall, '.' a dot, 'O' a power pellet, '-' the ghost house's door, ' ' empty. Rows 7, 9 and 11 leave
// the screen at both sides (the tunnel).
static const char maze[ROWS][COLS + 1] = {
    "###################",
    "#........#........#",
    "#O##.###.#.###.##O#",
    "#.................#",
    "#.##.#.#####.#.##.#",
    "#....#...#...#....#",
    "####.### # ###.####",
    "   #.#       #.#   ",
    "####.# ##-## #.####",
    "    .  #   #  .    ",
    "####.# ##### #.####",
    "   #.#       #.#   ",
    "####.# ##### #.####",
    "#........#........#",
    "#.##.###.#.###.##.#",
    "#O.#...........#.O#",
    "##.#.#.#####.#.#.##",
    "#....#...#...#....#",
    "#.######.#.######.#",
    "#.................#",
    "###################",
};

typedef struct {
    int8_t x, y;
    uint8_t dir;
    uint8_t wait; // ghost moves left in the house before going out
    bool in_house;
} ghost_t;

static const int8_t dir_x[4] = {0, 1, 0, -1};
static const int8_t dir_y[4] = {-1, 0, 1, 0};
static const int8_t ghost_start_x[GHOSTS] = {9, 8, 10};
static const int8_t ghost_start_y[GHOSTS] = {7, 9, 9};
static const uint8_t ghost_start_wait[GHOSTS] = {0, 0, 5}; // they don't all leave the house at once

static uint16_t c_bg, c_wall, c_dot, c_pac, c_fright, c_eye, c_pupil, c_card, c_text, c_dim, c_score;
static uint16_t c_ghost[GHOSTS];

static int pac_x, pac_y;
static int pac_dir, pac_want;
static ghost_t ghosts[GHOSTS];
static uint32_t dots[ROWS];
static int dots_left;
static uint32_t score, best;
static int level, lives, fright;
static int state;
static uint32_t pac_due, ghost_due, state_until;
static uint32_t pac_interval, ghost_interval;
static uint32_t rng_state = 0x1234567u;

static void schedule(void);

static void fill(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t colour)
{
    paint_fill(x, y, w, h, colour, FB_ALPHA_OPAQUE);
}

// ---- colours ----

static void colours_init(void)
{
    c_bg = paint_rgb(0x000000);
    c_wall = paint_rgb(0x2128BE);
    c_dot = paint_rgb(0xFFB8AE);
    c_pac = paint_rgb(0xFFE600);
    c_fright = paint_rgb(0x2121FF);
    c_eye = paint_rgb(0xFFFFFF);
    c_pupil = paint_rgb(0x0000A0);
    c_card = paint_rgb(0x1C1C1E);
    c_text = paint_rgb(0xFFFFFF);
    c_dim = paint_rgb(0x8E8E93);
    c_score = paint_rgb(0xFFCC00);
    c_ghost[0] = paint_rgb(0xFF2828);
    c_ghost[1] = paint_rgb(0xFF8CC8);
    c_ghost[2] = paint_rgb(0x00E6FF);
}

// ---- the maze ----

static void step_cell(int x, int y, int dir, int *nx, int *ny)
{
    *nx = x + dir_x[dir];
    *ny = y + dir_y[dir];

    if (*nx < 0) {
        *nx = COLS - 1;
    } else if (*nx >= COLS) {
        *nx = 0;
    }
}

static bool pac_blocked(int x, int y)
{
    if ((y < 0) || (y >= ROWS)) {
        return true;
    }
    return (maze[y][x] == '#') || (maze[y][x] == '-');
}

// Ghosts leave the house through the door; once out they never go back in (a returning ghost is put back inside).
static bool ghost_blocked(int x, int y)
{
    if ((y < 0) || (y >= ROWS)) {
        return true;
    }
    return (maze[y][x] == '#') || (maze[y][x] == '-');
}

static bool inside_house(int x, int y)
{
    return (y == HOUSE_Y) && (x >= (HOUSE_X - 1)) && (x <= (HOUSE_X + 1));
}

static uint32_t next_random(uint32_t n)
{
    rng_state = (rng_state * 1103515245u) + 12345u;
    return (rng_state >> 16) % n;
}

// ---- the game ----

static void update_best(void)
{
    if (score > best) {
        best = score;
    }
}

static void reset_dots(void)
{
    dots_left = 0;
    for (int y = 0; y < ROWS; y++) {
        dots[y] = 0;
        for (int x = 0; x < COLS; x++) {
            if ((maze[y][x] == '.') || (maze[y][x] == 'O')) {
                dots[y] |= 1u << x;
                dots_left++;
            }
        }
    }
}

static void place_actors(void)
{
    pac_x = PAC_START_X;
    pac_y = PAC_START_Y;
    pac_dir = pac_want = DIR_LEFT;

    for (int i = 0; i < GHOSTS; i++) {
        ghosts[i].x = ghost_start_x[i];
        ghosts[i].y = ghost_start_y[i];
        ghosts[i].dir = DIR_UP;
        ghosts[i].wait = ghost_start_wait[i];
        ghosts[i].in_house = (ghosts[i].y == HOUSE_Y) && inside_house(ghosts[i].x, ghosts[i].y);
    }
}

static void start_level(void)
{
    reset_dots();
    place_actors();
    fright = 0;
    pac_interval = (level >= 6) ? 100 : ((level >= 3) ? 120 : 150);
    ghost_interval = pac_interval + 50;
    state = ST_READY;
    state_until = systime_get_ms() + READY_MS;
    schedule();
}

static void start_game(void)
{
    score = 0;
    lives = 3;
    level = 1;
    rng_state ^= systime_get_ms();
    start_level();
}

static void respawn(void)
{
    place_actors();
    fright = 0;
    state = ST_READY;
    state_until = systime_get_ms() + RESPAWN_MS;
    schedule();
}

static void game_over(void)
{
    update_best();
    state = ST_OVER;
    ui_timer_stop();
}

static void die(void)
{
    if (lives > 0) {
        lives--;
    }
    fright = 0;
    state = ST_DYING;
    state_until = systime_get_ms() + RESPAWN_MS;
    sound_play(SOUND_ERROR);
}

static void check_hit(void)
{
    for (int i = 0; i < GHOSTS; i++) {
        if ((ghosts[i].x != pac_x) || (ghosts[i].y != pac_y)) {
            continue;
        }
        if (fright > 0) {
            score += 200;
            ghosts[i].x = HOUSE_X;
            ghosts[i].y = HOUSE_Y;
            ghosts[i].dir = DIR_UP;
            ghosts[i].wait = 0;
            ghosts[i].in_house = true;
            sound_play(SOUND_ACK);
        } else {
            die();
            return;
        }
    }
}

static void eat(void)
{
    uint32_t bit = 1u << pac_x;

    if ((dots[pac_y] & bit) == 0) {
        return;
    }
    dots[pac_y] &= ~bit;
    dots_left--;

    if (maze[pac_y][pac_x] == 'O') {
        score += 50;
        fright = FRIGHT_MOVES;
        sound_play(SOUND_ACK);
    } else {
        score += 10;
    }

    if (dots_left == 0) {
        level++;
        start_level();
    }
}

static void move_pac(void)
{
    int nx, ny;

    if ((pac_want != DIR_NONE) && (pac_want != pac_dir)) {
        step_cell(pac_x, pac_y, pac_want, &nx, &ny);
        if (!pac_blocked(nx, ny)) {
            pac_dir = pac_want;
        }
    }

    step_cell(pac_x, pac_y, pac_dir, &nx, &ny);
    if (!pac_blocked(nx, ny)) {
        pac_x = nx;
        pac_y = ny;
        eat();
        if (state != ST_PLAY) {
            return;
        }
    }
    check_hit();
}

// The cell a ghost heads for: Pac-Man, four tiles ahead (pink), or Pac-Man mirrored through the red ghost (cyan).
static void ghost_target(int index, int *tx, int *ty)
{
    if (index == 1) {
        *tx = pac_x + (dir_x[pac_dir] * 4);
        *ty = pac_y + (dir_y[pac_dir] * 4);
    } else if (index == 2) {
        *tx = (pac_x * 2) - ghosts[0].x;
        *ty = (pac_y * 2) - ghosts[0].y;
    } else {
        *tx = pac_x;
        *ty = pac_y;
    }
}

static void move_ghosts(void)
{
    if (fright > 0) {
        fright--;
    }

    for (int i = 0; i < GHOSTS; i++) {
        ghost_t *g = &ghosts[i];
        int nx, ny;

        if (g->in_house) {
            if (g->wait > 0) {
                g->wait--;
                continue;
            }
            int dir = (g->x < HOUSE_X) ? DIR_RIGHT : ((g->x > HOUSE_X) ? DIR_LEFT : DIR_UP);

            step_cell(g->x, g->y, dir, &nx, &ny);
            g->x = nx;
            g->y = ny;
            g->dir = dir;
            if (g->y <= (HOUSE_Y - 2)) {
                g->in_house = false;
            }
            continue;
        }

        int tx, ty;
        int best_dir = -1;
        uint32_t best_dist = 0xFFFFFFFFu;

        ghost_target(i, &tx, &ty);

        for (int dir = 0; dir < 4; dir++) {
            if (((dir + 2) & 3) == g->dir) { // no turning back
                continue;
            }
            step_cell(g->x, g->y, dir, &nx, &ny);
            if (ghost_blocked(nx, ny)) {
                continue;
            }

            uint32_t dist;
            if (fright > 0) {
                dist = next_random(1000);
            } else {
                int dx = nx - tx;
                int dy = ny - ty;
                dist = (uint32_t)((dx * dx) + (dy * dy));
            }
            if (dist < best_dist) {
                best_dist = dist;
                best_dir = dir;
            }
        }

        if (best_dir < 0) {
            best_dir = (g->dir + 2) & 3; // a dead end: turn back
        }
        step_cell(g->x, g->y, best_dir, &nx, &ny);
        if (!ghost_blocked(nx, ny)) {
            g->x = nx;
            g->y = ny;
            g->dir = best_dir;
        }
    }
    check_hit();
}

// ---- timing ----

static void schedule(void)
{
    uint32_t now = systime_get_ms();
    uint32_t due;

    if (state == ST_OVER) {
        ui_timer_stop();
        return;
    }
    if ((state == ST_READY) || (state == ST_DYING)) {
        due = state_until;
    } else {
        due = ((int32_t)(pac_due - ghost_due) < 0) ? pac_due : ghost_due;
    }

    int32_t left = (int32_t)(due - now);
    ui_timer_start((left > 0) ? (uint32_t)left : 1);
}

static bool timer_tick(void)
{
    uint32_t now = systime_get_ms();

    if (state == ST_READY) {
        if ((int32_t)(now - state_until) < 0) {
            schedule();
            return false;
        }
        state = ST_PLAY;
        pac_due = now + pac_interval;
        ghost_due = now + ghost_interval;
        schedule();
        return true;
    }

    if (state == ST_DYING) {
        if ((int32_t)(now - state_until) < 0) {
            schedule();
            return false;
        }
        if (lives == 0) {
            game_over();
        } else {
            respawn();
        }
        return true;
    }

    if (state != ST_PLAY) {
        return false;
    }

    bool redraw = false;

    for (int n = 0; (n < MAX_STEP_MS) && (state == ST_PLAY); n++) {
        if ((int32_t)(pac_due - now) > 0) {
            break;
        }
        move_pac();
        pac_due += pac_interval;
        redraw = true;
    }
    for (int n = 0; (n < MAX_STEP_MS) && (state == ST_PLAY); n++) {
        if ((int32_t)(ghost_due - now) > 0) {
            break;
        }
        uint32_t interval = ghost_interval + ((fright > 0) ? 100 : 0);
        move_ghosts();
        ghost_due += interval;
        redraw = true;
    }

    schedule();
    return redraw;
}

// ---- drawing ----

static void draw_wall(int x, int y)
{
    int32_t px = MAZE_X + (x * TILE);
    int32_t py = MAZE_Y + (y * TILE);
    bool up = (y > 0) && (maze[y - 1][x] == '#');
    bool down = ((y + 1) < ROWS) && (maze[y + 1][x] == '#');
    bool left = (x > 0) && (maze[y][x - 1] == '#');
    bool right = ((x + 1) < COLS) && (maze[y][x + 1] == '#');
    int32_t top = left ? 0 : 3;
    int32_t bottom = right ? 0 : 3;
    int32_t high = up ? 0 : 3;
    int32_t low = down ? 0 : 3;

    fill(px + top, py + 3, TILE - top - bottom, 4, c_wall);
    fill(px + 3, py + high, 4, TILE - high - low, c_wall);
}

static void draw_maze(void)
{
    for (int y = 0; y < ROWS; y++) {
        for (int x = 0; x < COLS; x++) {
            char c = maze[y][x];
            int32_t px = MAZE_X + (x * TILE);
            int32_t py = MAZE_Y + (y * TILE);

            if (c == '#') {
                draw_wall(x, y);
            } else if (c == '-') {
                fill(px + 1, py + 4, TILE - 2, 2, c_ghost[1]);
            } else if (dots[y] & (1u << x)) {
                if (c == 'O') {
                    paint_round_rect(px + 2, py + 2, 6, 6, 3, c_dot, FB_ALPHA_OPAQUE);
                } else {
                    fill(px + 4, py + 4, 2, 2, c_dot);
                }
            }
        }
    }
}

static const uint8_t disc[9] = {3, 7, 9, 9, 9, 9, 9, 7, 3};

static void draw_pac_at(int32_t x, int32_t y, int dir, uint16_t colour)
{
    for (int row = 0; row < 9; row++) {
        int w = disc[row];
        fill(x + ((9 - w) >> 1), y + row, w, 1, colour);
    }
    switch (dir) {
    case DIR_UP:
        fill(x + 3, y, 4, 4, c_bg);
        break;
    case DIR_RIGHT:
        fill(x + 5, y + 3, 4, 4, c_bg);
        break;
    case DIR_DOWN:
        fill(x + 3, y + 5, 4, 4, c_bg);
        break;
    case DIR_LEFT:
        fill(x, y + 3, 4, 4, c_bg);
        break;
    default:
        break;
    }
}

static void draw_ghost_at(int32_t x, int32_t y, int index)
{
    bool scared = (fright > 0);
    uint16_t body = scared ? c_fright : c_ghost[index];

    for (int row = 0; row < 9; row++) {
        int w = (row > 3) ? 9 : disc[row];
        fill(x + ((9 - w) >> 1), y + row, w, 1, body);
    }

    if (scared) {
        fill(x + 1, y + 3, 2, 2, c_eye);
        fill(x + 6, y + 3, 2, 2, c_eye);
        fill(x + 2, y + 6, 2, 1, c_eye);
        fill(x + 5, y + 6, 2, 1, c_eye);
    } else {
        fill(x + 1, y + 2, 3, 3, c_eye);
        fill(x + 5, y + 2, 3, 3, c_eye);
        fill(x + 2, y + 3, 1, 2, c_pupil);
        fill(x + 6, y + 3, 1, 2, c_pupil);
    }
}

static void draw_actors(void)
{
    if (state == ST_DYING) {
        return;
    }
    for (int i = 0; i < GHOSTS; i++) {
        draw_ghost_at(MAZE_X + (ghosts[i].x * TILE), MAZE_Y + (ghosts[i].y * TILE), i);
    }
    draw_pac_at(MAZE_X + (pac_x * TILE), MAZE_Y + (pac_y * TILE), pac_dir, c_pac);
}

static void draw_hud(void)
{
    char buffer[32];

    snprintf(buffer, sizeof(buffer), "%s %lu", text(TEXT_GAME_SCORE), (unsigned long)score);
    font_draw_text(WIDGET_MARGIN, HUD_Y, buffer, &font_roboto14, FONT_ALIGN_LEFT, c_score);

    snprintf(buffer, sizeof(buffer), "%s %lu", text(TEXT_GAME_BEST), (unsigned long)best);
    font_draw_text(FB_WIDTH - WIDGET_MARGIN, HUD_Y, buffer, &font_roboto14, FONT_ALIGN_RIGHT, c_dim);
}

static void draw_lives(void)
{
    char buffer[24];
    int shown = (lives > 5) ? 5 : lives;

    for (int i = 0; i < shown; i++) {
        draw_pac_at(WIDGET_MARGIN + (i * 12), LIVES_Y, DIR_RIGHT, c_pac);
    }

    snprintf(buffer, sizeof(buffer), "%s %u", text(TEXT_GAME_LEVEL), (unsigned)level);
    font_draw_text(FB_WIDTH - WIDGET_MARGIN, LIVES_Y, buffer, &font_roboto12, FONT_ALIGN_RIGHT, c_dim);
}

static void draw_ready(void)
{
    font_draw_text(FB_WIDTH / 2, MAZE_Y + (9 * TILE), text(TEXT_GAME_READY), &font_roboto20, FONT_ALIGN_CENTER,
                   c_pac);
}

static void draw_game_over(void)
{
    char buffer[32];

    paint_round_rect(BOX_X - 2, BOX_Y - 2, BOX_W + 4, BOX_H + 4, 10, c_wall, FB_ALPHA_OPAQUE);
    paint_round_rect(BOX_X, BOX_Y, BOX_W, BOX_H, 8, c_card, FB_ALPHA_OPAQUE);

    font_draw_text(FB_WIDTH / 2, BOX_Y + 14, text(TEXT_GAME_OVER), &font_roboto20, FONT_ALIGN_CENTER, c_pac);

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
    draw_maze();
    draw_actors();
    draw_lives();
    if (state == ST_READY) {
        draw_ready();
    }
    if (state == ST_OVER) {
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
    case UI_KEY_RIGHT:
    case UI_KEY_6:
        return DIR_RIGHT;
    case UI_KEY_DOWN:
    case UI_KEY_8:
        return DIR_DOWN;
    case UI_KEY_LEFT:
    case UI_KEY_4:
        return DIR_LEFT;
    default:
        return DIR_NONE;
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
        ui_pop();
        return true;
    }
    if (ev->key == UI_KEY_GREEN) {
        if (state == ST_OVER) {
            start_game();
            return true;
        }
        return false;
    }

    int dir = key_dir(ev->key);
    if (dir != DIR_NONE) {
        if (state == ST_OVER) {
            start_game();
            return true;
        }
        pac_want = dir;
    }
    return false;
}

static void enter(void *arg)
{
    (void)arg;
    colours_init();
    start_game();
}

static void leave(void)
{
    ui_timer_stop();
}

const ui_screen_t game_pacman_screen = {
    .enter = enter,
    .leave = leave,
    .handle = handle,
    .draw = draw,
};
