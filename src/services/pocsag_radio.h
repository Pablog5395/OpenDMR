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

// The POCSAG receiver: on a channel marked CODEPLUG_POCSAG (pocsag_screen.c, FM 25 kHz, receive only) the FD6818's
// flat FM discriminator audio goes through the baseband into the modem's 8 kHz recording, and pocsag.c decodes the
// pages in it. The decoder's state is in the overlay RAM (OVERLAY_POCSAG, ckcpu.ld .pocsag_rx). The pages heard are
// kept in RAM here for the screen.
#ifndef DM32_POCSAG_RADIO_H
#define DM32_POCSAG_RADIO_H

#include <stdbool.h>
#include <stdint.h>

#include "pocsag.h"

#define POCSAG_PAGES 8

typedef struct {
    uint32_t seq; // the newest has the highest
    uint32_t time; // UTC seconds (0: no clock)
    uint32_t capcode;
    uint8_t func;
    uint8_t baud_idx;
    bool alpha;
    bool tone_only;
    int8_t dbm;
    char text[POCSAG_TEXT_MAX + 1];
} pocsag_record_t;

typedef struct {
    uint32_t halves, missed, busy_us_max, busy_us_sum; // afrx
    uint32_t syncs, words, bad;                       // the decoder's counters since the receiver started
} pocsag_radio_stats_t;

extern volatile pocsag_radio_stats_t pocsag_radio_stats;

bool pocsag_radio_start(void); // the radio task (radio_rx.c); false: the recording is another's
void pocsag_radio_stop(void);
bool pocsag_radio_running(void);
bool pocsag_radio_receiving(void); // a decoder is synced to a transmission now

int pocsag_radio_count(void);
bool pocsag_radio_get(int index, pocsag_record_t *out); // 0: the newest
void pocsag_radio_clear(void);
uint32_t pocsag_radio_changes(void); // counts the pages stored and the clearings

#endif
