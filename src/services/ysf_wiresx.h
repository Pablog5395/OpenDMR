#ifndef DM32_YSF_WIRESX_H
#define DM32_YSF_WIRESX_H

#include <stdbool.h>
#include <stdint.h>
#include "ysf_core.h"

#define WX_ROOM_ID_LEN    5   // 5 digits of the room id
#define WX_ROOM_NAME_LEN  16  // room name (16 chars)
#define WX_LIST_PER_PAGE  20  // entries per page (ALL reply)
#define WX_FAVORITES_MAX  20  // saved favorites (stored in the codeplug's custom data)

typedef enum {
    WX_IDLE,             // nothing in progress
    WX_CHECKING,         // asking the gateway for the current connection (DX)
    WX_LIST,             // showing the host list (ALL)
    WX_CONNECTING,       // waiting for the CONNECT reply
    WX_LINKED,           // connected to a room / node
    WX_DISCONNECTING,    // waiting for the UNLINK reply
    WX_TIMEOUT,          // no reply in time
    WX_REFUSED,          // refused by the gateway
} wx_state_t;

typedef struct {
    uint8_t id[WX_ROOM_ID_LEN + 1];   // "00014" + NUL
    char    name[WX_ROOM_NAME_LEN + 1];
    uint8_t activity[4];              // "000" + NUL
} wx_host_t;

typedef struct {
    uint8_t id[WX_ROOM_ID_LEN + 1];   // "00014" + NUL
    char    name[WX_ROOM_NAME_LEN + 1];
} wx_favorite_t;

typedef struct {
    wx_state_t state;
    uint8_t  room_id[WX_ROOM_ID_LEN];
    char     room_name[WX_ROOM_NAME_LEN + 1];
    // ALL list
    uint8_t  list_page;           // 0, 1, 2 ..
    uint16_t list_total;          // hosts in all (up to 999)
    uint8_t  list_count;          // hosts in this page
    wx_host_t list[WX_LIST_PER_PAGE];
} wx_view_t;

/* One copy for drawing: the receive task publishes a reply in a short critical
   section while the framework draws the screen in several passes (ui.c), so the
   screen takes this copy once a frame and always draws the same one. */
typedef struct {
    wx_state_t state;
    uint8_t  room_id[WX_ROOM_ID_LEN];
    char     room_name[WX_ROOM_NAME_LEN + 1];
    uint8_t  list_page;
    uint16_t list_total;
    uint8_t  list_count;
    bool     reply_pending; /* a reply to the last request is expected */
    wx_host_t list[WX_LIST_PER_PAGE];
} wx_snapshot_t;

void ysf_wiresx_snapshot(wx_snapshot_t *out);

/* A request was sent and its reply is still expected (the inactivity timeout applies):
   the APRS background listening holds its off-channel windows for it, so the reply is
   not missed while the radio is tuned to the APRS frequency. */
bool ysf_wiresx_reply_pending(void);

/* The Wires-X screen is open (the host list in use): the APRS background listening pauses
   while it is, resuming ~3 s after it closes. The screen sets this in its enter / leave. */
void ysf_wiresx_screen_active(bool active);
bool ysf_wiresx_screen_busy(void);

/* The saved favorite rooms/nodes (CUSTOM_DATA_TYPE_WX_FAVORITES, at most
   WX_FAVORITES_MAX): a list kept across power off. The UI shows them and can
   add/remove the selected room, list, or connected room. */
int ysf_wiresx_favorites_count(void);
const wx_favorite_t *ysf_wiresx_favorite(int index);
int ysf_wiresx_favorite_find(const uint8_t room_id[WX_ROOM_ID_LEN]); // -1: not saved
int ysf_wiresx_favorite_toggle(const uint8_t room_id[WX_ROOM_ID_LEN], const char *name); // 1 added, 0 removed, -1 full
bool ysf_wiresx_favorite_remove(int index);
/* Bit i set when entry i of the list (up to WX_LIST_PER_PAGE) is a saved favorite.
   Reads flash once: the screen caches it per list instead of a lookup per row. */
uint32_t ysf_wiresx_favorite_mask(const wx_host_t *list, int count);
/* Copy up to max saved favorites from first into out (contiguous flash read): how many. */
int ysf_wiresx_favorites_read(int first, wx_favorite_t *out, int max);

void ysf_wiresx_init(void);
bool ysf_wiresx_active(void);
wx_state_t ysf_wiresx_state(void);

/* Ask the gateway for its current connection state (DX command). The reply
   updates the linked room (or clears it) without losing a cached list; false:
   a request is already in flight or the command could not be sent. */
bool ysf_wiresx_check(void);

/* Ask for the host list (ALL command, page 0). Refused while linked to a
   room: the gateway does not answer ALL then; disconnect first. */
bool ysf_wiresx_list_request(void);

/* Search the rooms by name substring IN THE GATEWAY (SEARCH command): the
   gateway filters and returns only the matches, 20 per page. page: 0, 1 ..
   Refused while linked to a room, as the list. */
bool ysf_wiresx_search(const char *text, uint8_t page);

/* A room change sent outside this service (the DTMF room entry: #12345
   connects, #99999 drops) updates the linked state, so a later list/search
   disconnects first only when a room really is in use. Ignored while a
   Wires-X reply is in flight. */
void ysf_wiresx_note_room(const uint8_t room_id[WX_ROOM_ID_LEN]);

/* Ask for the next page of hosts (index +20). */
bool ysf_wiresx_list_next(void);

/* Ask for the previous page of hosts. */
bool ysf_wiresx_list_prev(void);

/* Connect to a 5-digit room. */
bool ysf_wiresx_connect(const uint8_t room_id[5]);

/* Disconnect (UNLINK). */
bool ysf_wiresx_disconnect(void);

/* Process a Data FR frame received over the air: true if it was a Wires-X reply. */
/* dch1: data channel 1 (20 bytes); dch2: data channel 2 (20 bytes, may be NULL) */
/* fich: the frame's FICH (fi/fn/ft/bn/bt for the multi-frame reassembly) */
bool ysf_wiresx_rx_data(const uint8_t *dch1, int len1, const uint8_t *dch2, int len2, const ysf_fich_t *fich);

#endif
