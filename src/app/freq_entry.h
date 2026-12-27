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

<<<<<<<< HEAD:src/app/freq_entry.h
#ifndef DM32_FREQ_ENTRY_H
#define DM32_FREQ_ENTRY_H
========
// The SSTV sender (#662): an image of the flash (sstv_store.h: the one to send, or a received one) on the FM
// channel, as plain FM (no start / end tones) with the channel's CTCSS / DCS, the audio from the baseband's TX
// RAM (radio_fm_baseband()): sstv_txgen.c's samples by an 8 kHz interrupt, the frames' records read ahead from the
// flash by a task of its own. Its state in the overlay RAM (OVERLAY_SSTV_TX): the APRS receiver waits meanwhile.
#ifndef SSTV_TX_H
#define SSTV_TX_H
>>>>>>>> origin/develop:src/services/sstv_tx.h

#include <stdbool.h>
#include <stdint.h>
#include "ui.h"
#include "text.h"

<<<<<<<< HEAD:src/app/freq_entry.h
// A frequency typed on the keypad (#717: the scan's limits), as the VFO takes one: MHz, the digits not typed zeros.
// The left key (or the last digit) gives it to set(): taken, the screen closes; refused (set() beeps), the last digit
// is taken back. LEFT deletes a digit, the back key clears them, then closes; the left key with nothing typed closes.
========
#include "sstv_modes.h"

typedef enum {
    SSTV_TX_IDLE,
    SSTV_TX_KEYING,  // the transmitter coming on
    SSTV_TX_SENDING,
} sstv_tx_state;

typedef enum {
    SSTV_TX_DONE,       // the whole image sent
    SSTV_TX_CANCELLED,  // sstv_tx_cancel(), or the transmission ended by another (the PTT)
    SSTV_TX_NO_IMAGE,   // none at the address
    SSTV_TX_REFUSED,    // the channel can't (not FM, receive only, the band ...), or the radio didn't transmit
} sstv_tx_result;

>>>>>>>> origin/develop:src/services/sstv_tx.h
typedef struct {
    text_id_t title;
    uint32_t (*now)(void);         // the frequency now (10 Hz), shown under the digits
    bool (*set)(uint32_t frequency); // 10 Hz; true: taken
} freq_entry_t;

<<<<<<<< HEAD:src/app/freq_entry.h
extern const ui_screen_t freq_entry_screen; // arg: a const freq_entry_t, kept while shown
========
// The FM path's TX RAM units for the tone's deviation (calibrated with a receiver; over the cable: dm32dbg mw)
extern volatile int16_t sstv_tx_amp_wide;
extern volatile int16_t sstv_tx_amp_narrow;

void sstv_tx_init(void);
bool sstv_tx_send(uint32_t base); // the image at that address (sstv_store.h); false: sending already (else the result comes in the status)
void sstv_tx_cancel(void);
bool sstv_tx_running(void);  // keying or sending: the overlay RAM the sender's
void sstv_tx_status(sstv_tx_status_t *s);
>>>>>>>> origin/develop:src/services/sstv_tx.h

#endif
