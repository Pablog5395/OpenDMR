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
 * OpenDMR, service: POCSAG transmit (pocsag_tx.h). The HR_C7000 physical layer sends 4800 dibits/s from its 4FSK
 * sender; each POCSAG bit is repeated for 4800/baud symbols (a fractional accumulator keeps 512 and 2400 exact) as
 * the outer symbols: dibit 1 (+3) for a 0, dibit 3 (-3) for a 1. The deviation is the modem's calibrated 4FSK level
 * (MODEM_MOD_SCALE_ONE: +-1.8/1.94 kHz) scaled by the page's level (100 = 2.5x, ~+-4.5 kHz). No codec or prompt FIFO.
 */

#include "FreeRTOS.h"
#include "task.h"
#include "modem.h"
#include "p25_phy.h"
#include "pocsag_tx.h"

#define POCSAG_SYMBOLS_PER_SEC 4800u
#define POCSAG_TX_DRAIN_MS     60u

typedef struct {
    const uint8_t *bits;
    uint16_t nbits;
    uint16_t baud;
    uint32_t phase;
    uint32_t idx;
} gen_t;

static bool gen_more(const gen_t *g)
{
    return g->idx < g->nbits;
}

// Next dibits (up to max), stopping after the last bit's last symbol
static int gen_fill(gen_t *g, uint8_t *out, int max)
{
    int n = 0;

    while ((n < max) && (g->idx < g->nbits)) {
        bool b = ((g->bits[g->idx >> 3] >> (7u - (g->idx & 7u))) & 1u) != 0;
        out[n++] = b ? 3u : 1u; // 11 = -3, 01 = +3 (P25 dibit levels: 1 is +3, 3 is -3)
        g->phase += g->baud;
        if (g->phase >= POCSAG_SYMBOLS_PER_SEC) {
            g->phase -= POCSAG_SYMBOLS_PER_SEC;
            g->idx++;
        }
    }
    return n;
}

bool pocsag_tx_send(const uint8_t *bits, uint16_t nbits, uint16_t baud, uint8_t level)
{
    uint8_t tmp[128];
    gen_t g = {.bits = bits, .nbits = nbits, .baud = baud, .phase = 0, .idx = 0};

    if ((bits == NULL) || (nbits == 0) || ((baud != 512u) && (baud != 1200u) && (baud != 2400u))) {
        return false;
    }
    if (level > 100u) {
        level = 100u;
    }
    // 1024 = the modem's calibrated 4FSK outer symbols (+-1944 Hz); scale 1.0x at level 0 to 2.5x at 100
    uint32_t scale = (MODEM_MOD_SCALE_ONE * (100u + ((uint32_t)level * 150u / 100u))) / 100u;
    p25_phy_tx_reset();
    modem_set_mod_scale(scale);

    // Fill the FIFO ahead of keying: the first blocks must be there before the send timer starts
    while (gen_more(&g) && (p25_phy_tx_room() >= 144u)) {
        uint32_t room = p25_phy_tx_room();
        int max = (room > sizeof(tmp)) ? (int)sizeof(tmp) : (int)room;
        int n = gen_fill(&g, tmp, max);
        if (n <= 0) {
            break;
        }
        p25_phy_tx_put(tmp, n);
    }
    if (p25_phy_tx_begin(false) != 0) {
        modem_set_mod_scale(MODEM_MOD_SCALE_ONE);
        return false;
    }
    while (gen_more(&g)) {
        uint32_t room = p25_phy_tx_room();
        if (room < 144u) {
            if (p25_phy_tx_underrun >= 10u) {
                break;
            }
            vTaskDelay(pdMS_TO_TICKS(1));
            continue;
        }
        int max = (room > sizeof(tmp)) ? (int)sizeof(tmp) : (int)room;
        int n = gen_fill(&g, tmp, max);
        if (n > 0) {
            p25_phy_tx_put(tmp, n);
        }
    }
    p25_phy_tx_pad();
    TickType_t t0 = xTaskGetTickCount();
    while (!p25_phy_tx_sent() && (p25_phy_tx_underrun < 10u) && ((xTaskGetTickCount() - t0) < pdMS_TO_TICKS(2000))) {
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    vTaskDelay(pdMS_TO_TICKS(POCSAG_TX_DRAIN_MS));
    bool ok = (p25_phy_tx_underrun < 10u);
    p25_phy_tx_end();
    modem_set_mod_scale(MODEM_MOD_SCALE_ONE);
    return ok;
}
