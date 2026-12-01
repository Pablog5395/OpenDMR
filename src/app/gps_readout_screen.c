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
 * OpenDMR, screen: GPS readout, the second page of the GPS screen (◀ / ▶). The same data as the GPS screen, but
 * for reading them out loud: latitude and longitude in degrees, minutes and seconds in large, accent-coloured text,
 * with the altitude, the UTC and local times and the satellites underneath. Read only: no setting is written, and
 * the fixed position of the settings is not touched. Redrawn once a second (the seconds of the times).
 */

#include <stdio.h>
#include "util.h"
#include "widgets.h"
#include "draw.h"
#include "fonts.h"
#include "datetime.h"
#include "settings.h"
#include "gps.h"
#include "list_screen.h"
#include "gps_readout_screen.h"

#define REFRESH_MS   1000
#define TITLE_Y      36
#define LAT_LABEL_Y  58
#define LAT_Y        76
#define LON_LABEL_Y  116
#define LON_Y        134
#define SEP_Y        178
#define ROW1_LABEL_Y 184
#define ROW2_LABEL_Y 230
#define COL2_X       132
#define VALUE_DY     18 // the value goes under its label, at the left edge of the column

static gps_data_t gps; // about 210 bytes: not on the UI task stack

static bool gps_is_on(void)
{
    return settings.gps >= GPS_MODE_ON;
}

static void enter(void *arg)
{
    (void)arg;
    ui_timer_start(REFRESH_MS);
}

static bool handle(const ui_event_t *ev)
{
    if (ev->type == UI_EVENT_TIMER) {
        ui_timer_start(REFRESH_MS);
        return true;
    }
    if (ev->type == UI_EVENT_DATA) {
        return true;
    }
    // ◀ / ▶ go back to the sky plot page; the menu and back keys do too
    if ((ev->type == UI_EVENT_KEY_PRESS) &&
        ((ev->key == UI_KEY_LEFT) || (ev->key == UI_KEY_RIGHT) || (ev->key == UI_KEY_GREEN))) {
        ui_pop();
        return true;
    }
    list_handle_back(ev);
    return false;
}

// 1/10000 degree -> degrees and MM'SS"H, rounded to the nearest second (the receiver's resolution is finer). The
// degree sign is drawn separately: the flash fonts don't have it in every size.
static void format_dms(char *whole, size_t whole_size, char *rest_out, size_t rest_size, int32_t value,
                       char positive, char negative)
{
    uint32_t magnitude = (uint32_t)((value < 0) ? -value : value);
    uint32_t degrees = magnitude / 10000;
    uint32_t rest = magnitude % 10000;
    uint32_t seconds = ((rest * 3600) + 5000) / 10000; // up to 3600: a carry into the minutes
    uint32_t minutes = seconds / 60;

    seconds %= 60;
    if (minutes == 60) {
        minutes = 0;
        degrees++;
    }
    snprintf(whole, whole_size, "%lu", (unsigned long)degrees);
    snprintf(rest_out, rest_size, "%02lu'%02lu\"%c", (unsigned long)minutes, (unsigned long)seconds,
             ((value < 0) ? negative : positive));
}

// DD°MM'SS"H in large text; a small ring is the degree sign (no font glyph needed)
static void draw_dms(int32_t x, int32_t y, int32_t value, char positive, char negative, bool valid)
{
    const font_t *font = &font_roboto32_bold;
    theme_colour_t colour = (valid ? THEME_COLOUR_ACCENT : THEME_COLOUR_OFF);
    char whole[8];
    char rest[16];

    if (!valid) {
        font_draw_text(x, y, "--", font, FONT_ALIGN_LEFT, theme_colour(colour));
        return;
    }
    format_dms(whole, sizeof(whole), rest, sizeof(rest), value, positive, negative);
    x = font_draw_text(x, y, whole, font, FONT_ALIGN_LEFT, theme_colour(colour));
    draw_ring(x + 4, y + 9, 20, 6, colour);
    font_draw_text(x + 11, y, rest, font, FONT_ALIGN_LEFT, theme_colour(colour));
}

// HH:MM:SS of the clock with an offset in seconds, "--" when it was never set
static void format_time(char *buffer, size_t size, int32_t offset)
{
    datetime_fields_t t;

    if (!datetime_is_valid()) {
        snprintf(buffer, size, "--");
        return;
    }
    datetime_to_fields(datetime_now() + offset, &t);
    snprintf(buffer, size, "%02u:%02u:%02u", t.hour, t.minute, t.second);
}

// Convert latitude/longitude (1/10000 degree) to 6-character Maidenhead locator.
// Same arithmetic as radio_info.c maidenhead(): field 20/10 degrees, square 2/1 degrees, subsquare 5/2.5 minutes.
static void format_maidenhead(char *buffer, size_t size, int32_t lat, int32_t lon)
{
    // Scale to 1/100000 degree (multiply by 10) and add offsets matching the original algorithm
    int32_t lon_e5 = (lon * 10) + 18000000;
    int32_t lat_e5 = (lat * 10) + 9000000;

    // First two letters: longitude and latitude groups (indices 0-25 -> A-Z)
    int lo_idx = lon_e5 / 2000000; // 0-18 typical, we modulo 26 to be safe
    int la_idx = lat_e5 / 1000000; // 0-18 typical

    lo_idx = (lo_idx % 26 + 26) % 26;
    la_idx = (la_idx % 26 + 26) % 26;

    char c0 = 'A' + lo_idx;
    char c1 = 'A' + la_idx;

    // Two digits for 10' squares
    int lo2 = (lon_e5 % 2000000) / 200000; // 0-9
    int la2 = (lat_e5 % 1000000) / 100000; // 0-9

    char c2 = '0' + lo2;
    char c3 = '0' + la2;

    // Two lowercase letters for sub-squares (a-x)
    int lo3 = ((lon_e5 % 200000) * 24) / 200000; // 0-23
    int la3 = ((lat_e5 % 100000) * 24) / 100000; // 0-23

    char c4 = 'a' + lo3;
    char c5 = 'a' + la3;

    snprintf(buffer, size, "%c%c%c%c%c%c", c0, c1, c2, c3, c4, c5);
}

// Label on its line and the value under it, both at the left edge of the column. The times are eight characters of
// the 22 px font (76 px): beside a label they do not fit in the 240 px wide screen, they were cut at the right edge.
static void draw_value(int32_t x, int32_t y, const char *label, const char *value)
{
    draw_text(x, y, label, &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_LABEL);
    draw_text(x, y + VALUE_DY, value, &font_roboto22, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT);
}

static void draw(void)
{
    char buffer[32];
    status_bar_data_t bar = {0};
    bool on = gps_is_on();
    bool position;
    int received = 0;

    gps_read(&gps);
    for (int i = 0; i < MIN(gps.gps_count, GPS_SATELLITES_MAX); i++) {
        received += (gps.gps[i].snr > 0) ? 1 : 0;
    }
    for (int i = 0; i < MIN(gps.beidou_count, GPS_SATELLITES_MAX); i++) {
        received += (gps.beidou[i].snr > 0) ? 1 : 0;
    }

    bar.state = (gps.fix ? STATUS_BAR_RECEIVING : STATUS_BAR_IDLE);
    bar.signal_bars = (int8_t)MIN(received, ICONS_SIGNAL_BARS);
    bar.item1 = "GPS";
    bar.item1_bold = true;
    bar.item2 = (!on ? text(TEXT_OFF) : (gps.fix ? (gps.fix_3d ? "3D" : "2D") : text(TEXT_UI_NO_FIX)));
    status_bar_draw(&bar);

    position = gps.fix && gps.has_position;

    draw_text(WIDGET_MARGIN, TITLE_Y, "DMS", &font_roboto17_bold, FONT_ALIGN_LEFT, THEME_COLOUR_ACCENT);
    if (position) {
        format_maidenhead(buffer, sizeof(buffer), gps.latitude, gps.longitude);
    } else {
        snprintf(buffer, sizeof(buffer), "--");
    }
    int32_t grid_width = font_text_width(&font_roboto17_bold, buffer);
    draw_text(FB_WIDTH - WIDGET_MARGIN, TITLE_Y, buffer, &font_roboto17_bold, FONT_ALIGN_RIGHT,
              position ? THEME_COLOUR_ACCENT : THEME_COLOUR_TEXT_DIM);
    draw_text(FB_WIDTH - WIDGET_MARGIN - grid_width - 8, TITLE_Y, "GRID", &font_roboto17,
              FONT_ALIGN_RIGHT, THEME_COLOUR_TEXT_DIM);

    draw_text(WIDGET_MARGIN, LAT_LABEL_Y, text(TEXT_UI_LATITUDE), &font_roboto17, FONT_ALIGN_LEFT,
              THEME_COLOUR_TEXT_LABEL);
    draw_dms(WIDGET_MARGIN, LAT_Y, gps.latitude, 'N', 'S', position);

    draw_text(WIDGET_MARGIN, LON_LABEL_Y, text(TEXT_UI_LONGITUDE), &font_roboto17, FONT_ALIGN_LEFT,
              THEME_COLOUR_TEXT_LABEL);
    draw_dms(WIDGET_MARGIN, LON_Y, gps.longitude, 'E', 'W', position);

    draw_hline(WIDGET_MARGIN, SEP_Y, FB_WIDTH - (2 * WIDGET_MARGIN), THEME_COLOUR_LINE);

    if (gps.fix && gps.has_height) {
        snprintf(buffer, sizeof(buffer), "%d m", gps.height_m);
    } else {
        snprintf(buffer, sizeof(buffer), "--");
    }
    draw_value(WIDGET_MARGIN, ROW1_LABEL_Y, text(TEXT_ALTITUDE), buffer);
    format_time(buffer, sizeof(buffer), 0);
    draw_value(COL2_X, ROW1_LABEL_Y, text(TEXT_UTC), buffer);

    // Local time of the timezone setting and the satellites in the bottom row (the original design)
    format_time(buffer, sizeof(buffer), datetime_local_offset(datetime_now()));
    draw_value(WIDGET_MARGIN, ROW2_LABEL_Y, text(TEXT_LOCAL), buffer);
    snprintf(buffer, sizeof(buffer), "%d / %d", received, gps.gps_count + gps.beidou_count);
    draw_value(COL2_X, ROW2_LABEL_Y, text(TEXT_UI_SATS), buffer);

    bottom_bar_draw_soft_keys("<>", text(TEXT_UI_BACK));
}

const ui_screen_t gps_readout_screen = {
    .enter = enter,
    .handle = handle,
    .draw = draw,
};
