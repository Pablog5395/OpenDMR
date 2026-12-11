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
 * OpenDMR, screen: the zone list (menuZoneList.c). The zones of the codeplug and "all channels", from the
 * current one; the left key makes the zone current (the first channel of its list, no talkgroup override) and goes
 * back to the channel screen. The same picker, without "all channels", adds the channel shown to a zone.
 * At the end of the list: "New zone" names a new zone, "Edit zone" names the zone in use again (the name screen
 * below).
 */

#include <stdio.h>
#include <string.h>
#include "codeplug_text.h"
#include "settings.h"
#include "codeplug.h"
#include "menus.h"
#include "sound.h"
#include "channel_screen.h"
#include "tx_target.h"
#include "text_entry.h"
#include "widgets.h"
#include "list_screen.h"

static int zone_count(void)
{
    return codeplug_zone_count();
}

static int zone_current(void)
{
    return settings_valid() ? settings.current_zone : 0;
}

static void zone_name(int index, char *buffer, size_t size)
{
    static codeplug_zone_t zone; // 176 bytes: not on the UI task stack

    if (!codeplug_get_zone(index, &zone)) {
        snprintf(buffer, size, "--");
    } else if (zone.index < 0) {
        snprintf(buffer, size, "%s", text(TEXT_ALL_CHANNELS));
    } else {
        codeplug_text_name(zone.name, CODEPLUG_NAME_LENGTH, buffer, size);
    }
}

static void zone_pick(int index)
{
    settings.current_zone = (int16_t)index;
    tx_target_channel_forget(); // the TG and timeslot picked on the channel (not the VFOs')
    settings_changed();
    settings_save_if_changed();
    ui_home();
}

static int zone_list_count(void);                          // below: the zones, "all channels", New zone, Edit zone
static void zone_list_name(int index, char *buffer, size_t size);
static void zone_list_pick(int index);

const ui_pick_list_t zone_list = {
    .title = TEXT_ZONES,
    .icon = ICONS_ZONE,
    .count = zone_list_count,
    .current = zone_current,
    .name = zone_list_name,
    .pick = zone_list_pick,
};

static int add_channel; // the channel to append, from the channel screen

static int add_zone_count(void)
{
    return zone_count() - 1; // "all channels" is not a zone of the codeplug
}

static void add_to_picked(int index)
{
    if (codeplug_add_channel_to_zone(index, add_channel)) {
        channel_screen_zone_changed(); // the channel may show in that zone when it is selected next
        ui_key_beep(SOUND_ACK);
    } else {
        ui_key_beep(SOUND_ERROR);
    }
    ui_home();
}

const ui_pick_list_t zone_add_list = {
    .title = TEXT_ADD_TO_ZONE,
    .icon = ICONS_ZONE,
    .count = add_zone_count,
    .name = zone_name,
    .pick = add_to_picked,
};

void zone_list_add_to(int channel)
{
    add_channel = channel;
    ui_push(&pick_list_screen, (void *)&zone_add_list);
}

/*
 * The zone name screen, pushed from the zone list's "New zone" / "Edit zone" rows. The name is typed with the
 * keypad (text_entry.c) and is always uppercase (the tap map starts lowercase). The green key writes it; the red
 * key deletes a character (with an empty name it cancels), SK2 + LEFT deletes one too and holding SK2 + LEFT
 * clears the name. A new zone is empty: the channel menu's "Add to zone" fills it.
 */

static struct {
    bool create; // a new zone (else the zone renamed)
    int zone;    // the zone renamed
    text_entry_t entry;
    char name[CODEPLUG_NAME_LENGTH + 1]; // raw codeplug bytes, as channel_details.c
} zname;

static const ui_screen_t zone_name_screen; // below

// A zone's name is always uppercase (only ASCII letters: a GB2312 character's bytes are left alone)
static void zone_name_upper(void)
{
    for (char *p = zname.name; *p; p++) {
        if ((*p >= 'a') && (*p <= 'z')) {
            *p = (char)(*p - ('a' - 'A'));
        }
    }
}

static void zone_name_edit(bool create, int zone_number)
{
    zname.create = create;
    zname.zone = zone_number;
    zname.name[0] = '\0';
    if (!create) {
        static codeplug_zone_t zone; // 176 bytes: not on the UI task stack

        if (codeplug_get_zone(zone_number, &zone) && (zone.index >= 0)) {
            int i = 0;

            while ((i < CODEPLUG_NAME_LENGTH) && ((uint8_t)zone.name[i] != 0xFF) && (zone.name[i] != 0)) {
                zname.name[i] = zone.name[i];
                i++;
            }
            zname.name[i] = '\0';
        }
    }
    zone_name_upper();
    text_entry_start(&zname.entry, zname.name, CODEPLUG_NAME_LENGTH, false);
    ui_push(&zone_name_screen, NULL);
}

// The zone list: the zones of the codeplug, "all channels", and at the end "New zone" and "Edit zone" (the zone in
// use; its place at the end keeps the zones' numbers, and the quick keys stored for them, as they were)
static int zone_list_count(void)
{
    return zone_count() + 2;
}

static void zone_list_name(int index, char *buffer, size_t size)
{
    int count = zone_count();

    if (index == count) {
        snprintf(buffer, size, "%s", text(TEXT_NEW_ZONE));
    } else if (index == count + 1) {
        snprintf(buffer, size, "%s", text(TEXT_EDIT_ZONE));
    } else {
        zone_name(index, buffer, size);
    }
}

static void zone_list_pick(int index)
{
    int count = zone_count();

    if (index == count) { // New zone
        zone_name_edit(true, 0);
    } else if (index == count + 1) { // Edit zone: the zone in use
        int current = settings_valid() ? settings.current_zone : 0;

        if ((current < 0) || (current >= count - 1)) {
            ui_key_beep(SOUND_ERROR); // "all channels" has no zone to name
        } else {
            zone_name_edit(false, current);
        }
    } else {
        zone_pick(index);
    }
}

static bool zone_name_save(void)
{
    text_entry_commit(&zname.entry);
    zone_name_upper();
    if (zname.name[0] == '\0') { // no empty name, as the CPS
        ui_key_beep(SOUND_ERROR);
        return false;
    }
    if (zname.create) {
        int number = codeplug_zone_create(zname.name);

        if (number < 0) {
            ui_key_beep(SOUND_ERROR);
            return false;
        }
        // The zones after the new one move one place on: the zone shown stays the same
        if (settings_valid() && (settings.current_zone >= number)) {
            settings.current_zone = (int16_t)(settings.current_zone + 1);
            settings_changed();
            settings_save_if_changed();
        }
    } else if (!codeplug_zone_rename(zname.zone, zname.name)) {
        ui_key_beep(SOUND_ERROR);
        return false;
    }
    ui_key_beep(SOUND_ACK);
    channel_screen_zone_changed(); // the zone shown (its name, a new one) when it is entered again
    ui_timer_stop();
    ui_pop(); // back to the zone list, which redraws the names
    return true;
}

// Deletes the name's last character (a GB2312 character is two bytes, as in text_entry.c), the cursor at the end
static void zone_name_backspace(void)
{
    int len, at = 0, last = 0;

    text_entry_commit(&zname.entry); // the tapped character counts as written
    len = (int)strlen(zname.name);
    while (at < len) {
        last = at;
        at += (((uint8_t)zname.name[at] >= 0xA1) && (zname.name[at + 1] != 0)) ? 2 : 1;
    }
    zname.name[last] = '\0';
    text_entry_start(&zname.entry, zname.name, CODEPLUG_NAME_LENGTH, false);
    ui_timer_stop();
}

static void zone_name_leave(void)
{
    ui_timer_stop();
}

static bool zone_name_handle(const ui_event_t *ev)
{
    if ((ev->type == UI_EVENT_KEY_PRESS) && (ev->key == UI_KEY_GREEN)) {
        return zone_name_save();
    }
    if (ev->key == UI_KEY_RED) {
        if (ev->type == UI_EVENT_KEY_LONG) {
            ui_home();
        } else if ((ev->type == UI_EVENT_KEY_RELEASE) && !ev->long_press) {
            if (zname.name[0] != '\0') { // backspace: one character at a time
                zone_name_backspace();
                return true;
            }
            ui_timer_stop(); // an empty name: back leaves (cancel)
            ui_pop();
        }
        return false;
    }
    if ((ev->type == UI_EVENT_KEY_LONG) && (ev->key == UI_KEY_LEFT) && (ev->modifiers & UI_MODIFIER_SK2)) {
        // Holding SK2 + LEFT clears the name (a tap of SK2 + LEFT deletes one character, in text_entry.c)
        zname.name[0] = '\0';
        text_entry_start(&zname.entry, zname.name, CODEPLUG_NAME_LENGTH, false);
        ui_timer_stop();
        return true;
    }
    bool taken = text_entry_handle(&zname.entry, ev);

    if (taken) {
        zone_name_upper();
    }
    return taken;
}

static void zone_name_draw(void)
{
    char shown[48]; // a 16 byte GB2312 name in UTF-8

    codeplug_text_name(zname.name, CODEPLUG_NAME_LENGTH, shown, sizeof(shown));
    bars_draw_title(text(zname.create ? TEXT_NEW_ZONE : TEXT_UI_EDIT), NULL);
    const list_view_row_t row = {
        .icon = ICONS_ZONE,
        .name = text(TEXT_NAME),
        .value = shown,
        .selected = true,
        .cursor = text_entry_cursor(&zname.entry, 0),
    };

    list_view_draw_row(0, &row);
    bars_draw_keys(text(TEXT_UI_OK), text(TEXT_UI_CANCEL));
}

static const ui_screen_t zone_name_screen = {
    .leave = zone_name_leave,
    .handle = zone_name_handle,
    .draw = zone_name_draw,
};
