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
 * OpenDMR, service: the POCSAG receiver (pocsag_radio.h). Its running is the afrx task's (afrx.c) with the flat FM
 * discriminator audio at 8 kHz (AFREC_8K, AFREC_BW_FLAT): the same path the APRS and ACARS receivers use. The pages
 * are kept in the RAM ring below (not the overlay: the screen still shows them after the receiver is stopped).
 */

#include <stdio.h>
#include <string.h>
#include "FreeRTOS.h"
#include "task.h"
#include "afrx.h"
#include "p25_phy.h"
#include "radio.h"
#include "systime.h"
#include "datetime.h"
#include "sound.h"
#include "pocsag_radio.h"
#include "vocoder.h"

#define POCSAG_BSS __attribute__((section(".pocsag_bss"))) // the overlay RAM (ckcpu.ld .pocsag_rx), not zeroed
#define REC_RING   1024

volatile pocsag_radio_stats_t pocsag_radio_stats;

static pocsag_rx_t rx POCSAG_BSS;
static int16_t rec_ring[REC_RING] POCSAG_BSS;

static pocsag_record_t pages[POCSAG_PAGES];
static volatile int page_count;
static volatile uint32_t changes;
static volatile uint32_t seq;
static uint32_t last_ms;
static uint32_t last_cap;
static char last_text[POCSAG_TEXT_MAX + 1];
static bool have_last;

static void heard(const pocsag_msg_t *m, void *ctx)
{
    (void)ctx;
    uint32_t now = systime_get_ms();

    // the transmitter's repeats (the same page within 2.5 s) are one
    if (have_last && (m->capcode == last_cap) && !strcmp(m->text, last_text) && ((now - last_ms) < 2500u)) {
        return;
    }
    last_ms = now;
    last_cap = m->capcode;
    snprintf(last_text, sizeof(last_text), "%s", m->text);
    have_last = true;

    pocsag_record_t rec;
    memset(&rec, 0, sizeof(rec));
    rec.time = datetime_now();
    rec.capcode = m->capcode;
    rec.func = m->func;
    rec.baud_idx = m->baud_idx;
    rec.alpha = m->alpha;
    rec.tone_only = m->tone_only;
    rec.dbm = (int8_t)radio_signal_dbm();
    snprintf(rec.text, sizeof(rec.text), "%s", m->text);

    taskENTER_CRITICAL();
    if (page_count > 0) {
        memmove(&pages[1], &pages[0], sizeof(pages[0]) * (size_t)(page_count < POCSAG_PAGES ? page_count : POCSAG_PAGES - 1));
    }
    rec.seq = ++seq;
    pages[0] = rec;
    if (page_count < POCSAG_PAGES) {
        page_count++;
    }
    changes++;
    taskEXIT_CRITICAL();
    sound_play(SOUND_SMS);
}

static void rx_init(void)
{
    memset((void *)&pocsag_radio_stats, 0, sizeof(pocsag_radio_stats));
    pocsag_rx_init(&rx, heard, NULL);
}

static void samples(int16_t *x, int n)
{
    pocsag_rx_feed(&rx, x, (size_t)n);
    pocsag_radio_stats.syncs = rx.syncs;
    pocsag_radio_stats.words = rx.words;
    pocsag_radio_stats.bad = rx.bad;
}

static const afrx_ops_t ops = {
    .bw = AFREC_BW_FLAT,
    .rate = AFREC_8K,
    .ring = rec_ring,
    .ring_n = REC_RING,
    .overlay = OVERLAY_POCSAG,
    .rx_init = rx_init,
    .samples = samples,
    .stats = {
        .halves = &pocsag_radio_stats.halves,
        .missed = &pocsag_radio_stats.missed,
        .busy_us_max = &pocsag_radio_stats.busy_us_max,
        .busy_us_sum = &pocsag_radio_stats.busy_us_sum,
    },
};

bool pocsag_radio_start(void)
{
    return afrx_start(&ops);
}

void pocsag_radio_stop(void)
{
    if (afrx_running(&ops)) {
        afrx_stop();
    }
}

bool pocsag_radio_running(void)
{
    return afrx_running(&ops);
}

bool pocsag_radio_receiving(void)
{
    return pocsag_radio_running() && pocsag_rx_busy(&rx);
}

int pocsag_radio_count(void)
{
    return page_count;
}

bool pocsag_radio_get(int index, pocsag_record_t *out)
{
    bool ok = false;

    taskENTER_CRITICAL();
    if ((index >= 0) && (index < page_count)) {
        *out = pages[index];
        ok = true;
    }
    taskEXIT_CRITICAL();
    return ok;
}

void pocsag_radio_clear(void)
{
    taskENTER_CRITICAL();
    page_count = 0;
    changes++;
    taskEXIT_CRITICAL();
}

uint32_t pocsag_radio_changes(void)
{
    return changes;
}
