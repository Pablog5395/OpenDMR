/*
 * YSF / WIRES-X screen.
 * Opened from the channel and VFO quick menus or the Wires-X keymap action in
 * YSF mode, and by the # cycle there (DG-ID -> DTMF -> Wires-X).
 *
 * Uses the modern UI widgets (docs/ui-design.md): title bar, two-line list rows
 * and the key bar. Shows the room list the gateway sends (20 per page), connects
 * with 1 / OK and disconnects.
 *
 * The ALL reply arrives over the air (another task) while the framework draws
 * the frame in several passes (one per window): the screen takes a copy of the
 * published data once a frame (ysf_wiresx_snapshot()) and always draws that
 * copy, or the windows do not match and the previous screen stays below.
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

#define WX_QUERY_MAX   12   /* letters of the search query */
#define WX_SEARCH_MAX  40   /* matches kept from the walk */

#define WX_ROWS      LIST_VIEW_ROWS2      /* visible two-line rows */
#define CARD_Y       (WIDGET_MAIN_TOP + 10)
#define CARD_H       104
#define FOOTER_Y     263

static wx_snapshot_t snap;
static uint32_t snap_frame;
static bool snap_ok;
static bool send_failed;  /* the last command could not be sent (PTT busy ...) */

/* Search by name substring IN THE GATEWAY (SEARCH command): one query returns
   the matches (20 per page). */
static bool     search_entry;          /* typing the query */
static text_entry_t search_te;
static char     search_query[WX_QUERY_MAX + 1];
static bool     search_scan;           /* asking the gateway */
static bool     search_waiting;        /* the search was asked and we wait */
static bool     search_more;           /* asking more pages of the same search */
static uint8_t  search_page;           /* requested results page */
static uint16_t search_total;          /* total matches (list_total) */
static bool     search_done;           /* showing the results */
static bool     search_failed;         /* no reply */
static wx_host_t search_results[WX_SEARCH_MAX];
static uint8_t  search_count;
static int32_t  search_selected;
static uint32_t search_page_ms;        /* when the query was asked */
static uint8_t  search_tries;          /* retries */
static bool     search_after_unlink;   /* disconnect before searching */
static uint32_t search_unlink_ms;      /* when the UNLINK was asked */
static bool     list_after_unlink;     /* disconnect before asking the list (green on a room) */
static uint32_t list_unlink_ms;        /* when the UNLINK was asked */

#define WX_PAGE_TIMEOUT_MS 4000        /* per query; retried once if it does not arrive */

/* One copy of the data per frame: the drawing passes of the same frame (ui.c)
   all see the same one. */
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

/* A fresh copy for the event handlers (the frame may not have changed yet). */
static void refresh_snapshot(void)
{
    ysf_wiresx_snapshot(&snap);
    snap_frame = ui_frame();
    snap_ok = true;
}

static int page_count(uint16_t total)
{
    int pages = ((int)total + WX_LIST_PER_PAGE - 1) / WX_LIST_PER_PAGE;

    return (pages > 0) ? pages : 1;
}

/* Room name without the gateway's padding spaces */
static void host_name(const wx_host_t *h, char *out, size_t size)
{
    snprintf(out, size, "%.*s", WX_ROOM_NAME_LEN, (const char *)h->name);
    size_t n = strlen(out);
    while ((n > 0) && (out[n - 1] == ' ')) {
        out[--n] = '\0';
    }
    if (n == 0) {
        snprintf(out, size, text(TEXT_YSF_ROOM), WX_ROOM_ID_LEN, (const char *)h->id);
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

/* P1: open the keyboard to type the query. */
static void search_start(void)
{
    search_reset();
    search_entry = true;
    text_entry_start(&search_te, search_query, WX_QUERY_MAX, false);
    ui_timer_start(WX_REFRESH_MS);
}

/* Green / OK while typing: ask the gateway for the search (SEARCH command). */
static void search_begin(void)
{
    search_entry = false;
    if (search_query[0] == '\0') {
        return; /* nothing to search */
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
        /* The gateway does not answer SEARCH while in a room: disconnect first. */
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

/* Add the rooms of the page just received to the results. */
static void search_collect(void)
{
    if (!search_more) {
        search_count = 0; /* first page: start over */
    }
    for (int i = 0; (i < snap.list_count) && (search_count < WX_SEARCH_MAX); i++) {
        search_results[search_count++] = snap.list[i];
    }
    search_total = snap.list_total;
}

/* One step of the query: send it when none is in flight; when the reply arrives,
   collect the matches and show the results. */
static void search_step(void)
{
    wx_state_t st;

    if (!search_scan) {
        return;
    }
    if (search_after_unlink) {
        if ((ysf_wiresx_state() == WX_DISCONNECTING) &&
            ((systime_get_ms() - search_unlink_ms) < WX_PAGE_TIMEOUT_MS)) {
            return; /* waiting for the UNLINK */
        }
        search_after_unlink = false; /* done, or no reply: search anyway */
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
    /* The reply arrived: the list has only this page's matches. */
    if ((st == WX_LIST) && (snap.list_page == search_page) && (snap.list_count > 0)) {
        search_waiting = false;
        search_collect();
        search_more = false;
        search_scan = false;
        search_done = true;
        return;
    }
    /* No reply: retry once; then stop with what we have. */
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

/* From the results: ask the next page of the same search. */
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
    list_after_unlink = false;
    search_reset();
    refresh_snapshot();
    /* The previous screen may have anything below: this screen's first frame is
       drawn whole (once per entry, not per frame). */
    fb_invalidate();

    st = ysf_wiresx_state();
    if ((st != WX_LIST) && (st != WX_LINKED) && (st != WX_CONNECTING) && (st != WX_DISCONNECTING)) {
        /* No list (or a failed attempt before): ask for it again. */
        send_failed = !ysf_wiresx_list_request();
    }
    if (snap.list_count == 0) {
        *selected = 0;
    } else if (*selected >= snap.list_count) {
        *selected = snap.list_count - 1;
    }
    ui_timer_start(WX_REFRESH_MS);
}

static void leave(void)
{
    /* nothing: the state stays in the service, so entering again does not ask */
}

/* Move the selection; past the last one (or before the first) change the
   gateway page. */
static void move(int step)
{
    int32_t *selected = ui_state();
    int count = snap.list_count;

    if (count <= 0) {
        return;
    }
    if (step > 0) {
        if (*selected < (count - 1)) {
            (*selected)++;
        } else if (((int)snap.list_page + 1) < page_count(snap.list_total) && ysf_wiresx_list_next()) {
            *selected = 0;
        } else {
            *selected = 0;
        }
    } else {
        if (*selected > 0) {
            (*selected)--;
        } else if ((snap.list_page > 0) && ysf_wiresx_list_prev()) {
            *selected = 0;
        } else {
            *selected = count - 1;
        }
    }
}

/* 1 / OK: connect to the selected room, disconnect, or ask for the list */
static void action(void)
{
    wx_state_t st = ysf_wiresx_state();

    if (st == WX_LINKED) {
        /* Drop the room first: the gateway does not answer ALL while in one.
           The list is asked for when the UNLINK reply arrives. */
        list_after_unlink = true;
        list_unlink_ms = systime_get_ms();
        send_failed = !ysf_wiresx_disconnect();
        if (send_failed) {
            list_after_unlink = false;
        }
    } else if ((st == WX_LIST) && (snap.list_count > 0)) {
        int32_t *selected = ui_state();

        if ((*selected >= 0) && (*selected < snap.list_count)) {
            uint8_t room_id[WX_ROOM_ID_LEN];

            memcpy(room_id, (const void *)snap.list[*selected].id, WX_ROOM_ID_LEN);
            send_failed = !ysf_wiresx_connect(room_id);
        }
    } else {
        send_failed = !ysf_wiresx_list_request();
    }
}

/* A list request that waited for the room to be dropped (green on a room). */
static void list_after_unlink_step(void)
{
    wx_state_t st;

    if (!list_after_unlink) {
        return;
    }
    st = ysf_wiresx_state();
    if (((st == WX_DISCONNECTING) || (st == WX_LINKED)) &&
        ((systime_get_ms() - list_unlink_ms) < WX_PAGE_TIMEOUT_MS)) {
        return; /* still dropping the room */
    }
    list_after_unlink = false;
    send_failed = !ysf_wiresx_list_request();
}

static bool handle(const ui_event_t *ev)
{
    ysf_wiresx_tick(systime_get_ms());
    refresh_snapshot();
    list_after_unlink_step();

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

    /* Typing the query: the T9 keyboard handles it; Green searches, Red cancels. */
    if (search_entry) {
        if ((ev->type == UI_EVENT_KEY_LONG) && (ui_key_digit(ev->key) >= 0)) {
            text_entry_put_digit(&search_te, ui_key_digit(ev->key)); /* held: the number */
            return true;
        }
        if (ev->type == UI_EVENT_KEY_RELEASE) {
            if (!ev->long_press && ((ev->key == UI_KEY_GREEN) || (ev->key == UI_KEY_1))) {
                text_entry_commit(&search_te); /* takes the last tapped letter */
                search_begin();
                return true;
            }
            if (ev->key == UI_KEY_RED) {
                if (ev->long_press || (search_query[0] == '\0')) {
                    search_entry = false; /* Red held, or nothing typed: leave the keyboard */
                } else {
                    /* Short Red: delete the character before the cursor */
                    ui_event_t del = {.type = UI_EVENT_KEY_PRESS, .key = UI_KEY_LEFT,
                                      .modifiers = UI_MODIFIER_SK2};

                    text_entry_handle(&search_te, &del);
                }
                return true;
            }
        }
        return text_entry_handle(&search_te, ev);
    }

    /* Asking the gateway: only cancelling is possible. */
    if (search_scan) {
        if ((ev->type == UI_EVENT_KEY_RELEASE) && !ev->long_press && (ev->key == UI_KEY_RED)) {
            search_reset();
            return true;
        }
        return true;
    }

    /* Results: arrows to choose, Green connects, Red / P1 goes back. */
    if (search_done) {
        if ((ev->type == UI_EVENT_KEY_PRESS) || (ev->type == UI_EVENT_KEY_REPEAT)) {
            if (ev->key == UI_KEY_LEFT) {
                search_start(); /* P1: new search */
                return true;
            }
            if (ev->key == UI_KEY_DOWN) {
                if (search_selected < (search_count - 1)) {
                    search_selected++;
                } else if (search_count < search_total) {
                    search_more_begin(); /* past the last one: the next page */
                }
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
        search_start(); /* P1: open the search keyboard */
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
    }

    list_handle_back(ev); /* Red: back; held: home */
    return false;
}

/* The left key's label for the state */
static const char *action_label(const wx_snapshot_t *v)
{
    if (v->state == WX_LINKED) {
        return text(TEXT_YSF_DISCONNECT);
    }
    return text(TEXT_YSF_CONNECT);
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
        snprintf(sub, sizeof(sub), text(TEXT_YSF_ID_ACTIVE), WX_ROOM_ID_LEN,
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
        snprintf(name, sizeof(name), text(TEXT_YSF_ROOM), WX_ROOM_ID_LEN, (const char *)v->room_id);
    }

    card_draw(CARD_Y, CARD_Y + CARD_H, CARD_RADIUS, true, theme_colour(THEME_COLOUR_RX));
    draw_text(x, CARD_Y + 12, text(TEXT_YSF_CONNECTED), &font_roboto14, FONT_ALIGN_LEFT,
              THEME_COLOUR_TEXT_LABEL);
    draw_text_fitted(x, CARD_Y + 32, name, &font_roboto20, width, THEME_COLOUR_TEXT);
    snprintf(line, sizeof(line), text(TEXT_YSF_ROOM), WX_ROOM_ID_LEN, (const char *)v->room_id);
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

    bars_draw_title(text(TEXT_YSF_SEARCH_ROOMS), NULL);
    bars_draw_keys(text(TEXT_YSF_SEARCH), text(TEXT_UI_BACK));
    draw_text(WIDGET_SAFE + 2, LIST_VIEW_TOP + 12, shown, &font_roboto24_bold, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT);
    draw_fill_rect(WIDGET_SAFE + 2, LIST_VIEW_TOP + 46, FB_WIDTH - (2 * WIDGET_SAFE) - 4, 2, THEME_COLOUR_ACCENT);
    draw_text_fitted(WIDGET_SAFE, FOOTER_Y + 4, text(TEXT_YSF_SEARCH_HINT),
                     &font_roboto14, FB_WIDTH - (2 * WIDGET_SAFE), THEME_COLOUR_TEXT_LABEL);
}

static void draw_search_scan(void)
{
    char line[48];

    if (search_after_unlink) {
        bars_draw_title(text(TEXT_YSF_SEARCHING), NULL);
        bars_draw_keys(text(TEXT_UI_CANCEL), text(TEXT_UI_BACK));
        list_view_draw_text(text(TEXT_YSF_DISCONNECTING), text(TEXT_YSF_TO_SEARCH), THEME_COLOUR_TEXT_LABEL);
        return;
    }
    snprintf(line, sizeof(line), text(TEXT_YSF_SEARCHING_Q), search_query);
    bars_draw_title(text(TEXT_YSF_SEARCHING), NULL);
    bars_draw_keys(text(TEXT_UI_CANCEL), text(TEXT_UI_BACK));
    list_view_draw_text(text(TEXT_YSF_QUERYING), line, THEME_COLOUR_TEXT_LABEL);
}

static void draw_search_results(void)
{
    char position[24];
    char footer[48];

    position[0] = '\0';
    if (search_count > 0) {
        snprintf(position, sizeof(position), "%d/%d", (int)(search_selected + 1), (int)search_count);
    }
    bars_draw_title(text(TEXT_YSF_RESULTS), (position[0] != '\0') ? position : NULL);
    bars_draw_keys(text(TEXT_YSF_CONNECT), text(TEXT_UI_BACK));

    if (search_count == 0) {
        list_view_draw_text(search_failed ? text(TEXT_YSF_INCOMPLETE) : text(TEXT_YSF_NO_RESULTS),
                            text(TEXT_YSF_NEW_SEARCH_LEFT), THEME_COLOUR_TEXT_LABEL);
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
        snprintf(sub, sizeof(sub), text(TEXT_YSF_ID_ACTIVE), WX_ROOM_ID_LEN,
                 (const char *)search_results[index].id, act);

        memset(&data, 0, sizeof(data));
        data.icon = ICONS_TALKGROUP;
        data.name = name;
        data.sub = sub;
        data.selected = (index == search_selected);
        list_view_draw_row2(LIST_VIEW_TOP + (row * LIST_VIEW_ROW2_HEIGHT), &data);
    }
    if (search_count < search_total) {
        snprintf(footer, sizeof(footer), text(TEXT_YSF_ROOMS_OF), (unsigned)search_count, (unsigned)search_total);
    } else {
        snprintf(footer, sizeof(footer), text(TEXT_YSF_ROOMS_COUNT), (unsigned)search_count);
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

    /* Position in the list (as the other lists) */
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
                snprintf(buffer, sizeof(buffer), text(TEXT_YSF_PAGE),
                         (unsigned)(v->list_page + 1), (unsigned)page_count(v->list_total),
                         (unsigned)v->list_total);
                draw_text(WIDGET_SAFE, FOOTER_Y, buffer, &font_roboto14, FONT_ALIGN_LEFT,
                          THEME_COLOUR_TEXT_SECOND);
                draw_text(FB_WIDTH - WIDGET_SAFE, FOOTER_Y, text(TEXT_YSF_P1_SEARCH), &font_roboto14,
                          FONT_ALIGN_RIGHT, THEME_COLOUR_TEXT_SECOND);
            } else {
                list_view_draw_text(text(TEXT_YSF_LOADING),
                                    (send_failed ? text(TEXT_YSF_SEND_FAILED) : NULL), THEME_COLOUR_TEXT_LABEL);
            }
            break;

        case WX_CONNECTING:
            list_view_draw_text(text(TEXT_YSF_CONNECTING), NULL, THEME_COLOUR_TEXT_LABEL);
            break;

        case WX_DISCONNECTING:
            list_view_draw_text(text(TEXT_YSF_DISCONNECTING), NULL, THEME_COLOUR_TEXT_LABEL);
            break;

        case WX_TIMEOUT:
            list_view_draw_text(text(TEXT_YSF_NO_REPLY), NULL, THEME_COLOUR_TEXT_LABEL);
            break;

        case WX_REFUSED:
            list_view_draw_text(text(TEXT_YSF_ROOM_UNAVAILABLE), text(TEXT_YSF_RETRY_1),
                                THEME_COLOUR_TEXT_LABEL);
            break;

        case WX_IDLE:
        default:
            list_view_draw_text(text(TEXT_YSF_DISCONNECTED),
                                (send_failed ? text(TEXT_YSF_SEND_FAILED) : text(TEXT_YSF_ASK_LIST_1)),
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
