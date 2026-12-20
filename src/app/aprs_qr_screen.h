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
 * WHETHER IN CONTRACT, STRICT LIABILITY OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

/*
 * OpenDMR, screen: APRS station QR data (dist/gps bomberos/docs/aprs-qr-data.md).
 * Shows three pages from the APRS station data received in a beacon:
 *   page 0 : geo: link (Android map)
 *   page 1 : https://maps.apple.com link (iPhone map)
 *   page 2 : JSON object with call, lat, lon, alt, cmt (always shown)
 * Navigate with ▲ ▼ (or ◀ ▶), back (red) returns.
 */

#ifndef DM32_APRS_QR_SCREEN_H
#define DM32_APRS_QR_SCREEN_H

#include "ui.h"

typedef enum {
    QR_PAGE_GEO = 0,      // geo: link for Android maps
    QR_PAGE_MAPS = 1,     // https://maps.apple.com link for iPhone maps
    QR_PAGE_JSON = 2,     // JSON data (always visible)
    QR_PAGE_COUNT = 3
} qr_page_t;

typedef struct {
    bool has_position;
    char call[10];
    int32_t lat_e6;
    int32_t lon_e6;
    int alt_m;
    char cmt[APRS_TEXT_MAX];
} aprq_data_t;

extern const ui_screen_t aprs_qr_screen;

#endif /* DM32_APRS_QR_SCREEN_H */
