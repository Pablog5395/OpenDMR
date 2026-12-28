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
#include "sound.h"

#define WX_REFRESH_MS 250

#define WX_QUERY_MAX   12   /* letters of the search query */

#define WX_ROWS      LIST_VIEW_ROWS2      /* visible two-line rows */
#define CARD_Y       (WIDGET_MAIN_TOP + 10)
#define CARD_H       104
#define FOOTER_Y     263

static wx_snapshot_t snap;
static uint32_t snap_frame;
static bool snap_ok;
static bool pending_redraw; /* a snapshot change seen while handling an event that does not repaint by itself */
static bool send_failed;  /* the last command could not be sent (PTT busy ...) */

/* Saved-favorite bits of the current list, cached across frames: the lookup
   reads flash, so doing it per row on every draw pass made the list slow. */
static uint32_t fav_mask;
static uint32_t fav_sig;
static bool fav_mask_ok;

/* Search by name substring IN THE GATEWAY (SEARCH command): one query returns
   the matches (20 per page). */
static bool     search_entry;          /* typing the query */
static text_entry_t search_te;
static char     search_query[WX_QUERY_MAX + 1];
static bool     search_scan;           /* asking the gateway */
static bool     search_waiting;        /* the search was asked and we wait */
static uint8_t  search_page;           /* requested results page */
static uint16_t search_total;          /* total matches (list_total) */
static bool     search_done;           /* showing the results */
static bool     search_failed;         /* no reply */
static int32_t  search_selected;
static uint32_t search_page_ms;        /* when the query was asked */
static uint8_t  search_tries;          /* retries */
static bool     search_after_unlink;   /* disconnect before searching */
static uint32_t search_unlink_ms;      /* when the UNLINK was asked */
static bool     list_after_unlink;     /* disconnect before asking the list (green on a room) */
static uint32_t list_unlink_ms;        /* when the UNLINK was asked */
static bool     action_after_check;    /* green pressed while the status check was in flight */
static bool     timeout_checked;      /* the check after a timed-out request ran (once per entry): the
                                          gateway may be in a room the radio does not know, its own
                                          reconnect's doing, and an ALL into a linked gateway is what
                                          YSFGateway segfaults on (the hotspot's log) */
static bool     favorites_view;         /* showing the saved favorites list */
static int32_t  favorite_selected;

/* Entering the host list or the search while a room is in use: ask first.
   The room stays linked until the user answers yes, then the pending action
   (the list or the search) runs. */
static bool     confirm_unlink;
static bool     confirm_for_search;    /* the prompt was for a search (else the list) */

/* A timeout is the service's inactivity window plus the retry: a long ALL or
   SEARCH reply (several seconds on the air) is not cut short. */
#define WX_PAGE_TIMEOUT_MS 10000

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

/* A fresh copy for the event handlers (the frame may not have changed yet).
   Returns true when what is drawn changed, so the timer only redraws then. */
static bool refresh_snapshot(void)
{
    wx_snapshot_t next;
    bool changed;

    ysf_wiresx_snapshot(&next);
    changed = !snap_ok || (memcmp(&snap, &next, sizeof(next)) != 0);
    snap = next;
    snap_frame = ui_frame();
    snap_ok = true;
    return changed;
}

static void favorites_invalidate(void)
{
    fav_mask_ok = false;
}

static uint32_t list_signature(const wx_snapshot_t *v)
{
    uint32_t h = 2166136261u;

    h = (h ^ (uint32_t)v->list_count) * 16777619u;
    for (int i = 0; i < v->list_count; i++) {
        for (int j = 0; j < WX_ROOM_ID_LEN; j++) {
            h = (h ^ (uint32_t)v->list[i].id[j]) * 16777619u;
        }
    }
    return h;
}

static uint32_t favorite_mask(const wx_snapshot_t *v)
{
    uint32_t sig = list_signature(v);

    if (!fav_mask_ok || (fav_sig != sig)) {
        fav_mask = ysf_wiresx_favorite_mask(v->list, v->list_count);
        fav_sig = sig;
        fav_mask_ok = true;
    }
    return fav_mask;
}

static bool favorite_at(const wx_snapshot_t *v, int index)
{
    return (index >= 0) && (index < WX_LIST_PER_PAGE) && ((favorite_mask(v) & (1UL << index)) != 0);
}

static int page_count(uint16_t total)
{
    int pages = ((int)total + WX_LIST_PER_PAGE - 1) / WX_LIST_PER_PAGE;

    return (pages > 0) ? pages : 1;
}

/* In a room, or on the way in/out of one: the gateway does not answer
   ALL/SEARCH then, so list/search wait (disconnecting first if linked). */
static bool unlink_pending(wx_state_t st)
{
    return (st == WX_LINKED) || (st == WX_DISCONNECTING) || (st == WX_CONNECTING);
}

/* The room to show: its name (without the gateway's padding spaces), or
   "Room <id>" when the gateway sent none (a DTMF room entry). */
static void room_label(const char *name, const uint8_t *id, char *out, size_t size)
{
    snprintf(out, size, "%.*s", WX_ROOM_NAME_LEN, name);
    size_t n = strlen(out);
    while ((n > 0) && (out[n - 1] == ' ')) {
        out[--n] = '\0';
    }
    if (n == 0) {
        snprintf(out, size, text(TEXT_YSF_ROOM), WX_ROOM_ID_LEN, (const char *)id);
    }
}

static void host_name(const wx_host_t *h, char *out, size_t size)
{
    room_label((const char *)h->name, h->id, out, size);
}

/* ---- favorites list (ysf_wiresx.c custom data block) ---- */

static void favorite_toggle_id(const uint8_t id[WX_ROOM_ID_LEN], const char *name)
{
    int added = ysf_wiresx_favorite_toggle(id, name);

    favorites_invalidate();
    ui_key_beep((added == 1)      ? SOUND_ACK
                : (added == 0)    ? SOUND_KEY
                                  : SOUND_ERROR);
}

static void toggle_selected_room(void)
{
    char name[WX_ROOM_NAME_LEN + 1];
    int32_t *selected = ui_state();

    if ((snap.state == WX_LIST) && (snap.list_count > 0) && (*selected >= 0) &&
        (*selected < snap.list_count)) {
        host_name(&snap.list[*selected], name, sizeof(name));
        favorite_toggle_id((const uint8_t *)snap.list[*selected].id, name);
    } else if (snap.state == WX_LINKED) {
        room_label(snap.room_name, snap.room_id, name, sizeof(name));
        favorite_toggle_id(snap.room_id, name);
    }
}

static void toggle_selected_result(void)
{
    char name[WX_ROOM_NAME_LEN + 1];

    if ((snap.list_count > 0) && (search_selected >= 0) && (search_selected < snap.list_count)) {
        host_name(&snap.list[search_selected], name, sizeof(name));
        favorite_toggle_id((const uint8_t *)snap.list[search_selected].id, name);
    }
}

static void remove_favorite(void)
{
    int count = ysf_wiresx_favorites_count();

    if ((count <= 0) || (favorite_selected < 0) || (favorite_selected >= count)) {
        ui_key_beep(SOUND_ERROR);
        return;
    }
    if (ysf_wiresx_favorite_remove((int)favorite_selected)) {
        favorites_invalidate();
        count = ysf_wiresx_favorites_count();
        if ((count > 0) && (favorite_selected >= count)) {
            favorite_selected = count - 1;
        } else if (count == 0) {
            favorite_selected = 0;
        }
        ui_key_beep(SOUND_KEY);
    } else {
        ui_key_beep(SOUND_ERROR);
    }
}

static void connect_favorite(void)
{
    int count = ysf_wiresx_favorites_count();
    const wx_favorite_t *f;
    uint8_t room_id[WX_ROOM_ID_LEN];

    if (count <= 0) {
        ui_key_beep(SOUND_ERROR);
        return;
    }
    if (favorite_selected < 0) {
        favorite_selected = 0;
    } else if (favorite_selected >= count) {
        favorite_selected = count - 1;
    }
    f = ysf_wiresx_favorite((int)favorite_selected);
    if (!f) {
        ui_key_beep(SOUND_ERROR);
        return;
    }
    memcpy(room_id, f->id, WX_ROOM_ID_LEN);
    send_failed = !ysf_wiresx_connect(room_id);
    refresh_snapshot();
    fb_invalidate();
    if (!send_failed) {
        favorites_view = false;
    } else {
        ui_key_beep(SOUND_ERROR);
    }
}

static void search_reset(void)
{
    search_entry = false;
    search_scan = false;
    search_waiting = false;
    search_done = false;
    search_failed = false;
    search_page = 0;
    search_total = 0;
    search_selected = 0;
    search_tries = 0;
    search_after_unlink = false;
    search_query[0] = '\0';
}

/* A held digit: the number instead of the tapped letter. Only this screen's
   query does it; the other text entries keep their multi-tap letters. */
static void search_put_digit(int digit)
{
    char *query = search_query;
    int len = (int)strlen(query);

    if (search_te.tap_key == digit) {
        /* The press just put this key's first letter at the cursor: replace it. */
        if (search_te.pos < len) {
            memmove(&query[search_te.pos], &query[search_te.pos + 1], (size_t)(len - search_te.pos));
            len--;
        }
        search_te.tap_key = -1;
    } else {
        text_entry_commit(&search_te);
        len = (int)strlen(query);
    }
    if (len < search_te.max) {
        int pos = search_te.pos;

        memmove(&query[pos + 1], &query[pos], (size_t)(len - pos + 1));
        query[pos] = (char)('0' + digit);
        if (pos < (int)strlen(query)) {
            search_te.pos = (uint8_t)(pos + 1);
        }
    }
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
    search_done = false;
    search_failed = false;
    search_page = 0;
    search_total = 0;
    search_selected = 0;
    search_tries = 0;
    if (ysf_wiresx_state() == WX_LINKED) {
        /* The gateway does not answer SEARCH while in a room: ask before
           dropping it, the user may want to keep the room. */
        search_scan = false; /* held until the answer */
        confirm_unlink = true;
        confirm_for_search = true;
    } else if (ysf_wiresx_search(search_query, 0)) {
        search_waiting = true;
        search_page_ms = systime_get_ms();
    }
    ui_timer_start(WX_REFRESH_MS);
}

/* One step of the query: send it when none is in flight; when the reply arrives,
   show that page. The gateway filters and pages the matches itself, so the
   results are not accumulated here. */
static void search_step(void)
{
    wx_state_t st;

    if (!search_scan) {
        return;
    }
    if (search_after_unlink) {
        st = ysf_wiresx_state();
        if (unlink_pending(st)) {
            if ((systime_get_ms() - search_unlink_ms) < WX_PAGE_TIMEOUT_MS) {
                return; /* waiting for the UNLINK */
            }
            /* Still in a room: do not search into it. */
            search_after_unlink = false;
            search_failed = true;
            search_scan = false;
            search_done = true;
            return;
        }
        search_after_unlink = false; /* done, or no reply: search anyway */
    }
    if (!search_waiting) {
        st = ysf_wiresx_state();
        if (st == WX_CHECKING) {
            return; /* wait for the status check before searching */
        }
        if (unlink_pending(st)) {
            if ((st == WX_LINKED) && ysf_wiresx_disconnect()) {
                search_after_unlink = true;
                search_unlink_ms = systime_get_ms();
            }
            return;
        }
        if (ysf_wiresx_search(search_query, search_page)) {
            search_waiting = true;
            search_page_ms = systime_get_ms();
            search_tries = 0;
        }
        return;
    }
    st = ysf_wiresx_state();
    /* The reply arrived: the snapshot is this page's matches (none is an
       answer too: the gateway sends a not-found reply). The state alone is
       not enough: sending the request already puts the service in WX_LIST
       with an empty page, seconds before the reply lands. */
    if ((st == WX_LIST) && !snap.reply_pending && (snap.list_page == search_page)) {
        search_waiting = false;
        search_total = snap.list_total;
        search_scan = false;
        search_done = true;
        return;
    }
    /* No reply: retry once; then stop. A request still in flight (the long
       reply) refuses the retry: wait another window. */
    if ((systime_get_ms() - search_page_ms) >= WX_PAGE_TIMEOUT_MS) {
        if ((search_tries < 1) && ysf_wiresx_search(search_query, search_page)) {
            search_tries++;
            search_page_ms = systime_get_ms();
        } else if (search_tries >= 1) {
            search_failed = true;
            search_scan = false;
            search_done = true;
        } else {
            search_page_ms = systime_get_ms();
        }
    }
}

/* From the results: ask the next page of the same search. */
static void search_more_begin(void)
{
    if (((search_page + 1) * WX_LIST_PER_PAGE) >= search_total) {
        return;
    }
    search_page++;
    search_selected = 0;
    search_scan = true;
    search_done = false;
    search_failed = false;
    search_tries = 0;
    search_waiting = false;
    if (ysf_wiresx_search(search_query, search_page)) {
        search_waiting = true;
        search_page_ms = systime_get_ms();
    }
    ui_timer_start(WX_REFRESH_MS);
}

static void connect_result(void)
{
    if ((snap.list_count > 0) && (search_selected >= 0) && (search_selected < snap.list_count)) {
        uint8_t room_id[WX_ROOM_ID_LEN];

        memcpy(room_id, (const void *)snap.list[search_selected].id, WX_ROOM_ID_LEN);
        send_failed = !ysf_wiresx_connect(room_id);
        refresh_snapshot();
        fb_invalidate();
        search_reset();
    }
}

/* Answer to the "disconnect?" prompt: yes drops the room and runs the action
   that asked for it (the search, or the host list). */
static void confirm_yes(void)
{
    bool searching = confirm_for_search;

    confirm_unlink = false;
    if (searching) {
        search_scan = true;
        search_waiting = false;
        search_done = false;
        search_failed = false;
        search_page = 0;
        search_total = 0;
        search_selected = 0;
        search_tries = 0;
        if (ysf_wiresx_disconnect()) {
            search_after_unlink = true;
            search_unlink_ms = systime_get_ms();
        } else {
            search_scan = false;
            search_failed = true;
            search_done = true;
        }
    } else {
        list_after_unlink = true;
        list_unlink_ms = systime_get_ms();
        send_failed = !ysf_wiresx_disconnect();
        refresh_snapshot();
        fb_invalidate();
        if (send_failed) {
            list_after_unlink = false;
        }
    }
    ui_timer_start(WX_REFRESH_MS);
}

static void enter(void *arg)
{
    int32_t *selected = ui_state();

    (void)arg;
    ysf_wiresx_screen_active(true); /* the APRS background listening pauses while the list is used */
    snap_ok = false;
    pending_redraw = false;
    send_failed = false;
    list_after_unlink = false;
    action_after_check = false;
    timeout_checked = false;
    favorites_view = false;
    favorite_selected = 0;
    confirm_unlink = false;
    confirm_for_search = false;
    search_reset();
    favorites_invalidate();
    refresh_snapshot();
    /* Ask the gateway which room it is really on (DX): after a power cycle or
       a change made elsewhere the local state may be stale. */
    if (ysf_wiresx_check()) {
        refresh_snapshot();
    }
    /* The previous screen may have anything below: this screen's first frame is
       drawn whole (once per entry, not per frame). */
    fb_invalidate();

    /* No list request on entering: it is asked for only when the user presses
       OK / green (1). A stale list or a room in use is shown as it is. */
    if (snap.list_count == 0) {
        *selected = 0;
    } else if (*selected >= snap.list_count) {
        *selected = snap.list_count - 1;
    }
    ui_timer_start(WX_REFRESH_MS);
}

static void leave(void)
{
    ysf_wiresx_screen_active(false); /* the APRS background listening resumes (its first window ~3 s later) */
    /* the state stays in the service, so entering again does not ask */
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

    if (st == WX_CHECKING) {
        action_after_check = true; /* run once the status check answers */
        return;
    }
    if (st == WX_LINKED) {
        /* Ask before dropping the room: the user may want to stay in it. The
           list is asked for only after the answer and the UNLINK reply. */
        confirm_unlink = true;
        confirm_for_search = false;
    } else if ((st == WX_LIST) && (snap.list_count > 0)) {
        int32_t *selected = ui_state();

        if ((*selected >= 0) && (*selected < snap.list_count)) {
            uint8_t room_id[WX_ROOM_ID_LEN];

            memcpy(room_id, (const void *)snap.list[*selected].id, WX_ROOM_ID_LEN);
            send_failed = !ysf_wiresx_connect(room_id);
        }
    } else if ((st == WX_TIMEOUT) && !timeout_checked) {
        /* The last reply never came: the local state may not be the gateway's (it reconnects to its
           startup room on its own). Ask where it is, then this action runs on the answer; the check's
           reply leaves LINKED (the confirm -> unlink -> list flow) or IDLE (the list at once) */
        timeout_checked = true;
        if (ysf_wiresx_check()) {
            action_after_check = true;
        } else {
            send_failed = true;
        }
    } else {
        send_failed = !ysf_wiresx_list_request();
    }
}

/* A list request that waited for the room to be dropped (green on a room).
   Returns true when the pending step ran (the snapshot must be refreshed). */
static bool list_after_unlink_step(void)
{
    wx_state_t st;

    if (!list_after_unlink) {
        return false;
    }
    st = ysf_wiresx_state();
    if (unlink_pending(st)) {
        if ((systime_get_ms() - list_unlink_ms) < WX_PAGE_TIMEOUT_MS) {
            return false; /* still dropping the room */
        }
        list_after_unlink = false;
        send_failed = true; /* still in a room: do not ask the list into it */
        return true;
    }
    list_after_unlink = false;
    send_failed = !ysf_wiresx_list_request();
    refresh_snapshot();
    fb_invalidate();
    return true;
}

static bool handle(const ui_event_t *ev)
{
    bool changed = refresh_snapshot();

    if (changed) {
        pending_redraw = true;
    }
    if (list_after_unlink_step()) {
        (void)refresh_snapshot();
        changed = true;
        pending_redraw = true;
    }
    if (action_after_check && (ysf_wiresx_state() != WX_CHECKING)) {
        action_after_check = false;
        action();
        refresh_snapshot();
        pending_redraw = false;
        fb_invalidate();
        ui_timer_start(WX_REFRESH_MS);
        return true;
    }

    if (ev->type == UI_EVENT_TIMER) {
        bool repaint = pending_redraw;
        bool scan_was = search_scan;
        bool done_was = search_done;
        bool failed_was = search_failed;
        bool wait_was = search_waiting;
        bool after_was = search_after_unlink;
        bool entry_was = search_entry;
        uint8_t page_was = search_page;
        uint16_t total_was = search_total;
        int32_t sel_was = search_selected;

        if (search_entry) {
            repaint |= text_entry_handle(&search_te, ev);
        }
        if (search_scan) {
            search_step();
        }
        if ((entry_was != search_entry) || (scan_was != search_scan) || (done_was != search_done) ||
            (failed_was != search_failed) || (wait_was != search_waiting) || (after_was != search_after_unlink) ||
            (page_was != search_page) || (total_was != search_total) || (sel_was != search_selected)) {
            repaint = true;
        }
        if ((scan_was || search_scan) && refresh_snapshot()) {
            repaint = true;
        }
        pending_redraw = false;
        ui_timer_start(WX_REFRESH_MS);
        return repaint;
    }

    /* "Disconnect this room?": Green / 1 yes, Red / 3 no. The keys are
       swallowed until the user answers. */
    if (confirm_unlink) {
        if (ev->type == UI_EVENT_KEY_RELEASE) {
            if (!ev->long_press && ((ev->key == UI_KEY_GREEN) || (ev->key == UI_KEY_1))) {
                confirm_yes();
            } else if ((ev->key == UI_KEY_RED) || (!ev->long_press && (ev->key == UI_KEY_3))) {
                confirm_unlink = false;
            }
        }
        return true;
    }

    /* Typing the query: the T9 keyboard handles it; Green searches, Red cancels. */
    if (search_entry) {
        if ((ev->type == UI_EVENT_KEY_LONG) && (ui_key_digit(ev->key) >= 0)) {
            search_put_digit(ui_key_digit(ev->key)); /* held: the number */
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
            if ((ev->type == UI_EVENT_KEY_PRESS) && (ev->key == UI_KEY_STAR)) {
                toggle_selected_result();
                return true;
            }
            if (ev->key == UI_KEY_LEFT) {
                search_start(); /* P1: new search */
                return true;
            }
            if (ev->key == UI_KEY_DOWN) {
                if (search_selected < (snap.list_count - 1)) {
                    search_selected++;
                } else if (((search_page + 1) * WX_LIST_PER_PAGE) < search_total) {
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

    /* The saved favorites: arrows choose, Green / 1 connects, * removes, # / Red goes back. */
    if (favorites_view) {
        if ((ev->type == UI_EVENT_KEY_PRESS) || (ev->type == UI_EVENT_KEY_REPEAT)) {
            int count = ysf_wiresx_favorites_count();

            if (ev->key == UI_KEY_DOWN) {
                if (count > 0) {
                    favorite_selected = (favorite_selected + 1) % count;
                }
                return true;
            }
            if (ev->key == UI_KEY_UP) {
                if (count > 0) {
                    favorite_selected = (favorite_selected + count - 1) % count;
                }
                return true;
            }
            if (ev->type == UI_EVENT_KEY_PRESS) {
                if (ev->key == UI_KEY_STAR) {
                    remove_favorite();
                    return true;
                }
                if (ev->key == UI_KEY_HASH) {
                    favorites_view = false;
                    return true;
                }
            }
        }
        if (ev->type == UI_EVENT_KEY_RELEASE) {
            if (ev->key == UI_KEY_RED) {
                if (!ev->long_press) {
                    favorites_view = false;
                    return true;
                }
            } else if (!ev->long_press && ((ev->key == UI_KEY_GREEN) || (ev->key == UI_KEY_1))) {
                connect_favorite();
                return true;
            }
        }
        list_handle_back(ev); /* long Red: home */
        return false;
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

    if (ev->type == UI_EVENT_KEY_PRESS) {
        if (ev->key == UI_KEY_STAR) {
            toggle_selected_room();
            return true;
        }
        if (ev->key == UI_KEY_HASH) {
            favorites_view = true;
            favorite_selected = 0;
            ui_key_beep(SOUND_KEY);
            return true;
        }
        if (ev->key == UI_KEY_LEFT) {
            search_start(); /* P1: open the search keyboard */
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
        int index = list_row_index_n(row, selected, v->list_count, WX_ROWS);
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
        char marked[WX_ROOM_NAME_LEN + 4];
        if (favorite_at(v, index)) {
            snprintf(marked, sizeof(marked), "* %s", name);
        } else {
            snprintf(marked, sizeof(marked), "%s", name);
        }

        memset(&data, 0, sizeof(data));
        data.icon = ICONS_TALKGROUP;
        data.name = marked;
        data.sub = sub;
        data.selected = (index == selected);
        list_view_draw_row2(LIST_VIEW_TOP + (row * list_view_row2_height_shown()), &data);
    }
}

static void draw_linked(const wx_snapshot_t *v)
{
    char name[WX_ROOM_NAME_LEN + 1];
    char line[32];
    int32_t x = WIDGET_SAFE + 14;
    int32_t width = FB_WIDTH - (2 * x);

    room_label(v->room_name, v->room_id, name, sizeof(name));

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

static void draw_search_results(const wx_snapshot_t *v)
{
    char position[24];
    char footer[48];
    int count = v->list_count;

    position[0] = '\0';
    if (count > 0) {
        snprintf(position, sizeof(position), "%d/%d", (int)(search_selected + 1), count);
    }
    bars_draw_title(text(TEXT_YSF_RESULTS), (position[0] != '\0') ? position : NULL);
    bars_draw_keys(text(TEXT_YSF_CONNECT), text(TEXT_UI_BACK));

    if (count == 0) {
        list_view_draw_text(search_failed ? text(TEXT_YSF_INCOMPLETE) : text(TEXT_YSF_NO_RESULTS),
                            text(TEXT_YSF_NEW_SEARCH_LEFT), THEME_COLOUR_TEXT_LABEL);
        return;
    }
    for (int row = 0; row < WX_ROWS; row++) {
        int index = list_row_index_n(row, search_selected, count, WX_ROWS);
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
        char marked[WX_ROOM_NAME_LEN + 4];
        if (favorite_at(v, index)) {
            snprintf(marked, sizeof(marked), "* %s", name);
        } else {
            snprintf(marked, sizeof(marked), "%s", name);
        }

        memset(&data, 0, sizeof(data));
        data.icon = ICONS_TALKGROUP;
        data.name = marked;
        data.sub = sub;
        data.selected = (index == search_selected);
        list_view_draw_row2(LIST_VIEW_TOP + (row * list_view_row2_height_shown()), &data);
    }
    if (((search_page + 1) * WX_LIST_PER_PAGE) < search_total) {
        snprintf(footer, sizeof(footer), text(TEXT_YSF_ROOMS_OF),
                 (unsigned)((search_page * WX_LIST_PER_PAGE) + count), (unsigned)search_total);
    } else {
        snprintf(footer, sizeof(footer), text(TEXT_YSF_ROOMS_COUNT), (unsigned)search_total);
    }
    draw_text(WIDGET_SAFE, FOOTER_Y, footer, &font_roboto14, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_SECOND);
}

static void draw_favorites(void)
{
    int count = ysf_wiresx_favorites_count();
    char position[24];

    if (favorite_selected < 0) {
        favorite_selected = 0;
    } else if ((count > 0) && (favorite_selected >= count)) {
        favorite_selected = count - 1;
    }
    position[0] = '\0';
    if (count > 0) {
        snprintf(position, sizeof(position), "%d/%d", (int)favorite_selected + 1, count);
    }
    bars_draw_title(text(TEXT_YSF_FAVORITES), (position[0] != '\0') ? position : NULL);
    bars_draw_keys(text(TEXT_YSF_CONNECT), text(TEXT_UI_BACK));
    if (count == 0) {
        list_view_draw_text(text(TEXT_YSF_NO_FAVORITES), text(TEXT_YSF_FAV_EMPTY_HINT),
                            THEME_COLOUR_TEXT_LABEL);
        return;
    }
    int first = list_row_index_n(0, favorite_selected, count, WX_ROWS);
    wx_favorite_t favs[WX_ROWS];
    int got = ysf_wiresx_favorites_read(first, favs, WX_ROWS);

    for (int row = 0; (row < WX_ROWS) && (row < got); row++) {
        const wx_favorite_t *f = &favs[row];
        list_view_row_t data;
        char name[WX_ROOM_NAME_LEN + 1];
        char sub[24];

        if (first < 0) {
            break;
        }
        room_label(f->name, f->id, name, sizeof(name));
        snprintf(sub, sizeof(sub), text(TEXT_YSF_FAV_ID), WX_ROOM_ID_LEN, (const char *)f->id);
        memset(&data, 0, sizeof(data));
        data.icon = ICONS_TALKGROUP;
        data.name = name;
        data.sub = sub;
        data.selected = ((first + row) == favorite_selected);
        list_view_draw_row2(LIST_VIEW_TOP + (row * list_view_row2_height_shown()), &data);
    }
    draw_text(WIDGET_SAFE, FOOTER_Y, text(TEXT_YSF_FAV_REMOVE), &font_roboto14, FONT_ALIGN_LEFT,
              THEME_COLOUR_TEXT_SECOND);
}

/* "Connected to this room: disconnect?" before loading the list or searching. */
static void draw_confirm(const wx_snapshot_t *v)
{
    char name[WX_ROOM_NAME_LEN + 1];
    char line[32];

    room_label(v->room_name, v->room_id, name, sizeof(name));
    snprintf(line, sizeof(line), "%s?", text(TEXT_YSF_DISCONNECT));
    bars_draw_title(text(TEXT_YSF_CONNECTED), NULL);
    list_view_draw_text(name, line, THEME_COLOUR_TEXT);
    bars_draw_keys(text(TEXT_YES), text(TEXT_NO));
}

static void draw(void)
{
    const wx_snapshot_t *v = view();
    int32_t selected;
    char position[24];
    char buffer[64];

    if (confirm_unlink) {
        draw_confirm(v);
        return;
    }
    if (search_entry) {
        draw_search_entry();
        return;
    }
    if (search_scan) {
        draw_search_scan();
        return;
    }
    if (search_done) {
        draw_search_results(v);
        return;
    }
    if (favorites_view) {
        draw_favorites();
        return;
    }

    selected = *ui_state();

    /* Position in the list (as the other lists) */
    position[0] = '\0';
    if ((v->state == WX_LIST) && (v->list_count > 0)) {
        snprintf(position, sizeof(position), "%d/%d", (int)(selected + 1), (int)v->list_count);
    }
    bars_draw_title(text(TEXT_KEY_YSF_MENU), (position[0] != '\0') ? position : NULL);
    bars_draw_keys(action_label(v), text(TEXT_UI_BACK));

    switch (v->state) {
        case WX_CHECKING:
            list_view_draw_text(text(TEXT_YSF_QUERYING), NULL, THEME_COLOUR_TEXT_LABEL);
            break;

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
                draw_text(FB_WIDTH - WIDGET_SAFE, FOOTER_Y, text(TEXT_YSF_P1_FAV), &font_roboto14,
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
