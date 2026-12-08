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
#include "text_entry.h"
#include "systime.h"

#define WX_REFRESH_MS 250

#define WX_QUERY_MAX   12   /* letras de la consulta de busqueda */
#define WX_SEARCH_MAX  40   /* coincidencias guardadas del recorrido */

#define WX_ROWS      LIST_VIEW_ROWS2      /* filas de dos lineas visibles */
#define CARD_Y       (WIDGET_MAIN_TOP + 10)
#define CARD_H       104
#define FOOTER_Y     263

static wx_snapshot_t snap;
static uint32_t snap_frame;
static bool snap_ok;
static bool send_failed;  /* el ultimo comando no se pudo mandar (PTT ocupado...) */

/* Busqueda por subcadena del nombre EN EL GATEWAY (comando SEARCH): una sola
   consulta devuelve las coincidencias (20 por pagina). */
static bool     search_entry;          /* escribiendo la consulta */
static text_entry_t search_te;
static char     search_query[WX_QUERY_MAX + 1];
static bool     search_scan;           /* consultando al gateway */
static bool     search_waiting;        /* pedimos la busqueda y esperamos */
static bool     search_more;           /* pidiendo mas paginas de la misma busqueda */
static uint8_t  search_page;           /* pagina de resultados pedida */
static uint16_t search_total;          /* coincidencias totales (wx.list_total) */
static bool     search_done;           /* mostrando los resultados */
static bool     search_failed;         /* no respondio */
static wx_host_t search_results[WX_SEARCH_MAX];
static uint8_t  search_count;
static int32_t  search_selected;
static uint32_t search_page_ms;        /* cuando se pidio la consulta */
static uint8_t  search_tries;          /* reintentos */
static bool     search_after_unlink;   /* desconectar antes de buscar */
static uint32_t search_unlink_ms;      /* cuando se pidio el UNLINK */

#define WX_PAGE_TIMEOUT_MS 4000        /* por consulta; si no llega, reintenta una vez */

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

static void search_reset(void)
{
    search_entry = false;
    search_scan = false;
    search_waiting = false;
    search_more = false;
    search_done = false;
    search_failed = false;
    search_page = 0;
    search_total = 0;
    search_count = 0;
    search_selected = 0;
    search_tries = 0;
    search_after_unlink = false;
    search_query[0] = '\0';
}

/* Izquierda: abrir el teclado para escribir la consulta. */
static void search_start(void)
{
    search_reset();
    search_entry = true;
    text_entry_start(&search_te, search_query, WX_QUERY_MAX, false);
    ui_timer_start(WX_REFRESH_MS);
}

/* Verde/OK escribiendo: pedir la busqueda al gateway (comando SEARCH). */
static void search_begin(void)
{
    search_entry = false;
    if (search_query[0] == '\0') {
        return; /* nada que buscar */
    }
    search_scan = true;
    search_waiting = false;
    search_more = false;
    search_done = false;
    search_failed = false;
    search_page = 0;
    search_total = 0;
    search_count = 0;
    search_selected = 0;
    search_tries = 0;
    if (ysf_wiresx_state() == WX_LINKED) {
        /* El gateway no contesta SEARCH mientras estamos en una sala: desconectar primero. */
        if (ysf_wiresx_disconnect()) {
            search_after_unlink = true;
            search_unlink_ms = systime_get_ms();
        }
    } else if (ysf_wiresx_search(search_query, 0)) {
        search_waiting = true;
        search_page_ms = systime_get_ms();
    }
    ui_timer_start(WX_REFRESH_MS);
}

/* Agregar las salas de la pagina recibida a los resultados. */
static void search_collect(void)
{
    if (!search_more) {
        search_count = 0; /* primera pagina: empezar de cero */
    }
    for (int i = 0; (i < wx.list_count) && (search_count < WX_SEARCH_MAX); i++) {
        search_results[search_count++] = wx.list[i];
    }
    search_total = wx.list_total;
}

/* Un paso de la consulta: si no hay pedido en curso, lo manda; cuando llega la
   respuesta, junta las coincidencias y muestra los resultados. */
static void search_step(void)
{
    wx_state_t st;

    if (!search_scan) {
        return;
    }
    if (search_after_unlink) {
        if ((ysf_wiresx_state() == WX_DISCONNECTING) &&
            ((systime_get_ms() - search_unlink_ms) < WX_PAGE_TIMEOUT_MS)) {
            return; /* esperando el UNLINK */
        }
        search_after_unlink = false; /* listo, o el gateway no contesto: buscar igual */
    }
    if (!search_waiting) {
        if (ysf_wiresx_search(search_query, search_page)) {
            search_waiting = true;
            search_page_ms = systime_get_ms();
            search_tries = 0;
        }
        return;
    }
    st = ysf_wiresx_state();
    /* La respuesta llego: la lista trae solo las coincidencias de esta pagina. */
    if ((st == WX_LIST) && (wx.list_page == search_page) && ((wx.list_count > 0) || !wx.rx_all)) {
        search_waiting = false;
        search_collect();
        search_more = false;
        search_scan = false;
        search_done = true;
        return;
    }
    /* Sin respuesta: reintentar una vez; si no, cortar con lo que haya. */
    if ((systime_get_ms() - search_page_ms) >= WX_PAGE_TIMEOUT_MS) {
        if (search_tries < 1) {
            search_tries++;
            if (ysf_wiresx_search(search_query, search_page)) {
                search_page_ms = systime_get_ms();
            }
        } else {
            search_failed = true;
            search_scan = false;
            search_done = true;
        }
    }
}

/* Desde los resultados: pedir la pagina siguiente de la misma busqueda. */
static void search_more_begin(void)
{
    if (search_count >= search_total) {
        return;
    }
    search_page++;
    search_more = true;
    search_scan = true;
    search_done = false;
    search_failed = false;
    search_tries = 0;
    if (ysf_wiresx_search(search_query, search_page)) {
        search_waiting = true;
        search_page_ms = systime_get_ms();
    }
    ui_timer_start(WX_REFRESH_MS);
}

static void connect_result(void)
{
    if ((search_count > 0) && (search_selected >= 0) && (search_selected < search_count)) {
        uint8_t room_id[WX_ROOM_ID_LEN];

        memcpy(room_id, (const void *)search_results[search_selected].id, WX_ROOM_ID_LEN);
        send_failed = !ysf_wiresx_connect(room_id);
        search_reset();
    }
}

static void enter(void *arg)
{
    int32_t *selected = ui_state();
    wx_state_t st;

    (void)arg;
    snap_ok = false;
    send_failed = false;
    search_reset();
    /* La pantalla anterior puede tener cualquier cosa debajo: el primer cuadro
       de esta se dibuja entero (una vez por entrada, no cada cuadro). */
    fb_invalidate();

    st = ysf_wiresx_state();
    if ((st != WX_LIST) && (st != WX_LINKED) && (st != WX_CONNECTING) && (st != WX_DISCONNECTING)) {
        /* Sin lista (o con un intento fallido anterior): pedirla de nuevo. */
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
    /* nada: el estado queda en el servicio para volver a entrar sin pedirla */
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
        if (search_entry) {
            text_entry_handle(&search_te, ev);
        }
        if (search_scan) {
            search_step();
        }
        ui_timer_start(WX_REFRESH_MS);
        return true;
    }

    /* Escribiendo la consulta: el teclado T9 la maneja; Verde busca, Rojo cancela. */
    if (search_entry) {
        if ((ev->type == UI_EVENT_KEY_LONG) && (ui_key_digit(ev->key) >= 0)) {
            text_entry_put_digit(&search_te, ui_key_digit(ev->key)); /* mantener: el numero */
            return true;
        }
        if (ev->type == UI_EVENT_KEY_RELEASE) {
            if (!ev->long_press && ((ev->key == UI_KEY_GREEN) || (ev->key == UI_KEY_1))) {
                text_entry_commit(&search_te); /* toma la ultima letra tocada */
                search_begin();
                return true;
            }
            if (ev->key == UI_KEY_RED) {
                if (ev->long_press || (search_query[0] == '\0')) {
                    search_entry = false; /* mantener Rojo, o nada escrito: salir del teclado */
                } else {
                    /* Rojo corto: borrar el caracter anterior al cursor */
                    ui_event_t del = {.type = UI_EVENT_KEY_PRESS, .key = UI_KEY_LEFT,
                                      .modifiers = UI_MODIFIER_SK2};

                    text_entry_handle(&search_te, &del);
                }
                return true;
            }
        }
        return text_entry_handle(&search_te, ev);
    }

    /* Consultando al gateway: solo se puede cancelar. */
    if (search_scan) {
        if ((ev->type == UI_EVENT_KEY_RELEASE) && !ev->long_press && (ev->key == UI_KEY_RED)) {
            search_reset();
            return true;
        }
        return true;
    }

    /* Resultados: flechas para elegir, Verde conecta, Rojo/Izquierda vuelven. */
    if (search_done) {
        if ((ev->type == UI_EVENT_KEY_PRESS) || (ev->type == UI_EVENT_KEY_REPEAT)) {
            if (ev->key == UI_KEY_LEFT) {
                search_start(); /* P1: nueva busqueda */
                return true;
            }
            if ((ev->key == UI_KEY_DOWN) && (search_selected < (search_count - 1))) {
                search_selected++;
                return true;
            }
            if ((ev->key == UI_KEY_UP) && (search_selected > 0)) {
                search_selected--;
                return true;
            }
            return true;
        }
        if ((ev->type == UI_EVENT_KEY_RELEASE) && !ev->long_press) {
            if ((ev->key == UI_KEY_GREEN) || (ev->key == UI_KEY_1)) {
                connect_result();
                return true;
            }
            if ((ev->key == UI_KEY_RIGHT) || (ev->key == UI_KEY_SK2)) {
                search_more_begin(); /* pagina siguiente de la busqueda */
                return true;
            }
            if (ev->key == UI_KEY_RED) {
                search_reset();
                return true;
            }
        }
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

    if ((ev->type == UI_EVENT_KEY_PRESS) && (ev->key == UI_KEY_LEFT)) {
        search_start(); /* P1: abrir el teclado de busqueda */
        return true;
    }
    if (ev->type == UI_EVENT_KEY_RELEASE) {
        if (ev->long_press) {
            return false;
        }
        if ((ev->key == UI_KEY_1) || (ev->key == UI_KEY_GREEN)) {
            action();
            return true;
        }
        /* Paginas: SK1 anterior, SK2 siguiente, flecha derecha siguiente. */
        if ((ev->key == UI_KEY_RIGHT) || (ev->key == UI_KEY_SK2)) {
            if (((int)wx.list_page + 1) < page_count(wx.list_total) && ysf_wiresx_list_next()) {
                *ui_state() = 0;
            }
            return true;
        }
        if (ev->key == UI_KEY_SK1) {
            if (ysf_wiresx_list_prev()) {
                *ui_state() = 0;
            }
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

static void draw_search_entry(void)
{
    char shown[WX_QUERY_MAX + 3];
    int32_t pos = search_te.pos;
    int32_t len = (int32_t)strlen(search_query);

    if (pos < 0) {
        pos = 0;
    }
    if (pos > len) {
        pos = len;
    }
    snprintf(shown, sizeof(shown), "%.*s|%s", (int)pos, search_query, &search_query[pos]);

    bars_draw_title("Buscar salas", NULL);
    bars_draw_keys("Buscar", text(TEXT_UI_BACK));
    draw_text(WIDGET_SAFE + 2, LIST_VIEW_TOP + 12, shown, &font_roboto24_bold, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT);
    draw_fill_rect(WIDGET_SAFE + 2, LIST_VIEW_TOP + 46, FB_WIDTH - (2 * WIDGET_SAFE) - 4, 2, THEME_COLOUR_ACCENT);
    draw_text_fitted(WIDGET_SAFE, FOOTER_Y + 4,
                     "0-9 letras (mant. = num.)  Rojo: borra/sale  Verde: buscar",
                     &font_roboto14, FB_WIDTH - (2 * WIDGET_SAFE), THEME_COLOUR_TEXT_LABEL);
}

static void draw_search_scan(void)
{
    char line[48];

    if (search_after_unlink) {
        bars_draw_title("Buscando", NULL);
        bars_draw_keys("Cancelar", text(TEXT_UI_BACK));
        list_view_draw_text("Desconectando ...", "para buscar en el gateway", THEME_COLOUR_TEXT_LABEL);
        return;
    }
    snprintf(line, sizeof(line), "buscando \"%s\"", search_query);
    bars_draw_title("Buscando", NULL);
    bars_draw_keys("Cancelar", text(TEXT_UI_BACK));
    list_view_draw_text("Consultando al gateway ...", line, THEME_COLOUR_TEXT_LABEL);
}

static void draw_search_results(void)
{
    char position[24];
    char footer[48];

    position[0] = '\0';
    if (search_count > 0) {
        snprintf(position, sizeof(position), "%d/%d", (int)(search_selected + 1), (int)search_count);
    }
    bars_draw_title("Resultados", (position[0] != '\0') ? position : NULL);
    bars_draw_keys("Conectar", text(TEXT_UI_BACK));

    if (search_count == 0) {
        list_view_draw_text(search_failed ? "Busqueda incompleta" : "Sin resultados",
                            "Izq = nueva busqueda", THEME_COLOUR_TEXT_LABEL);
        return;
    }
    for (int row = 0; row < WX_ROWS; row++) {
        int index = list_row_index(row, search_selected, search_count);
        list_view_row_t data;
        char name[WX_ROOM_NAME_LEN + 1];
        char sub[40];
        char act[4];

        if (index < 0) {
            break;
        }
        host_name(&search_results[index], name, sizeof(name));
        memcpy(act, search_results[index].activity, 3);
        act[3] = '\0';
        snprintf(sub, sizeof(sub), "ID %.*s   activos %s", WX_ROOM_ID_LEN,
                 (const char *)search_results[index].id, act);

        memset(&data, 0, sizeof(data));
        data.icon = ICONS_TALKGROUP;
        data.name = name;
        data.sub = sub;
        data.selected = (index == search_selected);
        list_view_draw_row2(LIST_VIEW_TOP + (row * LIST_VIEW_ROW2_HEIGHT), &data);
    }
    if (search_count < search_total) {
        snprintf(footer, sizeof(footer), "%u de %u   Der = mas", (unsigned)search_count, (unsigned)search_total);
    } else {
        snprintf(footer, sizeof(footer), "%u salas", (unsigned)search_count);
    }
    draw_text(WIDGET_SAFE, FOOTER_Y, footer, &font_roboto14, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_SECOND);
}

static void draw(void)
{
    const wx_snapshot_t *v;
    int32_t selected;
    char position[24];
    char buffer[64];

    if (search_entry) {
        draw_search_entry();
        return;
    }
    if (search_scan) {
        draw_search_scan();
        return;
    }
    if (search_done) {
        draw_search_results();
        return;
    }

    v = view();
    selected = *ui_state();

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
                draw_text(FB_WIDTH - WIDGET_SAFE, FOOTER_Y, "P1: buscar", &font_roboto14, FONT_ALIGN_RIGHT,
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
