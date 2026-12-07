/*
 * Pantalla de YSF / WIRES-X.
 * Accesible con * en una pantalla VFO/Canal en modo YSF.
 *
 * Usa los widgets de la UI moderna (docs/ui-design.md): barra de titulo, filas
 * de lista de dos lineas y barra de teclas. Muestra la lista de salas que
 * manda el gateway (20 por pagina), permite conectarse con 1 / OK y
 * desconectarse.
 *
 * La respuesta ALL llega por radio (otra tarea) mientras el framework dibuja
 * el cuadro en varias pasadas (una por ventana): la pantalla toma una copia de
 * wx una vez por cuadro (ysf_wiresx_snapshot()) y dibuja siempre esa copia, o
 * las ventanas no coinciden y queda la pantalla anterior debajo.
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
#include "systime.h"

#define WX_REFRESH_MS 250

#define WX_ROWS      LIST_VIEW_ROWS2      /* filas de dos lineas visibles */
#define CARD_Y       (WIDGET_MAIN_TOP + 10)
#define CARD_H       104
#define FOOTER_Y     263

static wx_snapshot_t snap;
static uint32_t snap_frame;
static bool snap_ok;
static bool send_failed;  /* el ultimo comando no se pudo mandar (PTT ocupado...) */

/* Copia de los datos una vez por cuadro: las pasadas de dibujo del mismo
   cuadro (ui.c) ven todas lo mismo. */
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

static int page_count(uint16_t total)
{
    int pages = ((int)total + WX_LIST_PER_PAGE - 1) / WX_LIST_PER_PAGE;

    return (pages > 0) ? pages : 1;
}

/* Nombre de la sala sin los espacios de relleno del gateway */
static void host_name(const wx_host_t *h, char *out, size_t size)
{
    snprintf(out, size, "%.*s", WX_ROOM_NAME_LEN, (const char *)h->name);
    size_t n = strlen(out);
    while ((n > 0) && (out[n - 1] == ' ')) {
        out[--n] = '\0';
    }
    if (n == 0) {
        snprintf(out, size, "Sala %.*s", WX_ROOM_ID_LEN, (const char *)h->id);
    }
}

static void enter(void *arg)
{
    int32_t *selected = ui_state();
    wx_state_t st;

    (void)arg;
    snap_ok = false;
    send_failed = false;
    /* Invalida el cuadro: al entrar se dibuja entero para no dejar fantasmas
       de la pantalla anterior debajo. */
    fb_invalidate();

    st = ysf_wiresx_state();
    if (((st != WX_LIST) && (st != WX_LINKED) && (st != WX_CONNECTING) && (st != WX_DISCONNECTING)) ||
        ((st == WX_LIST) && (wx.list_count == 0))) {
        /* Pedir la lista de hosts al gateway.
           Si falla (PTT ocupado, DTMF pendiente...), send_failed se muestra
           en pantalla y el usuario puede reintentar entrando de nuevo o
           pulsando 1. No se reintenta solo para no colgar el radio. */
        send_failed = !ysf_wiresx_list_request();
    }
    if (wx.list_count == 0) {
        *selected = 0;
    } else if (*selected >= wx.list_count) {
        *selected = wx.list_count - 1;
    }
    ui_timer_start(WX_REFRESH_MS);
}

static void leave(void)
{
    /* Al salir, invalida: la pantalla de atras (canal/VFO) se dibuja entero
       y no quedan fantasmas de Wires-X. */
    fb_invalidate();
}

/* Mueve la seleccion; al pasar del ultimo (o antes del primero) cambia de
   pagina del gateway. */
static void move(int step)
{
    int32_t *selected = ui_state();
    int count = wx.list_count;

    if (count <= 0) {
        return;
    }
    if (step > 0) {
        if (*selected < (count - 1)) {
            (*selected)++;
        } else if (((int)wx.list_page + 1) < page_count(wx.list_total) && ysf_wiresx_list_next()) {
            *selected = 0;
        } else {
            *selected = 0;
        }
    } else {
        if (*selected > 0) {
            (*selected)--;
        } else if ((wx.list_page > 0) && ysf_wiresx_list_prev()) {
            *selected = 0;
        } else {
            *selected = count - 1;
        }
    }
}

/* 1 / OK: conectar a la sala elegida, desconectar, o pedir la lista */
static void action(void)
{
    wx_state_t st = ysf_wiresx_state();

    if (st == WX_LINKED) {
        send_failed = !ysf_wiresx_disconnect();
    } else if ((st == WX_LIST) && (wx.list_count > 0)) {
        int32_t *selected = ui_state();

        if ((*selected >= 0) && (*selected < wx.list_count)) {
            uint8_t room_id[WX_ROOM_ID_LEN];

            memcpy(room_id, (const void *)wx.list[*selected].id, WX_ROOM_ID_LEN);
            send_failed = !ysf_wiresx_connect(room_id);
        }
    } else {
        send_failed = !ysf_wiresx_list_request();
    }
}

static bool handle(const ui_event_t *ev)
{
    ysf_wiresx_tick(systime_get_ms());

    if (ev->type == UI_EVENT_TIMER) {
        ui_timer_start(WX_REFRESH_MS);
        return true;
    }

    if ((ev->type == UI_EVENT_KEY_PRESS) || (ev->type == UI_EVENT_KEY_REPEAT)) {
        if (ev->key == UI_KEY_DOWN) {
            move(+1);
            return true;
        }
        if (ev->key == UI_KEY_UP) {
            move(-1);
            return true;
        }
    }

    if (ev->type == UI_EVENT_KEY_RELEASE) {
        if (ev->long_press) {
            return false;
        }
        if ((ev->key == UI_KEY_1) || (ev->key == UI_KEY_GREEN)) {
            action();
            return true;
        }
        /* SK1 / SK2 (las laterales debajo del PTT): cambian de pagina de hosts. */
        if (ev->key == UI_KEY_SK1) {
            if (ysf_wiresx_list_prev()) {
                *ui_state() = 0;
            }
            return true;
        }
        if (ev->key == UI_KEY_SK2) {
            if (((int)wx.list_page + 1) < page_count(wx.list_total) && ysf_wiresx_list_next()) {
                *ui_state() = 0;
            }
            return true;
        }
        if (ev->key == UI_KEY_RIGHT) {
            if (((int)wx.list_page + 1) < page_count(wx.list_total) && ysf_wiresx_list_next()) {
                *ui_state() = 0;
            }
            return true;
        }
        if (ev->key == UI_KEY_LEFT) {
            if (ysf_wiresx_list_prev()) {
                *ui_state() = 0;
            }
            return true;
        }
        if (ev->key == UI_KEY_3) {
            ui_pop();
            return true;
        }
    }

    list_handle_back(ev); /* tecla roja: volver; mantenida: inicio */
    return false;
}

/* La etiqueta de la tecla izquierda segun el estado */
static const char *action_label(const wx_snapshot_t *v)
{
    if (v->state == WX_LINKED) {
        return "Desconectar";
    }
    return "Conectar";
}

static void draw_rows(const wx_snapshot_t *v, int32_t selected)
{
    for (int row = 0; row < WX_ROWS; row++) {
        int index = list_row_index(row, selected, v->list_count);
        list_view_row_t data;
        char name[WX_ROOM_NAME_LEN + 1];
        char sub[40];
        char act[4];

        if (index < 0) {
            break;
        }
        host_name(&v->list[index], name, sizeof(name));
        memcpy(act, v->list[index].activity, 3);
        act[3] = '\0';
        snprintf(sub, sizeof(sub), "ID %.*s   activos %s", WX_ROOM_ID_LEN,
                 (const char *)v->list[index].id, act);

        memset(&data, 0, sizeof(data));
        data.icon = ICONS_TALKGROUP;
        data.name = name;
        data.sub = sub;
        data.selected = (index == selected);
        list_view_draw_row2(LIST_VIEW_TOP + (row * LIST_VIEW_ROW2_HEIGHT), &data);
    }
}

static void draw_linked(const wx_snapshot_t *v)
{
    char name[WX_ROOM_NAME_LEN + 1];
    char line[32];
    int32_t x = WIDGET_SAFE + 14;
    int32_t width = FB_WIDTH - (2 * x);

    snprintf(name, sizeof(name), "%.*s", WX_ROOM_NAME_LEN, v->room_name);
    size_t n = strlen(name);
    while ((n > 0) && (name[n - 1] == ' ')) {
        name[--n] = '\0';
    }
    if (n == 0) {
        snprintf(name, sizeof(name), "Sala %.*s", WX_ROOM_ID_LEN, (const char *)v->room_id);
    }

    card_draw(CARD_Y, CARD_Y + CARD_H, CARD_RADIUS, true, theme_colour(THEME_COLOUR_RX));
    draw_text(x, CARD_Y + 12, "Conectado", &font_roboto14, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_LABEL);
    draw_text_fitted(x, CARD_Y + 32, name, &font_roboto20, width, THEME_COLOUR_TEXT);
    snprintf(line, sizeof(line), "Sala %.*s", WX_ROOM_ID_LEN, (const char *)v->room_id);
    draw_text(x, CARD_Y + 66, line, &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_SECOND);
}

static void draw(void)
{
    const wx_snapshot_t *v = view();
    int32_t selected = *ui_state();
    char position[24];
    char buffer[64];

    /* Posicion en la lista (como las demas listas) */
    position[0] = '\0';
    if ((v->state == WX_LIST) && (v->list_count > 0)) {
        snprintf(position, sizeof(position), "%d/%d", (int)(selected + 1), (int)v->list_count);
    }
    bars_draw_title(text(TEXT_KEY_YSF_MENU), (position[0] != '\0') ? position : NULL);
    bars_draw_keys(action_label(v), text(TEXT_UI_BACK));

    switch (v->state) {
        case WX_LINKED:
            draw_linked(v);
            break;

        case WX_LIST:
            if (v->list_count > 0) {
                draw_rows(v, selected);
                snprintf(buffer, sizeof(buffer), "Pag. %u/%u   %u salas",
                         (unsigned)(v->list_page + 1), (unsigned)page_count(v->list_total),
                         (unsigned)v->list_total);
                draw_text(WIDGET_SAFE, FOOTER_Y, buffer, &font_roboto14, FONT_ALIGN_LEFT,
                          THEME_COLOUR_TEXT_SECOND);
            } else if (v->rx_direct_ok || (v->rx_frames > 0)) {
                snprintf(buffer, sizeof(buffer), "t:%u L:%u s:%u/%u", (unsigned)v->rx_frames,
                         (unsigned)v->dbg_len, (unsigned)v->list_count, (unsigned)v->list_total);
                list_view_draw_text(text(TEXT_LIST_EMPTY), buffer, THEME_COLOUR_TEXT_LABEL);
            } else {
                list_view_draw_text("Cargando lista ...", (send_failed ? "No se pudo enviar" : NULL),
                                    THEME_COLOUR_TEXT_LABEL);
            }
            break;

        case WX_CONNECTING:
            list_view_draw_text("Conectando ...", NULL, THEME_COLOUR_TEXT_LABEL);
            break;

        case WX_DISCONNECTING:
            list_view_draw_text("Desconectando ...", NULL, THEME_COLOUR_TEXT_LABEL);
            break;

        case WX_TIMEOUT:
            if (v->rx_frames > 0) {
                snprintf(buffer, sizeof(buffer), "t:%u L:%u s:%u/%u", (unsigned)v->rx_frames,
                         (unsigned)v->dbg_len, (unsigned)v->list_count, (unsigned)v->list_total);
            } else {
                snprintf(buffer, sizeof(buffer), "h:%02X%02X%02X%02X b28:%02X",
                         (unsigned)v->dbg_hdr[0], (unsigned)v->dbg_hdr[1], (unsigned)v->dbg_hdr[2],
                         (unsigned)v->dbg_hdr[3], (unsigned)v->dbg_28);
            }
            list_view_draw_text("Sin respuesta", buffer, THEME_COLOUR_TEXT_LABEL);
            break;

        case WX_REFUSED:
            list_view_draw_text("Sala no disponible", "1 = reintentar", THEME_COLOUR_TEXT_LABEL);
            break;

        case WX_IDLE:
        default:
            list_view_draw_text("Desconectado", (send_failed ? "No se pudo enviar" : "1 = pedir lista"),
                                THEME_COLOUR_TEXT_LABEL);
            break;
    }
}

const ui_screen_t ysf_wiresx_screen = {
    .enter = enter,
    .leave = leave,
    .handle = handle,
    .draw = draw,
};
