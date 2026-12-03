/*
 * WIRES-X / YSF host list service.
 *
 * Commands over YSF Data FR frames (FI=COMMUNICATIONS, DT=DATA_FR), as decoded by
 * YSFGateway's process() in WiresX.cpp:
 *   DX      = 5D 71 5F + 2 model bytes          -> find local node
 *   ALL     = 5D 66 5F + "01" + index(3 digits) -> host list (20 per page)
 *   CONNECT = 5D 23 5F + room_id(5 digits)      -> connect to room
 *   DISCONNECT= 5D 2A 5F                        -> disconnect
 *
 * Replies come back as Data FR frames and are parsed here in ysf_wiresx_rx_data().
 * The ALL reply can span multiple Data FR frames (each carries up to 40 bytes: 20 in
 * DCH-1 + 20 in DCH-2), so we reassemble the full response before parsing.
 */

#include "ysf_wiresx.h"
#include "ysf_radio.h"
#include "codeplug.h"
#include "crc.h"
#include "systime.h"
#include <string.h>

volatile wx_view_t wx;

#define WX_TIMEOUT_MS 15000U

#define WX_CMD_DX      0x71U
#define WX_CMD_ALL     0x66U
#define WX_CMD_CONNECT 0x23U
#define WX_CMD_DISC    0x2AU
#define WX_RESP_ALL    0x46U
#define WX_RESP_CONN   0x41U

static bool wx_busy(void)
{
    return (wx.state != WX_IDLE) && (wx.state != WX_LINKED) && (wx.state != WX_LIST);
}

/* ---- build a Wires-X command buffer ---- */

/* DX command: 5D 71 5F + 2 model bytes (FT-2D style: 0x28 0x20) */
static uint8_t wx_build_dx(uint8_t *out)
{
    out[0] = 0x5D; out[1] = WX_CMD_DX; out[2] = 0x5F;
    out[3] = 0x28; out[4] = 0x20;
    return 5;
}

/* ALL command: 5D 66 5F + '0' + '1' + index(3 digits)
   YSFGateway processAll() receives m_command + 5, so:
     data[0] = m_command[5] must be '0' (ALL type)
     data[1] = m_command[6] must be '1' (page flag)
     data[2..4] = m_command[7..9] = 3-digit index
   The byte at m_command[4] is not used by processAll for ALL. */
static uint8_t wx_build_all(uint8_t *out, void *arg)
{
    uint8_t page = *(uint8_t *)arg;
    uint8_t index = (uint8_t)(page * 20 + 1); // 001, 021, 041 ..
    out[0] = 0x5D; out[1] = WX_CMD_ALL; out[2] = 0x5F;
    out[3] = '0';   // m_command[4]: filler (not used by processAll for ALL)
    out[4] = '0';   // m_command[5] = data[0] = '0' (ALL)
    out[5] = '1';   // m_command[6] = data[1] = '1'
    out[6] = (uint8_t)('0' + index / 100);     // m_command[7] = index[0]
    out[7] = (uint8_t)('0' + (index % 100) / 10); // m_command[8] = index[1]
    out[8] = (uint8_t)('0' + index % 10);       // m_command[9] = index[2]
    return 9;
}

/* CONNECT command: 5D 23 5F + room_id(5 digits ASCII) */
static uint8_t wx_build_connect(uint8_t *out, void *arg)
{
    const uint8_t *room_id = (const uint8_t *)arg;
    out[0] = 0x5D; out[1] = WX_CMD_CONNECT; out[2] = 0x5F;
    memcpy(out + 3, room_id, 5);
    return 8;
}

/* DISCONNECT command: 5D 2A 5F */
static uint8_t wx_build_disconnect(uint8_t *out, void *arg)
{
    (void)arg;
    out[0] = 0x5D; out[1] = WX_CMD_DISC; out[2] = 0x5F;
    return 3;
}

/* ---- send helper ---- */

static bool wx_send(uint8_t cmd, uint8_t (*build)(uint8_t *, void *), void *arg)
{
    if (wx_busy()) return false;
    uint8_t buf[20];
    uint8_t len = build(buf, arg);
    wx.state = (cmd == WX_CMD_CONNECT) ? WX_CONNECTING :
               (cmd == WX_CMD_DISC)    ? WX_DISCONNECTING : WX_LIST;
    wx.started_ms = systime_get_ms();
    return ysf_radio_send_wx_command(buf, len);
}

/* ---- parse a complete ALL reply (reassembled from multiple frames) ---- */

static void wx_parse_all_reply(const uint8_t *data, uint16_t len)
{
    if (len < 40) return; /* too short for a valid ALL response */

    /* Find ALL_RESP marker (0x46) at data[1] */
    if (data[1] != WX_RESP_ALL) return;

    /* data[5..6] = '2','1' ; data[22..24] = entries on page ; data[25..27] = total */
    wx.list_total = (uint8_t)((data[25] - '0') * 100 + (data[26] - '0') * 10 + (data[27] - '0'));
    if (wx.list_total > 99) wx.list_total = 99; // uint8_t max

    wx.list_count = 0;
    int offset = 29;
    for (int i = 0; i < WX_LIST_PER_PAGE && offset + 50 <= (int)len; i++, offset += 50) {
        wx_host_t *h = &wx.list[wx.list_count];
        memcpy(h->id, &data[offset + 1], WX_ROOM_ID_LEN);
        h->id[WX_ROOM_ID_LEN] = '\0';
        memcpy(h->name, &data[offset + 6], WX_ROOM_NAME_LEN);
        h->name[WX_ROOM_NAME_LEN] = '\0';
        memcpy(h->activity, &data[offset + 22], 3);
        h->activity[3] = '\0';
        wx.list_count++;
    }
    wx.state = WX_LIST;
}

/* ---- API pública ---- */

void ysf_wiresx_init(void)
{
    wx_view_t tmp;
    memset(&tmp, 0, sizeof(tmp));
    wx = tmp;
    wx.state = WX_IDLE;
}

bool ysf_wiresx_active(void)
{
    return wx.state != WX_IDLE;
}

wx_state_t ysf_wiresx_state(void)
{
    return wx.state;
}

bool ysf_wiresx_dx(void)
{
    uint8_t buf[20];
    uint8_t len = wx_build_dx(buf);
    wx.state = WX_CONNECTING;
    wx.started_ms = systime_get_ms();
    return ysf_radio_send_wx_command(buf, len);
}

bool ysf_wiresx_list_request(void)
{
    if (wx_busy()) return false;
    wx_view_t tmp = wx;
    tmp.list_page = 0;
    tmp.list_count = 0;
    tmp.list_total = 0;
    tmp.state = WX_LIST;
    tmp.started_ms = systime_get_ms();
    // prepare reassembly buffer
    tmp.rx_len = 0;
    tmp.rx_all = true;
    wx = tmp;

    uint8_t page = 0;
    uint8_t buf[20];
    uint8_t len = wx_build_all(buf, &page);
    return ysf_radio_send_wx_command(buf, len);
}

bool ysf_wiresx_list_next(void)
{
    if (wx.state != WX_LIST) return false;
    wx_view_t tmp = wx;
    tmp.list_page = (uint8_t)(tmp.list_page + 1);
    tmp.started_ms = systime_get_ms();
    tmp.rx_len = 0;
    tmp.rx_all = true;
    wx = tmp;

    uint8_t page = wx.list_page;
    uint8_t buf[20];
    uint8_t len = wx_build_all(buf, &page);
    return ysf_radio_send_wx_command(buf, len);
}

bool ysf_wiresx_connect(const uint8_t room_id[5])
{
    if (wx_busy()) return false;
    wx_view_t tmp = wx;
    memcpy(tmp.room_id, room_id, WX_ROOM_ID_LEN);
    tmp.state = WX_CONNECTING;
    tmp.started_ms = systime_get_ms();
    tmp.rx_len = 0;
    tmp.rx_all = false;
    wx = tmp;

    uint8_t buf[20];
    uint8_t len = wx_build_connect(buf, (void *)room_id);
    return ysf_radio_send_wx_command(buf, len);
}

bool ysf_wiresx_disconnect(void)
{
    if (wx_busy()) return false;
    wx_view_t tmp = wx;
    tmp.state = WX_DISCONNECTING;
    tmp.started_ms = systime_get_ms();
    tmp.rx_len = 0;
    tmp.rx_all = false;
    wx = tmp;

    uint8_t buf[20];
    uint8_t len = wx_build_disconnect(buf, NULL);
    return ysf_radio_send_wx_command(buf, len);
}

void ysf_wiresx_tick(uint32_t now_ms)
{
    if ((wx.state == WX_CONNECTING) || (wx.state == WX_DISCONNECTING) ||
        (wx.state == WX_LIST)) {
        if (now_ms - wx.started_ms >= WX_TIMEOUT_MS) {
            if (wx.state == WX_LIST && wx.rx_len >= 40) {
                // timeout while waiting for ALL reply: parse what we have
                wx_parse_all_reply(wx.rx_buf, wx.rx_len);
                wx.rx_len = 0;
                wx.rx_all = false;
            } else {
                wx.state = WX_TIMEOUT;
            }
        }
    }
}

bool ysf_wiresx_rx_data(const uint8_t *dch1, int len1, const uint8_t *dch2, int len2, const ysf_fich_t *fich)
{
    if (!dch1 || len1 < 1 || !fich) return false;

    uint8_t fn = fich->fn;

    // fn == 0: first data frame of a response, reset reassembly buffer
    if (fn == 0) {
        wx.rx_len = 0;
        wx.rx_all = true;
        return true;
    }

    if (!wx.rx_all) return false; // not assembling an ALL reply

    // Accumulate useful data bytes from DCH-1 and DCH-2
    // fn == 1: DCH-1 has CSD2 (not useful), DCH-2 has 20 bytes of data
    // fn >= 2: both DCH-1 and DCH-2 have 20 bytes each
    if (fn == 1) {
        if (dch2 && len2 >= 20) {
            if (wx.rx_len + 20 <= (uint16_t)sizeof(wx.rx_buf)) {
                memcpy(wx.rx_buf + wx.rx_len, dch2, 20);
                wx.rx_len += 20;
            }
        }
    } else {
        if (dch1 && len1 >= 20) {
            if (wx.rx_len + 20 <= (uint16_t)sizeof(wx.rx_buf)) {
                memcpy(wx.rx_buf + wx.rx_len, dch1, 20);
                wx.rx_len += 20;
            }
        }
        if (dch2 && len2 >= 20) {
            if (wx.rx_len + 20 <= (uint16_t)sizeof(wx.rx_buf)) {
                memcpy(wx.rx_buf + wx.rx_len, dch2, 20);
                wx.rx_len += 20;
            }
        }
    }

    return true;
}
