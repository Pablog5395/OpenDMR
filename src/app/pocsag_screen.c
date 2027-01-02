/*
 * Copyright (C) 2026 Junqiang Shi, VA3BPF / BG8AM
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 * following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
 *    disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following
 *    disclaimer in the documentation and/or other materials provided with the distribution.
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
 * OpenDMR, screen: Pager (pocsag_screen.h): POCSAG receive and send on a common paging frequency. The list shows the
 * frequency, the signal and the last eight pages (the first row sends a page); LEFT / RIGHT and the knob step the
 * frequency presets, the digits type another (as ACARS), UP / DOWN select, the left key reads or composes, SK2 + left
 * empties the list. The page reader scrolls with UP / DOWN and steps pages with LEFT / RIGHT. The sender edits the
 * capcode (digits) and the message (the keypad's letters), toggles function, type, baud and repeats with LEFT / RIGHT,
 * and sends with the left key. POCSAG is clear text and one-way: no answer, no acknowledgement.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "util.h"
#include "widgets.h"
#include "draw.h"
#include "fonts.h"
#include "codeplug.h"
#include "datetime.h"
#include "freq_entry.h"
#include "list_screen.h"
#include "message_box.h"
#include "radio.h"
#include "sound.h"
#include "text_entry.h"
#include "text_wrap.h"
#include "pocsag.h"
#include "pocsag_radio.h"
#include "pocsag_screen.h"

#define POLL_MS  200
#define ROWS     4 // two-line rows under the frequency: Send page + three pages
#define HEAD_Y   LIST_VIEW_TOP
#define HEAD_H   46
#define ROWS_Y   (HEAD_Y + HEAD_H)
#define READ_PITCH 21
#define WIDE     0x02 // codeplug_channel_t flag4: 25 kHz
#define NO_ECO   0x20 // libre_dmr_flag1
#define SQL      20
#define SEND_LEVEL 80 // POCSAG TX deviation scaling (pocsag_tx.c)

// The usual paging frequencies (10 Hz units) and where they are used
static const struct {
    uint32_t frequency;
    const char *where;
} usual[] = {
    {43998750u, "DAPNET"},   // 439.9875 MHz, amateur paging (DAPNET)
    {15200750u, "Paging US"}, // 152.0075 MHz
    {15224000u, "Paging US"}, // 152.2400 MHz
    {15745000u, "Paging US"}, // 157.4500 MHz
    {15810000u, "Paging US"}, // 158.1000 MHz
    {16325000u, "Paging US"}, // 163.2500 MHz
};
#define USUAL ((int)(sizeof(usual) / sizeof(usual[0])))

static codeplug_channel_t channel;
static pocsag_record_t record; // the page drawn or read (not on the UI task's stack)
static uint32_t changes;       // pocsag_radio_changes() as shown
static uint32_t shown_seq;     // the newest page's seq as shown
static uint8_t receiving;
static int16_t dbm;
static bool sk2_held;
static int first;
static int read_index;
static bool reading;
static uint8_t lines, read_first;

static const ui_screen_t read_screen;
static const ui_screen_t tx_screen;

static void tune(uint32_t frequency)
{
    memset(&channel, 0, sizeof(channel));
    memset(channel.name, 0xFF, sizeof(channel.name));
    channel.mode = CODEPLUG_MODE_FM;
    channel.rx_freq = frequency;
    channel.tx_freq = frequency;
    channel.rx_tone = CODEPLUG_CSS_NONE;
    channel.tx_tone = CODEPLUG_CSS_NONE;
    channel.flag4 = WIDE;
    channel.libre_dmr_flag1 = NO_ECO;
    channel.sql = SQL;
    channel.not_in_codeplug_flag = 0x01 | CODEPLUG_POCSAG | CODEPLUG_SILENT;
}

static const codeplug_channel_t *radio_channel(void)
{
    return &channel;
}

static int usual_index(void)
{
    for (int i = 0; i < USUAL; i++) {
        if (usual[i].frequency == channel.rx_freq) {
            return i;
        }
    }
    return -1;
}

static void step_frequency(int steps)
{
    int at = usual_index();

    if (at < 0) { // from a typed one to the first or the last
        at = (steps > 0) ? -1 : USUAL;
    }
    at = (at + steps) % USUAL;
    tune(usual[(at < 0) ? (at + USUAL) : at].frequency);
}

static uint32_t entry_now(void)
{
    return channel.rx_freq;
}

static bool entry_set(uint32_t frequency)
{
    if (!codeplug_frequency_is_valid(frequency)) {
        ui_key_beep(SOUND_ERROR);
        return false;
    }
    tune(frequency);
    return true;
}

static const freq_entry_t entry = {TEXT_PAGER, entry_now, entry_set};

/* ---- shared ---- */

static void format_frequency(uint32_t frequency, char *out, size_t size)
{
    if ((frequency % 100u) == 0) {
        snprintf(out, size, "%lu.%03lu", (unsigned long)(frequency / 100000u),
                 (unsigned long)((frequency / 100u) % 1000u));
    } else {
        snprintf(out, size, "%lu.%05lu", (unsigned long)(frequency / 100000u), (unsigned long)(frequency % 100000u));
    }
}

// The newest pages: pocsag_radio_get() 0 is the newest; the list is newest first
static uint32_t newest_seq(void)
{
    return pocsag_radio_get(0, &record) ? record.seq : 0;
}

static bool poll(int *added)
{
    uint8_t now = pocsag_radio_receiving() ? 1 : 0;
    int16_t signal = (int16_t)radio_signal_dbm();
    bool changed = (now != receiving) || (signal != dbm);

    receiving = now;
    dbm = signal;
    *added = 0;
    if (pocsag_radio_changes() != changes) {
        uint32_t seq = newest_seq();

        changes = pocsag_radio_changes();
        *added = (seq == 0) ? -1 : (int)(seq - shown_seq);
        shown_seq = seq;
        changed = true;
    }
    return changed;
}

static void clamp(int32_t *selected);

static void cleared(bool yes)
{
    if (yes) {
        pocsag_radio_clear();
        clamp(ui_state());
    }
}

static void ask_clear_really(void)
{
    static message_box_t question;

    question = (message_box_t){
        .title = text(TEXT_PAGER),
        .line1 = text(TEXT_PAGER_CLEAR_QM),
        .buttons = MESSAGE_BOX_YES_NO,
        .answered = cleared,
    };
    ui_push(&message_box_screen, (void *)&question);
}

/* ---- the list ---- */

// Index 0: Send page; 1 .. count: the pages (newest first); count + 1: Clear pages
static int list_total(void)
{
    return 2 + pocsag_radio_count();
}

static void clamp(int32_t *selected)
{
    int total = list_total();

    *selected = CLAMP(*selected, 0, MAX(total - 1, 0));
    first = CLAMP(first, (int)*selected - (ROWS - 1), (int)*selected);
    first = MAX(first, 0);
}

static void enter(void *arg)
{
    int32_t *selected = ui_state();

    (void)arg;
    if (channel.rx_freq == 0) { // first time since power on: DAPNET's frequency
        tune(usual[0].frequency);
    }
    changes = pocsag_radio_changes();
    shown_seq = newest_seq();
    receiving = pocsag_radio_receiving() ? 1 : 0;
    dbm = (int16_t)radio_signal_dbm();
    if (reading) {
        *selected = 1 + read_index;
        reading = false;
    }
    sk2_held = false;
    clamp(selected);
    ui_timer_start(POLL_MS);
}

static void leave(void)
{
    ui_timer_stop();
}

static bool handle(const ui_event_t *ev)
{
    int32_t *selected = ui_state();
    bool press = (ev->type == UI_EVENT_KEY_PRESS);
    bool step = press || (ev->type == UI_EVENT_KEY_REPEAT);
    int count = pocsag_radio_count();

    if (ev->type == UI_EVENT_TIMER) {
        int added;
        bool changed = poll(&added);

        if ((added > 0) && (*selected > 0)) { // keep the selected page selected as new ones arrive
            *selected += added;
        }
        clamp(selected);
        ui_timer_start(POLL_MS);
        return changed;
    }
    if (ev->type == UI_EVENT_DATA) {
        return (ev->what & UI_DATA_TIME) != 0;
    }
    if (ev->type == UI_EVENT_ROTARY) {
        step_frequency(ev->steps);
        return true;
    }
    if ((ev->key == UI_KEY_SK2) && (press || (ev->type == UI_EVENT_KEY_RELEASE))) {
        sk2_held = press;
        return true;
    }
    if (step && ((ev->key == UI_KEY_LEFT) || (ev->key == UI_KEY_RIGHT))) {
        step_frequency((ev->key == UI_KEY_RIGHT) ? 1 : -1);
        return true;
    }
    if (step && ((ev->key == UI_KEY_UP) || (ev->key == UI_KEY_DOWN))) {
        *selected += (ev->key == UI_KEY_DOWN) ? 1 : -1;
        clamp(selected);
        return true;
    }
    if (press && (ev->key == UI_KEY_GREEN)) {
        if (*selected == 0) {
            ui_push(&tx_screen, NULL);
        } else if (sk2_held || (*selected > count)) {
            if (count > 0) {
                ask_clear_really();
            }
        } else {
            read_index = (int)*selected - 1;
            reading = true;
            ui_push(&read_screen, NULL);
        }
        return false;
    }
    if (press && (ui_key_digit(ev->key) >= 0)) {
        ui_push(&freq_entry_screen, (void *)&entry);
        (void)freq_entry_screen.handle(ev);
        return false;
    }
    list_handle_back(ev);
    return false;
}

static void draw_head(void)
{
    char line[32];
    int at = usual_index();
    int32_t right = FB_WIDTH - WIDGET_SAFE;

    format_frequency(channel.rx_freq, line, sizeof(line));
    draw_text(WIDGET_SAFE, HEAD_Y + 1, line, &font_roboto24_bold, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT);
    draw_text(WIDGET_SAFE, HEAD_Y + 27, (at >= 0) ? usual[at].where : "FM 25K", &font_roboto14, FONT_ALIGN_LEFT,
              THEME_COLOUR_TEXT_LABEL);
    snprintf(line, sizeof(line), "%d dBm", (int)dbm);
    draw_text(right, HEAD_Y + 3, line, &font_roboto17, FONT_ALIGN_RIGHT, receiving ? THEME_COLOUR_RX : THEME_COLOUR_TEXT_DIM);
    draw_text(right, HEAD_Y + 27, receiving ? text(TEXT_PAGER_RX) : "", &font_roboto14, FONT_ALIGN_RIGHT,
              THEME_COLOUR_RX);
}

static void draw(void)
{
    char name[32], sub[48], when[8], line[32];
    int selected = (int)*ui_state();
    int count = pocsag_radio_count();
    int total = list_total();

    snprintf(line, sizeof(line), "%d/%d", selected + 1, total);
    bars_draw_title(text(TEXT_PAGER), line);
    draw_head();
    separator_draw(0, ROWS_Y - 1, FB_WIDTH);
    for (int r = 0; (r < ROWS) && ((first + r) < total); r++) {
        int index = first + r;
        list_view_row_t row = {.icon = ICONS_COUNT, .selected = index == selected};

        if (index == 0) {
            row.icon = ICONS_TX;
            row.name = text(TEXT_PAGER_SEND);
            row.sub = (count == 0) ? text(TEXT_PAGER_WAITING) : "";
            row.value = "";
        } else if (index <= count) {
            if (pocsag_radio_get(index - 1, &record)) {
                snprintf(name, sizeof(name), "RIC %lu", (unsigned long)record.capcode);
                text_ago(record.time, when, sizeof(when));
                snprintf(sub, sizeof(sub), "%s %s  %.32s", record.alpha ? "A" : "N",
                         (record.baud_idx == 0) ? "512" : ((record.baud_idx == 1) ? "1200" : "2400"),
                         record.tone_only ? text(TEXT_PAGER_TONE_ONLY) : record.text);
                row.name = name;
                row.sub = sub;
                row.value = when;
            }
        } else {
            row.name = text(TEXT_PAGER_CLEAR);
            row.dimmed = (count == 0);
        }
        list_view_draw_row2(ROWS_Y + (r * list_view_row2_height_shown()), &row);
    }
    bool on_clear = (selected > count);
    bars_hint_t left = {BARS_KEY_MENU, text(sk2_held ? TEXT_UI_DELETE : ((selected == 0) ? TEXT_PAGER_SEND : (on_clear ? TEXT_UI_DELETE : TEXT_SMS_READ))), 0};
    bars_hint_t middle = {BARS_KEY_ARROWS_KNOB, "MHz", BARS_ARROW_LEFT | BARS_ARROW_RIGHT};
    bars_hint_t right = {BARS_KEY_BACK, text(TEXT_UI_BACK), 0};

    bars_draw_hints(&left, &middle, &right);
}

const ui_screen_t pocsag_screen = {
    .enter = enter,
    .leave = leave,
    .handle = handle,
    .draw = draw,
    .channel = radio_channel,
};

/* ---- a page ---- */

#define READ_HEAD  4
#define READ_Y     (LIST_VIEW_TOP + 4)
#define READ_TEXT  (READ_Y + (READ_HEAD * READ_PITCH) + 6)
#define READ_ROWS  ((WIDGET_BOTTOM_BAR_TOP - READ_TEXT) / READ_PITCH)

static void load(int index, uint8_t from)
{
    int count = pocsag_radio_count();

    read_index = CLAMP(index, 0, MAX(count - 1, 0));
    read_first = from;
    lines = 0;
    if (pocsag_radio_get(read_index, &record)) {
        const char *body = record.tone_only ? text(TEXT_PAGER_TONE_ONLY) : record.text;
        lines = (uint8_t)text_wrap(body, &font_roboto17, FB_WIDTH - (2 * WIDGET_SAFE));
    }
}

static void read_enter(void *arg)
{
    (void)arg;
    load(read_index, 0);
}

static bool read_handle(const ui_event_t *ev)
{
    bool step = (ev->type == UI_EVENT_KEY_PRESS) || (ev->type == UI_EVENT_KEY_REPEAT);

    if (ev->type == UI_EVENT_DATA) {
        return (ev->what & UI_DATA_TIME) != 0;
    }
    if (step && (ev->key == UI_KEY_DOWN)) {
        read_first = (uint8_t)(read_first + (((read_first + READ_ROWS) < lines) ? 1 : 0));
        return true;
    }
    if (step && (ev->key == UI_KEY_UP)) {
        read_first = (uint8_t)(read_first > 0 ? (read_first - 1) : 0);
        return true;
    }
    if (step && ((ev->key == UI_KEY_LEFT) || (ev->key == UI_KEY_RIGHT))) {
        load(read_index + ((ev->key == UI_KEY_RIGHT) ? 1 : -1), 0);
        return true;
    }
    if (ev->type == UI_EVENT_ROTARY) {
        load(read_index + ev->steps, 0);
        return true;
    }
    list_handle_back(ev);
    return false;
}

static void read_line(int row, const char *left, const char *right)
{
    int32_t y = READ_Y + (row * READ_PITCH);
    int32_t end = FB_WIDTH - WIDGET_SAFE;

    draw_text(end, y, right, &font_roboto17, FONT_ALIGN_RIGHT, THEME_COLOUR_TEXT_DIM);
    draw_text_fitted(WIDGET_SAFE, y, left, &font_roboto17,
                     end - WIDGET_SAFE - 8 - font_text_width(&font_roboto17, right), THEME_COLOUR_TEXT);
}

static void read_draw(void)
{
    char line[48], other[32], freq[16];

    if (pocsag_radio_count() == 0) {
        bars_draw_title(text(TEXT_PAGER), NULL);
        bars_draw_keys(NULL, text(TEXT_UI_BACK));
        return;
    }
    snprintf(other, sizeof(other), "%d/%d", read_index + 1, pocsag_radio_count());
    snprintf(line, sizeof(line), "RIC %lu", (unsigned long)record.capcode);
    bars_draw_title(line, other);

    snprintf(line, sizeof(line), "%s %u", text(TEXT_PAGER_FUNCTION), (unsigned)record.func);
    read_line(0, line, record.alpha ? text(TEXT_PAGER_ALPHA) : text(TEXT_PAGER_NUMERIC));
    snprintf(line, sizeof(line), "%s %s", text(TEXT_PAGER_BAUD),
             (record.baud_idx == 0) ? "512" : ((record.baud_idx == 1) ? "1200" : "2400"));
    format_frequency(channel.rx_freq, freq, sizeof(freq));
    snprintf(other, sizeof(other), "%s MHz", freq);
    read_line(1, line, other);
    if (record.time != 0) {
        datetime_fields_t t;

        datetime_to_fields(record.time + datetime_local_offset(record.time), &t);
        snprintf(other, sizeof(other), "%02u-%02u %02u:%02u", t.month, t.day, t.hour, t.minute);
    } else {
        other[0] = 0;
    }
    snprintf(line, sizeof(line), "%d dBm", (int)record.dbm);
    read_line(2, line, other);
    read_line(3, record.tone_only ? text(TEXT_PAGER_TONE_ONLY) : "", "");
    separator_draw(WIDGET_SAFE, READ_TEXT - 4, FB_WIDTH - (2 * WIDGET_SAFE));

    const char *body = record.tone_only ? text(TEXT_PAGER_TONE_ONLY) : record.text;
    for (int i = 0; (i < READ_ROWS) && ((read_first + i) < lines); i++) {
        char part[TEXT_WRAP_LINE];
        int k = read_first + i;

        memcpy(part, &body[text_wrap_start[k]], text_wrap_length[k]);
        part[text_wrap_length[k]] = '\0';
        draw_text(WIDGET_SAFE, READ_TEXT + (i * READ_PITCH), part, &font_roboto17, FONT_ALIGN_LEFT, THEME_COLOUR_TEXT);
    }
    bars_draw_keys(NULL, text(TEXT_UI_BACK));
}

static const ui_screen_t read_screen = {
    .enter = read_enter,
    .handle = read_handle,
    .draw = read_draw,
};

/* ---- send a page ---- */

enum { TX_FREQ, TX_CAP, TX_FUNC, TX_TYPE, TX_BAUD, TX_REPEAT, TX_MSG, TX_SEND, TX_ROWS };

static const uint16_t tx_bauds[3] = {512, 1200, 2400};
static uint8_t tx_func = 3;
static bool tx_alpha = true;
static uint8_t tx_baud_idx = 1;
static uint8_t tx_repeat = 1;
static char tx_cap[8] = "1234567";
static char tx_msg[POCSAG_TEXT_MAX + 1] = "TEST";
static uint8_t tx_bits[POCSAG_MAX_BYTES];
static text_entry_t entry_cap, entry_msg;
static uint16_t tx_request;
static bool tx_sending;

static void tx_changed(int direction)
{
    int row = (int)ui_state()[0];

    if (row == TX_FREQ) {
        step_frequency(direction);
    } else if (row == TX_FUNC) {
        tx_func = (uint8_t)((tx_func + (direction > 0 ? 1 : 3)) & 3u);
    } else if (row == TX_TYPE) {
        tx_alpha = direction > 0;
    } else if (row == TX_BAUD) {
        tx_baud_idx = (uint8_t)CLAMP((int)tx_baud_idx + direction, 0, 2);
    } else if (row == TX_REPEAT) {
        tx_repeat = (uint8_t)CLAMP((int)tx_repeat + direction, 1, 4);
    }
}

static void tx_send(void)
{
    if (tx_sending) {
        return;
    }
    text_entry_commit(&entry_cap);
    text_entry_commit(&entry_msg);
    unsigned long cap = strtoul(tx_cap, NULL, 10);

    if ((tx_cap[0] == 0) || (cap > 0x1FFFFFu)) {
        ui_key_beep(SOUND_ERROR);
        ui_notify(TEXT_PAGER, TEXT_PAGER_ERR_RIC, UI_NOTICE_ERROR, 2200);
        return;
    }
    if (tx_msg[0] == 0) {
        ui_key_beep(SOUND_ERROR);
        ui_notify(TEXT_PAGER, TEXT_PAGER_ERR_TEXT, UI_NOTICE_ERROR, 2200);
        return;
    }
    pocsag_tx_cfg_t cfg = {
        .capcode = (uint32_t)cap,
        .func = tx_func,
        .repeat = tx_repeat,
        .level = SEND_LEVEL,
        .alpha = tx_alpha,
        .baud = tx_bauds[tx_baud_idx],
        .invert = false,
        .text = tx_msg,
    };
    uint16_t nbits = 0;

    if (!pocsag_build(&cfg, tx_bits, (uint16_t)(sizeof(tx_bits) * 8u), &nbits)) {
        ui_key_beep(SOUND_ERROR);
        ui_notify(TEXT_PAGER, TEXT_PAGER_FAILED, UI_NOTICE_ERROR, 2200);
        return;
    }
    radio_tx_check_t why = radio_tx_check();
    if (why != RADIO_TX_OK) {
        ui_key_beep(SOUND_ERROR);
        ui_notify(TEXT_PAGER, (why == RADIO_TX_RX_ONLY)       ? TEXT_RX_ONLY
                              : (why == RADIO_TX_OUT_OF_BAND) ? TEXT_OUT_OF_BAND
                              : (why == RADIO_TX_RF_NO_LOCK)  ? TEXT_RF_NO_LOCK
                              : (why == RADIO_TX_NO_CHANNEL)  ? TEXT_PAGER_FAILED
                                                              : TEXT_PAGER_FAILED,
                  UI_NOTICE_ERROR, 2500);
        return;
    }
    tx_request = radio_pocsag_send(tx_bits, nbits, cfg.baud, cfg.level, 0);
    if (tx_request == 0) {
        ui_key_beep(SOUND_ERROR);
        ui_notify(TEXT_PAGER, TEXT_PAGER_FAILED, UI_NOTICE_ERROR, 2500);
        return;
    }
    tx_sending = true;
    ui_timer_start(POLL_MS);
}

static void tx_enter(void *arg)
{
    (void)arg;
    text_entry_start(&entry_cap, tx_cap, 7, true);
    text_entry_start(&entry_msg, tx_msg, POCSAG_TEXT_MAX, false);
    text_entry_letter_sets(&entry_msg); // 0 a space first, * cycles abc / ABC / 123
    if (tx_sending) {
        ui_timer_start(POLL_MS);
    }
}

static void tx_leave(void)
{
    text_entry_commit(&entry_cap);
    text_entry_commit(&entry_msg);
    ui_timer_stop();
}

static bool tx_handle(const ui_event_t *ev)
{
    int32_t *selected = ui_state();
    bool press = (ev->type == UI_EVENT_KEY_PRESS);
    bool step = press || (ev->type == UI_EVENT_KEY_REPEAT);
    int row = (int)*selected;

    if (ev->type == UI_EVENT_TIMER) {
        if (tx_sending) {
            radio_result_t r = radio_result(tx_request);

            if (r != RADIO_PENDING) {
                tx_sending = false;
                if (r == RADIO_SENT) {
                    sound_play(SOUND_ACK);
                    ui_notify(TEXT_PAGER, TEXT_PAGER_SENT, UI_NOTICE_OK, 2000);
                } else {
                    sound_play(SOUND_ERROR);
                    ui_notify(TEXT_PAGER, TEXT_PAGER_FAILED, UI_NOTICE_ERROR, 2500);
                }
                return true;
            }
            ui_timer_start(POLL_MS);
        } else if (row == TX_CAP) {
            return text_entry_handle(&entry_cap, ev);
        } else if (row == TX_MSG) {
            return text_entry_handle(&entry_msg, ev);
        }
        return false;
    }
    if (ev->type == UI_EVENT_DATA) {
        return false;
    }
    if (ev->type == UI_EVENT_ROTARY) {
        if (row != TX_CAP && row != TX_MSG && row != TX_SEND) {
            tx_changed(ev->steps > 0 ? 1 : -1);
            return true;
        }
        return false;
    }
    // Text fields own the keypad while selected
    if ((row == TX_CAP) || (row == TX_MSG)) {
        text_entry_t *e = (row == TX_CAP) ? &entry_cap : &entry_msg;

        if (press && (ev->key == UI_KEY_GREEN)) {
            tx_send();
            return true;
        }
        if ((ev->type == UI_EVENT_KEY_RELEASE) && (ev->key == UI_KEY_RED) && !ev->long_press && (strlen(e->text) > 0)) {
            ui_event_t del = {.type = UI_EVENT_KEY_PRESS, .key = UI_KEY_LEFT, .modifiers = UI_MODIFIER_SK2};

            text_entry_commit(e);
            text_entry_handle(e, &del);
            return true;
        }
        if (text_entry_handle(e, ev)) {
            return true;
        }
    }
    if (step && ((ev->key == UI_KEY_UP) || (ev->key == UI_KEY_DOWN))) {
        text_entry_commit(&entry_cap);
        text_entry_commit(&entry_msg);
        *selected = CLAMP(row + ((ev->key == UI_KEY_DOWN) ? 1 : -1), 0, TX_ROWS - 1);
        return true;
    }
    if (step && ((ev->key == UI_KEY_LEFT) || (ev->key == UI_KEY_RIGHT))) {
        if (row == TX_CAP || row == TX_MSG) {
            return false;
        }
        tx_changed((ev->key == UI_KEY_RIGHT) ? 1 : -1);
        return true;
    }
    if (press && (ev->key == UI_KEY_GREEN) && !(ev->modifiers & UI_MODIFIER_SK2)) {
        if (row == TX_FREQ) {
            ui_push(&freq_entry_screen, (void *)&entry);
        } else if (row == TX_SEND) {
            tx_send();
        } else {
            tx_send();
        }
        return true;
    }
    if (press && (row == TX_FREQ) && (ui_key_digit(ev->key) >= 0)) {
        ui_push(&freq_entry_screen, (void *)&entry);
        (void)freq_entry_screen.handle(ev);
        return false;
    }
    list_handle_back(ev);
    return false;
}

static void tx_draw(void)
{
    char freq[16], val[POCSAG_TEXT_MAX + 2];
    int selected = (int)*ui_state();
    int shown = list_view_rows_shown();
    int first = (selected >= shown) ? (selected - shown + 1) : 0;

    if (first > (TX_ROWS - shown)) {
        first = MAX(TX_ROWS - shown, 0);
    }
    bars_draw_title(text(TEXT_PAGER),
                    (selected == TX_MSG) ? text_entry_set_name(&entry_msg) : text(TEXT_PAGER_SEND));
    for (int r = 0; r < shown; r++) {
        int index = first + r;
        list_view_row_t row = {.icon = ICONS_COUNT, .selected = (index == selected)};

        if (index >= TX_ROWS) {
            list_view_draw_row(r, &row);
            continue;
        }
        switch (index) {
            case TX_FREQ:
                format_frequency(channel.rx_freq, freq, sizeof(freq));
                row.name = text(TEXT_PAGER_FREQUENCY);
                row.value = freq;
                row.adjustable = true;
                break;
            case TX_CAP:
                row.name = text(TEXT_PAGER_CAPCODE);
                row.value = tx_cap;
                if (row.selected) {
                    row.cursor = text_entry_cursor(&entry_cap, 0);
                }
                break;
            case TX_FUNC:
                snprintf(val, sizeof(val), "%u", (unsigned)tx_func);
                row.name = text(TEXT_PAGER_FUNCTION);
                row.value = val;
                row.adjustable = true;
                break;
            case TX_TYPE:
                row.name = text(TEXT_TYPE);
                row.value = text(tx_alpha ? TEXT_PAGER_ALPHA : TEXT_PAGER_NUMERIC);
                row.adjustable = true;
                break;
            case TX_BAUD:
                snprintf(val, sizeof(val), "%u", (unsigned)tx_bauds[tx_baud_idx]);
                row.name = text(TEXT_PAGER_BAUD);
                row.value = val;
                row.adjustable = true;
                break;
            case TX_REPEAT:
                snprintf(val, sizeof(val), "%u", (unsigned)tx_repeat);
                row.name = text(TEXT_PAGER_REPEAT);
                row.value = val;
                row.adjustable = true;
                break;
            case TX_MSG:
                row.name = text(TEXT_PAGER_MESSAGE);
                row.value = tx_msg;
                if (row.selected) {
                    row.cursor = text_entry_cursor(&entry_msg, 0);
                }
                break;
            case TX_SEND:
                row.icon = ICONS_TX;
                row.name = text(TEXT_PAGER_SEND);
                row.value = text(tx_sending ? TEXT_PAGER_SENDING : TEXT_SMS_SEND);
                break;
            default:
                break;
        }
        list_view_draw_row(r, &row);
    }
    bars_draw_keys(text(TEXT_SMS_SEND), text(TEXT_UI_BACK));
}

static const ui_screen_t tx_screen = {
    .enter = tx_enter,
    .leave = tx_leave,
    .handle = tx_handle,
    .draw = tx_draw,
};
