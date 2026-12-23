/*
 * WIRES-X / YSF minimal service.
 *
 * Commands over YSF Data FR frames (FI=COMMUNICATIONS, DT=DATA_FR):
 *   DX      = 5D 71 5F + 2 model bytes          -> find local node (not used here)
 *   ALL     = 5D 66 5F ...                      -> host list (not used here)
 *   CONNECT = 5D 23 5F + room_id(5 digits)      -> connect to room
 *   DISCONNECT= 5D 2A 5F                        -> disconnect
 *
 * Replies come back as Data FR frames (FI=COMMUNICATIONS, fn=1) and are parsed
 * here in ysf_wiresx_rx_data().
 */

#include "ysf_wiresx.h"
#include "ysf_radio.h"
#include "codeplug.h"
#include <string.h>

volatile wx_view_t wx;

#define WX_TIMEOUT_MS 15000U

#define WX_CMD_CONNECT 0x23U
#define WX_CMD_DISC    0x2AU
#define WX_RESP_CONN   0x41U

static bool wx_busy(void)
{
    /* Solo estamos ocupados mientras esperamos una respuesta del gateway. */
    return (wx.state == WX_CONNECTING) || (wx.state == WX_DISCONNECTING);
}

/* ---- build a Wires-X command buffer ---- */

/* CONNECT command: 5D 23 5F + filler(0x00) + room_id(5 digits ASCII)
   processConnect() reads m_command + 5, so the room id starts at m_command[5]. */
static uint8_t wx_build_connect(uint8_t *out, const uint8_t *room_id)
{
    out[0] = 0x5D; out[1] = WX_CMD_CONNECT; out[2] = 0x5F;
    out[3] = 0x00; // filler (m_command[4])
    memcpy(out + 4, room_id, 5);
    return 9;
}

/* DISCONNECT command: 5D 2A 5F */
static uint8_t wx_build_disconnect(uint8_t *out)
{
    out[0] = 0x5D; out[1] = WX_CMD_DISC; out[2] = 0x5F;
    return 3;
}

/* ---- parse a connect/disconnect reply ----
   data[1..4] = 5D 41 5F 26, data[35] = status
   ('0' failed/offline, '2' disconnected, '3' connected),
   room id at data[36..40], room name at data[41..56]. */
static bool wx_parse_conn_reply(const uint8_t *data, uint16_t len)
{
    if (len < 36 || data[2] != WX_RESP_CONN) return false;

    if (data[35] == '3') {
        if (len >= 41) {
            memcpy(wx.room_id, &data[36], WX_ROOM_ID_LEN);
            wx.room_id[WX_ROOM_ID_LEN] = '\0';
        }
        if (len >= 57) {
            memcpy(wx.room_name, &data[41], WX_ROOM_NAME_LEN);
            wx.room_name[WX_ROOM_NAME_LEN] = '\0';
        }
        wx.state = WX_LINKED;
    } else if (data[35] == '2') {
        wx.state = WX_IDLE;
    } else {
        wx.state = WX_REFUSED;
    }
    return true;
}

static bool wx_parse_reply(const uint8_t *data, uint16_t len)
{
    if (len < 36) return false;
    if (data[2] == WX_RESP_CONN) {
        return wx_parse_conn_reply(data, len);
    }
    return false;
}

/* ---- API pública ---- */

void ysf_wiresx_init(void)
{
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

void ysf_wiresx_snapshot(wx_snapshot_t *out)
{
    if (!out) {
        return;
    }
    out->state = wx.state;
    memcpy(out->room_id, (const void *)wx.room_id, WX_ROOM_ID_LEN);
    memcpy(out->room_name, (const void *)wx.room_name, sizeof(out->room_name));
}

bool ysf_wiresx_connect(const uint8_t room_id[5])
{
    if (wx_busy()) return false;

    uint8_t buf[20];
    uint8_t len = wx_build_connect(buf, room_id);
    if (!ysf_radio_send_wx_command(buf, len)) {
        return false;
    }

    memcpy(wx.room_id, room_id, WX_ROOM_ID_LEN);
    wx.state = WX_CONNECTING;
    wx.started_ms = systime_get_ms();
    return true;
}

bool ysf_wiresx_disconnect(void)
{
    if (wx_busy()) return false;

    uint8_t buf[20];
    uint8_t len = wx_build_disconnect(buf);
    if (!ysf_radio_send_wx_command(buf, len)) {
        return false;
    }

    wx.state = WX_DISCONNECTING;
    wx.started_ms = systime_get_ms();
    return true;
}

void ysf_wiresx_tick(uint32_t now_ms)
{
    if ((wx.state == WX_CONNECTING) || (wx.state == WX_DISCONNECTING)) {
        if (now_ms - wx.started_ms >= WX_TIMEOUT_MS) {
            wx.state = WX_TIMEOUT;
        }
    }
}

/* Procesa una trama Data FR recibida del aire: true si fue un comando Wires-X consumido. */
bool ysf_wiresx_rx_data(const uint8_t *dch1, int len1, const uint8_t *dch2, int len2, const ysf_fich_t *fich)
{
    if (!fich) return false;
    /* Data FR frames only, fn=1 (data block). */
    if (fich->fi != YSF_FI_CC || fich->fn != 1) return false;
    if (!wx_busy()) return false;

    /* Reassemble reply: fn=1 block carries 20 bytes in DCH-2. */
    /* (Minimal: just copy whatever we get and try to parse.) */
    (void)dch1; (void)len1; (void)dch2; (void)len2;

    return false; // Not implemented: we don't reassemble multi-frame replies yet
}
