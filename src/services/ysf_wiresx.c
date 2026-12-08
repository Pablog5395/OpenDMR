/*
 * WIRES-X / YSF host list service.
 *
 * Commands over YSF Data FR frames (FI=COMMUNICATIONS, DT=DATA_FR), as decoded by
 * YSFGateway's process() in WiresX.cpp:
 *   ALL      = 5D 66 5F + "01" + index(3 digits) -> host list (20 per page)
 *   SEARCH   = 5D 66 5F + "11" + index(3) + 16 chars -> filter by name (20 per page)
 *   CONNECT  = 5D 23 5F + room_id(5 digits)      -> connect to a room
 *   DISCONNECT = 5D 2A 5F                       -> disconnect
 *
 * Replies come back as Data FR frames. The ALL reply can span several frames
 * (each carries up to 40 bytes: 20 in DCH-1 + 20 in DCH-2), so the receive task
 * reassembles it here. It parses into its own buffer and publishes the result
 * in a short critical section; the UI only asks for requests and reads through
 * ysf_wiresx_snapshot().
 */

#include "FreeRTOS.h"
#include "task.h"
#include "ysf_wiresx.h"
#include "ysf_radio.h"
#include "codeplug.h"
#include "crc.h"
#include "systime.h"
#include <string.h>

#define WX_TIMEOUT_MS 15000U

#define WX_CMD_ALL     0x66U
#define WX_CMD_CONNECT 0x23U
#define WX_CMD_DISC    0x2AU
#define WX_RESP_ALL    0x46U
#define WX_RESP_CONN   0x41U

/* Published state and the request in flight: guarded by taskENTER_CRITICAL().
   The receive task is the only writer of the list and room fields. */
static struct {
    wx_view_t view;
    uint32_t started_ms;
    bool rx_all;      /* a reply is expected */
    bool reset_rx;    /* the receive task must drop its reassembly buffer */
} shared;

/* Reassembly and parse buffers: the receive task only. */
typedef struct {
    uint8_t buf[1100];
    uint16_t len;
    uint8_t bt;
    uint8_t cur_bn;
} wx_rx_t;

static wx_rx_t rx;
static wx_view_t rx_view;

static void lock(void)
{
    taskENTER_CRITICAL();
}

static void unlock(void)
{
    taskEXIT_CRITICAL();
}

/* ---- build a Wires-X command buffer ---- */

/* ALL command: 5D 66 5F + filler(0x00) + '0' + '1' + index(3 digits)
   YSFGateway processAll() receives m_command + 5, so:
     m_command[5] = data[0] must be '0' (ALL type)
     m_command[6] = data[1] must be '1' (page flag)
     m_command[7..9] = 3-digit index
   m_command[4] is skipped by processAll. */
static uint8_t wx_build_all(uint8_t *out, void *arg)
{
    uint8_t page = *(uint8_t *)arg;
    uint16_t index = (uint16_t)(page * 20 + 1); /* 001, 021, 041 .. (up to 999) */

    out[0] = 0x5D; out[1] = WX_CMD_ALL; out[2] = 0x5F;
    out[3] = 0x00;                                /* filler (m_command[4]) */
    out[4] = '0';                                 /* m_command[5] = data[0] ('0' = ALL) */
    out[5] = '1';                                 /* m_command[6] = data[1] */
    out[6] = (uint8_t)('0' + (index / 100) % 10); /* m_command[7] = index[0] */
    out[7] = (uint8_t)('0' + (index / 10) % 10);  /* m_command[8] = index[1] */
    out[8] = (uint8_t)('0' + index % 10);         /* m_command[9] = index[2] */
    return 9;
}

/* SEARCH command (YSFGateway processAll(): data[0]=='1' && data[1]=='1'):
   5D 66 5F 00 '1' '1' index(3) + 16 characters of the text (uppercase, space
   padded). The gateway filters the rooms by name substring and replies with
   the same format as ALL (entries that start with '1'). */
static uint8_t wx_build_search(uint8_t *out, uint8_t page, const char *text)
{
    uint16_t index = (uint16_t)(page * 20 + 1);
    int j = 0;

    out[0] = 0x5D; out[1] = WX_CMD_ALL; out[2] = 0x5F;
    out[3] = 0x00;
    out[4] = '1';                                 /* data[0]: SEARCH */
    out[5] = '1';                                 /* data[1] */
    out[6] = (uint8_t)('0' + (index / 100) % 10);
    out[7] = (uint8_t)('0' + (index / 10) % 10);
    out[8] = (uint8_t)('0' + index % 10);
    for (int i = 0; i < 16; i++) {
        char c = text[j];

        if (c == '\0') {
            out[9 + i] = ' ';
        } else {
            out[9 + i] = ((c >= 'a') && (c <= 'z')) ? (uint8_t)(c - 'a' + 'A') : (uint8_t)c;
            j++;
        }
    }
    return 25;
}

/* CONNECT command: 5D 23 5F + filler(0x00) + room_id(5 digits ASCII)
   processConnect() reads m_command + 5, so the room id starts at m_command[5]. */
static uint8_t wx_build_connect(uint8_t *out, void *arg)
{
    const uint8_t *room_id = (const uint8_t *)arg;

    out[0] = 0x5D; out[1] = WX_CMD_CONNECT; out[2] = 0x5F;
    out[3] = 0x00; /* filler (m_command[4]) */
    memcpy(out + 4, room_id, 5);
    return 9;
}

/* DISCONNECT command: 5D 2A 5F */
static uint8_t wx_build_disconnect(uint8_t *out, void *arg)
{
    (void)arg;
    out[0] = 0x5D; out[1] = WX_CMD_DISC; out[2] = 0x5F;
    return 3;
}

/* ---- parse a complete reply (reassembled from several frames) ---- */

/* ALL / SEARCH reply: data[1..4] = 5D 46 5F 26. YSFGateway sendAllReply():
   data[5]='2', data[6]='1', data[7..11] = node id, data[12..21] = node,
   data[22..24] = page size ("020"), data[25..27] = total, data[28] = 0x0D,
   entries from 29 in 50-byte blocks. */
static bool wx_parse_all_reply(wx_view_t *out, const uint8_t *data, uint16_t len)
{
    if (len < 29) {
        return false;
    }
    if (data[1] != 0x5D || data[2] != WX_RESP_ALL || data[3] != 0x5F || data[4] != 0x26) {
        return false;
    }
    if ((data[28] != 0x0D) || (data[25] < '0') || (data[25] > '9') || (data[26] < '0') ||
        (data[26] > '9') || (data[27] < '0') || (data[27] > '9')) {
        return false;
    }

    out->list_total = (uint16_t)((data[25] - '0') * 100 + (data[26] - '0') * 10 + (data[27] - '0'));
    out->list_count = 0;

    int offset = 29;
    for (int i = 0; (i < WX_LIST_PER_PAGE) && ((offset + 50) <= (int)len); i++, offset += 50) {
        /* Entry starts with '5' (ALL) or '1' (SEARCH); padding is spaces. */
        if ((data[offset] != '5') && (data[offset] != '1')) {
            break;
        }
        wx_host_t *h = &out->list[out->list_count];

        memcpy(h->id, &data[offset + 1], WX_ROOM_ID_LEN);
        h->id[WX_ROOM_ID_LEN] = '\0';
        memcpy(h->name, &data[offset + 6], WX_ROOM_NAME_LEN);
        h->name[WX_ROOM_NAME_LEN] = '\0';
        memcpy(h->activity, &data[offset + 22], 3);
        h->activity[3] = '\0';
        out->list_count++;
    }
    return true;
}

/* CONNECT / DISCONNECT reply: data[1..4] = 5D 41 5F 26, data[35] = status
   ('0' failed/offline, '2' disconnected, '3' connected), room id at data[36..40],
   room name at data[41..56]. */
static bool wx_parse_conn_reply(wx_view_t *out, const uint8_t *data, uint16_t len)
{
    if ((len < 36) || (data[2] != WX_RESP_CONN)) {
        return false;
    }
    if (data[35] == '3') {
        if (len >= 41) {
            memcpy(out->room_id, &data[36], WX_ROOM_ID_LEN);
        }
        if (len >= 57) {
            memcpy(out->room_name, &data[41], WX_ROOM_NAME_LEN);
            out->room_name[WX_ROOM_NAME_LEN] = '\0';
        }
        out->state = WX_LINKED;
    } else if (data[35] == '2') {
        out->state = WX_IDLE;
    } else {
        out->state = WX_REFUSED;
    }
    return true;
}

static void wx_publish_list(const wx_view_t *v)
{
    lock();
    shared.view.list_total = v->list_total;
    shared.view.list_count = v->list_count;
    memcpy(shared.view.list, v->list, sizeof(shared.view.list));
    shared.view.state = WX_LIST;
    shared.rx_all = false;
    unlock();
}

static void wx_publish_conn(const wx_view_t *v)
{
    lock();
    if (v->state == WX_LINKED) {
        memcpy(shared.view.room_id, v->room_id, sizeof(shared.view.room_id));
        memcpy(shared.view.room_name, v->room_name, sizeof(shared.view.room_name));
    }
    shared.view.state = v->state;
    shared.rx_all = false;
    unlock();
}

static void wx_publish_timeout(void)
{
    lock();
    shared.view.state = WX_TIMEOUT;
    shared.rx_all = false;
    unlock();
}

static void wx_rx_complete(void)
{
    bool ok = false;
    bool is_list = false;

    if ((rx.len >= 40) && (rx.buf[2] == WX_RESP_ALL)) {
        ok = wx_parse_all_reply(&rx_view, rx.buf, rx.len);
        is_list = true;
    } else if ((rx.len >= 36) && (rx.buf[2] == WX_RESP_CONN)) {
        ok = wx_parse_conn_reply(&rx_view, rx.buf, rx.len);
    }

    if (!ok) {
        wx_publish_timeout();
    } else if (is_list) {
        wx_publish_list(&rx_view);
    } else {
        wx_publish_conn(&rx_view);
    }
    rx.len = 0;
}

/* ---- public API ---- */

void ysf_wiresx_init(void)
{
    lock();
    memset(&shared, 0, sizeof(shared));
    shared.view.state = WX_IDLE;
    unlock();
    memset(&rx, 0, sizeof(rx));
    memset(&rx_view, 0, sizeof(rx_view));
}

bool ysf_wiresx_active(void)
{
    return ysf_wiresx_state() != WX_IDLE;
}

wx_state_t ysf_wiresx_state(void)
{
    wx_state_t state;

    lock();
    state = shared.view.state;
    unlock();
    return state;
}

void ysf_wiresx_snapshot(wx_snapshot_t *out)
{
    if (!out) {
        return;
    }
    lock();
    out->state = shared.view.state;
    memcpy(out->room_id, shared.view.room_id, sizeof(out->room_id));
    memcpy(out->room_name, shared.view.room_name, sizeof(out->room_name));
    out->list_page = shared.view.list_page;
    out->list_total = shared.view.list_total;
    out->list_count = shared.view.list_count;
    memcpy(out->list, shared.view.list, sizeof(out->list));
    unlock();
}

/* A new request may be sent: not while connecting or disconnecting, and a list
   reply still arriving is not repeated before two seconds. */
static bool can_request(void)
{
    bool ok;

    lock();
    ok = !((shared.view.state == WX_CONNECTING) || (shared.view.state == WX_DISCONNECTING) ||
           ((shared.view.state == WX_LIST) && shared.rx_all &&
            ((systime_get_ms() - shared.started_ms) < 2000U)));
    unlock();
    return ok;
}

static bool busy(void)
{
    bool busy_now;

    lock();
    busy_now = (shared.view.state == WX_CONNECTING) || (shared.view.state == WX_DISCONNECTING) ||
               ((shared.view.state == WX_LIST) && shared.rx_all);
    unlock();
    return busy_now;
}

/* page: -1 keeps the page in use (connect / disconnect). */
static void request_start(wx_state_t state, int page, bool clear_list)
{
    lock();
    shared.view.state = state;
    if (page >= 0) {
        shared.view.list_page = (uint8_t)page;
    }
    if (clear_list) {
        shared.view.list_total = 0;
        shared.view.list_count = 0;
    }
    shared.started_ms = systime_get_ms();
    shared.rx_all = true;
    shared.reset_rx = true;
    unlock();
}

bool ysf_wiresx_list_request(void)
{
    uint8_t page = 0;
    uint8_t buf[20];
    uint8_t len;

    if (!can_request()) {
        return false;
    }
    len = wx_build_all(buf, &page);
    if (!ysf_radio_send_wx_command(buf, len)) {
        return false;
    }
    request_start(WX_LIST, 0, true);
    return true;
}

/* Ask for one page (0, 1, 2 ..): the gateway sends 20 hosts per page. */
static bool wx_request_page(uint8_t page)
{
    uint8_t buf[20];
    uint8_t len;

    if (!can_request()) {
        return false;
    }
    len = wx_build_all(buf, &page);
    if (!ysf_radio_send_wx_command(buf, len)) {
        return false;
    }
    request_start(WX_LIST, page, true);
    return true;
}

bool ysf_wiresx_search(const char *text, uint8_t page)
{
    uint8_t buf[32];
    uint8_t len;

    if (!text || (text[0] == '\0')) {
        return false;
    }
    if (!can_request()) {
        return false;
    }
    len = wx_build_search(buf, page, text);
    if (!ysf_radio_send_wx_command(buf, len)) {
        return false;
    }
    request_start(WX_LIST, page, true);
    return true;
}

bool ysf_wiresx_list_next(void)
{
    wx_state_t state;
    uint8_t page;

    lock();
    state = shared.view.state;
    page = shared.view.list_page;
    unlock();
    if (state != WX_LIST) {
        return false;
    }
    return wx_request_page((uint8_t)(page + 1));
}

bool ysf_wiresx_list_prev(void)
{
    wx_state_t state;
    uint8_t page;

    lock();
    state = shared.view.state;
    page = shared.view.list_page;
    unlock();
    if ((state != WX_LIST) || (page == 0)) {
        return false;
    }
    return wx_request_page((uint8_t)(page - 1));
}

bool ysf_wiresx_connect(const uint8_t room_id[5])
{
    uint8_t buf[20];
    uint8_t len;

    if (busy()) {
        return false;
    }
    len = wx_build_connect(buf, (void *)room_id);
    if (!ysf_radio_send_wx_command(buf, len)) {
        return false;
    }
    request_start(WX_CONNECTING, -1, false);
    lock();
    memcpy(shared.view.room_id, room_id, WX_ROOM_ID_LEN);
    unlock();
    return true;
}

bool ysf_wiresx_disconnect(void)
{
    uint8_t buf[20];
    uint8_t len;

    if (busy()) {
        return false;
    }
    len = wx_build_disconnect(buf, NULL);
    if (!ysf_radio_send_wx_command(buf, len)) {
        return false;
    }
    request_start(WX_DISCONNECTING, -1, false);
    return true;
}

void ysf_wiresx_tick(uint32_t now_ms)
{
    lock();
    if ((shared.view.state == WX_CONNECTING) || (shared.view.state == WX_DISCONNECTING) ||
        ((shared.view.state == WX_LIST) && shared.rx_all)) {
        if ((now_ms - shared.started_ms) >= WX_TIMEOUT_MS) {
            shared.view.state = WX_TIMEOUT;
            shared.rx_all = false;
        }
    }
    unlock();
}

bool ysf_wiresx_rx_data(const uint8_t *dch1, int len1, const uint8_t *dch2, int len2, const ysf_fich_t *fich)
{
    bool reset;
    bool expecting;

    if (!fich || (fich->dt != YSF_DT_DFR)) {
        return false;
    }

    lock();
    reset = shared.reset_rx;
    shared.reset_rx = false;
    expecting = shared.rx_all;
    unlock();

    if (reset) {
        rx.len = 0;
        rx.bt = 0;
        rx.cur_bn = 0;
    }
    if (!expecting) {
        return false;
    }

    /* Header: a new reply starts. */
    if (fich->fi == YSF_FI_HC) {
        rx.len = 0;
        rx.bt = fich->bt;
        rx.cur_bn = 0;
        return true;
    }

    /* Terminator: the reply is complete. */
    if (fich->fi == YSF_FI_TC) {
        wx_rx_complete();
        return true;
    }

    if (fich->fi != YSF_FI_CC) {
        return false;
    }

    uint8_t fn = fich->fn;
    uint8_t bn = fich->bn;

    /* BT = last block of the reply. BN has only two bits, so after the last
       block YSFGateway still sends a padding block whose BN is 0 again. If we
       reassembled it, it would write zeros over the start (5D 46 5F 26) and the
       parse would fail. */
    rx.bt = fich->bt;
    if (bn == 0) {
        if (rx.cur_bn != 0) {
            return true; /* padding block: ignore */
        }
    } else if (bn > fich->bt) {
        return true; /* block outside the reply */
    }
    rx.cur_bn = bn;

    if (fn == 0) {
        return true; /* Data FR replies start at fn=1 */
    }

    /* Offset of this block in the reassembled reply. A full block (bn=0) is 260
       bytes (fn1: 20, fn2..7: 40 each); later blocks are 259 bytes (fn1: 19,
       leading 0x00). */
    uint16_t base = (bn == 0) ? 0 : (uint16_t)(260 + (uint16_t)(bn - 1) * 259);

    if (fn == 1) {
        if (!dch2 || (len2 < 20)) {
            return true;
        }
        if (bn == 0) {
            if ((base + 20) <= (uint16_t)sizeof(rx.buf)) {
                memcpy(rx.buf + base, dch2, 20);
                if ((base + 20) > rx.len) {
                    rx.len = (uint16_t)(base + 20);
                }
            }
        } else {
            /* Later blocks: DCH-2 starts with a 0x00 pad, then 19 data bytes. */
            if ((base + 19) <= (uint16_t)sizeof(rx.buf)) {
                memcpy(rx.buf + base, dch2 + 1, 19);
                if ((base + 19) > rx.len) {
                    rx.len = (uint16_t)(base + 19);
                }
            }
        }
    } else {
        uint16_t p = (uint16_t)(base + ((bn == 0) ? 20 : 19) + (uint16_t)(fn - 2) * 40);

        if (dch1 && (len1 >= 20) && ((p + 20) <= (uint16_t)sizeof(rx.buf))) {
            memcpy(rx.buf + p, dch1, 20);
            if ((p + 20) > rx.len) {
                rx.len = (uint16_t)(p + 20);
            }
        }
        if (dch2 && (len2 >= 20) && ((p + 40) <= (uint16_t)sizeof(rx.buf))) {
            memcpy(rx.buf + p + 20, dch2, 20);
            if ((p + 40) > rx.len) {
                rx.len = (uint16_t)(p + 40);
            }
        }
    }

    return true;
}
