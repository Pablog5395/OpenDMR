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

// A QR code (ISO/IEC 18004) of a short text, for the screen to show and a phone to scan: byte mode, versions 1 - 6
// (21 x 21 to 41 x 41 modules), error correction M. qr.c
#ifndef DM32_QR_H
#define DM32_QR_H

#include <stdbool.h>
#include <stdint.h>

#define QR_MAX_MODULES 41 // version 6: 17 + 4 x 6

typedef struct {
    uint8_t size;                                   // modules per side; 0: the text didn't fit
    uint8_t module[QR_MAX_MODULES][QR_MAX_MODULES]; // [y][x]: 1 dark, 0 light (no quiet zone: the screen's)
} qr_code_t;

// The smallest version 1 - 6 that holds text in byte mode with error correction M (106 bytes), with the mask the
// standard's penalty scores best; false: it doesn't fit (qr.size is 0)
bool qr_encode(const char *text, qr_code_t *code);
// As qr_encode() with that mask (0 - 7): the host test's reference matrices
bool qr_encode_mask(const char *text, uint8_t mask, qr_code_t *code);

#endif
