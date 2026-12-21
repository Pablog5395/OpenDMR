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
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * An independent "copy the signal" screen, like the frequency-copy action of the hand-held channel radios: the
 * FD6818's own frequency scan finds the carrier (the BK4819 block it copies), then the chip's CTCSS / DCS scan reads
 * the tone. It has its own VHF / UHF selector and its own state; the probe it hands to ui_tune() is private, so the
 * VFO, the zone scan and the dual watch keep their own state.
 *
 * The frequency scan is the chip's: REG_32 starts a 0.2 s sweep around the tuned frequency, REG_0D / 0E give the
 * frequency it found (10 Hz units). Three results within 1 kHz lock it, as the UV-K5 firmware does; otherwise the
 * sweep is re-centred on the last result, and after a window without a result it steps 5 MHz across the band.
 * The tone scan is the chip's too: REG_68 is the CTCSS frequency, REG_69 / 6A the DCS code word, and REG_0C says what
 * it heard (a CTCSS, a DCS and its polarity). The polarity guides the DCS search: an inverted word is also a rotated
 * normal word of another code (the Golay code is cyclic), so without it D465I would read as D331N. A DCS word is
 * accepted only when its Golay code is valid; CTCSS is the nearest standard tone within 1 Hz. The bit 15 of REG_68
 * is not a reliable "found" flag on the FD6818: the frequency is valid with it set or clear.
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

extern bool freq_copy_active;

#define FC_TICK_MS         10
#define FC_SETTLE_MS       60     // after a retune, before the carrier / the chip's scan is believed
#define FC_SCAN_WINDOW_MS  400    // one 0.2 s chip sweep, and the time to see it finish
#define FC_SCAN_TIMEOUT_MS 8000   // no signal in the band by then: report it
#define FC_SCAN_HITS       3      // three results within 1 kHz: the carrier is stable
#define FC_SCAN_STABLE     100    // 1 kHz, in 10 Hz units
#define FC_SCAN_STEP_10HZ  500000 // 5 MHz: the next window when this one found nothing
#define FC_SCAN_MAX_STEPS  30
#define FC_TONE_POLL_MS    50
#define FC_TONE_TIMEOUT_MS 1500 // the chip answers in 125 (CTCSS) / 171 (DCS) ms; this is generous
#define FC_TONE_HITS       2    // the same tone twice: a DCS word mid-update, or a CTCSS reading, does not win alone
#define FC_TONE_SETTLE_MS  400  // before the scan registers are believed: the DCS detector needs its 171 ms first
#define FC_DCS_FLAG        0x4000 // REG_0C bit 14: a CDCSS (DCS) was received
#define FC_DCS_INVERTED    0x8000 // REG_0C bit 15: and it is the inverted code
#define FC_CTCSS_FLAG      0x0400 // REG_0C bit 10: a CTCSS tone was received
#define FC_SNAP_10HZ       30     // 300 Hz: the chip's frequency scan is a few hundred Hz off (463.1248 for 463.1250)
#define FC_MIN_SQUELCH     12
#define FC_FLAG4_WIDE      0x02
#define FC_FLAG4_RX_ONLY   0x04

typedef enum {
    FC_IDLE,
    FC_SCAN,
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
static codeplug_channel_t result; // the frequency and tone found, ready to save
static fc_state_t state = FC_IDLE;
static int band;
static uint32_t frequency;
static uint32_t scan_center;
static uint32_t scan_last;
static uint32_t scan_deadline;
static uint32_t scan_timeout;
static int scan_hits;
static int scan_steps;
static bool scan_started;
static uint32_t tone_deadline;
static uint32_t tone_ready;
static uint32_t tone_regs_ready;
static uint32_t tone_last;
static int tone_hits;
static uint16_t found_tone = CODEPLUG_CSS_NONE;
static uint16_t reverse_tone = CODEPLUG_CSS_NONE; // the same signal read as the other DCS code (D155I for D731N)
static bool no_signal;
static bool saved;
static bool initialized;
static bool context_saved;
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
    probe.sql = FC_MIN_SQUELCH;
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

static bool is_scanning_state(void)
{
    return (state == FC_SCAN) || (state == FC_CONFIRM) || (state == FC_TONE);
}

static void save_context(void)
{
    if (!context_saved) {
        saved_filter = settings.analog_filter_level;
        saved_scanning = radio_is_scanning();
        context_saved = true;
        freq_copy_active = true;
    }
    settings.analog_filter_level = 1; // the chip's CTCSS / DCS gate: ANALOG_FILTER_CSS
    radio_set_scanning(true);
}

static void restore_context(void)
{
    if (!context_saved) {
        return;
    }
    settings.analog_filter_level = saved_filter;
    radio_set_scanning(saved_scanning);
    context_saved = false;
    freq_copy_active = false;
}

static uint32_t band_middle(void)
{
    // The channel radios' usual places: 2 m around 145.5, 70 cm around 460 (the old UHF middle, much closer to them
    // than 400 MHz).
    return (band == 0) ? 14550000 : 46000000;
}

static uint32_t wrap_center(uint32_t center)
{
    uint32_t min = fc_bands[band].min;
    uint32_t max = fc_bands[band].max;
    uint32_t span = (max - min) + 1;

    if (center > max) {
        center = min + ((center - min) % span);
    }
    return center;
}

static void stop_scan(bool silent)
{
    ui_timer_stop();
    radio_frequency_scan_stop();
    radio_css_scan_stop();
    restore_context();
    state = FC_IDLE;
    no_signal = silent;
}

static void start_scan(void)
{
    uint32_t now = systime_get_ms();
    uint32_t origin = radio_current_frequency();
    uint32_t min = fc_bands[band].min;
    uint32_t max = fc_bands[band].max;

    if (radio_is_transmitting() || hotspot_active()) {
        sound_play(SOUND_ERROR);
        return;
    }
    save_context();
    no_signal = false;
    saved = false;
    found_tone = CODEPLUG_CSS_NONE;
    scan_hits = 0;
    scan_steps = 0;
    scan_last = 0;
    scan_started = false;
    // The other radio is usually near the frequency the receiver is on; a band with no such frequency starts in
    // the middle (460 MHz is much closer to the channel radios than 400 MHz).
    scan_center = ((origin >= min) && (origin <= max)) ? origin : band_middle();
    scan_center = wrap_center(scan_center);
    frequency = scan_center;
    build_probe(frequency);
    radio_set_channel(&probe);
    scan_deadline = now + FC_SETTLE_MS;
    scan_timeout = now + FC_SCAN_TIMEOUT_MS;
    state = FC_SCAN;
    ui_timer_start(FC_TICK_MS);
}

static void found_frequency(uint32_t freq, uint32_t now)
{
    radio_frequency_scan_stop();
    frequency = freq;
    build_probe(frequency);
    radio_set_channel(&probe);
    state = FC_CONFIRM;
    scan_deadline = now + FC_SETTLE_MS;
    ui_timer_start(FC_TICK_MS);
}

static bool scan_tick(uint32_t now)
{
    if (radio_is_transmitting() || hotspot_active()) {
        stop_scan(false);
        return true;
    }
    if (!scan_started) {
        if ((int32_t)(now - scan_deadline) < 0) {
            ui_timer_start(FC_TICK_MS);
            return false;
        }
        radio_frequency_scan_start(scan_center);
        scan_started = true;
        scan_deadline = now + FC_SCAN_WINDOW_MS;
        ui_timer_start(FC_TICK_MS);
        return true;
    }

    uint32_t freq;

    if (radio_frequency_scan_poll(&freq)) {
        uint32_t min = fc_bands[band].min;
        uint32_t max = fc_bands[band].max;

        radio_frequency_scan_stop();
        if ((freq >= min) && (freq <= max)) {
            int32_t diff = (int32_t)freq - (int32_t)scan_last;

            if (diff < 0) {
                diff = -diff;
            }
            frequency = freq;
            if (diff < FC_SCAN_STABLE) {
                if (++scan_hits >= FC_SCAN_HITS) {
                    found_frequency(freq, now);
                    return true;
                }
            } else {
                scan_hits = 1;
            }
            scan_last = freq;
            scan_center = freq; // follow the chip's result: a signal a little farther is found in a few sweeps
            radio_frequency_scan_start(scan_center);
            scan_started = true;
            scan_deadline = now + FC_SCAN_WINDOW_MS;
            if ((int32_t)(now - scan_timeout) >= 0) {
                stop_scan(true);
                return true;
            }
            ui_timer_start(FC_TICK_MS);
            return true;
        }
    }

    if ((int32_t)(now - scan_deadline) >= 0) {
        radio_frequency_scan_stop();
        scan_steps++;
        if (((int32_t)(now - scan_timeout) >= 0) || (scan_steps >= FC_SCAN_MAX_STEPS)) {
            stop_scan(true);
            return true;
        }
        scan_hits = 0;
        scan_last = 0;
        scan_center = wrap_center(scan_center + FC_SCAN_STEP_10HZ);
        frequency = scan_center;
        radio_frequency_scan_start(scan_center);
        scan_started = true;
        scan_deadline = now + FC_SCAN_WINDOW_MS;
        ui_timer_start(FC_TICK_MS);
        return true;
    }
    ui_timer_start(FC_TICK_MS);
    return true;
}

static bool confirm_tick(uint32_t now)
{
    if (radio_is_transmitting() || hotspot_active()) {
        stop_scan(false);
        return true;
    }
    if ((int32_t)(now - scan_deadline) < 0) {
        ui_timer_start(FC_TICK_MS);
        return false;
    }
    // The chip found a frequency; the carrier has to be there now, or it was noise: scan on from it.
    if (!radio_has_carrier()) {
        radio_frequency_scan_start(frequency);
        scan_started = true;
        scan_deadline = now + FC_SCAN_WINDOW_MS;
        scan_hits = 0;
        scan_last = 0;
        state = FC_SCAN;
        ui_timer_start(FC_TICK_MS);
        return true;
    }
    radio_css_scan_start();
    found_tone = CODEPLUG_CSS_NONE;
    tone_last = 0;
    tone_hits = 0;
    tone_ready = now + 200;       // the chip's CTCSS 125 ms and DCS 171 ms; the registers may hold the last tone before
    tone_regs_ready = now + FC_TONE_SETTLE_MS; // before this the chip's own flags decide, never the raw registers
    tone_deadline = now + FC_TONE_TIMEOUT_MS;
    state = FC_TONE;
    ui_timer_start(FC_TONE_POLL_MS);
    return true;
}

static void finish_found(uint16_t tone)
{
    radio_css_scan_stop();
    restore_context();
    ui_timer_stop();
    found_tone = tone;
    reverse_tone = tones_dcs_reverse(tone);
    // The chip's frequency scan is a few hundred Hz off (463.1248 for a signal on 463.1250). Close to the 12.5 kHz
    // raster, the channel frequency is snapped to it: the operator programmed a channel, not that measurement error.
    // A frequency farther off the raster is kept as the chip read it.
    uint32_t rem = frequency % 1250; // 12.5 kHz steps, in 10 Hz units

    if (rem <= FC_SNAP_10HZ) {
        frequency -= rem;
    } else if (rem >= (1250 - FC_SNAP_10HZ)) {
        frequency += 1250 - rem;
    }
    probe.rx_freq = frequency;
    probe.tx_freq = frequency;
    probe.rx_tone = tone;
    probe.tx_tone = tone;
    radio_set_channel(&probe);
    build_result();
    state = FC_FOUND;
    no_signal = false;
    saved = false;
    sound_play(SOUND_ACK);
}

static bool tone_tick(uint32_t now)
{
    uint32_t dcs;
    uint16_t tone = CODEPLUG_CSS_NONE;
    uint16_t flags;

    if (radio_is_transmitting() || hotspot_active()) {
        stop_scan(false);
        return true;
    }
    if ((int32_t)(now - tone_ready) < 0) {
        ui_timer_start(FC_TONE_POLL_MS);
        return false;
    }
    flags = radio_css_flags();
    // The chip's own flags say what it heard (REG_0C): a DCS, and its polarity. The polarity must guide the search:
    // an inverted word is also a rotated normal word of another code (the Golay code is cyclic), so without it D465I
    // reads as D331N. A DCS present with the polarity, only that side's rotations are tried.
    if (flags & (FC_DCS_FLAG | FC_DCS_INVERTED)) {
        bool inverted = (flags & FC_DCS_INVERTED) != 0;

        if (radio_css_dcs_word(&dcs)) {
            tone = tones_from_css_dcs_polarity(dcs, inverted);
            if (tone == CODEPLUG_CSS_NONE) {
                tone = tones_from_css_dcs_polarity(dcs, !inverted); // the flag said the other side: still a code
            }
        }
    } else if (flags & FC_CTCSS_FLAG) {
        tone = tones_from_css_ctcss(radio_css_ctcss_raw());
    } else if ((int32_t)(now - tone_regs_ready) >= 0) {
        // No flag yet (the FD6818 does not always raise them): the scan registers, DCS first. The CTCSS field is
        // left at its last reading in DCS mode, so a DCS code must win over it.
        if (radio_css_dcs_word(&dcs)) {
            tone = tones_from_css_dcs(dcs);
        }
        if (tone == CODEPLUG_CSS_NONE) {
            tone = tones_from_css_ctcss(radio_css_ctcss_raw());
        }
    }
    if (tone != CODEPLUG_CSS_NONE) {
        if (tone == tone_last) {
            tone_hits++;
        } else {
            tone_last = tone;
            tone_hits = 1;
        }
        if (tone_hits >= FC_TONE_HITS) {
            finish_found(tone);
            return true;
        }
    } else {
        tone_hits = 0;
    }
    if ((int32_t)(now - tone_deadline) >= 0) {
        finish_found(CODEPLUG_CSS_NONE); // a carrier with no valid tone
        return true;
    }
    ui_timer_start(FC_TONE_POLL_MS);
    return false;
}

static void save_new_channel(void)
{
    int number;

    if (saved) {
        sound_play(SOUND_ERROR);
        return;
    }
    build_result();
    number = codeplug_write_new_channel(&result);
    if (number <= 0) {
        sound_play(SOUND_ERROR);
        return;
    }
    saved = true;
    sound_play(SOUND_ACK);
}

static void step_band(int direction, bool force)
{
    if ((state != FC_IDLE) && !force) {
        return;
    }
    band = (band + direction + (int)(sizeof(fc_bands) / sizeof(fc_bands[0]))) %
           (int)(sizeof(fc_bands) / sizeof(fc_bands[0]));
    frequency = band_middle();
    build_probe(frequency);
    no_signal = false;
    saved = false;
    found_tone = CODEPLUG_CSS_NONE;
    state = FC_IDLE;
}

static void init(void)
{
    if (initialized) {
        return;
    }
    uint32_t origin = radio_current_frequency();

    band = (origin >= fc_bands[0].min && origin <= fc_bands[0].max) ? 0 : 1;
    if ((origin < fc_bands[1].min) || (origin > fc_bands[1].max)) {
        if ((origin < fc_bands[0].min) || (origin > fc_bands[0].max)) {
            band = 0;
        }
    }
    frequency = ((origin >= fc_bands[band].min) && (origin <= fc_bands[band].max)) ? origin : band_middle();
    found_tone = CODEPLUG_CSS_NONE;
    no_signal = false;
    saved = false;
    context_saved = false;
    build_probe(frequency);
    initialized = true;
}

static void enter(void *arg)
{
    (void)arg;
    init();
    start_scan();
}

static void leave(void)
{
    if (!initialized) {
        return;
    }
    ui_timer_stop();
    radio_frequency_scan_stop();
    radio_css_scan_stop();
    restore_context();
    state = FC_IDLE;
    initialized = false;
}

static bool handle(const ui_event_t *ev)
{
    if (ev->type == UI_EVENT_TIMER) {
        uint32_t now = systime_get_ms();

        if (state == FC_SCAN) {
            return scan_tick(now);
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
                // Again: from the frequency the receiver is on now (the one just found, or the VFO's)
                if (state == FC_FOUND) {
                    stop_scan(false);
                    start_scan();
                    return true;
                }
                sound_play(SOUND_ERROR);
                return true;
            case UI_KEY_HASH:
                stop_scan(false);
                step_band(1, true);
                start_scan();
                return true;
            case UI_KEY_PTT:
                ui_pop(); // as the UV-K5: the PTT leaves the screen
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
    bars_status_t bar = {0};
    list_view_row_t row = {0};
    char position[8];
    char freq_text[24];
    char tone_text[24];
    char hint[48];
    const char *label;
    int rows;

    bar.state = radio_is_receiving() ? BARS_RECEIVING : BARS_IDLE;
    bar.scanning = is_scanning_state();
    bars_draw_status(&bar);

    snprintf(position, sizeof(position), "%s", text(band ? TEXT_FREQ_COPY_UHF : TEXT_FREQ_COPY_VHF));
    bars_draw_title(text(TEXT_FREQ_COPY), position);

    snprintf(freq_text, sizeof(freq_text), "%lu.%05lu", (unsigned long)(frequency / 100000),
             (unsigned long)(frequency % 100000));
    if (state == FC_FOUND) {
        tones_format(found_tone, tone_text, sizeof(tone_text));
        if (tone_text[0] == '\0') {
            snprintf(tone_text, sizeof(tone_text), "%s", text(TEXT_FREQ_COPY_NONE));
        }
    } else {
        snprintf(tone_text, sizeof(tone_text), "--");
    }

    if (state == FC_SCAN) {
        label = text(TEXT_FREQ_COPY_SEARCH);
    } else if (state == FC_CONFIRM) {
        label = text(TEXT_FREQ_COPY_FOUND);
    } else if (state == FC_TONE) {
        label = text(TEXT_FREQ_COPY_TONE_SCAN);
    } else if (state == FC_FOUND) {
        label = saved ? text(TEXT_FREQ_COPY_SAVED) : text(TEXT_FREQ_COPY_FOUND);
    } else {
        label = no_signal ? text(TEXT_FREQ_COPY_NOSIGNAL) : text(TEXT_FREQ_COPY_NONE);
    }

    rows = 0;
    row.icon = ICONS_SIGNAL;
    row.name = text(TEXT_FREQ_COPY_FREQ);
    row.value = freq_text;
    list_view_draw_row(rows++, &row);

    memset(&row, 0, sizeof(row));
    row.icon = ICONS_TONE;
    row.name = text(TEXT_FREQ_COPY_RX_TONE);
    row.value = tone_text;
    list_view_draw_row(rows++, &row);

    // The same signal read as the other code (D731N for D155I): shown below, read only. Every inverted DCS code is
    // also a normal one rotated, so the two are the same on the air; this never changes what is saved.
    if ((state == FC_FOUND) && (reverse_tone != CODEPLUG_CSS_NONE)) {
        char reverse_text[24];

        tones_format(reverse_tone, reverse_text, sizeof(reverse_text));
        memset(&row, 0, sizeof(row));
        row.icon = ICONS_TONE;
        row.name = text(TEXT_FREQ_COPY_REVERSE);
        row.value = reverse_text;
        row.dimmed = true;
        list_view_draw_row(rows++, &row);
    }

    memset(&row, 0, sizeof(row));
    row.name = text(TEXT_FREQ_COPY_STATUS);
    row.value = label;
    list_view_draw_row(rows++, &row);

    if (state == FC_FOUND) {
        snprintf(hint, sizeof(hint), "* %s   # %s", text(TEXT_FREQ_COPY_AGAIN), text(TEXT_FREQ_COPY_BAND));
        draw_text(WIDGET_MARGIN, LIST_VIEW_TOP + (rows * LIST_VIEW_ROW_HEIGHT) + 4, hint, &font_roboto17,
                  FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_LABEL);
    }

    if (is_scanning_state()) {
        bars_draw_keys(text(TEXT_FREQ_COPY_STOP), text(TEXT_FREQ_COPY_BACK));
    } else {
        bars_draw_keys(text((state == FC_FOUND) ? TEXT_FREQ_COPY_SAVE : TEXT_FREQ_COPY_START),
                       text(TEXT_FREQ_COPY_BACK));
    }
}

const ui_screen_t freq_copy_screen = {
    .enter = enter,
    .leave = leave,
    .handle = handle,
    .draw = draw,
    .channel = radio_channel,
};
