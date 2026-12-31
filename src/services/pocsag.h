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

// POCSAG (ITU-R M.584): the page as bits to transmit, and the decoder of the 8 kHz flat FM discriminator audio.
// The framing is the public standard: a 576-bit preamble, the sync word 0x7CD215D8, then batches of a sync word and
// sixteen 32-bit codewords (BCH(31,21) and even parity). No hardware here; built on the PC too.
#ifndef DM32_POCSAG_H
#define DM32_POCSAG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define POCSAG_TEXT_MAX 80
#define POCSAG_BAUDS    3
#define POCSAG_MAX_WORDS 32
#define POCSAG_MAX_BITS  (4u * (576u + 3u * 544u)) // 80 characters, alpha, 4 repeats
#define POCSAG_MAX_BYTES ((POCSAG_MAX_BITS + 7u) / 8u)

typedef struct {
    uint32_t capcode; // 21 bits: address << 3 | frame
    uint8_t func;     // 0 numeric, 1..3 alpha / tone depending on the pager
    uint8_t repeat;   // 1 .. 4
    uint8_t level;    // 0 .. 100 (the transmitter's deviation scaling)
    bool alpha;       // 7-bit text (true) or 4-bit numeric (false)
    uint16_t baud;    // 512, 1200 or 2400
    bool invert;      // flip the data polarity
    const char *text;
} pocsag_tx_cfg_t;

typedef struct {
    uint32_t capcode;
    uint8_t func;
    uint8_t baud_idx; // 0: 512, 1: 1200, 2: 2400
    bool alpha;
    bool tone_only;
    char text[POCSAG_TEXT_MAX + 1];
} pocsag_msg_t;

typedef void (*pocsag_msg_cb)(const pocsag_msg_t *msg, void *ctx);

// One speed's decoder state. All three run together (auto baud) from the same 8 kHz samples.
typedef struct {
    uint32_t step;  // the bit clock: a turn (2^32) per bit
    uint32_t ph;
    int32_t integ;  // the samples summed over the bit being read
    uint32_t sr;    // the last 32 bits (sync search, codeword)
    uint32_t ric;
    uint32_t pay[POCSAG_MAX_WORDS];
    int32_t ring[4];
    int32_t ma_sum;
    int32_t peak;
    uint16_t baud;
    uint8_t ma_sh;
    uint8_t decay;
    uint8_t ri;
    uint8_t state;
    uint8_t synced;
    uint8_t inv;
    uint8_t building;
    uint8_t bits;
    uint8_t idx;
    uint8_t np;
    uint8_t bad;
    uint8_t bad_batch;
    uint8_t func;
    uint8_t truncated;
} pocsag_dec_t;

typedef struct {
    pocsag_dec_t d[POCSAG_BAUDS];
    pocsag_msg_cb cb;
    void *ctx;
    int32_t hp_x, hp_y; // the discriminator's DC blocker
    uint32_t samples;
    uint32_t syncs;
    uint32_t words;
    uint32_t bad;
} pocsag_rx_t;

// Pack the page for transmission, most significant bit first into out (cap_bits): the preamble, the sync word and
// the batches, repeated cfg->repeat times. False when it doesn't fit, the capcode is out of range or a baud is not one
// of the three.
bool pocsag_build(const pocsag_tx_cfg_t *cfg, uint8_t *out, uint16_t cap_bits, uint16_t *nbits);

void pocsag_rx_init(pocsag_rx_t *rx, pocsag_msg_cb cb, void *ctx);
void pocsag_rx_feed(pocsag_rx_t *rx, const int16_t *samples, size_t n);
bool pocsag_rx_busy(const pocsag_rx_t *rx); // a decoder is synced (a transmission is in progress)

// BCH(31,21) helpers (the host tests and the decoder); rem31() returns the 10-bit remainder of a 31-bit codeword
uint32_t pocsag_rem31(uint32_t v);
bool pocsag_bch_ok(uint32_t word); // 32-bit codeword including its even parity bit

#endif
