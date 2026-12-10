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
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDER AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * OpenDMR, the cable command line's debug commands (cli.h, docs/cli.md): memory, a function called, the chips'
 * registers, the data flash. Addresses come from the ELF of the firmware on the radio (tools/debug/dm32dbg.py): one of
 * another build reads or writes the wrong place, or calls into the middle of a function.
 */

#include <string.h>
#include "codeplug.h"
#include "flash.h"
#include "hal.h"
#include "rda5807.h"
#include "tones.h"
#include "trx_spi.h"
#include "systime.h"
#include "cli.h"

#define BOOTLOADER_ENTRY 0x03001000 // jumped to: the radio restarts as at power on

static uint32_t read_value(uint32_t address, uint32_t width)
{
    switch (width) {
        case 1: return *(volatile uint8_t *)address;
        case 2: return *(volatile uint16_t *)address;
        default: return *(volatile uint32_t *)address;
    }
}

static void write_value(uint32_t address, uint32_t width, uint32_t value)
{
    switch (width) {
        case 1: *(volatile uint8_t *)address = (uint8_t)value; break;
        case 2: *(volatile uint16_t *)address = (uint16_t)value; break;
        default: *(volatile uint32_t *)address = value; break;
    }
}

static bool width_ok(cli_out_t *out, const char *word, uint32_t *width)
{
    if (!cli_unsigned(out, word, 1, 4, width)) {
        return false;
    }
    if (*width == 3) {
        cli_error(out, "%s", word);
        return false;
    }
    return true;
}

// mem read ADDR LEN: the bytes as they are (the reply's only binary one)
static void run_mem_read(cli_args_t *args, cli_out_t *out)
{
    uint32_t address;
    uint32_t length;

    if (args->count != 2) {
        cli_error(out, "args");
        return;
    }
    if (cli_unsigned(out, args->word[0], 0, 0xFFFFFFFFu, &address) &&
        cli_unsigned(out, args->word[1], 1, cli_room(out), &length)) {
        cli_raw(out, (const uint8_t *)address, length);
    }
}

// mem write ADDR HEX: bytes ("0102ff") into memory
static void run_mem_write(cli_args_t *args, cli_out_t *out)
{
    uint8_t *data;
    uint32_t address;
    uint32_t n;

    if (args->count != 2) {
        cli_error(out, "args");
        return;
    }
    if (cli_unsigned(out, args->word[0], 0, 0xFFFFFFFFu, &address) &&
        cli_hex(out, args->word[1], &data, &n)) {
        memcpy((uint8_t *)address, data, n);
        cli_ok(out);
    }
}

// mem get ADDR WIDTH: one value read with an 8, 16 or 32 bit access -> value=
static void run_mem_get(cli_args_t *args, cli_out_t *out)
{
    uint32_t address;
    uint32_t width;

    if (args->count != 2) {
        cli_error(out, "args");
        return;
    }
    if (cli_unsigned(out, args->word[0], 0, 0xFFFFFFFFu, &address) && width_ok(out, args->word[1], &width)) {
        cli_put(out, "value", "0x%lx", (unsigned long)read_value(address, width));
    }
}

// mem set ADDR WIDTH VALUE: one value written with that access -> value= (read back)
static void run_mem_set(cli_args_t *args, cli_out_t *out)
{
    uint32_t address;
    uint32_t width;
    uint32_t value;

    if (args->count != 3) {
        cli_error(out, "args");
        return;
    }
    if (cli_unsigned(out, args->word[0], 0, 0xFFFFFFFFu, &address) && width_ok(out, args->word[1], &width) &&
        cli_unsigned(out, args->word[2], 0, 0xFFFFFFFFu, &value)) {
        write_value(address, width, value);
        cli_put(out, "value", "0x%lx", (unsigned long)read_value(address, width));
    }
}

// mem bits ADDR WIDTH MASK VALUE: the mask's bits of the value written, the others kept -> old= new=
static void run_mem_bits(cli_args_t *args, cli_out_t *out)
{
    uint32_t address;
    uint32_t width;
    uint32_t mask;
    uint32_t value;

    if (args->count != 4) {
        cli_error(out, "args");
        return;
    }
    if (cli_unsigned(out, args->word[0], 0, 0xFFFFFFFFu, &address) && width_ok(out, args->word[1], &width) &&
        cli_unsigned(out, args->word[2], 0, 0xFFFFFFFFu, &mask) &&
        cli_unsigned(out, args->word[3], 0, 0xFFFFFFFFu, &value)) {
        uint32_t old = read_value(address, width);
        uint32_t new = (old & ~mask) | (value & mask);

        write_value(address, width, new);
        cli_put(out, "old", "0x%lx", (unsigned long)old);
        cli_put(out, "new", "0x%lx", (unsigned long)new);
    }
}

// call ADDR [R0 [R1 [R2 [R3]]]]: a function called in the cable task -> r0=
static void run_call(cli_args_t *args, cli_out_t *out)
{
    uint32_t address;
    uint32_t r[4] = {0, 0, 0, 0};

    if ((args->count < 1) || (args->count > 5) || !cli_unsigned(out, args->word[0], 0, 0xFFFFFFFFu, &address)) {
        if ((args->count < 1) || (args->count > 5)) {
            cli_error(out, "args");
        }
        return;
    }
    for (int i = 1; i < args->count; i++) {
        if (!cli_unsigned(out, args->word[i], 0, 0xFFFFFFFFu, &r[i - 1])) {
            return;
        }
    }
    uint32_t (*function)(uint32_t, uint32_t, uint32_t, uint32_t) =
        (uint32_t (*)(uint32_t, uint32_t, uint32_t, uint32_t))address;

    cli_put(out, "r0", "0x%lx", (unsigned long)function(r[0], r[1], r[2], r[3]));
}

// reboot: the radio restarts as at power on (no reply)
static void run_reboot(cli_args_t *args, cli_out_t *out)
{
    (void)args;
    (void)out;
    systime_mark_restart();
    ((void (*)(void))BOOTLOADER_ENTRY)();
}

// fd read FIRST [COUNT]: the FD6818's registers read from the chip -> XX=YYYY lines (hex)
static void run_fd_read(cli_args_t *args, cli_out_t *out)
{
    uint32_t first;
    uint32_t count = 1;

    if ((args->count < 1) || (args->count > 2)) {
        cli_error(out, "args");
        return;
    }
    if (!cli_unsigned(out, args->word[0], 0, 0xFF, &first) ||
        ((args->count == 2) && !cli_unsigned(out, args->word[1], 1, 0x100 - first, &count))) {
        return;
    }
    for (uint32_t reg = first; reg < (first + count); reg++) {
        char key[4];

        key[0] = "0123456789abcdef"[(reg >> 4) & 0x0F];
        key[1] = "0123456789abcdef"[reg & 0x0F];
        key[2] = '\0';
        cli_put(out, key, "%04x", (unsigned)trx_spi_read((uint8_t)reg));
    }
}

// fd write REG VALUE: an FD6818 register written -> ok
static void run_fd_write(cli_args_t *args, cli_out_t *out)
{
    uint32_t reg;
    uint32_t value;

    if (args->count != 2) {
        cli_error(out, "args");
        return;
    }
    if (cli_unsigned(out, args->word[0], 0, 0xFF, &reg) && cli_unsigned(out, args->word[1], 0, 0xFFFF, &value)) {
        trx_spi_write((uint8_t)reg, (uint16_t)value);
        cli_ok(out);
    }
}

// fd css [setup]: the FD6818's CTCSS / DCS scan result (REG_68 / 69 / 6A and the flags in REG_0C, as the BK4819's) ->
// 68= 69= 6a= 0c=, and ctcss= (Hz) or dcs= (the 23 bit code) when one is found. "setup" runs the tone scan as the
// frequency copy screen does (REG_30 off, REG_51 to 0x0300, receive on) for 250 ms first, then restores REG_51;
// without it the registers are read as they are.
static void run_fd_css(cli_args_t *args, cli_out_t *out)
{
    uint16_t reg68;
    uint16_t reg69;
    uint16_t reg6a;
    uint16_t flags;
    uint16_t old_css = 0;
    bool setup = (args->count == 1) && (strcmp(args->word[0], "setup") == 0);

    if ((args->count > 1) || ((args->count == 1) && !setup)) {
        cli_error(out, "args");
        return;
    }
    if (setup) {
        old_css = trx_spi_read(0x51);
        trx_spi_write(0x30, 0x0000);  // the mode cycle the tone scan needs (BK4819_CssScanStart())
        trx_spi_write(0x51, 0x0300);  // CDCSS mode, the automatic bandwidths off (BK4819_GetCxCSSScanResult)
        trx_spi_write(0x30, 0xBFF1);  // receive back on
        delay_ms(250);                // CTCSS 125 ms, DCS 171 ms (the datasheet)
    }
    reg68 = trx_spi_read(0x68);
    reg69 = trx_spi_read(0x69);
    reg6a = trx_spi_read(0x6A);
    flags = trx_spi_read(0x0C);
    if (setup) {
        trx_spi_write(0x51, old_css);
    }
    cli_put(out, "68", "%04x", (unsigned)reg68);
    cli_put(out, "69", "%04x", (unsigned)reg69);
    cli_put(out, "6a", "%04x", (unsigned)reg6a);
    cli_put(out, "0c", "%04x", (unsigned)flags);
    // The same decoder the frequency copy screen uses. The chip's flags (REG_0C: bit 10 CTCSS, bit 14 CDCSS, bit 15
    // the inverted CDCSS) give the polarity, which is what tells an inverted code from the normal code whose rotated
    // word it also is; without them the word is tried as it is, then the CTCSS field (whose bit 15 is not a reliable
    // "found" flag on the FD6818).
    uint32_t dcs = ((uint32_t)(reg69 & 0x0FFF) << 12) | (reg6a & 0x0FFF);
    uint16_t tone = CODEPLUG_CSS_NONE;

    if (flags & 0xC000) {
        tone = tones_from_css_dcs_polarity(dcs, (flags & 0x8000) != 0);
    }
    if (tone == CODEPLUG_CSS_NONE) {
        tone = tones_from_css_dcs(dcs);
    }
    if (tone == CODEPLUG_CSS_NONE) {
        tone = tones_from_css_ctcss(reg68);
    }
    if (tone != CODEPLUG_CSS_NONE) {
        char tone_text[16];

        tones_format(tone, tone_text, sizeof(tone_text));
        cli_put(out, "tone", "%s", tone_text);
        cli_put(out, "result", (tone & TONES_DCS) ? "dcs" : "ctcss");
    } else {
        cli_put(out, "result", "none");
    }
}

// fd scan [MS]: the FD6818's frequency scan (REG_32, result in REG_0D / 0E, as the BK4819's): start it, wait up to MS
// (2 s by default) for a result, stop it and restore the frequency -> freq= (10 Hz units), mhz=, ms=; timeout if none.
// The receiver is off while the scan runs: it is a test command, not the normal receive path.
static void run_fd_scan(cli_args_t *args, cli_out_t *out)
{
    uint32_t timeout = 2000;
    uint16_t old_low;
    uint16_t old_high;
    uint16_t high;
    uint16_t low;
    uint32_t start;
    uint32_t elapsed;

    if ((args->count > 1) || ((args->count == 1) && !cli_unsigned(out, args->word[0], 10, 10000, &timeout))) {
        if (args->count > 1) {
            cli_error(out, "args");
        }
        return;
    }
    old_low = trx_spi_read(0x38);
    old_high = trx_spi_read(0x39);
    trx_spi_write(0x32, 0x0245); // 0.2 s scan time, scan on
    start = systime_get_ms();
    do {
        high = trx_spi_read(0x0D);
        if ((high & 0x8000) == 0) {
            break;
        }
        delay_ms(10);
    } while ((systime_get_ms() - start) < timeout);
    elapsed = systime_get_ms() - start;
    low = trx_spi_read(0x0E);
    trx_spi_write(0x32, 0x0244);  // scan off
    trx_spi_write(0x38, old_low); // the frequency it was on
    trx_spi_write(0x39, old_high);
    if ((high & 0x8000) != 0) {
        cli_put(out, "ms", "%lu", (unsigned long)elapsed);
        cli_error(out, "timeout");
        return;
    }
    uint32_t freq = ((uint32_t)(high & 0x07FF) << 16) | low;

    cli_put(out, "freq", "%lu", (unsigned long)freq);
    cli_put(out, "mhz", "%lu.%05lu", (unsigned long)(freq / 100000), (unsigned long)(freq % 100000));
    cli_put(out, "ms", "%lu", (unsigned long)elapsed);
}

// fm read REG: an RDA5807M (FM broadcast receiver) register -> value=
static void run_fm_read(cli_args_t *args, cli_out_t *out)
{
    uint32_t reg;
    uint16_t value;

    if (args->count != 1) {
        cli_error(out, "args");
        return;
    }
    if (cli_unsigned(out, args->word[0], 0, 0xFF, &reg)) {
        if (rda5807_read((uint8_t)reg, &value)) {
            cli_put(out, "value", "0x%04x", (unsigned)value);
        } else {
            cli_error(out, "i2c"); // no answer from the chip
        }
    }
}

// fm write REG VALUE: an RDA5807M register written
static void run_fm_write(cli_args_t *args, cli_out_t *out)
{
    uint32_t reg;
    uint32_t value;

    if (args->count != 2) {
        cli_error(out, "args");
        return;
    }
    if (cli_unsigned(out, args->word[0], 0, 0xFF, &reg) && cli_unsigned(out, args->word[1], 0, 0xFFFF, &value)) {
        if (rda5807_write((uint8_t)reg, (uint16_t)value)) {
            cli_ok(out);
        } else {
            cli_error(out, "i2c");
        }
    }
}

// flash write ADDR HEX: bytes into the data flash window (flash_write(): the sector read, changed, written)
static void run_flash_write(cli_args_t *args, cli_out_t *out)
{
    uint8_t *data;
    uint32_t address;
    uint32_t n;

    if (args->count != 2) {
        cli_error(out, "args");
        return;
    }
    if (cli_unsigned(out, args->word[0], 0, 0xFFFFFFFFu, &address) &&
        cli_hex(out, args->word[1], &data, &n)) {
        if (flash_write(address, data, n)) {
            cli_ok(out);
        } else {
            cli_error(out, "flash");
        }
    }
}

const cli_command_t cli_debug_commands[] = {
    {"mem read", "", run_mem_read}, {"mem write", "", run_mem_write},     {"mem get", "", run_mem_get},
    {"mem set", "", run_mem_set},   {"mem bits", "", run_mem_bits},       {"call", "", run_call},
    {"reboot", "", run_reboot},     {"fd read", "", run_fd_read},         {"fd write", "", run_fd_write},
    {"fd css", "", run_fd_css},     {"fd scan", "", run_fd_scan},         {"fm read", "", run_fm_read},
    {"fm write", "", run_fm_write}, {"flash write", "", run_flash_write}, {NULL, NULL, NULL},
};
