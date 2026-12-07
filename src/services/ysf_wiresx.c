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
    /* Solo estamos ocupados mientras esperamos una respuesta del gateway. Un
       TIMEOUT o una lista ya cargada no impiden pedir de nuevo. */
    return (wx.state == WX_CONNECTING) || (wx.state == WX_DISCONNECTING) ||
           (wx.state == WX_LIST && wx.rx_all);
}

/* ---- build a Wires-X command buffer ---- */

/* DX command: 5D 71 5F + 2 model bytes (FT-2D style: 0x28 0x20) */
static uint8_t wx_build_dx(uint8_t *out)
{
    out[0] = 0x5D; out[1] = WX_CMD_DX; out[2] = 0x5F;
    out[3] = 0x28; out[4] = 0x20;
    return 5;
}

/* ALL command: 5D 66 5F + filler(0x00) + '0' + '1' + index(3 digits)
   YSFGateway processAll() receives m_command + 5, so:
     m_command[5] = data[0] must be '0' (ALL type)
     m_command[6] = data[1] must be '1' (page flag)
     m_command[7..9] = 3-digit index
   m_command[4] is skipped by processAll. */
static uint8_t wx_build_all(uint8_t *out, void *arg)
{
    uint8_t page = *(uint8_t *)arg;
    uint16_t index = (uint16_t)(page * 20 + 1); // 001, 021, 041 .. (hasta 999)
    out[0] = 0x5D; out[1] = WX_CMD_ALL; out[2] = 0x5F;
    out[3] = 0x00;                                // filler (m_command[4])
    out[4] = '0';                                 // m_command[5] = data[0]  ('0' = ALL)
    out[5] = '1';                                 // m_command[6] = data[1]
    out[6] = (uint8_t)('0' + (index / 100) % 10); // m_command[7] = index[0]
    out[7] = (uint8_t)('0' + (index / 10) % 10);  // m_command[8] = index[1]
    out[8] = (uint8_t)('0' + index % 10);         // m_command[9] = index[2]
    return 9;
}

/* SEARCH command (YSFGateway processAll(): data[0]=='1' && data[1]=='1'):
   5D 66 5F 00 '1' '1' index(3) + 16 caracteres del texto (mayusculas, relleno
   con espacios). El gateway filtra las salas por subcadena del nombre y
   responde con el mismo formato que ALL (entradas que empiezan con '1'). */
static uint8_t wx_build_search(uint8_t *out, uint8_t page, const char *text)
{
    uint16_t index = (uint16_t)(page * 20 + 1);
    int j = 0;

    out[0] = 0x5D; out[1] = WX_CMD_ALL; out[2] = 0x5F;
    out[3] = 0x00;
    out[4] = '1';                                 // data[0]: SEARCH
    out[5] = '1';                                 // data[1]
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
    out[3] = 0x00; // filler (m_command[4])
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

/* ---- parse a complete reply (reassembled from multiple frames) ---- */

static bool wx_parse_all_reply(const uint8_t *data, uint16_t len)
{
    if (len < 32) return false; /* sequence + marker + total + first entry */

    /* data[0] = sequence byte; data[1..4] = 5D 46 5F 26 (ALL reply) */
    if (data[1] != 0x5D || data[2] != WX_RESP_ALL || data[3] != 0x5F || data[4] != 0x26) {
        return false;
    }

    /* YSFGateway sendAllReply(): data[5]='2', data[6]='1', data[7..11] = node id,
       data[12..21] = node, data[22..24] = page size ("020"), data[25..27] = total,
       data[28] = 0x0D, entries from 29 in 50-byte blocks. */
    uint16_t total = 0;
    int total_off = -1;
    if (len >= 29 && data[28] == 0x0D &&
        data[25] >= '0' && data[25] <= '9' && data[26] >= '0' && data[26] <= '9' &&
        data[27] >= '0' && data[27] <= '9') {
        total = (uint16_t)((data[25] - '0') * 100 + (data[26] - '0') * 10 + (data[27] - '0'));
        total_off = 29;
    } else if (data[5] >= '0' && data[5] <= '9' && data[6] >= '0' && data[6] <= '9' &&
               data[7] >= '0' && data[7] <= '9') {
        /* Older/alternative gateways: total at 5..7, CR-separated entries from 8. */
        total = (uint16_t)((data[5] - '0') * 100 + (data[6] - '0') * 10 + (data[7] - '0'));
        total_off = 8;
    } else {
        return false;
    }
    wx.list_total = total;
    wx.list_count = 0;

    if (total_off == 29) {
        /* YSFGateway: fixed 50-byte entries, each ending in 0x0D at +49. */
        int offset = 29;
        for (int i = 0; i < WX_LIST_PER_PAGE && offset + 50 <= (int)len; i++, offset += 50) {
            /* Entry starts with '5' (ALL) or '1' (SEARCH); padding is spaces. */
            if (data[offset] != '5' && data[offset] != '1') break;
            wx_host_t *h = &wx.list[wx.list_count];
            memcpy(h->id, &data[offset + 1], WX_ROOM_ID_LEN);
            h->id[WX_ROOM_ID_LEN] = '\0';
            memcpy(h->name, &data[offset + 6], WX_ROOM_NAME_LEN);
            h->name[WX_ROOM_NAME_LEN] = '\0';
            memcpy(h->activity, &data[offset + 22], 3);
            h->activity[3] = '\0';
            wx.list_count++;
        }
    } else {
        /* Alternative: entries separated by 0x0D (CR). */
        int off = total_off;
        while (off < (int)len && wx.list_count < WX_LIST_PER_PAGE) {
            while (off < (int)len && data[off] == 0x0D) off++;
            if (off >= (int)len) break;
            if (data[off] != '5' && data[off] != '1') break;
            if (off + 25 > (int)len) break;
            wx_host_t *h = &wx.list[wx.list_count];
            memcpy(h->id, &data[off + 1], WX_ROOM_ID_LEN);
            h->id[WX_ROOM_ID_LEN] = '\0';
            memcpy(h->name, &data[off + 6], WX_ROOM_NAME_LEN);
            h->name[WX_ROOM_NAME_LEN] = '\0';
            memcpy(h->activity, &data[off + 22], 3);
            h->activity[3] = '\0';
            wx.list_count++;
            int nl = off;
            while (nl < (int)len && data[nl] != 0x0D) nl++;
            off = (nl < (int)len) ? nl + 1 : nl;
        }
    }
    wx.state = WX_LIST;
    return true;
}

/* CONNECT / DISCONNECT reply: data[1..4] = 5D 41 5F 26, data[35] = status
   ('0' failed/offline, '2' disconnected, '3' connected), room id at data[36..40],
   room name at data[41..56]. */
static bool wx_parse_conn_reply(const uint8_t *data, uint16_t len)
{
    if (len < 36 || data[2] != WX_RESP_CONN) return false;

    if (data[35] == '3') {
        if (len >= 41) {
            memcpy(wx.room_id, &data[36], WX_ROOM_ID_LEN);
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
    if (len < 40) return false;
    if (data[2] == WX_RESP_ALL) {
        return wx_parse_all_reply(data, len);
    }
    if (data[2] == WX_RESP_CONN) {
        return wx_parse_conn_reply(data, len);
    }
    return false;
}

/* ---- API pública ---- */

void ysf_wiresx_init(void)
{
    wx_view_t tmp;
    memset(&tmp, 0, sizeof(tmp));
    wx = tmp;
    wx.state = WX_IDLE;
}

/* Procesa una respuesta WIRES-X que llega en un frame YSF normal (VD2) en lugar
   de Data FR. El gateway envia la respuesta ALL como datos de red y MMDVMHost la
   retransmite por RF como un frame VD2 cuyo DCH-1(fn=0) empieza con 0x5D. */
bool ysf_wiresx_rx_vd2(const uint8_t *dch1, int len1)
{
    if (!dch1 || len1 < 20 || !wx.rx_all) return false;
    /* Only frames whose DCH-1 starts with the Wires-X marker 0x5D belong to us. */
    if (dch1[0] != 0x5D && dch1[1] != 0x5D) return false;

    /* Copia los datos al buffer de reensamblado (como un bloque CC fn=1). */
    if (wx.rx_len + (uint16_t)len1 <= (uint16_t)sizeof(wx.rx_buf)) {
        memcpy(wx.rx_buf + wx.rx_len, dch1, (uint16_t)len1);
        wx.rx_len += (uint16_t)len1;
    }

    /* Guarda copia para diagnostico. */
    memcpy(wx.rx_direct, dch1, (len1 > 20) ? 20 : (uint16_t)len1);
    wx.rx_direct_ok = true;

    /* Si ya tenemos datos suficientes, intenta parsear la respuesta. Un
       bloque VD2 lleva 20 bytes; la respuesta ALL completa puede ocupar varios
       frames. Si el primer bloque ya tiene el marcador y el total, parseamos. */
    if (wx.rx_len >= 8 && wx.rx_buf[2] == WX_RESP_ALL) {
        if (wx_parse_reply(wx.rx_buf, wx.rx_len)) {
            wx.rx_len = 0;
            wx.rx_all = false;
            return true;
        }
    }
    return true;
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
    /* Copia de los campos que dibuja la pantalla. No hace falta seccion
       critica: como mucho una copia pilla una entrada a medio escribir y ese
       cuadro sale raro; el siguiente ya esta bien. */
    out->state = wx.state;
    memcpy(out->room_id, (const void *)wx.room_id, WX_ROOM_ID_LEN);
    memcpy(out->room_name, (const void *)wx.room_name, sizeof(out->room_name));
    out->list_page = wx.list_page;
    out->list_total = wx.list_total;
    out->list_count = wx.list_count;
    memcpy(out->list, (const void *)wx.list, sizeof(out->list));
    out->rx_frames = wx.rx_frames;
    out->rx_direct_ok = wx.rx_direct_ok;
    out->dbg_len = wx.dbg_len;
    memcpy(out->dbg_hdr, (const void *)wx.dbg_hdr, sizeof(out->dbg_hdr));
    out->dbg_28 = wx.dbg_28;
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
    /* A request still waiting for its reply can be repeated after a couple of
       seconds (the gateway may have missed the command); connecting or
       disconnecting is not interrupted. */
    if ((wx.state == WX_CONNECTING) || (wx.state == WX_DISCONNECTING)) {
        return false;
    }
    if ((wx.state == WX_LIST) && wx.rx_all &&
        ((systime_get_ms() - wx.started_ms) < 2000U)) {
        return false;
    }

    uint8_t page = 0;
    uint8_t buf[20];
    uint8_t len = wx_build_all(buf, &page);
    if (!ysf_radio_send_wx_command(buf, len)) {
        return false;
    }

    wx_view_t tmp = wx;
    tmp.list_page = 0;
    tmp.list_count = 0;
    tmp.list_total = 0;
    tmp.state = WX_LIST;
    tmp.started_ms = systime_get_ms();
    // prepare reassembly buffer
    tmp.rx_len = 0;
    tmp.rx_all = true;
    tmp.rx_direct_ok = false;
    tmp.rx_frames = 0;
    tmp.rx_bt = 0;
    tmp.rx_cur_bn = 0;
    tmp.dbg_len = 0;
    wx = tmp;
    return true;
}

/* Pide una pagina de la lista (0, 1, 2 ..): el gateway manda 20 hosts por
   pagina. Mientras llega la respuesta se ocultan las entradas anteriores. */
static bool wx_request_page(uint8_t page)
{
    if ((wx.state == WX_CONNECTING) || (wx.state == WX_DISCONNECTING)) {
        return false;
    }
    if (wx.rx_all && ((systime_get_ms() - wx.started_ms) < 2000U)) {
        return false;
    }

    uint8_t buf[20];
    uint8_t len = wx_build_all(buf, &page);
    if (!ysf_radio_send_wx_command(buf, len)) {
        return false;
    }

    wx_view_t tmp = wx;
    tmp.list_page = page;
    tmp.list_count = 0;
    tmp.state = WX_LIST;
    tmp.started_ms = systime_get_ms();
    tmp.rx_len = 0;
    tmp.rx_all = true;
    tmp.rx_direct_ok = false;
    tmp.rx_frames = 0;
    tmp.rx_bt = 0;
    tmp.rx_cur_bn = 0;
    tmp.dbg_len = 0;
    wx = tmp;
    return true;
}

bool ysf_wiresx_request_page(uint8_t page)
{
    return wx_request_page(page);
}

/* Busca salas por subcadena del nombre en el propio gateway (comando SEARCH):
   el gateway filtra y devuelve solo coincidencias (20 por pagina, total en
   wx.list_total). El texto se manda tal cual (el gateway lo pasa a mayusculas). */
bool ysf_wiresx_search(const char *text, uint8_t page)
{
    if ((wx.state == WX_CONNECTING) || (wx.state == WX_DISCONNECTING)) {
        return false;
    }
    if (!text || (text[0] == '\0')) {
        return false;
    }
    if (wx.rx_all && ((systime_get_ms() - wx.started_ms) < 2000U)) {
        return false;
    }

    uint8_t buf[32];
    uint8_t len = wx_build_search(buf, page, text);
    if (!ysf_radio_send_wx_command(buf, len)) {
        return false;
    }

    wx_view_t tmp = wx;
    tmp.list_page = page;
    tmp.list_count = 0;
    tmp.list_total = 0;
    tmp.state = WX_LIST;
    tmp.started_ms = systime_get_ms();
    tmp.rx_len = 0;
    tmp.rx_all = true;
    tmp.rx_direct_ok = false;
    tmp.rx_frames = 0;
    tmp.rx_bt = 0;
    tmp.rx_cur_bn = 0;
    tmp.dbg_len = 0;
    wx = tmp;
    return true;
}

bool ysf_wiresx_list_next(void)
{
    if (wx.state != WX_LIST) return false;
    return wx_request_page((uint8_t)(wx.list_page + 1));
}

bool ysf_wiresx_list_prev(void)
{
    if (wx.state != WX_LIST || wx.list_page == 0) return false;
    return wx_request_page((uint8_t)(wx.list_page - 1));
}

bool ysf_wiresx_connect(const uint8_t room_id[5])
{
    if (wx_busy()) return false;

    uint8_t buf[20];
    uint8_t len = wx_build_connect(buf, (void *)room_id);
    if (!ysf_radio_send_wx_command(buf, len)) {
        return false;
    }

    wx_view_t tmp = wx;
    memcpy(tmp.room_id, room_id, WX_ROOM_ID_LEN);
    tmp.state = WX_CONNECTING;
    tmp.started_ms = systime_get_ms();
    tmp.rx_len = 0;
    tmp.rx_all = true;
    tmp.rx_frames = 0;
    tmp.rx_bt = 0;
    tmp.rx_cur_bn = 0;
    tmp.dbg_len = 0;
    wx = tmp;
    return true;
}

bool ysf_wiresx_disconnect(void)
{
    if (wx_busy()) return false;

    uint8_t buf[20];
    uint8_t len = wx_build_disconnect(buf, NULL);
    if (!ysf_radio_send_wx_command(buf, len)) {
        return false;
    }

    wx_view_t tmp = wx;
    tmp.state = WX_DISCONNECTING;
    tmp.started_ms = systime_get_ms();
    tmp.rx_len = 0;
    tmp.rx_all = true;
    tmp.rx_frames = 0;
    tmp.rx_bt = 0;
    tmp.rx_cur_bn = 0;
    tmp.dbg_len = 0;
    wx = tmp;
    return true;
}

/* Guarda un resumen de lo recibido justo antes de parsear, para poder verlo
   en pantalla si el parseo falla (marcador, byte 28, longitud). */
static void wx_dbg_capture(void)
{
    wx.dbg_len = wx.rx_len;
    wx.dbg_hdr[0] = (wx.rx_len > 1) ? wx.rx_buf[1] : 0;
    wx.dbg_hdr[1] = (wx.rx_len > 2) ? wx.rx_buf[2] : 0;
    wx.dbg_hdr[2] = (wx.rx_len > 3) ? wx.rx_buf[3] : 0;
    wx.dbg_hdr[3] = (wx.rx_len > 4) ? wx.rx_buf[4] : 0;
    wx.dbg_28 = (wx.rx_len > 28) ? wx.rx_buf[28] : 0;
}

void ysf_wiresx_tick(uint32_t now_ms)
{
    if (wx.state == WX_CONNECTING || wx.state == WX_DISCONNECTING) {
        if (now_ms - wx.started_ms >= WX_TIMEOUT_MS) {
            wx.state = WX_TIMEOUT;
            wx.rx_all = false;
        }
    } else if (wx.state == WX_LIST && wx.rx_all) {
        /* Solo mientras esperamos la respuesta. Una vez parseada (rx_all=false)
           el estado WX_LIST se mantiene aunque pase el tiempo. */
        if (now_ms - wx.started_ms >= WX_TIMEOUT_MS) {
            wx_dbg_capture();
            if (wx.rx_len >= 40 && wx_parse_reply(wx.rx_buf, wx.rx_len)) {
                /* parse ok */
            } else {
                wx.state = WX_TIMEOUT;
            }
            wx.rx_len = 0;
            wx.rx_all = false;
        }
    }
}

bool ysf_wiresx_rx_data(const uint8_t *dch1, int len1, const uint8_t *dch2, int len2, const ysf_fich_t *fich)
{
    if (!fich) return false;
    /* Data FR frames are always accepted. VD2 frames are accepted only while we
       are waiting for an ALL reply (the gateway sends the answer as VD2 data). */
    if (fich->dt != YSF_DT_DFR && !(fich->dt == YSF_DT_VD2 && wx.rx_all)) return false;

    /* Diagnostico: cuenta las tramas de respuesta que llegan mientras esperamos. */
    if (wx.rx_all) wx.rx_frames++;

    /* Header: if we are waiting for a reply, this starts a new one. */
    if (fich->fi == YSF_FI_HC) {
        if (wx.rx_all) {
            wx.rx_len = 0;
            wx.rx_bt = fich->bt;
            wx.rx_cur_bn = 0;
        }
        return true;
    }

    /* Terminator: the reply is complete (or as complete as it will get). */
    if (fich->fi == YSF_FI_TC) {
        if (wx.rx_all) {
            wx_dbg_capture();
            if (wx.rx_len < 40 || !wx_parse_reply(wx.rx_buf, wx.rx_len)) {
                wx.state = WX_TIMEOUT;
            }
        }
        wx.rx_len = 0;
        wx.rx_all = false;
        return true;
    }

    if (fich->fi != YSF_FI_CC || !wx.rx_all) return false;

    uint8_t fn = fich->fn;
    uint8_t bn = fich->bn;

    /* BT = ultimo bloque de la respuesta. BN solo tiene 2 bits, asi que despues
       del ultimo bloque YSFGateway sigue mandando un bloque de relleno cuyo BN
       vuelve a 0. Si lo reensamblaramos, escribiria ceros encima del principio
       (marcador 5D 46 5F 26) y el parseo fallaria. */
    wx.rx_bt = fich->bt;
    if (bn == 0) {
        if (wx.rx_cur_bn != 0) return true; /* bloque de relleno: ignorar */
    } else if (bn > fich->bt) {
        return true; /* bloque fuera de la respuesta */
    }
    wx.rx_cur_bn = bn;

    /* fn=0: for VD2, DCH-1 carries the destination/first data bytes. */
    if (fn == 0) {
        if (fich->dt == YSF_DT_VD2 && dch1 && len1 >= 20) {
            ysf_wiresx_rx_vd2(dch1, len1);
        }
        return true;
    }

    /* Offset of this block in the reassembled reply. A full block (bn=0) is 260 bytes
       (fn1: 20, fn2..7: 40 each); later blocks are 259 bytes (fn1: 19, leading 0x00). */
    uint16_t base = (bn == 0) ? 0 : (uint16_t)(260 + (uint16_t)(bn - 1) * 259);

    if (fn == 1) {
        if (!dch2 || len2 < 20) return true;
        if (bn == 0) {
            if (base + 20 <= (uint16_t)sizeof(wx.rx_buf)) {
                memcpy(wx.rx_buf + base, dch2, 20);
                if (base + 20 > wx.rx_len) wx.rx_len = (uint16_t)(base + 20);
            }
        } else {
            /* Later blocks: DCH-2 starts with a 0x00 pad, then 19 data bytes. */
            if (base + 19 <= (uint16_t)sizeof(wx.rx_buf)) {
                memcpy(wx.rx_buf + base, dch2 + 1, 19);
                if (base + 19 > wx.rx_len) wx.rx_len = (uint16_t)(base + 19);
            }
        }
    } else {
        uint16_t p = (uint16_t)(base + ((bn == 0) ? 20 : 19) + (uint16_t)(fn - 2) * 40);
        if (dch1 && len1 >= 20 && p + 20 <= (uint16_t)sizeof(wx.rx_buf)) {
            memcpy(wx.rx_buf + p, dch1, 20);
            if (p + 20 > wx.rx_len) wx.rx_len = (uint16_t)(p + 20);
        }
        if (dch2 && len2 >= 20 && p + 40 <= (uint16_t)sizeof(wx.rx_buf)) {
            memcpy(wx.rx_buf + p + 20, dch2, 20);
            if (p + 40 > wx.rx_len) wx.rx_len = (uint16_t)(p + 40);
        }
    }

    return true;
}
