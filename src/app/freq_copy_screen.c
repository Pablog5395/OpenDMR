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
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * An independent "copy the signal" screen, like the frequency-copy action of the hand-held channel radios. It has its
 * own VHF/UHF selector and its own scan state: it never borrows the VFO's scan or tone_scan. The channel it hands to
 * ui_tune() is a private FM probe, so the VFO, the zone scan and the dual watch keep their own state.
 */

#include <stdio.h>
#include <string.h>
#include "util.h"
#include "settings.h"
#include "text.h"
#include "draw.h"
#include "fonts.h"
#include "widgets.h"
#include "list_screen.h"
#include "sound.h"
#include "systime.h"
#include "codeplug.h"
#include "radio.h"
#include "tones.h"
#include "hotspot.h"
#include "vfo_screen.h"
#include "freq_copy_screen.h"

#define FC_TICK_MS        10  // like SCAN_TICK_MS: a responsive stop on a carrier
#define FC_DWELL_MS       30  // after the settle, move on if the squelch stayed shut
#define FC_SETTLE_MS      30  // the FD6818 needs this after a retune (scan.c SETTLE_MS)
#define FC_TONE_MS        200 // as the VFO's tone scan: one tone every 200 ms
#define FC_CONFIRM_MS     250 // "effective and stable signal": the carrier must survive this long (one-touch search)
#define FC_STEP_10HZ      2500 // 25 kHz, in the codeplug's 10 Hz units
#define FC_STORED_SIZE    56  // codeplug.h: the bytes written to the flash channel
#define FC_FLAG4_WIDE     0x02
#define FC_FLAG4_RX_ONLY  0x04 // no accidental transmission while the probe is retuning

typedef enum {
    FC_IDLE,
    FC_FREQ,
    FC_CONFIRM,
    FC_TONE,
    FC_FOUND
} fc_state_t;

// 10 Hz units, as in codeplug_channel_t. Only the two bands the selector offers.
static const struct {
    uint32_t min;
    uint32_t max;
} fc_bands[] = {
    {13700000, 18000000}, // VHF
    {40000000, 52000000}, // UHF
};

static codeplug_channel_t probe;  // static: ui_screen_t.channel must not point at the UI task's stack
static codeplug_channel_t result; // the frequency and tone found, ready to save or copy to a VFO
static fc_state_t state = FC_IDLE;
static int band;
static uint32_t frequency;
static uint32_t step_ms;
static uint32_t confirm_ms;
static uint32_t tone_ms;
static uint32_t candidate_frequency;
static int tone_position;
static uint16_t found_tone = CODEPLUG_CSS_NONE;
static bool no_signal;
static bool saved;
static bool initialized;
static uint8_t saved_filter;
static bool saved_scanning;

static const codeplug_channel_t *radio_channel(void)
{
    return initialized ? &probe : NULL; // NULL: the screen below keeps the radio
}

static int squelch_for(uint32_t freq)
{
    int index = radio_band_of(freq);

    return settings.squelch_defaults[(index >= 0) ? index : 0];
}

static void build_probe(uint32_t freq)
{
    memset(&probe, 0, sizeof(probe));
    memset(probe.name, 0xFF, CODEPLUG_NAME_LENGTH);
    probe.rx_freq = freq;
    probe.tx_freq = freq;
    probe.mode = CODEPLUG_MODE_FM;
    probe.opendmr_mode = 0; // FM when the channel is read back
    probe.rx_tone = CODEPLUG_CSS_NONE;
    probe.tx_tone = CODEPLUG_CSS_NONE;
    probe.sql = squelch_for(freq);
    probe.libre_dmr_power = (uint8_t)(settings.tx_power_level + 1);
    probe.flag4 = FC_FLAG4_WIDE | FC_FLAG4_RX_ONLY;
    probe.not_in_codeplug_flag = 0;
    probe.not_in_codeplug_distance_x10 = -1;
}

static void build_result(void)
{
    memset(&result, 0, sizeof(result));
    memset(result.name, 0xFF, CODEPLUG_NAME_LENGTH);
    result.rx_freq = frequency;
    result.tx_freq = frequency;
    result.mode = CODEPLUG_MODE_FM;
    result.opendmr_mode = 0;
    result.rx_tone = found_tone;
    result.tx_tone = found_tone;
    result.sql = squelch_for(frequency);
    result.libre_dmr_power = (uint8_t)(settings.tx_power_level + 1);
    result.flag4 = FC_FLAG4_WIDE;
    result.not_in_codeplug_flag = 0;
    result.not_in_codeplug_distance_x10 = -1;
}

static void restore_context(void)
{
    settings.analog_filter_level = saved_filter;
    radio_set_scanning(saved_scanning);
}

static void init(void)
{
    if (initialized) {
        return;
    }
    saved_filter = settings.analog_filter_level;
    saved_scanning = radio_is_scanning();
    band = 0;
    state = FC_IDLE;
    frequency = fc_bands[0].min;
    found_tone = CODEPLUG_CSS_NONE;
    no_signal = false;
    saved = false;
    build_probe(frequency);
    initialized = true;
}

static void stop_scan(bool silent)
{
    if ((state != FC_FREQ) && (state != FC_CONFIRM) && (state != FC_TONE)) {
        return;
    }
    ui_timer_stop();
    state = FC_IDLE;
    no_signal = silent;
    restore_context();
}

static void start_scan(void)
{
    if (radio_is_transmitting() || hotspot_active()) {
        sound_play(SOUND_ERROR);
        return;
    }
    // The tone gate has to be active for radio_audio_heard() to tell a matching CTCSS/DCS from a bare carrier.
    // Both values are restored on exit; the VFO's tone scan changes the filter but never puts it back.
    saved_filter = settings.analog_filter_level;
    saved_scanning = radio_is_scanning();
    settings.analog_filter_level = 1;
    radio_set_scanning(true);

    no_signal = false;
    saved = false;
    found_tone = CODEPLUG_CSS_NONE;
    frequency = fc_bands[band].min;
    build_probe(frequency);
    step_ms = systime_get_ms();
    state = FC_FREQ;
    ui_timer_start(FC_TICK_MS);
}

static void advance_frequency(void)
{
    frequency += FC_STEP_10HZ;
    if (frequency > fc_bands[band].max) {
        frequency = fc_bands[band].min;
    }
    build_probe(frequency);
    step_ms = systime_get_ms();
}

static void set_tone(void)
{
    probe.rx_tone = (tone_position < tones_count()) ? tones_at(tone_position) : CODEPLUG_CSS_NONE;
    probe.tx_tone = CODEPLUG_CSS_NONE;
    tone_ms = systime_get_ms();
    ui_timer_start(FC_TICK_MS); // the screen's timer is one-shot: every state must arm the next tick
}

static void start_tone_scan(void)
{
    state = FC_TONE;
    tone_position = 1; // tones_at(0) is "none": a bare carrier is accepted only after the whole list fails
    set_tone();
}

static void finish_found(uint16_t tone)
{
    found_tone = tone;
    probe.rx_tone = tone;
    probe.tx_tone = tone;
    build_result();
    ui_timer_stop();
    state = FC_FOUND;
    no_signal = false;
    saved = false;
    restore_context();
    sound_play(SOUND_ACK);
}

static bool freq_tick(uint32_t now)
{
    if (radio_is_transmitting() || hotspot_active()) {
        stop_scan(false);
        return true;
    }
    if ((now - step_ms) < FC_SETTLE_MS) {
        ui_timer_start(FC_TICK_MS);
        return false;
    }
    if (radio_has_carrier()) {
        // The one-touch search of the originals keeps only a signal that stays there, not a momentary carrier
        candidate_frequency = frequency;
        confirm_ms = now;
        state = FC_CONFIRM;
        return true;
    }
    if ((now - step_ms) < FC_DWELL_MS) {
        ui_timer_start(FC_TICK_MS);
        return false;
    }
    advance_frequency();
    ui_timer_start(FC_TICK_MS);
    return true; // show the frequency stepping
}

static bool confirm_tick(uint32_t now)
{
    if (radio_is_transmitting() || hotspot_active() || !radio_has_carrier()) {
        // It was noise or a very short burst: carry on from the next frequency
        state = FC_FREQ;
        step_ms = now;
        ui_timer_start(FC_TICK_MS);
        return true;
    }
    if ((now - confirm_ms) < FC_CONFIRM_MS) {
        ui_timer_start(FC_TICK_MS);
        return false;
    }
    frequency = candidate_frequency;
    build_probe(frequency); // back to the exact frequency where the carrier was first heard
    start_tone_scan();
    return true;
}

static bool tone_tick(uint32_t now)
{
    uint32_t left;

    if (radio_is_transmitting() || hotspot_active() ||
        (((now - tone_ms) >= FC_SETTLE_MS) && !radio_has_carrier())) {
        stop_scan(true);
        return true;
    }
    left = (now >= tone_ms) ? 0 : (FC_TONE_MS - (now - tone_ms));
    if ((now - tone_ms) < FC_TONE_MS) {
        ui_timer_start(left ? left : FC_TICK_MS);
        return false;
    }
    if (radio_audio_heard()) {
        finish_found(probe.rx_tone);
        return true;
    }
    tone_position++;
    if (tone_position >= tones_count()) {
        finish_found(CODEPLUG_CSS_NONE); // a carrier with no matching tone
        return true;
    }
    set_tone(); // ui_tune() programs it before the next timer event
    return true;
}

static void save_new_channel(void)
{
    int number = codeplug_write_new_channel(&result);

    if (number <= 0) {
        sound_play(SOUND_ERROR);
        return;
    }
    // codeplug_write_new_channel() only finds the slot: add it to the zone unless "all channels" is selected
    if ((settings.current_zone >= (codeplug_zone_count() - 1)) ||
        codeplug_add_channel_to_zone(settings.current_zone, number)) {
        saved = true;
        sound_play(SOUND_ACK);
    } else {
        sound_play(SOUND_ERROR);
    }
}

static void copy_to_vfo(void)
{
    codeplug_channel_t *vfo = vfo_screen_vfo(vfo_screen_current());

    // The VFO keeps its name, as in the channel --> VFO quick-menu action
    memcpy((uint8_t *)vfo + CODEPLUG_NAME_LENGTH, (uint8_t *)&result + CODEPLUG_NAME_LENGTH,
           FC_STORED_SIZE - CODEPLUG_NAME_LENGTH);
    vfo_screen_save(vfo_screen_current());
    vfo_screen_show(); // home becomes the VFO screen and runs our leave()
}

static void step_band(int direction, bool force)
{
    if ((state != FC_IDLE) && !force) {
        return;
    }
    band = (band + direction + (int)(sizeof(fc_bands) / sizeof(fc_bands[0]))) %
           (int)(sizeof(fc_bands) / sizeof(fc_bands[0]));
    frequency = fc_bands[band].min;
    build_probe(frequency);
    no_signal = false;
    saved = false;
}

static void enter(void *arg)
{
    (void)arg;
    init();
}

static void leave(void)
{
    if (!initialized) {
        return;
    }
    ui_timer_stop();
    state = FC_IDLE;
    restore_context();
    initialized = false;
}

static bool handle(const ui_event_t *ev)
{
    if (ev->type == UI_EVENT_TIMER) {
        uint32_t now = systime_get_ms();

        if (state == FC_FREQ) {
            return freq_tick(now);
        }
        if (state == FC_CONFIRM) {
            return confirm_tick(now);
        }
        if (state == FC_TONE) {
            return tone_tick(now);
        }
        return false;
    }
    if (ev->type == UI_EVENT_DATA) {
        return true; // battery, time, signal
    }
    if (ev->type == UI_EVENT_ROTARY) {
        step_band((ev->steps > 0) ? 1 : -1, false);
        return true;
    }
    if ((ev->type == UI_EVENT_KEY_PRESS) || (ev->type == UI_EVENT_KEY_REPEAT)) {
        if ((ev->key == UI_KEY_LEFT) || (ev->key == UI_KEY_RIGHT)) {
            step_band((ev->key == UI_KEY_RIGHT) ? 1 : -1, false);
            return true;
        }
    }
    if (ev->type == UI_EVENT_KEY_PRESS) {
        switch (ev->key) {
            case UI_KEY_GREEN:
                if (state == FC_IDLE) {
                    start_scan();
                } else if (state == FC_FOUND) {
                    save_new_channel();
                } else {
                    stop_scan(false);
                }
                return true;
            case UI_KEY_STAR:
                if (state == FC_FOUND) {
                    copy_to_vfo();
                } else {
                    sound_play(SOUND_ERROR);
                }
                return true;
            case UI_KEY_HASH:
                // As the originals: # flips UHF/VHF even while searching, and the new band is searched at once
                stop_scan(false);
                step_band(1, true);
                start_scan();
                return true;
            default:
                break;
        }
    }
    list_handle_back(ev);
    return false;
}

static void draw(void)
{
    status_bar_data_t bar = {0};
    list_view_row_t row = {0};
    char position[8];
    char freq_text[24];
    char tone_text[24];
    char hint[48];
    const char *status;
    bool scanning = (state == FC_FREQ) || (state == FC_CONFIRM) || (state == FC_TONE);

    bar.state = radio_is_receiving() ? STATUS_BAR_RECEIVING : STATUS_BAR_IDLE;
    bar.scanning = scanning;
    status_bar_draw(&bar);

    snprintf(position, sizeof(position), "%d/2", band + 1);
    list_view_draw_title(text(TEXT_FREQ_COPY), position);

    snprintf(freq_text, sizeof(freq_text), "%lu.%05lu", (unsigned long)(frequency / 100000),
             (unsigned long)(frequency % 100000));
    if (state == FC_FOUND) {
        tones_format(found_tone, tone_text, sizeof(tone_text));
        if (tone_text[0] == '\0') {
            snprintf(tone_text, sizeof(tone_text), "%s", text(TEXT_NONE));
        }
    } else if (state == FC_TONE) {
        tones_format(probe.rx_tone, tone_text, sizeof(tone_text));
    } else {
        snprintf(tone_text, sizeof(tone_text), "--");
    }

    if ((state == FC_FREQ) || (state == FC_CONFIRM)) {
        status = text(TEXT_FREQ_COPY_SEARCH);
    } else if (state == FC_TONE) {
        status = text(TEXT_TONE_SCAN);
    } else if (state == FC_FOUND) {
        status = saved ? text(TEXT_FREQ_COPY_SAVED) : text(TEXT_FREQ_COPY_FOUND);
    } else {
        status = no_signal ? text(TEXT_FREQ_COPY_NOSIGNAL) : text(TEXT_NONE);
    }

    row.icon = ICONS_SCAN;
    row.name = text(TEXT_FREQ_COPY_BAND);
    row.value = text(band ? TEXT_FREQ_COPY_UHF : TEXT_FREQ_COPY_VHF);
    row.selected = (state == FC_IDLE);
    list_view_draw_row(0, &row);

    memset(&row, 0, sizeof(row));
    row.icon = ICONS_SIGNAL;
    row.name = text(TEXT_FREQ_COPY_FREQ);
    row.value = freq_text;
    list_view_draw_row(1, &row);

    memset(&row, 0, sizeof(row));
    row.icon = ICONS_TONE;
    row.name = text(TEXT_FREQ_COPY_RX_TONE);
    row.value = tone_text;
    list_view_draw_row(2, &row);

    memset(&row, 0, sizeof(row));
    row.name = text(TEXT_FREQ_COPY_STATUS);
    row.value = status;
    list_view_draw_row(3, &row);

    if (state == FC_FOUND) {
        snprintf(hint, sizeof(hint), "* %s   # %s", text(TEXT_FREQ_COPY_TO_VFO), text(TEXT_FREQ_COPY_BAND));
        draw_text(WIDGET_MARGIN, LIST_VIEW_TOP + (4 * LIST_VIEW_ROW_HEIGHT) + 4, hint, &font_roboto17,
                  FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_LABEL);
    }

    if ((state == FC_FREQ) || (state == FC_CONFIRM) || (state == FC_TONE)) {
        bottom_bar_draw_soft_keys(text(TEXT_FREQ_COPY_STOP), text(TEXT_UI_BACK));
    } else {
        bottom_bar_draw_soft_keys(text((state == FC_FOUND) ? TEXT_UI_SAVE : TEXT_UI_START), text(TEXT_UI_BACK));
    }
}

const ui_screen_t freq_copy_screen = {
    .enter = enter,
    .leave = leave,
    .handle = handle,
    .draw = draw,
    .channel = radio_channel,
};
