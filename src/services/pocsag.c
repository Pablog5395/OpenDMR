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
 * OpenDMR, service: POCSAG (ITU-R M.584). The encoder builds a page (preamble, sync word, batches of codewords with
 * BCH(31,21)+parity); the decoder finds 512, 1200 and 2400 baud pages in the 8 kHz flat discriminator audio. The
 * approach follows DM32Mayhem's MIT POCSAG core (ideas) and WaveX DM-32's pager (content-based numeric/text choice,
 * syndrome table built lazily); written for this fork, no table of 1024 codewords.
 */

#include <string.h>
#include "pocsag.h"

#define POC_SYNC 0x7CD215D8u
#define POC_IDLE 0x7A89C197u
#define POC_GEN  0x769u
#define POC_PREAMBLE 576u
#define POC_RATES_INIT {512, 1200, 2400}
#define POC_MA_SH {2, 1, 0}   // the moving average: 4, 2, 1 samples
#define POC_DECAY {9, 8, 7}   // the peak follower: ~32 bits

/* ---- BCH(31,21) + even parity ---- */

uint32_t pocsag_rem31(uint32_t v)
{
    for (int i = 30; i >= 10; i--) {
        if (v & (1u << i)) {
            v ^= POC_GEN << (i - 10);
        }
    }
    return v & 0x3FFu;
}

static uint32_t parity32(uint32_t v)
{
    v ^= v >> 16;
    v ^= v >> 8;
    v ^= v >> 4;
    return (0x6996u >> (v & 15u)) & 1u;
}

bool pocsag_bch_ok(uint32_t word)
{
    return (pocsag_rem31(word >> 1) == 0) && (parity32(word) == 0);
}

static uint32_t codeword(uint32_t data21)
{
    uint32_t cw31 = (data21 << 10) | pocsag_rem31(data21 << 10);
    return (cw31 << 1) | parity32(cw31);
}

static int popcount32(uint32_t v)
{
    int n = 0;
    while (v) {
        v &= v - 1u;
        n++;
    }
    return n;
}

static int hamming32(uint32_t a, uint32_t b)
{
    return popcount32(a ^ b);
}

/* Correct up to two bit errors in a 32-bit codeword (data/BCH bits and the parity bit). The 31 single-bit syndromes
   are worked out once; a two-bit error is a pair whose syndromes xor to the word's. */
static uint16_t syn1[31];

static int bch_fix(uint32_t cw, uint32_t *out)
{
    uint32_t c = cw >> 1;
    uint32_t s = pocsag_rem31(c);
    uint32_t mask = 0;

    if (s) {
        if (!syn1[0]) {
            for (int i = 0; i < 31; i++) {
                syn1[i] = (uint16_t)pocsag_rem31(1u << i);
            }
        }
        for (int i = 0; i < 31 && !mask; i++) {
            if (syn1[i] == s) {
                mask = 1u << i;
            }
        }
        for (int i = 0; i < 31 && !mask; i++) {
            for (int j = i + 1; j < 31; j++) {
                if ((uint32_t)(syn1[i] ^ syn1[j]) == s) {
                    mask = (1u << i) | (1u << j);
                    break;
                }
            }
        }
        if (!mask) {
            return -1;
        }
    }
    c ^= mask;
    uint32_t par = parity32(c) & 1u;
    int errors = popcount32(mask) + (par != (cw & 1u));
    if (errors > 2) {
        return -1;
    }
    *out = (c << 1) | par;
    return errors;
}

/* ---- encoder ---- */

static bool put_bit(uint8_t *out, uint32_t *bit, uint32_t cap, bool v)
{
    if (*bit >= cap) {
        return false;
    }
    if (v) {
        out[*bit >> 3] |= (uint8_t)(1u << (7u - (*bit & 7u)));
    }
    (*bit)++;
    return true;
}

static bool put_word(uint8_t *out, uint32_t *bit, uint32_t cap, uint32_t w, uint8_t n)
{
    for (int i = n - 1; i >= 0; i--) {
        if (!put_bit(out, bit, cap, ((w >> i) & 1u) != 0)) {
            return false;
        }
    }
    return true;
}

static int numeric_code(char c)
{
    if ((c >= '0') && (c <= '9')) {
        return c - '0';
    }
    switch (c) {
        case '*': return 0xA;
        case 'U': case 'u': return 0xB;
        case ' ': return 0xC;
        case '-': return 0xD;
        case ')': return 0xE;
        case '(': return 0xF;
        default: return 0xC;
    }
}

bool pocsag_build(const pocsag_tx_cfg_t *cfg, uint8_t *out, uint16_t cap_bits, uint16_t *nbits)
{
    uint32_t words[48];
    uint8_t nw = 0;

    if ((cfg == NULL) || (out == NULL) || (nbits == NULL) || (cfg->text == NULL) || (cfg->capcode > 0x1FFFFFu) ||
        (cfg->repeat < 1) || (cfg->repeat > 4)) {
        return false;
    }
    if ((cfg->baud != 512u) && (cfg->baud != 1200u) && (cfg->baud != 2400u)) {
        return false;
    }
    memset(out, 0, (size_t)((cap_bits + 7u) / 8u));

    if (cfg->alpha) {
        uint32_t word = 0;
        int wn = 0;
        /* 7-bit characters, LSB first, then EOT (0x04), zero padded to a whole 20-bit word */
        for (const char *p = cfg->text; *p; p++) {
            uint8_t c = (uint8_t)*p & 0x7Fu;
            for (int k = 0; k < 7; k++) {
                word = (word << 1) | ((c >> k) & 1u);
                if (++wn == 20) {
                    if (nw >= (sizeof(words) / sizeof(words[0]))) {
                        return false;
                    }
                    words[nw++] = word;
                    word = 0;
                    wn = 0;
                }
            }
        }
        for (int k = 0; k < 7; k++) {
            word = (word << 1) | ((0x04u >> k) & 1u);
            if (++wn == 20) {
                if (nw >= (sizeof(words) / sizeof(words[0]))) {
                    return false;
                }
                words[nw++] = word;
                word = 0;
                wn = 0;
            }
        }
        if (wn) {
            if (nw >= (sizeof(words) / sizeof(words[0]))) {
                return false;
            }
            words[nw++] = word << (20 - wn);
        }
    } else {
        uint32_t word = 0;
        int wn = 0;
        for (const char *p = cfg->text; *p; p++) {
            int d = numeric_code(*p);
            for (int k = 0; k < 4; k++) {
                word = (word << 1) | ((uint32_t)(d >> k) & 1u);
                if (++wn == 20) {
                    if (nw >= (sizeof(words) / sizeof(words[0]))) {
                        return false;
                    }
                    words[nw++] = word;
                    word = 0;
                    wn = 0;
                }
            }
        }
        while (wn != 0) { /* trailing spaces (0xC) */
            for (int k = 0; (k < 4) && (wn != 0); k++) {
                word = (word << 1) | ((0xCu >> k) & 1u);
                if (++wn == 20) {
                    if (nw >= (sizeof(words) / sizeof(words[0]))) {
                        return false;
                    }
                    words[nw++] = word;
                    word = 0;
                    wn = 0;
                }
            }
        }
    }

    uint32_t frame = cfg->capcode & 7u;
    uint32_t address = cfg->capcode >> 3;
    uint32_t slots = (2u * frame) + 1u + nw;
    uint32_t batches = (slots + 15u) / 16u;
    uint64_t total = (uint64_t)cfg->repeat * (POC_PREAMBLE + ((uint64_t)batches * (32u + (16u * 32u))));
    if (total > cap_bits) {
        return false;
    }
    uint32_t bit = 0;
    for (uint8_t r = 0; r < cfg->repeat; r++) {
        for (uint32_t i = 0; i < POC_PREAMBLE; i++) {
            if (!put_bit(out, &bit, cap_bits, (i & 1u) == 0u)) {
                return false;
            }
        }
        uint32_t wi = 0;
        for (uint32_t b = 0; b < batches; b++) {
            if (!put_word(out, &bit, cap_bits, POC_SYNC, 32)) {
                return false;
            }
            for (uint32_t s = 0; s < 16u; s++) {
                uint32_t global = (b * 16u) + s;
                uint32_t cw;
                if ((b == 0) && (s == (2u * frame))) {
                    cw = codeword((address << 2) | (cfg->func & 3u));
                } else if ((wi < nw) && (global > (2u * frame))) {
                    cw = codeword((1u << 20) | (words[wi++] & 0xFFFFFu));
                } else {
                    cw = POC_IDLE;
                }
                if (!put_word(out, &bit, cap_bits, cw, 32)) {
                    return false;
                }
            }
        }
    }
    if (cfg->invert) {
        for (uint32_t i = 0; (i < bit) && (i < cap_bits); i++) {
            out[i >> 3] ^= (uint8_t)(1u << (7u - (i & 7u)));
        }
    }
    *nbits = (uint16_t)bit;
    return true;
}

/* ---- decoder ---- */

static const char POC_NUM[16] = "0123456789*U -)(";

static void emit(pocsag_rx_t *rx, pocsag_dec_t *d, int baud_idx)
{
    pocsag_msg_t m;

    if (!d->building) {
        return;
    }
    d->building = 0;
    m.capcode = d->ric;
    m.func = d->func;
    m.baud_idx = (uint8_t)baud_idx;
    m.tone_only = (d->np == 0);
    m.text[0] = 0;
    m.alpha = false;
    if (!m.tone_only) {
        char num[POCSAG_MAX_WORDS * 5 + 1];
        char al[POCSAG_MAX_WORDS * 3 + 1];
        int nn = 0, na = 0;
        bool alpha_end = false;
        uint32_t acc = 0;
        int nb = 0;
        for (int i = 0; i < d->np; i++) {
            for (int k = 4; k >= 0; k--) {
                uint32_t nib = (d->pay[i] >> (k * 4)) & 15u;
                uint32_t r = ((nib & 1u) << 3) | ((nib & 2u) << 1) | ((nib & 4u) >> 1) | ((nib & 8u) >> 3);
                if (nn < (int)sizeof(num) - 1) {
                    num[nn++] = POC_NUM[r & 15u];
                }
            }
            for (int b = 19; b >= 0; b--) {
                acc = ((acc << 1) | ((d->pay[i] >> b) & 1u)) & 0x7Fu;
                if (++nb < 7) {
                    continue;
                }
                uint32_t c = ((acc & 1u) << 6) | ((acc & 2u) << 4) | ((acc & 4u) << 2) | (acc & 8u) |
                             ((acc & 16u) >> 2) | ((acc & 32u) >> 4) | ((acc & 64u) >> 6);
                acc = 0;
                nb = 0;
                if (alpha_end) {
                    continue;
                }
                if ((c == 3u) || (c == 4u)) {
                    alpha_end = true; // ETX / EOT ends the text
                } else if (c == 0u) {
                    continue; // padding
                } else if ((c == 10u) || (c == 13u)) {
                    if (na < (int)sizeof(al) - 1) {
                        al[na++] = ' ';
                    }
                } else if ((c >= 32u) && (c <= 126u)) {
                    if (na < (int)sizeof(al) - 1) {
                        al[na++] = (char)c;
                    }
                } else {
                    if (na < (int)sizeof(al) - 1) {
                        al[na++] = '?';
                    }
                }
            }
        }
        num[nn] = 0;
        al[na] = 0;
        while ((nn > 0) && (num[nn - 1] == ' ')) {
            num[--nn] = 0;
        }
        while ((na > 0) && (al[na - 1] == ' ')) {
            al[--na] = 0;
        }
        const char *n0 = num;
        while (*n0 == ' ') {
            n0++;
        }
        int ln = (int)strlen(n0);
        int la = (int)strlen(al);
        int odd = 0, bad = 0;
        for (const char *s = n0; *s; s++) {
            if (!(((*s >= '0') && (*s <= '9')) || (*s == ' ') || (*s == '-'))) {
                odd++;
            }
        }
        for (const char *s = al; *s; s++) {
            if (*s == '?') {
                bad++;
            }
        }
        int numeric;
        if (la == 0) {
            numeric = 1;
        } else if ((odd * la) != (bad * (ln ? ln : 1))) {
            numeric = (odd * la) < (bad * (ln ? ln : 1));
        } else {
            numeric = (d->func == 0) && (ln <= 16);
        }
        if (numeric) {
            m.alpha = false;
            int n = (ln > POCSAG_TEXT_MAX) ? POCSAG_TEXT_MAX : ln;
            memcpy(m.text, n0, (size_t)n);
            m.text[n] = 0;
        } else {
            m.alpha = true;
            int n = (la > POCSAG_TEXT_MAX) ? POCSAG_TEXT_MAX : la;
            memcpy(m.text, al, (size_t)n);
            m.text[n] = 0;
        }
        if (m.text[0] == 0) {
            m.tone_only = true;
        }
    }
    if (rx->cb != NULL) {
        rx->cb(&m, rx->ctx);
    }
}

static void lose(pocsag_rx_t *rx, pocsag_dec_t *d, int baud_idx)
{
    emit(rx, d, baud_idx);
    d->synced = 0;
    d->idx = 0;
    d->bits = 0;
}

static void word_in(pocsag_rx_t *rx, pocsag_dec_t *d, uint32_t raw, int idx, int baud_idx)
{
    uint32_t w;

    if (bch_fix(raw, &w) < 0) {
        rx->bad++;
        d->bad++;
        if (++d->bad_batch >= 6) { // noise, not a page
            lose(rx, d, baud_idx);
        }
        return;
    }
    rx->words++;
    if (w == POC_IDLE) {
        emit(rx, d, baud_idx);
        return;
    }
    if ((w & 0x80000000u) == 0) { // an address: the frame gives the low 3 bits
        emit(rx, d, baud_idx);
        d->building = 1;
        d->ric = (((w >> 13) & 0x3FFFFu) << 3) | (uint32_t)(idx >> 1);
        d->func = (uint8_t)((w >> 11) & 3u);
        d->np = 0;
        d->bad = 0;
        d->truncated = 0;
    } else if (d->building) {
        if (d->np < POCSAG_MAX_WORDS) {
            d->pay[d->np++] = (w >> 11) & 0xFFFFFu;
        } else {
            d->truncated = 1;
        }
    }
}

static void dec_bit(pocsag_rx_t *rx, pocsag_dec_t *d, int b, int baud_idx)
{
    d->sr = (d->sr << 1) | (uint32_t)(b & 1);
    if (!d->synced) {
        if (hamming32(d->sr, POC_SYNC) <= 2) {
            d->synced = 1;
            d->inv = 0;
            rx->syncs++;
            d->bits = 0;
            d->idx = 0;
            d->bad_batch = 0;
            d->building = 0;
        } else if (hamming32(d->sr, ~POC_SYNC) <= 2) {
            d->synced = 1;
            d->inv = 1;
            rx->syncs++;
            d->bits = 0;
            d->idx = 0;
            d->bad_batch = 0;
            d->building = 0;
        }
        return;
    }
    if (++d->bits < 32u) {
        return;
    }
    d->bits = 0;
    uint32_t cw = d->inv ? ~d->sr : d->sr;
    if (d->idx == 16u) { // the next batch's sync word, or the end of the page
        if (hamming32(cw, POC_SYNC) <= 2) {
            d->inv = 0;
            d->idx = 0;
            d->bad_batch = 0;
        } else if (hamming32(cw, ~POC_SYNC) <= 2) {
            d->inv = 1;
            d->idx = 0;
            d->bad_batch = 0;
        } else {
            lose(rx, d, baud_idx);
        }
        return;
    }
    word_in(rx, d, cw, d->idx, baud_idx);
    d->idx++;
}

static void dec_sample(pocsag_rx_t *rx, pocsag_dec_t *d, int32_t x, int baud_idx)
{
    d->ma_sum += x - d->ring[d->ri];
    d->ring[d->ri] = x;
    if (++d->ri >= (uint8_t)(1u << d->ma_sh)) {
        d->ri = 0;
    }
    int32_t v = d->ma_sum >> d->ma_sh;
    int32_t a = (v < 0) ? -v : v;
    if (a > d->peak) {
        d->peak = a;
    } else {
        d->peak -= d->peak >> d->decay;
    }
    int32_t thr = (d->peak * 45) / 128; // about 0.35 of the peak
    int ns = d->state ? (v > -thr) : (v > thr);
    if (ns != d->state) { // an edge belongs to a bit boundary
        d->state = (uint8_t)ns;
        uint32_t p = d->ph;
        uint32_t k = d->synced ? 16u : 5u;
        d->ph = (p < 0x80000000u) ? (p - (p / k)) : (p + ((0u - p) / k));
    }
    d->integ += v;
    uint32_t p = d->ph + d->step;
    int wrap = (p < d->ph);
    d->ph = p;
    if (wrap) {
        dec_bit(rx, d, d->integ > 0, baud_idx);
        d->integ = 0;
    }
}

void pocsag_rx_init(pocsag_rx_t *rx, pocsag_msg_cb cb, void *ctx)
{
    static const uint16_t rates[POCSAG_BAUDS] = POC_RATES_INIT;
    static const uint8_t ma_sh[POCSAG_BAUDS] = POC_MA_SH;
    static const uint8_t decay[POCSAG_BAUDS] = POC_DECAY;

    memset(rx, 0, sizeof(*rx));
    rx->cb = cb;
    rx->ctx = ctx;
    for (int i = 0; i < POCSAG_BAUDS; i++) {
        pocsag_dec_t *d = &rx->d[i];
        d->baud = rates[i];
        d->step = (uint32_t)(((uint64_t)rates[i] << 32) / 8000u);
        d->ma_sh = ma_sh[i];
        d->decay = decay[i];
    }
}

void pocsag_rx_feed(pocsag_rx_t *rx, const int16_t *samples, size_t n)
{
    rx->samples += (uint32_t)n;
    for (size_t k = 0; k < n; k++) {
        int32_t x = samples[k];
        rx->hp_y += ((x - rx->hp_x) * 256) - (rx->hp_y >> 11);
        rx->hp_x = x;
        int32_t v = rx->hp_y >> 8;
        if (v > 32767) {
            v = 32767;
        } else if (v < -32768) {
            v = -32768;
        }
        for (int i = 0; i < POCSAG_BAUDS; i++) {
            dec_sample(rx, &rx->d[i], v, i);
        }
    }
}

bool pocsag_rx_busy(const pocsag_rx_t *rx)
{
    for (int i = 0; i < POCSAG_BAUDS; i++) {
        if (rx->d[i].synced) {
            return true;
        }
    }
    return false;
}
