/*
 * Copyright (C) 2026 Junqiang Shi, VA3BPF / BG8AM
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 * following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
 *    disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
 *    following disclaimer in the documentation and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote
 *    products derived from this software without specific prior written permission.
 *
 * 4. Use of this source code or binary releases for commercial purposes is strictly forbidden without the written
 *    permission of the copyright holder. This includes, without limitation, incorporation in a commercial product or
 *    incorporation into a product or project which allows commercial use.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDER AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * OpenDMR, screen: an APRS station's QR codes (qr_screen.h), heard or our own position from the GPS screen. Pages, left
 * to right: its position for Android's map apps (the geo: URI, which OsmAnd or Organic Maps open with their offline
 * maps), the same for Apple Maps (its https: link, also on iPhone), and its raw data as JSON (call, lat, lon, alt in
 * metres, cmt), for an app of one's own. A station without a position: its raw data page only. The code is white on
 * black in the area between the bars, as large as the pages' 4 module quiet zone allows, and encoded once per page
 * (services/qr.c). The pages: left / right (or up / down, or the knob). Back: the right key.
 */

#include <stdio.h>
#include <string.h>

#include "framebuffer.h"
#include "fonts.h"
#include "aprs.h"
#include "aprs_path.h"
#include "gps.h"
#include "last_heard.h"
#include "list_screen.h"
#include "paint.h"
#include "qr.h"
#include "qr_screen.h"
#include "text.h"
#include "util.h"
#include "widgets.h"

#define QR_QUIET      4     // the standard's quiet zone, in modules
#define QR_AREA_TOP   WIDGET_MAIN_TOP
#define QR_AREA_BOTTOM WIDGET_HINT_BAR_TOP // no mode bar here: down to the hint bar
#define QR_TEXT_MAX   106   // version 6, error correction M: the most bytes qr_encode() takes

typedef enum {
    QR_PAGE_ANDROID = 0, // geo: latitude,longitude?z=16
    QR_PAGE_IPHONE,      // https://maps.apple.com/?q=latitude,longitude
    QR_PAGE_DATA,        // {"call":"...","lat":...,"lon":...,"alt":...,"cmt":"..."}
    QR_PAGE_COUNT
} qr_page_t;

typedef struct {
    char callsign[LAST_HEARD_TEXT_SIZE];
    bool own; // the radio's own position (GPS screen), not a heard station
} qr_open_t;

static char station_call[LAST_HEARD_TEXT_SIZE]; // the station shown
static last_heard_entry_t station;              // its entry, as it was when the screen opened
static bool has_station;                        // the entry was found (else only its callsign is known)
static int page;                                // QR_PAGE_x
static int pages;                               // QR_PAGE_COUNT with a position, else 1
static qr_code_t code;                          // the page's code
static bool encoded;                            // it fit (it always should: the payloads are short)

static void copy_callsign(char *to, size_t size, const char *from)
{
    strncpy(to, from, size - 1);
    to[size - 1] = 0;
}

static bool find_station(void)
{
    static last_heard_entry_t e;

    for (int i = 0; last_heard_get(i, &e); i++) {
        if ((e.timeslot == LAST_HEARD_TS_APRS) && (strcmp(e.text, station_call) == 0)) {
            station = e;
            return true;
        }
    }
    return false;
}

// Our own position and callsign, for the GPS screen's QR pages
static void load_own_position(void)
{
    gps_data_t gps;
    static char comment[APRS_STATION_MESSAGE_MAX + 1];

    memset(&station, 0, sizeof(station));
    station_call[0] = 0;
    aprs_own_call(station_call, sizeof(station_call));
    gps_read(&gps);
    if (gps.fix && gps.has_position) {
        station.has_location = true;
        station.latitude_e5 = gps.latitude * 10; // 1/10000 -> 1/100000 degree
        station.longitude_e5 = gps.longitude * 10;
    }
    if (gps.fix && gps.has_height) {
        station.has_altitude = true;
        station.altitude_m = gps.height_m;
    }
    if (aprs_path_station_message(comment, sizeof(comment))) {
        copy_callsign(station.talker_alias, sizeof(station.talker_alias), comment);
    }
    has_station = true;
}

// A position in 1/100000 degree as the links write it: "-34.60370"
static void format_coordinate(char *out, size_t size, int32_t e5)
{
    int32_t value = (e5 < 0) ? -e5 : e5;

    snprintf(out, size, "%s%ld.%05lu", (e5 < 0) ? "-" : "", (long)(value / 100000), (unsigned long)(value % 100000));
}

// The comment as JSON string contents into out (already used bytes): '"' and '\' escaped, control bytes as \u00XX,
// whole UTF-8 characters while the closing quote and brace still fit in QR_TEXT_MAX; the new length
static size_t append_json_text(char *out, size_t used, const char *text)
{
    const uint8_t *p = (const uint8_t *)text;
    const size_t limit = QR_TEXT_MAX - 2; // the closing quote and brace

    while (*p) {
        size_t n = 1;

        if ((*p & 0x80) != 0) { // a UTF-8 sequence (or a stray byte: the text stops there)
            if ((*p & 0xE0) == 0xC0) {
                n = 2;
            } else if ((*p & 0xF0) == 0xE0) {
                n = 3;
            } else if ((*p & 0xF8) == 0xF0) {
                n = 4;
            } else {
                break;
            }
            bool valid = true;

            for (size_t i = 1; i < n; i++) {
                if ((p[i] & 0xC0) != 0x80) {
                    valid = false;
                    break;
                }
            }
            if (!valid) {
                break;
            }
        }
        char escape[6];
        size_t length = 0;

        if ((*p == '"') || (*p == '\\')) {
            escape[0] = '\\';
            escape[1] = (char)*p;
            length = 2;
        } else if (*p < 0x20) {
            static const char hex[] = "0123456789abcdef";

            escape[0] = '\\';
            escape[1] = 'u';
            escape[2] = '0';
            escape[3] = '0';
            escape[4] = hex[*p >> 4];
            escape[5] = hex[*p & 0x0F];
            length = 6;
        }
        if (length == 0) {
            if ((used + n) > limit) {
                break;
            }
            memcpy(out + used, p, n);
            used += n;
        } else {
            if ((used + length) > limit) {
                break;
            }
            memcpy(out + used, escape, length);
            used += length;
        }
        p += n;
    }
    return used;
}

// The page's text: what the phone gets when it scans the code
static void build_payload(char *out, size_t size)
{
    char latitude[16];
    char longitude[16];

    switch (page) {
    case QR_PAGE_ANDROID:
    case QR_PAGE_IPHONE:
        format_coordinate(latitude, sizeof(latitude), station.latitude_e5);
        format_coordinate(longitude, sizeof(longitude), station.longitude_e5);
        if (page == QR_PAGE_ANDROID) {
            snprintf(out, size, "geo:%s,%s?z=16", latitude, longitude);
        } else {
            snprintf(out, size, "https://maps.apple.com/?q=%s,%s", latitude, longitude);
        }
        break;
    default: { // JSON: a small, versionless object for one's own app (lat/lon/alt only when heard)
        int used = snprintf(out, size, "{\"call\":\"%s\"", station_call);

        if (used < 0) {
            used = 0;
        }
        if (station.has_location) {
            format_coordinate(latitude, sizeof(latitude), station.latitude_e5);
            format_coordinate(longitude, sizeof(longitude), station.longitude_e5);
            used += snprintf(out + used, size - (size_t)used, ",\"lat\":%s,\"lon\":%s", latitude, longitude);
        }
        if (station.has_altitude) {
            used += snprintf(out + used, size - (size_t)used, ",\"alt\":%ld", (long)station.altitude_m);
        }
        if (station.talker_alias[0] && ((size_t)used + 10 <= QR_TEXT_MAX)) { // ,"cmt":"" at the least
            used += snprintf(out + used, size - (size_t)used, ",\"cmt\":\"");
            used = (int)append_json_text(out, (size_t)used, station.talker_alias);
            out[used++] = '"';
        }
        out[used++] = '}';
        out[used] = 0;
        break;
    }
    }
}

static void encode_page(void)
{
    char payload[QR_TEXT_MAX + 1];

    build_payload(payload, sizeof(payload));
    encoded = qr_encode(payload, &code);
}

static text_id_t page_title(void)
{
    switch (page) {
    case QR_PAGE_ANDROID:
        return TEXT_UI_QR_ANDROID;
    case QR_PAGE_IPHONE:
        return TEXT_UI_QR_IPHONE;
    default:
        return TEXT_UI_QR_DATA;
    }
}

static void enter(void *arg)
{
    if (arg) {
        const qr_open_t *opening = arg;

        if (opening->own) {
            load_own_position();
        } else {
            copy_callsign(station_call, sizeof(station_call), opening->callsign);
            has_station = find_station();
        }
        pages = (has_station && station.has_location) ? QR_PAGE_COUNT : 1;
        page = (pages > 1) ? QR_PAGE_ANDROID : QR_PAGE_DATA;
    }
    encode_page();
}

// Another page: the code worked out again (and only then); false: no other page to go to
static bool show_page(int next)
{
    if (pages < 2) {
        return false;
    }
    next = ((next % pages) + pages) % pages;
    if (next == page) {
        return false;
    }
    page = next;
    encode_page();
    return true;
}

static bool handle(const ui_event_t *ev)
{
    if (ev->type == UI_EVENT_KEY_PRESS) {
        if ((ev->key == UI_KEY_LEFT) || (ev->key == UI_KEY_UP)) {
            return show_page(page - 1);
        }
        if ((ev->key == UI_KEY_RIGHT) || (ev->key == UI_KEY_DOWN)) {
            return show_page(page + 1);
        }
    }
    if ((ev->type == UI_EVENT_ROTARY) && ev->steps) {
        return show_page((ev->steps > 0) ? (page + 1) : (page - 1));
    }
    list_handle_back(ev);
    return false;
}

static void draw(void)
{
    const uint16_t black = paint_rgb(0x000000);
    char position[24];
    bars_hint_t page_hint = {BARS_KEY_ARROWS, text(TEXT_UI_QR_PAGE)};
    bars_hint_t back_hint = {BARS_KEY_BACK, text(TEXT_UI_BACK)};

    if (pages > 1) {
        snprintf(position, sizeof(position), "%d/%d", page + 1, pages);
    }
    bars_draw_title(text(page_title()), (pages > 1) ? position : NULL);

    // The area white, the code black on it: its quiet zone is the white around it
    paint_fill(0, QR_AREA_TOP, FB_WIDTH, QR_AREA_BOTTOM - QR_AREA_TOP, paint_rgb(0xFFFFFF), FB_ALPHA_OPAQUE);
    if (encoded) {
        int32_t total = code.size + (2 * QR_QUIET);
        int32_t scale = MIN(FB_WIDTH / total, (QR_AREA_BOTTOM - QR_AREA_TOP) / total);
        int32_t left = (FB_WIDTH - (code.size * scale)) / 2;
        int32_t top = QR_AREA_TOP + (((QR_AREA_BOTTOM - QR_AREA_TOP) - (code.size * scale)) / 2);

        for (int32_t y = 0; y < code.size; y++) {
            for (int32_t x = 0; x < code.size; x++) {
                if (code.module[y][x]) {
                    paint_fill(left + (x * scale), top + (y * scale), scale, scale, black, FB_ALPHA_OPAQUE);
                }
            }
        }
    } else {
        font_draw_text(FB_WIDTH / 2, (QR_AREA_TOP + QR_AREA_BOTTOM - font_roboto17.line_height) / 2,
                       text(TEXT_N_A), &font_roboto17, FONT_ALIGN_CENTER, black);
    }
    bars_draw_hints(NULL, (pages > 1) ? &page_hint : NULL, &back_hint);
}

void qr_screen_open(const char *callsign)
{
    static qr_open_t opening; // copied in enter(), during ui_push_titled()

    copy_callsign(opening.callsign, sizeof(opening.callsign), callsign);
    opening.own = false;
    ui_push_titled(&qr_screen, &opening, ICONS_APRS);
}

void qr_screen_open_own(void)
{
    static qr_open_t opening; // copied in enter(), during ui_push_titled()

    opening.callsign[0] = 0;
    opening.own = true;
    ui_push_titled(&qr_screen, &opening, ICONS_LOCATION);
}

const ui_screen_t qr_screen = {
    .enter = enter,
    .handle = handle,
    .draw = draw,
};
