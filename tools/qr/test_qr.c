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

/*
 * Host test of src/services/qr.c (tests/firmware/test_qr.py): every mask of every reference matrix of
 * tools/qr/ref_vectors.h (python-qrcode, the same text, version, error correction M and mask), the mask the standard's
 * penalty picks, and the version a text of a length asks for.
 */

#include <stdio.h>
#include <string.h>

#include "qr.c"
#include "ref_vectors.h"

static int checks;
static int failures;

typedef struct {
    const char *name;
    const char *text;
    int size;                // modules a side
    int best_mask;           // what the standard's penalty picks
    const char *const *ref;  // 8 masks, size rows each
} case_t;

static const case_t CASES[] = {
    {"v1", "01234567", 21, 6, ref_v1[0]},
    {"v2", "1234567890123456", 25, 3, ref_v2[0]},
    {"v3", "geo:-34.60370,-58.38160?z=16", 29, 2, ref_v3[0]},
    {"v3 aprs.fi", "https://aprs.fi/#!call=a%2FLU1ABC-9", 29, 3, ref_v3b[0]},
    {"v4", "https://maps.apple.com/?q=-34.60370,-58.38160", 33, 2, ref_v4[0]},
    {"v5", "LU1ABC-9 -34.60370,-58.38160 GF05tj Comentario de prueba para la quinta 1234567890", 37, 7,
     ref_v5[0]},
    {"v6", "LU1ABC-9 -34.60370,-58.38160 GF05tj Comentario de prueba para la version seis del QR 1234567890", 41,
     3, ref_v6[0]},
};

static const char *const *reference_rows(const case_t *item, int mask)
{
    return item->ref + (mask * item->size);
}

static void check_matrix(const char *name, const qr_code_t *code, int size, const char *const *rows)
{
    checks++;
    if (code->size != size) {
        printf("FAIL %s: %u modules, wanted %d\n", name, (unsigned)code->size, size);
        failures++;
        return;
    }
    for (int y = 0; y < size; y++) {
        for (int x = 0; x < size; x++) {
            int wanted = rows[y][x] == '1';

            if (code->module[y][x] != wanted) {
                char row[QR_MAX_MODULES + 1];

                for (int i = 0; i < size; i++) {
                    row[i] = code->module[y][i] ? '1' : '0';
                }
                row[size] = 0;
                printf("FAIL %s: module (%d, %d) is %u, wanted %d\n", name, x, y, (unsigned)code->module[y][x],
                       wanted);
                printf("  got      %s\n  expected %s\n", row, rows[y]);
                failures++;
                return;
            }
        }
    }
}

static void check_masks(const case_t *item)
{
    for (int mask = 0; mask < 8; mask++) {
        char name[48];
        qr_code_t code;

        snprintf(name, sizeof(name), "%s mask %d", item->name, mask);
        memset(&code, 0xA5, sizeof(code));
        if (!qr_encode_mask(item->text, (uint8_t)mask, &code)) {
            printf("FAIL %s: did not encode\n", name);
            checks++;
            failures++;
            continue;
        }
        check_matrix(name, &code, item->size, reference_rows(item, mask));
    }
}

static void check_best(const case_t *item)
{
    char name[48];
    qr_code_t code;

    snprintf(name, sizeof(name), "%s best mask", item->name);
    checks++;
    memset(&code, 0xA5, sizeof(code));
    if (!qr_encode(item->text, &code)) {
        printf("FAIL %s: did not encode\n", name);
        failures++;
        return;
    }
    check_matrix(name, &code, item->size, reference_rows(item, item->best_mask));
}

// The version (1 - 6) a text of length bytes asks for
static int wanted_version(int length)
{
    for (int version = 1; version <= 6; version++) {
        if (length <= (VERSIONS[version - 1].data - 2)) {
            return version;
        }
    }
    return 0;
}

static void check_versions(void)
{
    char text[128];
    qr_code_t code;

    for (int length = 0; length <= 106; length++) {
        int wanted = wanted_version(length);
        int got;

        memset(text, 'A', sizeof(text));
        text[length] = 0;
        checks++;
        if (!qr_encode(text, &code)) {
            printf("FAIL %d bytes: did not encode\n", length);
            failures++;
            continue;
        }
        got = (code.size - 17) / 4;
        if (got != wanted) {
            printf("FAIL %d bytes: version %d, wanted %d\n", length, got, wanted);
            failures++;
        }
    }
}

static void check_edges(void)
{
    char text[108];
    qr_code_t code;

    checks++;
    if (!qr_encode("", &code) || (code.size != 21)) {
        printf("FAIL empty text: size %u\n", (unsigned)code.size);
        failures++;
    }
    checks++;
    if (qr_encode_mask("01234567", 8, &code)) {
        printf("FAIL mask 8: accepted\n");
        failures++;
    }
    checks++;
    if (qr_encode(NULL, &code)) {
        printf("FAIL null text: accepted\n");
        failures++;
    }
    // 107 bytes: one more than version 6, error correction M holds
    memset(text, 'A', sizeof(text) - 1);
    text[sizeof(text) - 1] = 0;
    checks++;
    if (qr_encode(text, &code)) {
        printf("FAIL 107 bytes: encoded as version %d\n", (code.size - 17) / 4);
        failures++;
    }
}

int main(void)
{
    for (size_t i = 0; i < (sizeof(CASES) / sizeof(CASES[0])); i++) {
        check_masks(&CASES[i]);
        check_best(&CASES[i]);
    }
    check_versions();
    check_edges();
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
