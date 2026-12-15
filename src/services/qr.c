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

// A QR code of a short text (qr.h): byte mode, versions 1 - 6, error correction M (ISO/IEC 18004). Reed-Solomon over
// GF(256), the standard's function patterns, and the 8 data masks scored as its penalty says. No floating point and
// no allocation: the module matrix is the caller's, the rest is static, so one encoding at a time (the UI task).

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "qr.h"

#define QR_VERSIONS   6
#define QR_MAX_DATA   108 // version 6, error correction M
#define QR_MAX_TOTAL  172
#define QR_MAX_ECC    26 // version 3, error correction M
#define QR_MAX_BLOCKS 4  // version 6, error correction M

// The codewords of a version: all of them, the data ones, the error correction ones of each block, and the blocks
typedef struct {
    uint8_t total;
    uint8_t data;
    uint8_t ecc;
    uint8_t blocks;
} qr_version_t;

static const qr_version_t VERSIONS[QR_VERSIONS] = {
    {26, 16, 10, 1},   // version 1
    {44, 28, 16, 1},   // 2
    {70, 44, 26, 1},   // 3
    {100, 64, 18, 2},  // 4
    {134, 86, 24, 2},  // 5
    {172, 108, 16, 4}, // 6
};

// GF(256) with the QR code's primitive polynomial x^8 + x^4 + x^3 + x^2 + 1 (0x11D)
static const uint8_t GF_EXP[512] = {
    0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1D, 0x3A, 0x74, 0xE8, 0xCD, 0x87, 0x13, 0x26,
    0x4C, 0x98, 0x2D, 0x5A, 0xB4, 0x75, 0xEA, 0xC9, 0x8F, 0x03, 0x06, 0x0C, 0x18, 0x30, 0x60, 0xC0,
    0x9D, 0x27, 0x4E, 0x9C, 0x25, 0x4A, 0x94, 0x35, 0x6A, 0xD4, 0xB5, 0x77, 0xEE, 0xC1, 0x9F, 0x23,
    0x46, 0x8C, 0x05, 0x0A, 0x14, 0x28, 0x50, 0xA0, 0x5D, 0xBA, 0x69, 0xD2, 0xB9, 0x6F, 0xDE, 0xA1,
    0x5F, 0xBE, 0x61, 0xC2, 0x99, 0x2F, 0x5E, 0xBC, 0x65, 0xCA, 0x89, 0x0F, 0x1E, 0x3C, 0x78, 0xF0,
    0xFD, 0xE7, 0xD3, 0xBB, 0x6B, 0xD6, 0xB1, 0x7F, 0xFE, 0xE1, 0xDF, 0xA3, 0x5B, 0xB6, 0x71, 0xE2,
    0xD9, 0xAF, 0x43, 0x86, 0x11, 0x22, 0x44, 0x88, 0x0D, 0x1A, 0x34, 0x68, 0xD0, 0xBD, 0x67, 0xCE,
    0x81, 0x1F, 0x3E, 0x7C, 0xF8, 0xED, 0xC7, 0x93, 0x3B, 0x76, 0xEC, 0xC5, 0x97, 0x33, 0x66, 0xCC,
    0x85, 0x17, 0x2E, 0x5C, 0xB8, 0x6D, 0xDA, 0xA9, 0x4F, 0x9E, 0x21, 0x42, 0x84, 0x15, 0x2A, 0x54,
    0xA8, 0x4D, 0x9A, 0x29, 0x52, 0xA4, 0x55, 0xAA, 0x49, 0x92, 0x39, 0x72, 0xE4, 0xD5, 0xB7, 0x73,
    0xE6, 0xD1, 0xBF, 0x63, 0xC6, 0x91, 0x3F, 0x7E, 0xFC, 0xE5, 0xD7, 0xB3, 0x7B, 0xF6, 0xF1, 0xFF,
    0xE3, 0xDB, 0xAB, 0x4B, 0x96, 0x31, 0x62, 0xC4, 0x95, 0x37, 0x6E, 0xDC, 0xA5, 0x57, 0xAE, 0x41,
    0x82, 0x19, 0x32, 0x64, 0xC8, 0x8D, 0x07, 0x0E, 0x1C, 0x38, 0x70, 0xE0, 0xDD, 0xA7, 0x53, 0xA6,
    0x51, 0xA2, 0x59, 0xB2, 0x79, 0xF2, 0xF9, 0xEF, 0xC3, 0x9B, 0x2B, 0x56, 0xAC, 0x45, 0x8A, 0x09,
    0x12, 0x24, 0x48, 0x90, 0x3D, 0x7A, 0xF4, 0xF5, 0xF7, 0xF3, 0xFB, 0xEB, 0xCB, 0x8B, 0x0B, 0x16,
    0x2C, 0x58, 0xB0, 0x7D, 0xFA, 0xE9, 0xCF, 0x83, 0x1B, 0x36, 0x6C, 0xD8, 0xAD, 0x47, 0x8E, 0x01,
    0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1D, 0x3A, 0x74, 0xE8, 0xCD, 0x87, 0x13, 0x26, 0x4C,
    0x98, 0x2D, 0x5A, 0xB4, 0x75, 0xEA, 0xC9, 0x8F, 0x03, 0x06, 0x0C, 0x18, 0x30, 0x60, 0xC0, 0x9D,
    0x27, 0x4E, 0x9C, 0x25, 0x4A, 0x94, 0x35, 0x6A, 0xD4, 0xB5, 0x77, 0xEE, 0xC1, 0x9F, 0x23, 0x46,
    0x8C, 0x05, 0x0A, 0x14, 0x28, 0x50, 0xA0, 0x5D, 0xBA, 0x69, 0xD2, 0xB9, 0x6F, 0xDE, 0xA1, 0x5F,
    0xBE, 0x61, 0xC2, 0x99, 0x2F, 0x5E, 0xBC, 0x65, 0xCA, 0x89, 0x0F, 0x1E, 0x3C, 0x78, 0xF0, 0xFD,
    0xE7, 0xD3, 0xBB, 0x6B, 0xD6, 0xB1, 0x7F, 0xFE, 0xE1, 0xDF, 0xA3, 0x5B, 0xB6, 0x71, 0xE2, 0xD9,
    0xAF, 0x43, 0x86, 0x11, 0x22, 0x44, 0x88, 0x0D, 0x1A, 0x34, 0x68, 0xD0, 0xBD, 0x67, 0xCE, 0x81,
    0x1F, 0x3E, 0x7C, 0xF8, 0xED, 0xC7, 0x93, 0x3B, 0x76, 0xEC, 0xC5, 0x97, 0x33, 0x66, 0xCC, 0x85,
    0x17, 0x2E, 0x5C, 0xB8, 0x6D, 0xDA, 0xA9, 0x4F, 0x9E, 0x21, 0x42, 0x84, 0x15, 0x2A, 0x54, 0xA8,
    0x4D, 0x9A, 0x29, 0x52, 0xA4, 0x55, 0xAA, 0x49, 0x92, 0x39, 0x72, 0xE4, 0xD5, 0xB7, 0x73, 0xE6,
    0xD1, 0xBF, 0x63, 0xC6, 0x91, 0x3F, 0x7E, 0xFC, 0xE5, 0xD7, 0xB3, 0x7B, 0xF6, 0xF1, 0xFF, 0xE3,
    0xDB, 0xAB, 0x4B, 0x96, 0x31, 0x62, 0xC4, 0x95, 0x37, 0x6E, 0xDC, 0xA5, 0x57, 0xAE, 0x41, 0x82,
    0x19, 0x32, 0x64, 0xC8, 0x8D, 0x07, 0x0E, 0x1C, 0x38, 0x70, 0xE0, 0xDD, 0xA7, 0x53, 0xA6, 0x51,
    0xA2, 0x59, 0xB2, 0x79, 0xF2, 0xF9, 0xEF, 0xC3, 0x9B, 0x2B, 0x56, 0xAC, 0x45, 0x8A, 0x09, 0x12,
    0x24, 0x48, 0x90, 0x3D, 0x7A, 0xF4, 0xF5, 0xF7, 0xF3, 0xFB, 0xEB, 0xCB, 0x8B, 0x0B, 0x16, 0x2C,
    0x58, 0xB0, 0x7D, 0xFA, 0xE9, 0xCF, 0x83, 0x1B, 0x36, 0x6C, 0xD8, 0xAD, 0x47, 0x8E, 0x01, 0x02,
};

static const uint8_t GF_LOG[256] = {
    0x00, 0x00, 0x01, 0x19, 0x02, 0x32, 0x1A, 0xC6, 0x03, 0xDF, 0x33, 0xEE, 0x1B, 0x68, 0xC7, 0x4B,
    0x04, 0x64, 0xE0, 0x0E, 0x34, 0x8D, 0xEF, 0x81, 0x1C, 0xC1, 0x69, 0xF8, 0xC8, 0x08, 0x4C, 0x71,
    0x05, 0x8A, 0x65, 0x2F, 0xE1, 0x24, 0x0F, 0x21, 0x35, 0x93, 0x8E, 0xDA, 0xF0, 0x12, 0x82, 0x45,
    0x1D, 0xB5, 0xC2, 0x7D, 0x6A, 0x27, 0xF9, 0xB9, 0xC9, 0x9A, 0x09, 0x78, 0x4D, 0xE4, 0x72, 0xA6,
    0x06, 0xBF, 0x8B, 0x62, 0x66, 0xDD, 0x30, 0xFD, 0xE2, 0x98, 0x25, 0xB3, 0x10, 0x91, 0x22, 0x88,
    0x36, 0xD0, 0x94, 0xCE, 0x8F, 0x96, 0xDB, 0xBD, 0xF1, 0xD2, 0x13, 0x5C, 0x83, 0x38, 0x46, 0x40,
    0x1E, 0x42, 0xB6, 0xA3, 0xC3, 0x48, 0x7E, 0x6E, 0x6B, 0x3A, 0x28, 0x54, 0xFA, 0x85, 0xBA, 0x3D,
    0xCA, 0x5E, 0x9B, 0x9F, 0x0A, 0x15, 0x79, 0x2B, 0x4E, 0xD4, 0xE5, 0xAC, 0x73, 0xF3, 0xA7, 0x57,
    0x07, 0x70, 0xC0, 0xF7, 0x8C, 0x80, 0x63, 0x0D, 0x67, 0x4A, 0xDE, 0xED, 0x31, 0xC5, 0xFE, 0x18,
    0xE3, 0xA5, 0x99, 0x77, 0x26, 0xB8, 0xB4, 0x7C, 0x11, 0x44, 0x92, 0xD9, 0x23, 0x20, 0x89, 0x2E,
    0x37, 0x3F, 0xD1, 0x5B, 0x95, 0xBC, 0xCF, 0xCD, 0x90, 0x87, 0x97, 0xB2, 0xDC, 0xFC, 0xBE, 0x61,
    0xF2, 0x56, 0xD3, 0xAB, 0x14, 0x2A, 0x5D, 0x9E, 0x84, 0x3C, 0x39, 0x53, 0x47, 0x6D, 0x41, 0xA2,
    0x1F, 0x2D, 0x43, 0xD8, 0xB7, 0x7B, 0xA4, 0x76, 0xC4, 0x17, 0x49, 0xEC, 0x7F, 0x0C, 0x6F, 0xF6,
    0x6C, 0xA1, 0x3B, 0x52, 0x29, 0x9D, 0x55, 0xAA, 0xFB, 0x60, 0x86, 0xB1, 0xBB, 0xCC, 0x3E, 0x5A,
    0xCB, 0x59, 0x5F, 0xB0, 0x9C, 0xA9, 0xA0, 0x51, 0x0B, 0xF5, 0x16, 0xEB, 0x7A, 0x75, 0x2C, 0xD7,
    0x4F, 0xAE, 0xD5, 0xE9, 0xE6, 0xE7, 0xAD, 0xE8, 0x74, 0xD6, 0xF4, 0xEA, 0xA8, 0x50, 0x58, 0xAF,
};

// Which modules are the standard's function patterns (not masked, not data): fill_matrix() sets it
static bool function[QR_MAX_MODULES][QR_MAX_MODULES];

static uint8_t gf_mul(uint8_t a, uint8_t b)
{
    if (!a || !b) {
        return 0;
    }
    return GF_EXP[(uint16_t)GF_LOG[a] + GF_LOG[b]];
}

// The Reed-Solomon divisor of degree (its coefficients without the leading 1), as qr_encode()'s division needs it
static void rs_divisor(uint8_t degree, uint8_t *divisor)
{
    uint8_t root = 1;

    memset(divisor, 0, degree);
    divisor[degree - 1] = 1;
    for (uint8_t i = 0; i < degree; i++) {
        for (uint8_t j = 0; j < degree; j++) {
            divisor[j] = gf_mul(divisor[j], root);
            if ((j + 1) < degree) {
                divisor[j] ^= divisor[j + 1];
            }
        }
        root = gf_mul(root, 0x02);
    }
}

// The remainder of data (length bytes) divided by the divisor: the error correction codewords of a block
static void rs_remainder(const uint8_t *data, uint8_t length, const uint8_t *divisor, uint8_t degree, uint8_t *out)
{
    memset(out, 0, degree);
    for (uint8_t i = 0; i < length; i++) {
        uint8_t factor = data[i] ^ out[0];

        memmove(out, &out[1], degree - 1);
        out[degree - 1] = 0;
        for (uint8_t j = 0; j < degree; j++) {
            out[j] ^= gf_mul(divisor[j], factor);
        }
    }
}

static void put_bits(uint8_t *bytes, uint16_t *bit, uint32_t value, uint8_t count)
{
    for (uint8_t i = count; i > 0; i--) {
        if (value & (1UL << (i - 1))) {
            bytes[*bit >> 3] |= (uint8_t)(0x80u >> (*bit & 7));
        }
        (*bit)++;
    }
}

static void set_function(qr_code_t *code, int32_t x, int32_t y, bool dark)
{
    code->module[y][x] = dark ? 1 : 0;
    function[y][x] = true;
}

// A finder pattern (its centre at x, y) and its separator: the modules of distance 0 - 4 from the centre
static void draw_finder(qr_code_t *code, int32_t x, int32_t y)
{
    for (int32_t dy = -4; dy <= 4; dy++) {
        for (int32_t dx = -4; dx <= 4; dx++) {
            int32_t xx = x + dx;
            int32_t yy = y + dy;
            int32_t adx = (dx < 0) ? -dx : dx;
            int32_t ady = (dy < 0) ? -dy : dy;
            int32_t distance = (adx > ady) ? adx : ady;

            if ((xx >= 0) && (yy >= 0) && (xx < code->size) && (yy < code->size)) {
                set_function(code, xx, yy, (distance != 2) && (distance != 4));
            }
        }
    }
}

// An alignment pattern, its centre at x, y: 5 x 5, dark, light, dark
static void draw_alignment(qr_code_t *code, int32_t x, int32_t y)
{
    for (int32_t dy = -2; dy <= 2; dy++) {
        for (int32_t dx = -2; dx <= 2; dx++) {
            int32_t adx = (dx < 0) ? -dx : dx;
            int32_t ady = (dy < 0) ? -dy : dy;

            set_function(code, x + dx, y + dy, ((adx > ady) ? adx : ady) != 1);
        }
    }
}

// The 15 bits of the format: error correction M (00), the mask, its BCH(15, 5) code, XOR 0x5412 as the standard says
static uint16_t format_bits(uint8_t mask)
{
    uint32_t data = mask; // the level's two bits are 00
    uint32_t rem = data;

    for (uint8_t i = 0; i < 10; i++) {
        rem = (rem << 1) ^ (((rem >> 9) & 1) ? 0x537u : 0u);
    }
    return (uint16_t)(((data << 10) | (rem & 0x3FFu)) ^ 0x5412u);
}

// The format, in its two copies (around the top-left finder, and the top-right and bottom-left ones)
static void draw_format(qr_code_t *code, uint8_t mask)
{
    uint16_t bits = format_bits(mask);
    int32_t size = code->size;

    for (int32_t i = 0; i <= 5; i++) {
        set_function(code, 8, i, ((bits >> i) & 1) != 0);
    }
    set_function(code, 8, 7, ((bits >> 6) & 1) != 0);
    set_function(code, 8, 8, ((bits >> 7) & 1) != 0);
    set_function(code, 7, 8, ((bits >> 8) & 1) != 0);
    for (int32_t i = 9; i < 15; i++) {
        set_function(code, 14 - i, 8, ((bits >> i) & 1) != 0);
    }
    for (int32_t i = 0; i < 8; i++) {
        set_function(code, size - 1 - i, 8, ((bits >> i) & 1) != 0);
    }
    for (int32_t i = 8; i < 15; i++) {
        set_function(code, 8, size - 15 + i, ((bits >> i) & 1) != 0);
    }
}

// The function patterns of the version, with a first format (mask 0: draw_format() replaces it with the mask chosen)
static void draw_function_patterns(qr_code_t *code)
{
    int32_t size = code->size;

    memset(code->module, 0, sizeof(code->module));
    memset(function, 0, sizeof(function));
    for (int32_t i = 0; i < size; i++) { // the timing patterns
        set_function(code, 6, i, (i & 1) == 0);
        set_function(code, i, 6, (i & 1) == 0);
    }
    draw_finder(code, 3, 3);
    draw_finder(code, size - 4, 3);
    draw_finder(code, 3, size - 4);
    if (code->size > 21) { // versions 2 - 6: the one alignment pattern they have, bottom right
        draw_alignment(code, size - 7, size - 7);
    }
    set_function(code, 8, size - 8, true); // the dark module
    draw_format(code, 0);
}

static bool mask_inverts(uint8_t mask, int32_t x, int32_t y)
{
    switch (mask) {
    case 0:
        return ((x + y) & 1) == 0;
    case 1:
        return (y & 1) == 0;
    case 2:
        return (x % 3) == 0;
    case 3:
        return ((x + y) % 3) == 0;
    case 4:
        return (((x / 3) + (y / 2)) & 1) == 0;
    case 5:
        return (((x * y) % 2) + ((x * y) % 3)) == 0;
    case 6:
        return (((x * y) % 2) + ((x * y) % 3)) % 2 == 0;
    default:
        return ((((x + y) % 2) + ((x * y) % 3)) % 2) == 0;
    }
}

// The mask over the data modules (the function patterns are left alone), applied or taken off again
static void apply_mask(qr_code_t *code, uint8_t mask)
{
    for (int32_t y = 0; y < code->size; y++) {
        for (int32_t x = 0; x < code->size; x++) {
            if (!function[y][x] && mask_inverts(mask, x, y)) {
                code->module[y][x] ^= 1;
            }
        }
    }
}

// The runs of five or more modules of a colour of a line: penalty N1
static int32_t run_penalty(const uint8_t *line, int32_t size)
{
    int32_t score = 0;
    int32_t run = 0;
    int32_t previous = -1;

    for (int32_t i = 0; i < size; i++) {
        if (line[i] == previous) {
            run++;
        } else {
            if (run >= 5) {
                score += run - 2;
            }
            run = 1;
            previous = line[i];
        }
    }
    if (run >= 5) {
        score += run - 2;
    }
    return score;
}

// The finder-like 1:1:3:1:1 pattern with its four light modules (or the edge) on a side: penalty N3
static int32_t finder_like_penalty(const uint8_t *line, int32_t size)
{
    static const uint8_t PATTERN[7] = {1, 0, 1, 1, 1, 0, 1};
    int32_t score = 0;
    int32_t at = 0;

    while (at <= (size - 7)) {
        bool match = true;

        for (int32_t i = 0; i < 7; i++) {
            if (line[at + i] != PATTERN[i]) {
                match = false;
                break;
            }
        }
        if (!match) {
            at++;
            continue;
        }
        int32_t next = at + 7;
        bool before = true;
        bool after = true;

        for (int32_t i = (at > 4) ? (at - 4) : 0; i < at; i++) {
            if (line[i]) {
                before = false;
                break;
            }
        }
        for (int32_t i = next; (i < (next + 4)) && (i < size); i++) {
            if (line[i]) {
                after = false;
                break;
            }
        }
        if ((at == 0) || (at == (size - 7)) || before || after) {
            score += 40;
        } else {
            next = at + 4;
        }
        at = next;
    }
    return score;
}

// N4: the dark modules' share of the symbol, in steps of 5% away from half
static int32_t balance_penalty(int32_t dark, int32_t size)
{
    int32_t total = size * size;
    int32_t difference = (dark * 100) - (50 * total);

    if (difference < 0) {
        difference = -difference;
    }
    return 10 * (difference / (5 * total));
}

// The standard's four penalties (N1 3, N2 3, N3 40, N4 10) of the matrix with its format already drawn
static int32_t penalty(const qr_code_t *code)
{
    uint8_t column[QR_MAX_MODULES];
    int32_t size = code->size;
    int32_t dark = 0;
    int32_t score = 0;

    for (int32_t y = 0; y < size; y++) {
        score += run_penalty(code->module[y], size);
        score += finder_like_penalty(code->module[y], size);
        for (int32_t x = 0; x < size; x++) {
            if ((x > 0) && (y > 0) && (code->module[y][x] == code->module[y][x - 1]) &&
                (code->module[y][x] == code->module[y - 1][x]) &&
                (code->module[y][x] == code->module[y - 1][x - 1])) {
                score += 3; // N2: a 2 x 2 block of one colour
            }
            dark += code->module[y][x];
        }
    }
    for (int32_t x = 0; x < size; x++) {
        for (int32_t y = 0; y < size; y++) {
            column[y] = code->module[y][x];
        }
        score += run_penalty(column, size);
        score += finder_like_penalty(column, size);
    }
    // N4: the dark modules' share, in steps of 5% away from half
    score += balance_penalty(dark, size);
    return score;
}

static bool encode(const char *text, int32_t mask, qr_code_t *code)
{
    static uint8_t data[QR_MAX_DATA];
    static uint8_t codewords[QR_MAX_TOTAL];
    static uint8_t ecc[QR_MAX_BLOCKS][QR_MAX_ECC];
    uint8_t divisor[QR_MAX_ECC];
    uint8_t length = 0;
    uint8_t offset[QR_MAX_BLOCKS];
    uint8_t block_length[QR_MAX_BLOCKS];
    uint16_t bit = 0;
    uint16_t total_bits;
    int32_t version;

    code->size = 0;
    if (!text) {
        return false;
    }
    while (text[length]) { // byte mode: 8 bits each, 106 at most
        if (length == 255) {
            return false;
        }
        length++;
    }
    for (version = 0; version < QR_VERSIONS; version++) {
        if (length <= (VERSIONS[version].data - 2)) {
            break;
        }
    }
    if (version == QR_VERSIONS) {
        return false;
    }
    const qr_version_t *parameters = &VERSIONS[version];
    uint8_t size = (uint8_t)(17 + (4 * (version + 1)));
    uint8_t short_length = parameters->data / parameters->blocks;
    uint8_t long_blocks = parameters->data % parameters->blocks;
    uint8_t position = 0;

    for (uint8_t block = 0; block < parameters->blocks; block++) {
        block_length[block] = short_length + ((block >= (parameters->blocks - long_blocks)) ? 1 : 0);
        offset[block] = position;
        position += block_length[block];
    }

    // The data codewords: mode, length, the bytes, the terminator, the padding
    memset(data, 0, sizeof(data));
    put_bits(data, &bit, 0x04, 4); // byte mode
    put_bits(data, &bit, length, 8);
    for (uint8_t i = 0; i < length; i++) {
        put_bits(data, &bit, (uint8_t)text[i], 8);
    }
    for (uint8_t i = 0; (i < 4) && (bit < (parameters->data * 8)); i++) {
        put_bits(data, &bit, 0, 1);
    }
    while (bit & 7) {
        put_bits(data, &bit, 0, 1);
    }
    for (uint8_t i = (uint8_t)(bit >> 3), pad = 0; i < parameters->data; i++, pad ^= 1) {
        data[i] = pad ? 0x11 : 0xEC;
    }

    // The error correction of each block, then the blocks interleaved as the standard says
    rs_divisor(parameters->ecc, divisor);
    for (uint8_t block = 0; block < parameters->blocks; block++) {
        rs_remainder(&data[offset[block]], block_length[block], divisor, parameters->ecc, ecc[block]);
    }
    position = 0;
    for (uint8_t i = 0; i <= short_length; i++) {
        for (uint8_t block = 0; block < parameters->blocks; block++) {
            if (i < block_length[block]) {
                codewords[position++] = data[offset[block] + i];
            }
        }
    }
    for (uint8_t i = 0; i < parameters->ecc; i++) {
        for (uint8_t block = 0; block < parameters->blocks; block++) {
            codewords[position++] = ecc[block][i];
        }
    }

    // The function patterns, then the data in the two-column zigzag from the bottom right
    code->size = size;
    draw_function_patterns(code);
    total_bits = (uint16_t)(parameters->total * 8);
    uint16_t index = 0;
    for (int32_t right = size - 1; right >= 1; right -= 2) {
        if (right == 6) {
            right = 5;
        }
        for (int32_t vertical = 0; vertical < size; vertical++) {
            for (int32_t pair = 0; pair < 2; pair++) {
                int32_t x = right - pair;
                bool upward = ((right + 1) & 2) == 0;
                int32_t y = upward ? (size - 1 - vertical) : vertical;

                if (!function[y][x] && (index < total_bits)) {
                    code->module[y][x] = (uint8_t)((codewords[index >> 3] >> (7 - (index & 7))) & 1);
                    index++;
                }
            }
        }
    }

    // The mask: the one asked for, or the best of the eight by the penalty
    if (mask < 0) {
        int32_t best = 0;
        int32_t best_score = -1;

        for (uint8_t candidate = 0; candidate < 8; candidate++) {
            apply_mask(code, candidate);
            draw_format(code, candidate);
            int32_t score = penalty(code);
            apply_mask(code, candidate);
            if ((best_score < 0) || (score < best_score)) {
                best_score = score;
                best = candidate;
            }
        }
        mask = best;
    }
    apply_mask(code, (uint8_t)mask);
    draw_format(code, (uint8_t)mask);
    return true;
}

bool qr_encode(const char *text, qr_code_t *code)
{
    return encode(text, -1, code);
}

bool qr_encode_mask(const char *text, uint8_t mask, qr_code_t *code)
{
    if (mask >= 8) {
        code->size = 0;
        return false;
    }
    return encode(text, mask, code);
}
