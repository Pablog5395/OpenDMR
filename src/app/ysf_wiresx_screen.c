/*
 * Pantalla extra de YSF / WIRES-X.
 * Accesible con doble toque de * (KEYMAP_YSF_MENU) en una pantalla VFO/Canal en modo YSF.
 * Muestra estado, lista de hosts (solo las que entran en pantalla, aprox 10) y permite
 * conectar/desconectar. LEFT/RIGHT piden la pagina anterior/siguiente al gateway.
 */

#include <stdio.h>
#include <string.h>
#include "widgets.h"
#include "draw.h"
#include "fonts.h"
#include "text.h"
#include "ysf_wiresx.h"
#include "ysf_wiresx_screen.h"
#include "ysf_radio.h"
#include "systime.h"

#define STATUS_Y  64
#define INFO2_Y   88
#define LIST_Y    110
#define ROW_H     22
#define HINT_Y    248

/* Cuantas filas entran en pantalla: espacio entre LIST_Y y HINT_Y, menos margen */
#define ROWS_ON_SCREEN  ((HINT_Y - LIST_Y) / ROW_H)   /* ~6 filas */

/* Refresco periodico: el listado llega por radio (otra tarea) y hay que
   repintar y comprobar timeouts aunque el usuario no pulse nada. */
#define WX_REFRESH_MS   250

static int selected = 0;          /* fila seleccionada relativa a la pantalla (0..rows-1) */
static int scroll_offset = 0;     /* indice del primer host mostrado en pantalla */
static bool shown = false;
static char status_msg[48];       /* mensaje de feedback temporal (conectando, ok, error) */
static uint32_t status_msg_ms = 0; /* tiempo del mensaje */

static const char *state_text(wx_state_t s)
{
    switch (s) {
        case WX_IDLE:         return "Desconectado";
        case WX_LINKED:       return "Conectado";
        case WX_CONNECTING:   return "Conectando ...";
        case WX_DISCONNECTING:return "Desconectando ...";
        case WX_LIST:         return "Lista de hosts";
        case WX_TIMEOUT:      return "Tiempo agotado";
        case WX_REFUSED:      return "Rechazado";
        default:              return "?";
    }
}

/* Numero de filas realmente visibles en pantalla */
static int visible_rows(void)
{
    int n = ROWS_ON_SCREEN;
    if (n <= 0) n = 1;
    if (n > WX_LIST_PER_PAGE) n = WX_LIST_PER_PAGE;
    return n;
}

static void show_send_result(bool ok)
{
    if (ok) {
        snprintf(status_msg, sizeof(status_msg), "Solicitando hosts ...");
    } else {
        const char *why = ysf_radio_wx_block_reason();
        snprintf(status_msg, sizeof(status_msg), "Error: %s", why ? why : "no se pudo");
    }
    status_msg_ms = systime_get_ms();
}

static void enter(void *arg)
{
    shown = true;
    selected = 0;
    scroll_offset = 0;
    /* Siempre pedimos la lista de hosts al entrar al menu, salvo que ya
       tengamos una lista valida (WX_LIST con datos). Si quedamos en
       TIMEOUT/REFUSED de una sesion anterior, volvemos a pedirla. */
    wx_state_t st = ysf_wiresx_state();
    if (st != WX_LIST || wx.list_count == 0) {
        show_send_result(ysf_wiresx_list_request());
    }
    /* La respuesta del gateway llega de forma asincrona: refrescamos la
       pantalla periodicamente para verla y para detectar el timeout. */
    ui_timer_start(WX_REFRESH_MS);
}

static void leave(void)
{
    shown = false;
}

/* Baja la seleccion una fila; si llegamos al final de lo visible, pedimos pagina siguiente */
static void scroll_down(void)
{
    int rows = visible_rows();
    int last_index = scroll_offset + rows - 1;
    if (last_index >= wx.list_count - 1) {
        /* ya estamos al final de esta pagina: pedir siguiente */
        ysf_wiresx_list_next();
        scroll_offset = 0;
        selected = 0;
        return;
    }
    if (selected < rows - 1) {
        selected++;
    } else {
        scroll_offset++;
        /* selected se mantiene en la ultima fila visible */
    }
}

/* Sube la seleccion una fila; si llegamos al principio, pedimos pagina anterior */
static void scroll_up(void)
{
    if (selected > 0) {
        selected--;
    } else if (scroll_offset > 0) {
        scroll_offset--;
    } else {
        /* ya estamos al principio: pedir pagina anterior */
        wx.list_page = 0;
        ysf_wiresx_list_request();
        scroll_offset = 0;
        selected = 0;
    }
}

static bool handle(const ui_event_t *ev)
{
    ysf_wiresx_tick(systime_get_ms());

    /* Timer de refresco: repinta (la lista pudo llegar) y lo relanza. */
    if (ev->type == UI_EVENT_TIMER) {
        ui_timer_start(WX_REFRESH_MS);
        return true;
    }

    /* Tecla derecha (Home/Back) mantenida: volver al inicio. */
    if (ev->type == UI_EVENT_KEY_LONG && ev->key == UI_KEY_RED) {
        ui_home();
        return true;
    }

    if (ev->type == UI_EVENT_KEY_RELEASE) {
        /* Tecla derecha (Home/Back): volver atras. */
        if (ev->key == UI_KEY_RED && !ev->long_press) {
            ui_pop();
            return true;
        }
        /* SK1 / SK2 (botones laterales): navegacion arriba / abajo */
        if (ev->key == UI_KEY_SK1) {
            scroll_up();
            return true;
        }
        if (ev->key == UI_KEY_SK2) {
            scroll_down();
            return true;
        }
        /* Tecla 1 = hace lo mismo que GREEN (conectar / desconectar / pedir lista) */
        if (ev->key == UI_KEY_1) {
            wx_state_t st = ysf_wiresx_state();
            bool ok = false;
            if (st == WX_LIST && wx.list_count > 0) {
                int real_index = scroll_offset + selected;
                if (real_index < wx.list_count) {
                    uint8_t room_id[WX_ROOM_ID_LEN];
                    memcpy(room_id, wx.list[real_index].id, WX_ROOM_ID_LEN);
                    ok = ysf_wiresx_connect(room_id);
                    if (ok) {
                        snprintf(status_msg, sizeof(status_msg), "Conectando ...");
                    } else {
                        snprintf(status_msg, sizeof(status_msg), "Error: ocupado");
                    }
                } else {
                    snprintf(status_msg, sizeof(status_msg), "Error: sin sala");
                }
            } else if (st == WX_LINKED) {
                ok = ysf_wiresx_disconnect();
                if (ok) {
                    snprintf(status_msg, sizeof(status_msg), "Desconectando ...");
                } else {
                    snprintf(status_msg, sizeof(status_msg), "Error: ocupado");
                }
            } else if (st == WX_IDLE || st == WX_TIMEOUT || st == WX_REFUSED ||
                       (st == WX_LIST && wx.list_count == 0)) {
                show_send_result(ysf_wiresx_list_request());
            } else {
                snprintf(status_msg, sizeof(status_msg), "Seleccione una sala");
            }
            status_msg_ms = systime_get_ms();
            return true;
        }
        /* Tecla 3 = hace lo mismo que RED (volver atras) */
        if (ev->key == UI_KEY_3) {
            ui_pop();
            return true;
        }
        if (ev->key == UI_KEY_UP) {
            scroll_up();
            return true;
        }
        if (ev->key == UI_KEY_DOWN) {
            scroll_down();
            return true;
        }
        if (ev->key == UI_KEY_RIGHT) {
            ysf_wiresx_list_next();
            scroll_offset = 0;
            selected = 0;
            return true;
        }
        if (ev->key == UI_KEY_LEFT) {
            wx.list_page = 0;
            ysf_wiresx_list_request();
            scroll_offset = 0;
            selected = 0;
            return true;
        }
    }
    return false;
}

static void draw_host_row(int y, int list_index, bool sel)
{
    if (list_index >= wx.list_count) return;
    wx_host_t h;
    memcpy(h.id, wx.list[list_index].id, sizeof(h.id));
    memcpy(h.name, wx.list[list_index].name, sizeof(h.name));
    memcpy(h.activity, wx.list[list_index].activity, sizeof(h.activity));
    char id_str[16];
    snprintf(id_str, sizeof(id_str), "%.*s", WX_ROOM_ID_LEN, (const char *)h.id);

    int32_t x = WIDGET_MARGIN + (sel ? 10 : 0);
    draw_text(x, y, id_str,
              sel ? &font_roboto17_bold : &font_roboto17,
              FONT_ALIGN_LEFT, sel ? THEME_COLOUR_WHITE : THEME_COLOUR_TEXT);

    draw_text(WIDGET_MARGIN + 70 + (sel ? 10 : 0), y, h.name,
              sel ? &font_roboto17_bold : &font_roboto17,
              FONT_ALIGN_LEFT, sel ? THEME_COLOUR_WHITE : THEME_COLOUR_TEXT);

    char act[8];
    snprintf(act, sizeof(act), "act:%.*s", 3, (const char *)h.activity);
    draw_text(FB_WIDTH - WIDGET_MARGIN - 60, y, act,
              &font_roboto17, FONT_ALIGN_RIGHT, THEME_COLOUR_TEXT_SECOND);

    if (sel) {
        draw_fill_rect(WIDGET_MARGIN, y - 2, 4, ROW_H, THEME_COLOUR_ACCENT);
    }
}

static void draw(void)
{
    /* El framework llama a draw() varias veces por frame (una para calcular
       las zonas cambiadas y luego una por cada ventana a refrescar). Cada
       llamada debe dibujar el MISMO cuadro: nada de throttling ni de cambiar
       estado aqui, o las ventanas se limpian y quedan en blanco. */
    uint32_t now = ui_frame_ms();
    wx_state_t st = ysf_wiresx_state();
    char buffer[96];

    /* Barras del UI nuevo: titulo arriba (tapa la barra de estado anterior) y
       teclas abajo (tapa la barra inferior anterior: nada queda "detras"). */
    bars_draw_title(text(TEXT_KEY_YSF_MENU), NULL);

    /* Estado actual en la linea de cabecera. */
    header_line_draw(HEADER_LINE_Y, state_text(st), NULL);

    /* Mensaje de feedback temporal (conectando, ok, error) */
    if (status_msg[0] != '\0' && (now - status_msg_ms) < 4000U) {
        draw_text(WIDGET_SAFE, STATUS_Y, status_msg,
                  &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_SECOND);
    } else {
        /* Diagnostico: por que no se puede enviar un comando WIRES-X, y cuantos
           comandos salieron (ok) y cuantos no pudieron keyear (err). */
        const char *why = ysf_radio_wx_block_reason();
        if (why) {
            snprintf(buffer, sizeof(buffer), "TX: %s", why);
        } else {
            snprintf(buffer, sizeof(buffer), "TX libre  ok:%u err:%u",
                     (unsigned)ysf_wx_tx_ok, (unsigned)ysf_wx_tx_fail);
        }
        draw_text(WIDGET_SAFE, STATUS_Y, buffer,
                  &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_SECOND);
        /* Diagnostico de recepcion: tramas Data FR de respuesta que llegaron,
           y salas parseadas de la ultima lista. */
        if (wx.rx_frames > 0) {
            snprintf(buffer, sizeof(buffer), "RX t:%u L:%u s:%u/%u",
                     (unsigned)wx.rx_frames, (unsigned)wx.dbg_len,
                     (unsigned)wx.list_count, (unsigned)wx.list_total);
        } else if (wx.rx_direct_ok) {
            snprintf(buffer, sizeof(buffer), "RX directo ok  salas:%u",
                     (unsigned)wx.list_count);
        } else {
            snprintf(buffer, sizeof(buffer), "RX: sin respuesta");
        }
        draw_text(WIDGET_SAFE, INFO2_Y, buffer,
                  &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_SECOND);
    }

    if (st == WX_LINKED) {
        snprintf(buffer, sizeof(buffer), "Sala: %.*s", WX_ROOM_ID_LEN, (const char *)wx.room_id);
        draw_text(WIDGET_SAFE, STATUS_Y, buffer,
                  &font_roboto17_bold, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT);
        snprintf(buffer, sizeof(buffer), "Nombre: %s", wx.room_name);
        draw_text(WIDGET_SAFE, INFO2_Y, buffer,
                  &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_SECOND);
    }

    if (st == WX_LIST) {
        int rows = visible_rows();
        int y = LIST_Y;
        for (int i = 0; i < rows; i++, y += ROW_H) {
            int list_index = scroll_offset + i;
            bool sel = (i == selected);
            draw_host_row(y, list_index, sel);
        }
        snprintf(buffer, sizeof(buffer), "Pagina %u   salas: %u   1=conectar",
                 wx.list_page + 1, wx.list_total);
        draw_text(WIDGET_SAFE, HINT_Y, buffer,
                  &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_SECOND);
    } else if (st == WX_TIMEOUT || st == WX_REFUSED) {
        draw_text(WIDGET_SAFE, LIST_Y, "Reintenta con 1",
                  &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_SECOND);
        /* Diagnostico: marcador (deberia ser 5D 46 5F 26) y byte 28 (0D) */
        snprintf(buffer, sizeof(buffer), "h:%02X%02X%02X%02X b28:%02X",
                 (unsigned)wx.dbg_hdr[0], (unsigned)wx.dbg_hdr[1],
                 (unsigned)wx.dbg_hdr[2], (unsigned)wx.dbg_hdr[3],
                 (unsigned)wx.dbg_28);
        draw_text(WIDGET_SAFE, LIST_Y + ROW_H, buffer,
                  &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_SECOND);
    } else if (st == WX_IDLE || st == WX_CONNECTING || st == WX_DISCONNECTING) {
        draw_text(WIDGET_SAFE, LIST_Y, "Esperando respuesta del gateway...",
                  &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_SECOND);
    }

    /* Barra inferior: la tecla derecha (Home/Back) vuelve. */
    bars_draw_keys(NULL, text(TEXT_UI_BACK));
}

const ui_screen_t ysf_wiresx_screen = {
    .enter = enter,
    .leave = leave,
    .handle = handle,
    .draw = draw,
};
