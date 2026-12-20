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
 * WHETHER IN CONTRACT, STRICT LIABILITY OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * OpenDMR, screen: APRS station QR data with external map links.
 * Page 0 : geo: link for Android maps.
 * Page 1 : https://maps.apple.com link for iPhone maps.
 * Page 2 : JSON object with station data (always visible).
 * Navigate with ▲ ▼; back returns.
 */

#include <stdio.h>
#include <string.h>

#include "aprs_parse.h"
#include "aprs_qr_screen.h"
#include "last_heard.h"
#include "position.h"
#include "text.h"
#include "icons.h"
#include "widgets.h"

#define REFRESH_MS   10000

static aprq_data_t data;
static int page;

static void page_name(char *out, size_t size)
{
    snprintf(out, size, "%s %d/%d", text(TEXT_UI_QR_PAGE), page + 1, QR_PAGE_COUNT);
}

static void lat_lon(char *out, size_t size)
{
    if (!data.has_position) {
        snprintf(out, size, "%s", text(TEXT_UI_NO_FIX));
        return;
    }
    int32_t lat_e5 = data.lat_e6 / 10;
    int32_t lon_e5 = data.lon_e6 / 10;
    position_format(out, size, lat_e5, lon_e5);
}

static void geo_link(char *out, size_t size)
{
    if (!data.has_position) {
        snprintf(out, size, "%s", text(TEXT_UI_NO_FIX));
        return;
    }
    int32_t lat_e5 = data.lat_e6 / 10;
    int32_t lon_e5 = data.lon_e6 / 10;
    position_format(out, size, lat_e5, lon_e5);
    char with_prefix[64];
    snprintf(with_prefix, sizeof(with_prefix), "geo:%s", out);
    snprintf(out, size, "%s", with_prefix);
}

static void apple_maps_link(char *out, size_t size)
{
    if (!data.has_position) {
        snprintf(out, size, "%s", text(TEXT_UI_NO_FIX));
        return;
    }
    int32_t lat_e5 = data.lat_e6 / 10;
    int32_t lon_e5 = data.lon_e6 / 10;
    position_format(out, size, lat_e5, lon_e5);
    char with_prefix[128];
    snprintf(with_prefix, sizeof(with_prefix), "https://maps.apple.com/?q=%s", out);
    snprintf(out, size, "%s", with_prefix);
}

static void json_data(char *out, size_t size)
{
    // Build JSON: {"call":"...","lat":...,"lon":...,"alt":...,"cmt":"..."}
    char pos[24];
    lat_lon(pos, sizeof(pos));
    snprintf(out, size,
             "{\"call\":\"%s\",\"lat\":%s,\"lon\":%s,\"alt\":%d,\"cmt\":\"%s\"}",
             data.call,
             data.has_position ? pos : "null",
             data.has_position ? pos : "null",
             data.alt_m,
             data.cmt);
}

static void enter(void *arg)
{
    if (arg) {
        const aprq_data_t *d = arg;
        data = *d;
    } else {
        memset(&data, 0, sizeof(data));
    }
    page = QR_PAGE_GEO;
    ui_timer_start(REFRESH_MS);
}

static bool handle(const ui_event_t *ev)
{
    if (ev->type == UI_EVENT_TIMER) {
        ui_timer_start(REFRESH_MS);
        return true;
    }
    if (ev->type == UI_EVENT_DATA) {
        return (ev->what & (UI_DATA_LAST_HEARD | UI_DATA_GPS)) != 0;
    }
    if ((ev->type == UI_EVENT_KEY_PRESS) || (ev->type == UI_EVENT_KEY_REPEAT)) {
        if (ev->key == UI_KEY_UP || ev->key == UI_KEY_DOWN) {
            page = (ev->key == UI_KEY_UP) ? (page > 0 ? page - 1 : QR_PAGE_COUNT - 1)
                                          : (page < QR_PAGE_COUNT - 1 ? page + 1 : 0);
            return true;
        }
    }
    list_handle_back(ev);
    return false;
}

static void draw(void)
{
    char page_str[32];
    char body[256];

    bars_draw_title(data.call[0] ? data.call : text(TEXT_UNKNOWN), NULL);
    bars_draw_keys(text(TEXT_UI_OK), text(TEXT_UI_BACK));

    snprintf(page_str, sizeof(page_str), "%s %d/%d", text(TEXT_UI_QR_PAGE), page + 1, QR_PAGE_COUNT);
    list_view_draw_text(page_str, NULL, THEME_COLOUR_TEXT_DIM);

    switch (page) {
        case QR_PAGE_GEO:
            geo_link(body, sizeof(body));
            break;
        case QR_PAGE_MAPS:
            apple_maps_link(body, sizeof(body));
            break;
        default: // QR_PAGE_JSON
            json_data(body, sizeof(body));
            break;
    }

    list_view_row_t row = {.icon = ICONS_APRS, .name = text(TEXT_UI_QR), .value = body};
    list_view_draw_row(0, &row);
}

const ui_screen_t aprs_qr_screen = {
    .enter = enter,
    .handle = handle,
    .draw = draw,
};
