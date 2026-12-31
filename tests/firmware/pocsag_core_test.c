// POCSAG core: the encoder's pages decoded from synthetic 8 kHz discriminator audio, at 512, 1200 and 2400 baud,
// normal and inverted, with DC offset, BCH correction and content-based numeric/text selection.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pocsag.h"

static pocsag_rx_t rx;
static pocsag_msg_t last;
static int got;

static void on_msg(const pocsag_msg_t *m, void *ctx)
{
    (void)ctx;
    last = *m;
    got++;
}

static size_t synth(const uint8_t *bits, uint16_t nbits, uint16_t baud, int16_t *s, size_t cap, int16_t dc)
{
    size_t pos = 0;
    uint32_t acc = 0;
    for (uint32_t i = 0; i < nbits; i++) {
        acc += 8000u;
        uint32_t samples = acc / baud;
        acc %= baud;
        int16_t v = (int16_t)(dc + (((bits[i >> 3] >> (7u - (i & 7u))) & 1u) ? 9000 : -9000));
        while (samples-- && (pos < cap)) {
            s[pos++] = v;
        }
    }
    return pos;
}

static int decode(const uint8_t *bits, uint16_t nbits, uint16_t baud, int16_t dc, bool *ok, int flip_two)
{
    static int16_t audio[8000 * 20];
    size_t n = 0;
    // some DC / silence first so the DC blocker settles, then the signal
    for (int i = 0; i < 1200; i++) {
        audio[n++] = dc;
    }
    uint8_t copy[POCSAG_MAX_BYTES];
    memcpy(copy, bits, (size_t)((nbits + 7u) / 8u));
    if (flip_two) {
        for (uint32_t k = 0; k < 2; k++) {
            uint32_t at = 576u + 32u + 32u + 5u + k * 9u;
            copy[at >> 3] ^= (uint8_t)(1u << (7u - (at & 7u)));
        }
    }
    n += synth(copy, nbits, baud, audio + n, (sizeof(audio) / sizeof(audio[0])) - n, dc);
    got = 0;
    memset(&last, 0, sizeof(last));
    pocsag_rx_init(&rx, on_msg, NULL);
    for (size_t i = 0; i < n; i += 80) {
        size_t k = ((n - i) < 80) ? (n - i) : 80;
        pocsag_rx_feed(&rx, audio + i, k);
    }
    *ok = (got == 1);
    return n;
}

static int roundtrip(uint32_t capcode, uint8_t func, bool alpha, const char *text, uint16_t baud, bool invert,
                     int16_t dc, int flip_two)
{
    uint8_t bits[POCSAG_MAX_BYTES];
    uint16_t nbits = 0;
    pocsag_tx_cfg_t cfg = {.capcode = capcode, .func = func, .repeat = 1, .level = 80, .alpha = alpha,
                           .baud = baud, .invert = invert, .text = text};
    if (!pocsag_build(&cfg, bits, (uint16_t)sizeof(bits) * 8u, &nbits)) {
        printf("FAIL build cap %u baud %u text '%s'\n", (unsigned)capcode, (unsigned)baud, text);
        return 1;
    }
    bool ok;
    decode(bits, nbits, baud, dc, &ok, flip_two);
    if (!ok) {
        printf("FAIL no message cap %u baud %u invert %d text '%s' got %d\n", (unsigned)capcode, (unsigned)baud,
               (int)invert, text, got);
        return 1;
    }
    if ((last.capcode != capcode) || (last.func != func) || (last.alpha != alpha) || (last.tone_only) ||
        (strcmp(last.text, text) != 0)) {
        printf("FAIL got cap %u func %u alpha %d baud_idx %u text '%s' wanted cap %u func %u alpha %d text '%s'\n",
               (unsigned)last.capcode, (unsigned)last.func, (int)last.alpha, (unsigned)last.baud_idx, last.text,
               (unsigned)capcode, (unsigned)func, (int)alpha, text);
        return 1;
    }
    if (!invert && (last.baud_idx != (baud == 512 ? 0 : (baud == 1200 ? 1 : 2)))) {
        printf("FAIL baud_idx %u wanted %u\n", (unsigned)last.baud_idx, (unsigned)baud);
        return 1;
    }
    return 0;
}

static uint32_t enc_word(uint32_t data21)
{
    uint32_t cw31 = (data21 << 10) | pocsag_rem31(data21 << 10);
    uint32_t par = 0;
    for (uint32_t v = cw31; v; v >>= 1) {
        par ^= v & 1u;
    }
    return (cw31 << 1) | par;
}

static int test_tone_only(void)
{
    static uint8_t bits[256];
    uint16_t nb = 0;
    for (int i = 0; i < 576; i++) {
        bits[nb >> 3] |= (uint8_t)(((i & 1) == 0) << (7 - (nb & 7)));
        nb++;
    }
    uint32_t words[17];
    words[0] = 0x7CD215D8u;
    for (int i = 0; i < 16; i++) {
        words[i + 1] = 0x7A89C197u;
    }
    words[1] = enc_word(((0x12345u) << 2) | 3u); // frame 0, first slot
    for (int w = 0; w < 17; w++) {
        for (int b = 31; b >= 0; b--) {
            if ((words[w] >> b) & 1u) {
                bits[nb >> 3] |= (uint8_t)(1u << (7 - (nb & 7)));
            }
            nb++;
        }
    }
    bool ok;
    decode(bits, nb, 1200, 0, &ok, 0);
    if (!ok || !last.tone_only || (last.capcode != (0x12345u << 3)) || (last.func != 3)) {
        printf("FAIL tone-only ok=%d tone=%d cap=%u func=%u alpha=%d\n", (int)ok, (int)last.tone_only,
               (unsigned)last.capcode, (unsigned)last.func, (int)last.alpha);
        return 1;
    }
    return 0;
}

int main(void)
{
    int bad = 0;
    if (!pocsag_bch_ok(0x7CD215D8u) || !pocsag_bch_ok(0x7A89C197u) || pocsag_bch_ok(0x7CD215D9u)) {
        printf("FAIL BCH sync/idle\n");
        bad++;
    }
    bad += roundtrip(123456u, 3, true, "HELLO DAPNET 123", 1200, false, 0, 0);
    bad += roundtrip(123456u, 3, true, "HELLO 512", 512, false, 800, 0);
    bad += roundtrip(123456u, 3, true, "HELLO 2400", 2400, false, -700, 0);
    bad += roundtrip(0x12340u, 3, true, "INVERTED", 1200, true, 300, 0);
    bad += roundtrip(0x12340u, 3, true, "BCH FIX", 1200, false, 600, 1);
    bad += roundtrip(123456u, 0, false, "12345", 1200, false, 0, 0);
    bad += roundtrip(2000000u, 1, false, "0123456789*U -)(", 512, false, 0, 0);
    // function bits are not reliable for the alphabet: content decides
    bad += roundtrip(777u, 0, true, "ALPHA WITH FUNC 0", 1200, false, 0, 0);
    bad += roundtrip(778u, 3, false, "1234567890", 2400, false, 0, 0);
    char longtext[POCSAG_TEXT_MAX + 1];
    memset(longtext, 'A', POCSAG_TEXT_MAX);
    longtext[POCSAG_TEXT_MAX] = 0;
    bad += roundtrip(424242u, 3, true, longtext, 2400, false, 0, 0);
    bad += test_tone_only();
    // repeat and limits
    uint8_t bits[POCSAG_MAX_BYTES];
    uint16_t nbits = 0;
    pocsag_tx_cfg_t cfg = {.capcode = 123456u, .func = 3, .repeat = 4, .level = 80, .alpha = true, .baud = 1200,
                           .invert = false, .text = longtext};
    if (!pocsag_build(&cfg, bits, (uint16_t)sizeof(bits) * 8u, &nbits) || (nbits > POCSAG_MAX_BITS)) {
        printf("FAIL 4 repeats build nbits %u\n", (unsigned)nbits);
        bad++;
    }
    cfg.repeat = 5;
    if (pocsag_build(&cfg, bits, (uint16_t)sizeof(bits) * 8u, &nbits)) {
        printf("FAIL repeat 5 accepted\n");
        bad++;
    }
    cfg.repeat = 1;
    cfg.capcode = 0x200000u;
    if (pocsag_build(&cfg, bits, (uint16_t)sizeof(bits) * 8u, &nbits)) {
        printf("FAIL bad capcode accepted\n");
        bad++;
    }
    printf("pocsag core test: sizeof(rx)=%zu, bytes=%zu, %s\n", sizeof(pocsag_rx_t), sizeof(pocsag_dec_t),
           bad ? "FAILED" : "all passed");
    return bad ? 1 : 0;
}
