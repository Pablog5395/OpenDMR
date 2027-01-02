# Pager (POCSAG)

The **Pager** app (Tools → Pager, on the second icon page) receives POCSAG pages on FM and sends a page on the same frequency. POCSAG is
one-way clear text (ITU-R M.584): no server, no acknowledgement, no encryption.

## Receive

1. Tools → Pager (second icon page). The radio tunes a temporary FM 25 kHz channel, speaker silent (`CODEPLUG_POCSAG`), and starts the
   POCSAG receiver through the `afrx` recording at 8 kHz flat discriminator audio (`AFREC_BW_FLAT`). The FM audio output's
   own 300 Hz high pass, 3 kHz low pass and de-emphasis are switched off (`trx_set_fm_flat()`, FD6818 `0x2B` bits
   10:8 = 111): the software does its own DC removal and timing. All three bit rates (512, 1200 and 2400) and both
   polarities are tried together; the alphabet (numeric / alphanumeric) is chosen from the page content. BCH(31,21)
   corrects up to two bit errors per codeword.
2. LEFT / RIGHT or the knob step the preset frequencies; the digits type any frequency (`freq_entry`). Presets:
   439.9875 MHz DAPNET (amateur paging), 152.0075 / 152.2400 / 157.4500 / 158.1000 / 163.2500 MHz (common US
   paging channels; local fire/EMS paging assignments vary — check your local allocation).
3. The page list keeps the newest eight pages in RAM (RIC, type, baud, text, age): the ninth drops the oldest and
   powering off empties it. UP / DOWN select, the left key opens a page (UP / DOWN scroll, LEFT / RIGHT step pages).
   The last row, **Clear pages**, empties the list after confirmation (SK2 + left also does). A new page beeps with
   the message melody. POCSAG TX repeats within 2.5 s are shown once.
4. Leaving the app restores the previous channel.

## Send

The first row of the list (**Send page**) opens the composer:

| Row | What |
|---|---|
| Frequency | shared with the receiver; LEFT / RIGHT step presets, digits open the frequency entry |
| Capcode | RIC 0–2097151 (7 digits) |
| Function | 0–3 (0 numeric, 3 alphanumeric are the common defaults) |
| Type | Alphanumeric (7-bit) or Numeric (4-bit) |
| Baud | 512, 1200 or 2400 |
| Repeat | 1–4 |
| Message | up to 80 characters (keypad multi-tap; `*` cycles abc → ABC → 123, in abc / ABC `0` gives a space first and `1` the symbols) |
| Send page | left key sends (works from any row) |

The page is built by `pocsag_build()` (preamble 576 bits, sync `0x7CD215D8`, batches of sixteen 32-bit codewords with
BCH(31,21)+even parity, IDLE `0x7A89C197`) and sent by `pocsag_tx_send()` through the HR_C7000 physical layer's 4FSK
sender at 4800 symbols/s: each bit is held for 4800 / baud symbols (dibit 1 = +3 for 0, 3 = −3 for 1), deviation
scaled by level (80 = ~2.2× the modem's calibrated outer symbols). The radio must be on an FM channel. The Pager app's
temporary channel is exempt from the transmit band limits setting (Settings → radio options → Band Limits), so all its
presets (including the VHF paging frequencies) can transmit within the radio's hardware band; other channels still obey
Band Limits. Transmit only where you are licensed/authorized.

Handy-to-handy works with two radios on the same frequency (one sending, one on the Pager screen); the radio does not
need MMDVM/Pi-Star or a server. Transmit only where you are licensed/authorized (amateur 70 cm DAPNET or your local
allocation); POCSAG is unencrypted and unacknowledged.
