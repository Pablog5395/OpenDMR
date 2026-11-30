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
 *
 * Unlike a simple "stop at the first carrier" search, this one measures the signal strength while it sweeps and keeps
 * the strongest peaks. It starts at the current VFO frequency and searches outwards on both sides at 25 kHz, so a
 * nearby signal is found in seconds. It tunes back to the best peak, confirms it and only then runs the tone scan,
 * trying the common CTCSS/DCS tones first.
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
#define FC_SETTLE_MS      30  // after a retune before the reading is believed (scan.c SETTLE_MS)
#define FC_SWEEP_MS       40  // 30 ms settle + 10 ms reading, per 25 kHz step
#define FC_REFINE_MS      40  // 30 ms settle + 10 ms reading, per 25 kHz step
#define FC_CONFIRM_MS     250 // an "effective and stable" signal, not a momentary carrier
#define FC_TONE_MS        350 // a tone is given this long; audio is checked continuously after FC_TONE_CHECK_MS
#define FC_TONE_CHECK_MS  180 // the CTCSS/DCS gate needs a moment, and can drop for a few readings
#define FC_TONE_MAX_MS    12000 // do not sit for a minute trying every tone: report None and let the user retry
#define FC_STEP_10HZ      2500  // 25 kHz, in the codeplug's 10 Hz units
#define FC_SWEEP_MAX_STEPS 400  // 0, +1, -1, +2, -2 ...: about 5 MHz on each side of the VFO, ~16 s
#define FC_SWEEP_ALL_STEPS 1200 // keep going this long if nothing was found at all (~48 s)
#define FC_REFINE_RANGE   5000  // +/- 50 kHz around the strongest peak, at 25 kHz
#define FC_REFINE_STEPS   5
#define FC_CANDIDATES     4
#define FC_MIN_RSSI       85   // raw steps below this are noise (the scan's floor is around 76 - 82)
#define FC_RISE           10   // a peak must clear the measured noise floor by this much
#define FC_MIN_SQUELCH    12   // stricter than the user's normal squelch: no weak/noise bursts
#define FC_STORED_SIZE    56   // codeplug.h: the bytes written to the flash channel
#define FC_FLAG4_WIDE     0x02
#define FC_FLAG4_RX_ONLY  0x04 // no accidental transmission while the probe is retuning

typedef enum {
    FC_IDLE,
    FC_SWEEP,
    FC_REFINE,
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
static uint32_t tone_scan_ms;
static uint8_t step_peak;
static uint8_t noise_floor;
static uint32_t cand_freq[FC_CANDIDATES];
static uint8_t cand_rssi[FC_CANDIDATES];
static int cand_count;
static int cand_index;
static uint32_t sweep_steps_done;
static uint32_t sweep_start;
static int sweep_index;
static int refine_steps_done;
static uint32_t refine_best_freq;
static uint8_t refine_best_rssi;
static int tone_order[256];
static int tone_order_len;
static int tone_index;
static uint16_t tone_current;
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

static bool is_scanning_state(void)
{
    return (state == FC_SWEEP) || (state == FC_REFINE) || (state == FC_CONFIRM) || (state == FC_TONE);
}

static void stop_scan(bool silent)
{
    if (!is_scanning_state()) {
        return;
    }
    ui_timer_stop();
    state = FC_IDLE;
    no_signal = silent;
    restore_context();
}

// The threshold moves with the band's noise: an absolute value alone would be too sensitive on a quiet band and
// would miss a real signal on a noisy one. The scan service uses the same "peak over the floor" idea (scan.c).
static uint8_t peak_threshold(void)
{
    uint8_t threshold = (uint8_t)(noise_floor + FC_RISE);

    return (threshold > FC_MIN_RSSI) ? threshold : FC_MIN_RSSI;
}

static void add_candidate(uint32_t freq, uint8_t rssi)
{
    int i;

    if (rssi < FC_MIN_RSSI) {
        return;
    }
    for (i = 0; i < cand_count; i++) {
        uint32_t diff = (freq > cand_freq[i]) ? (freq - cand_freq[i]) : (cand_freq[i] - freq);

        if (diff <= FC_STEP_10HZ) { // the same signal on two neighbouring sweep steps: keep the higher reading
            if (rssi <= cand_rssi[i]) {
                return;
            }
            cand_rssi[i] = rssi;
            cand_freq[i] = freq;
            break;
        }
    }
    if (i == cand_count) {
        if (cand_count == FC_CANDIDATES) {
            if (rssi <= cand_rssi[cand_count - 1]) {
                return;
            }
            cand_rssi[cand_count - 1] = rssi;
            cand_freq[cand_count - 1] = freq;
        } else {
            cand_rssi[cand_count] = rssi;
            cand_freq[cand_count] = freq;
            cand_count++;
        }
    }
    for (i = cand_count - 1; i > 0; i--) {
        if (cand_rssi[i] > cand_rssi[i - 1]) {
            uint8_t rssi_tmp = cand_rssi[i];
            uint32_t freq_tmp = cand_freq[i];

            cand_rssi[i] = cand_rssi[i - 1];
            cand_freq[i] = cand_freq[i - 1];
            cand_rssi[i - 1] = rssi_tmp;
            cand_freq[i - 1] = freq_tmp;
        }
    }
}

static void start_refine(void);
static void start_tone_scan(void);

static void finish_sweep(void)
{
    int i;

    for (i = cand_count - 1; i >= 0; i--) {
        if (cand_rssi[i] < peak_threshold()) {
            cand_rssi[i] = 0;
            cand_freq[i] = 0;
        }
    }
    for (i = 0; i < cand_count; i++) {
        while ((i < cand_count) && (cand_rssi[i] == 0)) {
            int j;

            for (j = i; j < (cand_count - 1); j++) {
                cand_rssi[j] = cand_rssi[j + 1];
                cand_freq[j] = cand_freq[j + 1];
            }
            cand_count--;
        }
    }
    cand_index = 0;
    start_refine();
}

// 0, +25 kHz, -25 kHz, +50 kHz, -50 kHz ... around the current VFO, wrapping inside the band. The nearest signals
// are visited first, so a handheld a few MHz away is found without sweeping the whole 120 MHz UHF band.
static uint32_t sweep_frequency(int index)
{
    uint32_t min = fc_bands[band].min;
    uint32_t max = fc_bands[band].max;
    uint32_t span = (max - min) + FC_STEP_10HZ;
    int64_t offset = 0;
    int64_t freq;

    if (index > 0) {
        int n = (index + 1) / 2;

        offset = ((index & 1) ? 1 : -1) * (int64_t)n * FC_STEP_10HZ;
    }
    freq = (int64_t)sweep_start + offset;
    while (freq > (int64_t)max) {
        freq -= span;
    }
    while (freq < (int64_t)min) {
        freq += span;
    }
    return (uint32_t)freq;
}

static void start_sweep(void)
{
    uint32_t min = fc_bands[band].min;
    uint32_t max = fc_bands[band].max;
    uint32_t vfo_freq = vfo_screen_vfo(vfo_screen_current())->rx_freq;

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
    cand_count = 0;
    cand_index = 0;
    noise_floor = 0;
    sweep_steps_done = 0;
    sweep_index = 0;
    // A VHF VFO tells us nothing about where to start on UHF: the middle of the band (460 MHz) is much closer to the
    // usual channel-radio frequencies than 400 MHz, so the outward search reaches them in a few seconds.
    sweep_start = ((vfo_freq >= min) && (vfo_freq <= max)) ? vfo_freq : (min + max) / 2;
    sweep_start -= (sweep_start - min) % FC_STEP_10HZ;
    frequency = sweep_start;
    step_peak = 0;
    step_ms = systime_get_ms();
    build_probe(frequency);
    state = FC_SWEEP;
    ui_timer_start(FC_TICK_MS);
}

static bool sweep_tick(uint32_t now)
{
    if (radio_is_transmitting() || hotspot_active()) {
        stop_scan(false);
        return true;
    }
    if ((now - step_ms) >= FC_SETTLE_MS) {
        uint8_t rssi = radio_signal_raw();

        if (rssi > step_peak) {
            step_peak = rssi;
        }
    }
    if ((now - step_ms) < FC_SWEEP_MS) {
        ui_timer_start(FC_TICK_MS);
        return false;
    }
    if ((noise_floor == 0) || (step_peak < noise_floor)) {
        noise_floor = step_peak;
    }
    add_candidate(frequency, step_peak);
    sweep_steps_done++;
    if (((cand_count > 0) && (sweep_steps_done >= FC_SWEEP_MAX_STEPS)) ||
        (sweep_steps_done >= FC_SWEEP_ALL_STEPS)) {
        finish_sweep(); // enough nearby peaks, or nothing anywhere: decide now
        return true;
    }
    sweep_index++;
    frequency = sweep_frequency(sweep_index);
    build_probe(frequency);
    step_peak = 0;
    step_ms = now;
    ui_timer_start(FC_TICK_MS);
    return true; // the display follows the sweep
}

static void start_refine(void)
{
    uint32_t min = fc_bands[band].min;

    if (cand_index >= cand_count) {
        stop_scan(true); // every peak failed the stability check: nothing usable in this band
        return;
    }
    frequency = (cand_freq[cand_index] > min + FC_REFINE_RANGE) ?
                    (cand_freq[cand_index] - FC_REFINE_RANGE) : min;
    refine_steps_done = 0;
    refine_best_rssi = 0;
    refine_best_freq = frequency;
    step_peak = 0;
    step_ms = systime_get_ms();
    build_probe(frequency);
    state = FC_REFINE;
    ui_timer_start(FC_TICK_MS);
}

static bool refine_tick(uint32_t now)
{
    if (radio_is_transmitting() || hotspot_active()) {
        stop_scan(false);
        return true;
    }
    if ((now - step_ms) >= FC_SETTLE_MS) {
        uint8_t rssi = radio_signal_raw();

        if (rssi > step_peak) {
            step_peak = rssi;
        }
    }
    if ((now - step_ms) < FC_REFINE_MS) {
        ui_timer_start(FC_TICK_MS);
        return false;
    }
    if (step_peak > refine_best_rssi) {
        refine_best_rssi = step_peak;
        refine_best_freq = frequency;
    }
    refine_steps_done++;
    if (refine_steps_done >= FC_REFINE_STEPS) {
        frequency = refine_best_freq;
        build_probe(frequency);
        confirm_ms = now;
        state = FC_CONFIRM;
        return true; // ui_tune() applies the exact frequency before the next tick
    }
    frequency += FC_STEP_10HZ;
    build_probe(frequency);
    step_peak = 0;
    step_ms = now;
    ui_timer_start(FC_TICK_MS);
    return true;
}

static bool confirm_tick(uint32_t now)
{
    uint32_t elapsed = now - confirm_ms;

    // The retune to the exact frequency needs a moment before the carrier and the RSSI mean anything
    bool settled = elapsed >= FC_SETTLE_MS;

    if (radio_is_transmitting() || hotspot_active() ||
        (settled && (!radio_has_carrier() || (radio_signal_raw() < peak_threshold())))) {
        cand_index++;
        start_refine(); // noise or a short burst: try the next strongest peak
        return true;
    }
    if (elapsed < (FC_SETTLE_MS + FC_CONFIRM_MS)) {
        ui_timer_start(FC_TICK_MS);
        return false;
    }
    start_tone_scan();
    return true;
}

// A handy finds the common sub-tones in a second or two; the full list in frequency order can take a minute. Try the
// usual CTCSS frequencies and DCS codes first, then everything else. "None" stays last: with no tone programmed the
// speaker opens on any carrier, so it must never win before a real tone had its chance.
static void tone_add_position(int pos, bool *seen)
{
    if ((pos <= 0) || (pos >= tones_count()) || seen[pos] ||
        (tone_order_len >= (int)(sizeof(tone_order) / sizeof(tone_order[0])))) {
        return;
    }
    seen[pos] = true;
    tone_order[tone_order_len++] = pos;
}

static void tone_order_init(void)
{
    static const uint16_t common[] = {
        1000, 1109, 1230, 1318, 1413, 1514, 1622, 1738, 1862, 2035, 1072, 1148, 1273, 1598, 1679, 1799, 1928,
        2107, 2503, 854, 974, (TONES_DCS | 0x023), (TONES_DCS | 0x025), (TONES_DCS | 0x043), (TONES_DCS | 0x114),
        (TONES_DCS | 0x131), (TONES_DCS | 0x205), (TONES_DCS | 0x243), (TONES_DCS | 0x331), (TONES_DCS | 0x432),
        (TONES_DCS | 0x606), (TONES_DCS | 0x754), (TONES_DCS | TONES_DCS_INVERTED | 0x023),
        (TONES_DCS | TONES_DCS_INVERTED | 0x025), (TONES_DCS | TONES_DCS_INVERTED | 0x043),
        (TONES_DCS | TONES_DCS_INVERTED | 0x114), (TONES_DCS | TONES_DCS_INVERTED | 0x131),
        (TONES_DCS | TONES_DCS_INVERTED | 0x205), (TONES_DCS | TONES_DCS_INVERTED | 0x243),
        (TONES_DCS | TONES_DCS_INVERTED | 0x331), (TONES_DCS | TONES_DCS_INVERTED | 0x432),
        (TONES_DCS | TONES_DCS_INVERTED | 0x606), (TONES_DCS | TONES_DCS_INVERTED | 0x754),
    };
    static bool seen[256];

    if (tone_order_len != 0) {
        return;
    }
    for (int i = 0; i < (int)(sizeof(common) / sizeof(common[0])); i++) {
        tone_add_position(tones_position(common[i]), seen);
    }
    for (int p = 1; p < tones_count(); p++) {
        tone_add_position(p, seen);
    }
}

static void set_tone(void)
{
    tone_current = tones_at(tone_order[tone_index]);
    probe.rx_tone = tone_current;
    probe.tx_tone = CODEPLUG_CSS_NONE;
    tone_ms = systime_get_ms();
    ui_timer_start(FC_TICK_MS); // the screen's timer is one-shot: every state must arm the next tick
}

static void start_tone_scan(void)
{
    tone_order_init();
    state = FC_TONE;
    tone_index = 0;
    tone_scan_ms = systime_get_ms();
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

static bool tone_tick(uint32_t now)
{
    uint32_t elapsed = now - tone_ms;

    if (radio_is_transmitting() || hotspot_active() ||
        ((elapsed >= FC_SETTLE_MS) && !radio_has_carrier())) {
        cand_index++;
        start_refine(); // the transmission ended before its tone was found: try the next peak
        return true;
    }
    // Polling only at the end of a tone can miss a short opening of the CTCSS/DCS gate; check on every tick once the
    // receiver has had time to switch and the previous tone's hold has expired.
    if ((elapsed >= FC_TONE_CHECK_MS) && radio_audio_heard()) {
        finish_found(tone_current);
        return true;
    }
    if ((now - tone_scan_ms) >= FC_TONE_MAX_MS) {
        finish_found(CODEPLUG_CSS_NONE); // no common tone matched: do not keep the user waiting forever
        return true;
    }
    if (elapsed >= FC_TONE_MS) {
        tone_index++;
        if (tone_index >= tone_order_len) {
            finish_found(CODEPLUG_CSS_NONE); // a carrier with no matching tone
            return true;
        }
        set_tone(); // ui_tune() programs it before the next timer event
        return true;
    }
    ui_timer_start(FC_TICK_MS);
    return false;
}

// Keep the found frequency in the VFO as well: on exit the radio then stays on it instead of dropping back to the
// old VHF channel. The VFO keeps its name, as in the channel --> VFO quick-menu action.
static void keep_vfo_frequency(void)
{
    codeplug_channel_t *vfo = vfo_screen_vfo(vfo_screen_current());

    memcpy((uint8_t *)vfo + CODEPLUG_NAME_LENGTH, (uint8_t *)&result + CODEPLUG_NAME_LENGTH,
           FC_STORED_SIZE - CODEPLUG_NAME_LENGTH);
    vfo_screen_save(vfo_screen_current());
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
        keep_vfo_frequency();
        saved = true;
        sound_play(SOUND_ACK);
    } else {
        sound_play(SOUND_ERROR);
    }
}

static void copy_to_vfo(void)
{
    keep_vfo_frequency();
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

        if (state == FC_SWEEP) {
            return sweep_tick(now);
        }
        if (state == FC_REFINE) {
            return refine_tick(now);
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
                    start_sweep();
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
                // As the originals: # flips VHF/UHF and searches the new band at once
                stop_scan(false);
                step_band(1, true);
                start_sweep();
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
    char position[16];
    char freq_text[24];
    char tone_text[24];
    char hint[48];
    char status[48];
    const char *label;
    uint8_t shown_rssi;
    int shown_dbm;

    bar.state = radio_is_receiving() ? STATUS_BAR_RECEIVING : STATUS_BAR_IDLE;
    bar.scanning = is_scanning_state();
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
        tones_format(tone_current, tone_text, sizeof(tone_text));
    } else {
        snprintf(tone_text, sizeof(tone_text), "--");
    }

    shown_rssi = (state == FC_SWEEP || state == FC_REFINE) ? step_peak : radio_signal_raw();
    shown_dbm = (int)shown_rssi - ((band == 0) ? 177 : 167);

    if (state == FC_SWEEP) {
        unsigned percent = (unsigned)((sweep_steps_done * 100) / FC_SWEEP_MAX_STEPS);

        if (percent > 100) {
            percent = 100;
        }
        snprintf(status, sizeof(status), "%s %u%%  %d dBm", text(TEXT_FREQ_COPY_SEARCH), percent, shown_dbm);
        label = status;
    } else if (state == FC_TONE) {
        snprintf(status, sizeof(status), "%s %d/%d  %d dBm", text(TEXT_TONE_SCAN), tone_index + 1, tone_order_len,
                 shown_dbm);
        label = status;
    } else if (is_scanning_state()) {
        if (shown_rssi != 0) {
            snprintf(status, sizeof(status), "%s  %d dBm", text(TEXT_FREQ_COPY_SEARCH), shown_dbm);
            label = status;
        } else {
            label = text(TEXT_FREQ_COPY_SEARCH);
        }
    } else if (state == FC_FOUND) {
        label = saved ? text(TEXT_FREQ_COPY_SAVED) : text(TEXT_FREQ_COPY_FOUND);
    } else {
        label = no_signal ? text(TEXT_FREQ_COPY_NOSIGNAL) : text(TEXT_NONE);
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
    row.value = label;
    list_view_draw_row(3, &row);

    if (state == FC_FOUND) {
        snprintf(hint, sizeof(hint), "* %s   # %s", text(TEXT_FREQ_COPY_TO_VFO), text(TEXT_FREQ_COPY_BAND));
        draw_text(WIDGET_MARGIN, LIST_VIEW_TOP + (4 * LIST_VIEW_ROW_HEIGHT) + 4, hint, &font_roboto17,
                  FONT_ALIGN_LEFT, THEME_COLOUR_TEXT_LABEL);
    }

    if (is_scanning_state()) {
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
