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
 * parses it byte by byte as the frames arrive (no whole-reply buffer) and
 * publishes the result at the terminator in a short critical section; the UI
 * only asks for requests and reads through ysf_wiresx_snapshot(). Entries go
 * into the list slots as they complete, but list_count stays 0 until the
 * terminator validates the reply (header, type, length and additive CRC), so
 * a damaged reply never shows a half-parsed list.
 */

#include "FreeRTOS.h"
#include "task.h"
#include "ysf_wiresx.h"
#include "ysf_radio.h"
#include "codeplug.h"
#include "crc.h"
#include "custom_data.h"
#include "flash.h"
#include "systime.h"
#include <string.h>

/* A timeout is 6 s without a byte, not 6 s since the request: the ALL list is
   ~1030 bytes (4 blocks, ~3 s on the air after the gateway's pause), so a fixed
   window from the start would cut a long reply short. */
#define WX_TIMEOUT_MS 6000U
#define WX_FAVORITES_VERSION 1

#define WX_CMD_DX      0x71U
#define WX_CMD_ALL     0x66U
#define WX_CMD_CONNECT 0x23U
#define WX_CMD_DISC    0x2AU
#define WX_RESP_DX     0x51U
#define WX_RESP_ALL    0x46U
#define WX_RESP_CONN   0x41U

/* Published state and the request in flight: guarded by taskENTER_CRITICAL().
   The receive task is the only writer of the list fields; room_id / room_name /
   state are also written from the UI task (connect / note_room) under the
   same lock, so they are safe, just not receive-task-only. */
static struct {
    wx_view_t view;
    uint32_t rx_ms;       /* the last frame of the reply (activity timeout) */
    bool rx_all;          /* a reply is expected */
    bool reset_rx;        /* the receive task must drop its reassembly state */
    wx_state_t check_prev; /* state before a DX status check */
} shared;

/* Incremental parse state: the receive task only. Bytes are fed in stream
   order; the additive CRC is tracked on the fly (the gateway's CCRC::addCRC:
   the byte after the last 0x03 is the sum of everything up to and including
   that 0x03). */
typedef struct {
    uint16_t pos;         /* bytes fed so far (the next byte's stream position) */
    uint8_t crc;          /* running sum of the bytes fed */
    uint8_t type;         /* data[2] (WX_RESP_ALL / WX_RESP_CONN) */
    uint8_t cur[50];      /* the list entry being assembled */
    uint16_t total;       /* ALL/SEARCH: the total from data[25..27] */
    uint8_t status;       /* CONNECT reply: data[35] */
    uint8_t conn_room_id[WX_ROOM_ID_LEN]; /* CONNECT reply: room id, copied to shared.view only when ok */
    char conn_room_name[WX_ROOM_NAME_LEN + 1]; /* CONNECT reply: room name, copied to shared.view only when ok */
    uint8_t bt;
    uint8_t cur_bn;
    uint8_t entry_count;  /* valid entries written to the list slots */
    bool header;          /* the reply's header was seen (do not start mid-reply) */
    bool hdr_ok;          /* 5D .. 5F 26 seen at data[1..4] */
    bool digits_ok;       /* data[25..27] are digits */
    bool cr_ok;           /* data[28] is 0x0D */
    bool damaged;         /* a gap in the stream (a frame lost) */
    bool prev03;          /* the previous byte was the 0x03 end marker */
    bool cand_seen;       /* a byte followed the last 0x03 */
    bool cand_ok;         /* that byte is the additive CRC of everything before it */
} wx_rx_t;

static wx_rx_t rx;

/* Favorites: a fixed-size custom data block written only when the list changes. The list stays in flash; only the
   entry being shown (or the whole block while changing it) passes through RAM: the firmware has no room for a full
   copy. */
typedef struct {
    uint8_t version;
    uint8_t count;
    wx_favorite_t list[WX_FAVORITES_MAX];
} wx_favorites_store_t;

static wx_favorite_t favorite_read; // the entry returned by ysf_wiresx_favorite()

static uint32_t favorites_address(uint32_t *length)
{
    return custom_data_find(CUSTOM_DATA_TYPE_WX_FAVORITES, length);
}

/* Find the favorites block once and validate its header: the callers avoid
   walking the custom-data chain twice (which made the list sluggish). */
static bool favorites_open(uint32_t *address, int *count)
{
    uint32_t length = 0;
    uint32_t addr = favorites_address(&length);
    uint8_t head[2];

    if ((addr == 0) || (length != sizeof(wx_favorites_store_t)) ||
        !flash_read(addr, head, sizeof(head)) || (head[0] != WX_FAVORITES_VERSION) ||
        (head[1] > WX_FAVORITES_MAX)) {
        return false;
    }
    if (address) {
        *address = addr;
    }
    if (count) {
        *count = head[1];
    }
    return true;
}

static int favorites_count_raw(void)
{
    int count;

    return favorites_open(NULL, &count) ? count : 0;
}

static bool favorites_read_store(wx_favorites_store_t *store)
{
    uint32_t length = 0;
    uint32_t address = favorites_address(&length);

    if ((address == 0) || (length != sizeof(*store)) || !flash_read(address, (uint8_t *)store, sizeof(*store)) ||
        (store->version != WX_FAVORITES_VERSION) || (store->count > WX_FAVORITES_MAX)) {
        memset(store, 0, sizeof(*store));
        store->version = WX_FAVORITES_VERSION;
        return false;
    }
    return true;
}

static bool favorites_save_store(const wx_favorites_store_t *store)
{
    return custom_data_write(CUSTOM_DATA_TYPE_WX_FAVORITES, (const uint8_t *)store, sizeof(*store));
}

int ysf_wiresx_favorites_count(void)
{
    return favorites_count_raw();
}

const wx_favorite_t *ysf_wiresx_favorite(int index)
{
    uint32_t address;
    int count;

    if ((index < 0) || !favorites_open(&address, &count) || (index >= count)) {
        return NULL;
    }
    if (!flash_read(address + 2U + ((uint32_t)index * sizeof(wx_favorite_t)), (uint8_t *)&favorite_read,
                    sizeof(favorite_read))) {
        return NULL;
    }
    favorite_read.id[WX_ROOM_ID_LEN] = '\0';
    favorite_read.name[WX_ROOM_NAME_LEN] = '\0';
    return &favorite_read;
}

int ysf_wiresx_favorite_find(const uint8_t room_id[WX_ROOM_ID_LEN])
{
    uint32_t address;
    int count;

    if (!room_id || !favorites_open(&address, &count) || (count <= 0)) {
        return -1;
    }
    for (int i = 0; i < count; i++) {
        uint8_t id[WX_ROOM_ID_LEN];

        if (flash_read(address + 2U + ((uint32_t)i * sizeof(wx_favorite_t)), id, sizeof(id)) &&
            (memcmp(id, room_id, WX_ROOM_ID_LEN) == 0)) {
            return i;
        }
    }
    return -1;
}

uint32_t ysf_wiresx_favorite_mask(const wx_host_t *list, int count)
{
    uint32_t address;
    int total;
    uint32_t mask = 0;

    if (!list || (count <= 0)) {
        return 0;
    }
    if (count > WX_LIST_PER_PAGE) {
        count = WX_LIST_PER_PAGE;
    }
    if (!favorites_open(&address, &total) || (total <= 0)) {
        return 0;
    }
    for (int i = 0; i < total; i++) {
        uint8_t id[WX_ROOM_ID_LEN];

        if (!flash_read(address + 2U + ((uint32_t)i * sizeof(wx_favorite_t)), id, sizeof(id))) {
            continue;
        }
        for (int j = 0; j < count; j++) {
            if (memcmp(id, list[j].id, WX_ROOM_ID_LEN) == 0) {
                mask |= (1UL << j);
                break;
            }
        }
    }
    return mask;
}

int ysf_wiresx_favorites_read(int first, wx_favorite_t *out, int max)
{
    uint32_t address;
    int count;
    int n;

    if (!out || (max <= 0) || (first < 0) || !favorites_open(&address, &count) || (first >= count)) {
        return 0;
    }
    n = count - first;
    if (n > max) {
        n = max;
    }
    if (!flash_read(address + 2U + ((uint32_t)first * sizeof(wx_favorite_t)), (uint8_t *)out,
                    (uint32_t)n * sizeof(wx_favorite_t))) {
        return 0;
    }
    for (int i = 0; i < n; i++) {
        out[i].id[WX_ROOM_ID_LEN] = '\0';
        out[i].name[WX_ROOM_NAME_LEN] = '\0';
    }
    return n;
}

int ysf_wiresx_favorite_toggle(const uint8_t room_id[WX_ROOM_ID_LEN], const char *name)
{
    wx_favorites_store_t store;
    int found = -1;
    size_t n;

    if (!room_id) {
        return -1;
    }
    (void)favorites_read_store(&store);
    for (int i = 0; i < store.count; i++) {
        if (memcmp(store.list[i].id, room_id, WX_ROOM_ID_LEN) == 0) {
            found = i;
            break;
        }
    }
    if (found >= 0) {
        for (int i = found; (i + 1) < store.count; i++) {
            store.list[i] = store.list[i + 1];
        }
        store.count--;
        if (!favorites_save_store(&store)) {
            return -1;
        }
        return 0;
    }
    if (store.count >= WX_FAVORITES_MAX) {
        return -1;
    }
    wx_favorite_t *f = &store.list[store.count++];

    memset(f, 0, sizeof(*f));
    memcpy(f->id, room_id, WX_ROOM_ID_LEN);
    f->id[WX_ROOM_ID_LEN] = '\0';
    n = 0;
    if (name) {
        while ((n < WX_ROOM_NAME_LEN) && name[n]) {
            f->name[n] = name[n];
            n++;
        }
    }
    while ((n > 0) && (f->name[n - 1] == ' ')) {
        f->name[--n] = '\0';
    }
    if (!favorites_save_store(&store)) {
        return -1;
    }
    return 1;
}

bool ysf_wiresx_favorite_remove(int index)
{
    wx_favorites_store_t store;
    int count = favorites_count_raw();

    if ((index < 0) || (index >= count)) {
        return false;
    }
    (void)favorites_read_store(&store);
    if ((index >= store.count)) {
        return false;
    }
    for (int i = index; (i + 1) < store.count; i++) {
        store.list[i] = store.list[i + 1];
    }
    store.count--;
    if (!favorites_save_store(&store)) {
        return false;
    }
    return true;
}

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

/* DX command (YSFGateway processDX()): 5D 71 5F + model byte (the gateway
   ignores the model; 0x29 is FTM-100D, as our GPS frames say). */
static uint8_t wx_build_dx(uint8_t *out)
{
    out[0] = 0x5D; out[1] = WX_CMD_DX; out[2] = 0x5F;
    out[3] = 0x29;
    return 4;
}

/* ---- incremental parse of a reply, byte by byte as the frames arrive ---- */

static void wx_rx_reset(void)
{
    memset(&rx, 0, sizeof(rx));
    rx.hdr_ok = true;
    rx.digits_ok = true;
    rx.cr_ok = true;
}

/* One byte of the reassembled reply. data[0] is the sequence byte, then the
   5D xx 5F 26 header. ALL / SEARCH (YSFGateway sendAllReply() /
   sendSearchReply()): data[22..24] = page size, data[25..27] = total,
   data[28] = 0x0D, entries from 29 in 50-byte blocks ('5' = ALL, '1' =
   SEARCH; padding is spaces). CONNECT (sendConnectReply() /
   sendDisconnectReply()): data[35] = status ('0'/'1' refused, '2'
   disconnected, '3' connected), room id at [36..40], name at [41..56].
   Every reply carries the gateway's additive CRC (CCRC::addCRC): the byte
   after the last 0x03 is the sum of everything up to and including that 0x03.
   Called with the lock held: a completed entry goes straight into its list
   slot, but list_count is only published at the terminator. */
static void wx_rx_byte(uint8_t b)
{
    uint16_t pos = rx.pos;

    if (rx.prev03) {
        rx.cand_seen = true;
        rx.cand_ok = (b == rx.crc); /* rx.crc is the sum up to and including the 0x03 */
    }
    rx.crc = (uint8_t)(rx.crc + b);
    rx.prev03 = (b == 0x03);

    switch (pos) {
        case 1:
            rx.hdr_ok = (b == 0x5D);
            break;
        case 2:
            rx.type = b;
            break;
        case 3:
            if (b != 0x5F) {
                rx.hdr_ok = false;
            }
            break;
        case 4:
            if (b != 0x26) {
                rx.hdr_ok = false;
            }
            break;
        case 25:
        case 26:
        case 27:
            if ((b < '0') || (b > '9')) {
                rx.digits_ok = false;
            } else {
                rx.total = (uint16_t)(rx.total * 10 + (b - '0'));
            }
            break;
        case 28:
            rx.cr_ok = (b == 0x0D);
            break;
        case 35:
            rx.status = b;
            break;
        default:
            break;
    }
    if (((rx.type == WX_RESP_CONN) || (rx.type == WX_RESP_DX)) && (pos >= 36) && (pos <= 40)) {
        rx.conn_room_id[pos - 36] = b;
    } else if (((rx.type == WX_RESP_CONN) || (rx.type == WX_RESP_DX)) && (pos >= 41) && (pos <= 56)) {
        rx.conn_room_name[pos - 41] = (char)b;
        if (pos == 56) {
            rx.conn_room_name[WX_ROOM_NAME_LEN] = '\0';
        }
    }
    if ((rx.type == WX_RESP_ALL) && (pos >= 29)) {
        uint8_t off = (uint8_t)((pos - 29) % 50);

        rx.cur[off] = b;
        if (off == 49) {
            /* Entry starts with '5' (ALL) or '1' (SEARCH); padding is spaces. */
            if (((rx.cur[0] == '5') || (rx.cur[0] == '1')) && (rx.entry_count < WX_LIST_PER_PAGE)) {
                wx_host_t *h = &shared.view.list[rx.entry_count++];

                memcpy(h->id, &rx.cur[1], WX_ROOM_ID_LEN);
                h->id[WX_ROOM_ID_LEN] = '\0';
                memcpy(h->name, &rx.cur[6], WX_ROOM_NAME_LEN);
                h->name[WX_ROOM_NAME_LEN] = '\0';
                memcpy(h->activity, &rx.cur[22], 3);
                h->activity[3] = '\0';
            }
        }
    }
    rx.pos++;
}

/* Feed one chunk of the reassembled stream (its bytes are at stream offsets
   base..base+len-1). A repeated frame overlaps what was fed: skip its head.
   A gap (a frame lost on the air) marks the reply damaged. */
static void wx_rx_feed(const uint8_t *data, int len, uint16_t base)
{
    int start = 0;

    lock();
    if (base > rx.pos) {
        rx.damaged = true;
        rx.pos = base;
    } else if (base < rx.pos) {
        start = (int)(rx.pos - base);
    }
    for (int i = start; i < len; i++) {
        wx_rx_byte(data[i]);
    }
    unlock();
}

/* The terminator arrived: validate what was fed (5D xx 5F 26 header, type
   matching the request in flight, length and additive CRC) and publish. A
   reply of another type, or a damaged one, is not ours: it is dropped and
   the inactivity timeout ends the wait. */
static void wx_rx_complete(void)
{
    bool matched = false;
    bool ok = false;
    bool checking = false;
    wx_state_t want;

    lock();
    want = shared.view.state;
    if (rx.hdr_ok && !rx.damaged && rx.cand_seen && rx.cand_ok) {
        if ((want == WX_CHECKING) && (rx.type == WX_RESP_DX)) {
            matched = true;
            checking = true;
            ok = ((rx.status >= '0') && (rx.status <= '3')) && (rx.pos >= 36) &&
                 ((rx.status != '3') || (rx.pos >= 57));
            if (ok) {
                if (rx.status == '3') {
                    shared.view.state = WX_LINKED;
                    memcpy(shared.view.room_id, rx.conn_room_id, WX_ROOM_ID_LEN);
                    memcpy(shared.view.room_name, rx.conn_room_name, WX_ROOM_NAME_LEN + 1);
                } else {
                    memset(shared.view.room_id, 0, WX_ROOM_ID_LEN);
                    shared.view.room_name[0] = '\0';
                    shared.view.state = ((shared.check_prev == WX_LIST) && (shared.view.list_count > 0))
                                            ? WX_LIST : WX_IDLE;
                }
            } else {
                shared.view.state = shared.check_prev;
            }
        } else if ((want == WX_LIST) && (rx.type == WX_RESP_ALL)) {
            matched = true;
            ok = (rx.pos >= 29) && rx.digits_ok && rx.cr_ok;
            if (ok) {
                shared.view.list_total = rx.total;
                shared.view.list_count = rx.entry_count;
            }
        } else if (((want == WX_CONNECTING) || (want == WX_DISCONNECTING)) &&
                   (rx.type == WX_RESP_CONN)) {
            matched = true;
            ok = ((rx.status >= '0') && (rx.status <= '3')) && (rx.pos >= 36) &&
                 ((rx.status != '3') || (rx.pos >= 57));
            if (ok) {
                if (rx.status == '3') {
                    shared.view.state = WX_LINKED; /* the connect reply sets its own state */
                    memcpy(shared.view.room_id, rx.conn_room_id, WX_ROOM_ID_LEN);
                    memcpy(shared.view.room_name, rx.conn_room_name, WX_ROOM_NAME_LEN + 1);
                } else if (rx.status == '2') {
                    shared.view.state = WX_IDLE;
                    memset(shared.view.room_id, 0, WX_ROOM_ID_LEN);
                    shared.view.room_name[0] = '\0';
                } else {
                    shared.view.state = WX_REFUSED;
                    memset(shared.view.room_id, 0, WX_ROOM_ID_LEN);
                    shared.view.room_name[0] = '\0';
                }
            }
        }
    }
    if (matched) {
        shared.rx_all = false;
        if (!ok && !checking) {
            shared.view.state = WX_TIMEOUT; /* shorter than its type needs */
            shared.view.list_count = 0;
            shared.view.list_total = 0;
        }
    }
    unlock();
    wx_rx_reset();
}

/* ---- public API ---- */

void ysf_wiresx_init(void)
{
    lock();
    memset(&shared, 0, sizeof(shared));
    shared.view.state = WX_IDLE;
    unlock();
    memset(&rx, 0, sizeof(rx));
}

static void wx_timeout_locked(void)
{
    if (shared.rx_all && ((systime_get_ms() - shared.rx_ms) >= WX_TIMEOUT_MS)) {
        shared.rx_all = false;
        if (shared.view.state == WX_CHECKING) {
            shared.view.state = shared.check_prev;
        } else {
            shared.view.state = WX_TIMEOUT;
        }
    }
}

bool ysf_wiresx_active(void)
{
    return ysf_wiresx_state() != WX_IDLE;
}

wx_state_t ysf_wiresx_state(void)
{
    wx_state_t state;

    lock();
    /* Inactivity timeout: a reply that stops arriving for 6 s is dead even if
       the screen that asked for it was left (ysf_wiresx_tick() only runs while
       the Wires-X screen is open). */
    wx_timeout_locked();
    state = shared.view.state;
    unlock();
    return state;
}

void ysf_wiresx_snapshot(wx_snapshot_t *out)
{
    if (!out) {
        return;
    }
    memset(out, 0, sizeof(*out)); /* no indeterminate padding for the screen's change check */
    lock();
    wx_timeout_locked(); /* the screen's timer only snapshots: the timeout shows here too */
    out->state = shared.view.state;
    memcpy(out->room_id, shared.view.room_id, sizeof(out->room_id));
    memcpy(out->room_name, shared.view.room_name, sizeof(out->room_name));
    out->list_page = shared.view.list_page;
    out->list_total = shared.view.list_total;
    out->list_count = shared.view.list_count;
    out->reply_pending = shared.rx_all;
    memcpy(out->list, shared.view.list, sizeof(out->list));
    unlock();
}

/* A request was sent and its reply is still expected: the APRS background listening
   holds its off-channel windows for it (radio_rx.c), else the reply arrives while the
   radio is on the APRS frequency and is lost - the list seemed to hang (#761's cousin).
   The inactivity timeout applies, as in a snapshot. */
bool ysf_wiresx_reply_pending(void)
{
    bool pending;

    lock();
    wx_timeout_locked();
    pending = shared.rx_all;
    unlock();
    return pending;
}

/* The Wires-X screen (the host list) is open: the APRS background listening pauses for the whole
   time, not only around a request (radio_rx.c reads it). Set by the screen's enter / leave. */
static volatile bool screen_in_use;

void ysf_wiresx_screen_active(bool active)
{
    screen_in_use = active;
}

bool ysf_wiresx_screen_busy(void)
{
    return screen_in_use;
}

/* A new list/search request may be sent: not while linked to a room (the
   gateway does not answer ALL/SEARCH then), not while connecting or
   disconnecting, and not while a reply is arriving (a byte in the last three
   seconds). A reply that stalled for longer is fair to re-ask. */
static bool can_request(void)
{
    bool ok;
    uint32_t now = systime_get_ms();

    lock();
    wx_timeout_locked(); /* as busy(): a reply that never came must not block later requests forever */
    ok = !((shared.view.state == WX_LINKED) || (shared.view.state == WX_CONNECTING) ||
           (shared.view.state == WX_DISCONNECTING) ||
           (shared.rx_all && ((now - shared.rx_ms) < 3000U)));
    unlock();
    return ok;
}

static bool busy(void)
{
    bool busy_now;

    lock();
    wx_timeout_locked(); /* the inactivity timeout as the readers apply it: without this a reply that
                            never came (the screen closed on it) left rx_all set forever and every
                            request, the enter check included, was refused with nothing shown */
    busy_now = (shared.view.state == WX_CONNECTING) || (shared.view.state == WX_DISCONNECTING) ||
               shared.rx_all;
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
    shared.rx_ms = systime_get_ms();
    shared.rx_all = true;
    shared.reset_rx = true;
    unlock();
}

bool ysf_wiresx_check(void)
{
    uint8_t buf[20];
    uint8_t len;

    if (busy()) {
        return false;
    }
    len = wx_build_dx(buf);
    if (!ysf_radio_send_wx_command(buf, len)) {
        return false;
    }
    lock();
    shared.check_prev = shared.view.state;
    shared.view.state = WX_CHECKING;
    shared.rx_ms = systime_get_ms();
    shared.rx_all = true;
    shared.reset_rx = true;
    unlock();
    return true;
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

void ysf_wiresx_note_room(const uint8_t room_id[WX_ROOM_ID_LEN])
{
    if (!room_id) {
        return;
    }
    lock();
    /* Inactivity timeout: a stalled reply frees the service so a DTMF room
       change is not blocked forever by a reply that never came. */
    wx_timeout_locked();
    if (shared.rx_all || (shared.view.state == WX_CONNECTING) ||
        (shared.view.state == WX_DISCONNECTING)) {
        unlock();
        return; /* a Wires-X reply is in flight: do not disturb it */
    }
    if (memcmp(room_id, "99999", WX_ROOM_ID_LEN) == 0) {
        shared.view.state = WX_IDLE;
        memset(shared.view.room_id, 0, WX_ROOM_ID_LEN);
        shared.view.room_name[0] = '\0';
    } else {
        shared.view.state = WX_LINKED;
        memcpy(shared.view.room_id, room_id, WX_ROOM_ID_LEN);
        shared.view.room_name[0] = '\0'; /* unknown: the screen shows the id */
    }
    unlock();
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
    if (expecting) {
        shared.rx_ms = systime_get_ms(); /* any frame of the reply: the timeout moves */
    }
    unlock();

    if (reset) {
        wx_rx_reset();
    }
    if (!expecting) {
        return false;
    }

    /* Header: a new reply starts. */
    if (fich->fi == YSF_FI_HC) {
        wx_rx_reset();
        rx.bt = fich->bt;
        rx.header = true;
        return true;
    }

    /* A data frame with no header seen: the tail of an earlier reply, or the
       middle of one we joined late. It is not ours. */
    if (!rx.header) {
        return false;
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
            wx_rx_feed(dch2, 20, base);
        } else {
            /* Later blocks: DCH-2 starts with a 0x00 pad, then 19 data bytes. */
            wx_rx_feed(dch2 + 1, 19, base);
        }
    } else {
        uint16_t p = (uint16_t)(base + ((bn == 0) ? 20 : 19) + (uint16_t)(fn - 2) * 40);

        if (dch1 && (len1 >= 20)) {
            wx_rx_feed(dch1, 20, p);
        }
        if (dch2 && (len2 >= 20)) {
            wx_rx_feed(dch2, 20, (uint16_t)(p + 20));
        }
    }

    return true;
}
