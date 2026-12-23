/*
 * Pantalla de YSF / WIRES-X (minimal).
 *
 * Usa los widgets de la UI moderna: barra de titulo, filas de lista y barra de
 * teclas. Muestra el estado actual de WIRES-X (desconectado, conectando,
 * conectado, etc.) y permite conectarse a una sala por su ID de 5 digitos o
 * desconectarse.
 *
 * La respuesta del gateway llega por radio (otra tarea) mientras el framework
 * dibuja el cuadro: la pantalla toma una copia de wx una vez por cuadro
 * (ysf_wiresx_snapshot()) y dibuja siempre esa copia.
 */

#include <stdio.h>
#include <string.h>
#include "widgets.h"
#include "draw.h"
#include "fonts.h"
#include "text.h"
#include "ui.h"
#include "list_screen.h"
#include "ysf_wiresx.h"
#include "ysf_wiresx_screen.h"
#include "ysf_radio.h"
#include "text_entry.h"
#include "systime.h"

#define WX_REFRESH_MS 250

#define CARD_Y       (WIDGET_MAIN_TOP + 10)
#define CARD_H       104
#define FOOTER_Y     263

static wx_snapshot_t snap;
static uint32_t snap_frame;
static bool snap_ok;
static bool send_failed;  /* el ultimo comando no se pudo mandar (PTT ocupado...) */

/* Entrada de ID de sala (5 digitos) para conectar */
static bool     entering_room;   /* escribiendo el ID de la sala */
static text_entry_t room_te;
static char     room_text[WX_ROOM_ID_LEN + 1];

static const wx_snapshot_t *view(void)
{
    uint32_t frame = ui_frame();

    if (!snap_ok || (snap_frame != frame)) {
        ysf_wiresx_snapshot(&snap);
        snap_frame = frame;
        snap_ok = true;
    }
    return &snap;
}

static const char *wx_state_name(wx_state_t st)
{
    switch (st) {
    case WX_IDLE:         return "Desconectado";
    case WX_CONNECTING:   return "Conectando...";
    case WX_LINKED:       return "Conectado";
    case WX_DISCONNECTING:return "Desconectando...";
    case WX_TIMEOUT:      return "Tiempo agotado";
    case WX_REFUSED:      return "Rechazado";
    default:              return "?";
    }
}

static void room_reset(void)
{
    room_text[0] = '\0';
    entering_room = false;
}

static void room_enter(void)
{
    text_entry_start(&room_te, room_text, sizeof(room_text), false);
    text_entry_letter_sets(&room_te);
    room_te.set = TEXT_ENTRY_UPPER;
    entering_room = true;
}

static void room_submit(void)
{
    text_entry_commit(&room_te);
    if (room_text[0] == '\0') {
        entering_room = false;
        return;
    }
    /* El ID de sala son 5 digitos */
    uint8_t room_id[WX_ROOM_ID_LEN];
    int n = 0;
    for (int i = 0; i < (int)strlen(room_text) && n < WX_ROOM_ID_LEN; i++) {
        if ((room_text[i] >= '0') && (room_text[i] <= '9')) {
            room_id[n++] = (uint8_t)room_text[i];
        }
    }
    if (n == WX_ROOM_ID_LEN) {
        ysf_wiresx_connect(room_id);
    }
    entering_room = false;
}

static void disconnect(void)
{
    ysf_wiresx_disconnect();
}

static const ui_custom_t room_entry = {
    .format = NULL, .select = room_enter, .change = NULL, .is_bool = false
};

/* Barra de teclas */
static void draw_hints(bool can_connect, bool can_disconnect)
{
    bars_hint_t ok = {BARS_KEY_MENU, text(can_connect ? TEXT_SMS_SEND : TEXT_UI_BACK), 0};
    bars_hint_t back = {BARS_KEY_BACK, text(TEXT_UI_BACK), 0};
    bars_draw_hints(can_connect ? &ok : NULL, NULL, can_disconnect ? &back : NULL);
}

static void draw_card(wx_state_t st)
{
    char buf[48];
    int32_t y = CARD_Y + 8;

    /* Estado */
    snprintf(buf, sizeof(buf), "%s", wx_state_name(st));
    draw_text_fitted(WIDGET_SAFE, y, buf, &font_roboto20, FB_WIDTH - (2 * WIDGET_SAFE),
                     THEME_COLOUR_TEXT);
    y += font_roboto20.line_height + 4;

    /* Sala */
    if ((st == WX_LINKED) || (st == WX_CONNECTING)) {
        snprintf(buf, sizeof(buf), "Sala: %.*s", WX_ROOM_ID_LEN, (const char *)snap.room_id);
        draw_text(WIDGET_SAFE, y, buf, &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_LABEL);
        y += font_roboto17.line_height + 2;
        if (snap.room_name[0]) {
            snprintf(buf, sizeof(buf), "Nombre: %.*s", WX_ROOM_NAME_LEN, snap.room_name);
            draw_text(WIDGET_SAFE, y, buf, &font_roboto14, FB_WIDTH - (2 * WIDGET_SAFE),
                      THEME_COLOUR_TEXT_DIM);
        }
    } else {
        snprintf(buf, sizeof(buf), "Ninguna");
        draw_text(WIDGET_SAFE, y, buf, &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_LABEL);
    }
}

static void draw(void)
{
    const wx_snapshot_t *s = view();
    wx_state_t st = s->state;

    char title[32];
    snprintf(title, sizeof(title), "%s", text(TEXT_KEY_YSF_MENU));
    bars_draw_title(title, NULL);
    bars_draw_keys(NULL, NULL); /* se actualiza abajo */

    draw_card(st);

    bool can_connect = (st == WX_IDLE) || (st == WX_TIMEOUT) || (st == WX_REFUSED);
    bool can_disconnect = (st == WX_LINKED) || (st == WX_CONNECTING);
    draw_hints(can_connect, can_disconnect);
}

static bool handle(const ui_event_t *ev)
{
    bool press = (ev->type == UI_EVENT_KEY_PRESS);

    if (ev->type == UI_EVENT_TIMER) {
        ui_timer_start(WX_REFRESH_MS);
        return true;
    }
    if (ev->type == UI_EVENT_DATA) {
        return true;
    }

    /* Si estamos entrando el ID de la sala, delegamos en text_entry */
    if (entering_room) {
        if (text_entry_handle(&room_te, ev)) {
            return true;
        }
        if (press && (ev->key == UI_KEY_GREEN)) {
            room_submit();
            return true;
        }
        if (press && (ev->key == UI_KEY_RED)) {
            entering_room = false;
            return true;
        }
        list_handle_back(ev);
        return false;
    }

    wx_state_t st = view()->state;

    if (press && (ev->key == UI_KEY_GREEN)) {
        if ((st == WX_IDLE) || (st == WX_TIMEOUT) || (st == WX_REFUSED)) {
            room_enter();
        }
        return true;
    }
    if (press && (ev->key == UI_KEY_RED)) {
        if ((st == WX_LINKED) || (st == WX_CONNECTING)) {
            disconnect();
        } else {
            list_handle_back(ev);
        }
        return true;
    }
    list_handle_back(ev);
    return false;
}

static void enter(void *arg)
{
    (void)arg;
    snap_ok = false;
    send_failed = false;
    room_reset();
    ysf_wiresx_init();
    ui_timer_start(WX_REFRESH_MS);
}

static void leave(void)
{
    entering_room = false;
}

const ui_screen_t ysf_wiresx_screen = {
    .enter = enter,
    .leave = leave,
    .handle = handle,
    .draw = draw,
};
