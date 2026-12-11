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

const ui_pick_list_t zone_list = {
    .title = TEXT_ZONES,
    .icon = ICONS_ZONE,
    .count = zone_count,
    .current = zone_current,
    .name = zone_name,
    .pick = zone_pick,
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
 * The zone manager (menu > Manage zones): "New zone" and the zones of the codeplug, the left key names one (a new one
 * or the selected one again), the right key goes back. The name is typed with the keypad (text_entry.c), the green key
 * writes it (SK2 + LEFT deletes, SK2 + RIGHT inserts a space), the red key cancels. A new zone is empty: the channel
 * menu's "Add to zone" fills it.
 */

enum {
    ZM_LIST,
    ZM_NAME,
};

static struct {
    uint8_t mode;
    int32_t selected; // 0: New zone; 1 ..: the zones (as the zone list)
    bool create;      // the name entry makes a new zone (else renames the selected one)
    int zone;         // the zone renamed
    text_entry_t entry;
    char name[CODEPLUG_NAME_LENGTH + 1]; // raw codeplug bytes, as channel_details.c
} manage;

static int manage_count(void)
{
    return zone_count(); // "New zone" and the zones of the codeplug (not "all channels")
}

static void manage_row_name(int row, char *buffer, size_t size)
{
    if (row == 0) {
        snprintf(buffer, size, "%s", text(TEXT_NEW_ZONE));
    } else {
        zone_name(row - 1, buffer, size);
    }
}

static void name_edit(bool create, int zone_number)
{
    manage.mode = ZM_NAME;
    manage.create = create;
    manage.zone = zone_number;
    manage.name[0] = '\0';
    if (!create) {
        static codeplug_zone_t zone; // 176 bytes: not on the UI task stack

        if (codeplug_get_zone(zone_number, &zone) && (zone.index >= 0)) {
            int i = 0;

            while ((i < CODEPLUG_NAME_LENGTH) && ((uint8_t)zone.name[i] != 0xFF) && (zone.name[i] != 0)) {
                manage.name[i] = zone.name[i];
                i++;
            }
            manage.name[i] = '\0';
        }
    }
    text_entry_start(&manage.entry, manage.name, CODEPLUG_NAME_LENGTH, false);
}

static bool name_save(void)
{
    text_entry_commit(&manage.entry);
    if (manage.name[0] == '\0') { // no empty name, as the CPS
        ui_key_beep(SOUND_ERROR);
        return false;
    }
    if (manage.create) {
        int number = codeplug_zone_create(manage.name);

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
        manage.selected = number + 1;
    } else if (!codeplug_zone_rename(manage.zone, manage.name)) {
        ui_key_beep(SOUND_ERROR);
        return false;
    }
    ui_key_beep(SOUND_ACK);
    channel_screen_zone_changed(); // the zone shown (its name, a new one) when it is entered again
    manage.mode = ZM_LIST;
    ui_timer_stop();
    return true;
}

static void manage_enter(void *arg)
{
    (void)arg;
    manage.mode = ZM_LIST;
    manage.selected = 0;
    ui_timer_stop();
}

static void manage_leave(void)
{
    ui_timer_stop();
}

static bool manage_handle(const ui_event_t *ev)
{
    int count = manage_count();

    if (manage.mode == ZM_NAME) {
        if ((ev->type == UI_EVENT_KEY_PRESS) && (ev->key == UI_KEY_GREEN)) {
            return name_save();
        }
        if (ev->key == UI_KEY_RED) {
            if (ev->type == UI_EVENT_KEY_LONG) {
                ui_home();
            } else if ((ev->type == UI_EVENT_KEY_RELEASE) && !ev->long_press) {
                manage.mode = ZM_LIST;
                ui_timer_stop();
                return true;
            }
            return false;
        }
        return text_entry_handle(&manage.entry, ev);
    }

    if ((ev->type == UI_EVENT_KEY_PRESS) || (ev->type == UI_EVENT_KEY_REPEAT)) {
        int step = (ev->key == UI_KEY_DOWN) ? 1 : ((ev->key == UI_KEY_UP) ? -1 : 0);

        if ((count > 0) && (step != 0)) {
            manage.selected = (((manage.selected + step) % count) + count) % count;
            if (manage.selected == 0) {
                ui_key_beep(SOUND_KEY_FIRST_ITEM); // as the lists
            }
            return true;
        }
    }
    if (ev->type == UI_EVENT_ROTARY) {
        int step = (ev->steps > 0) ? 1 : -1;

        manage.selected = (((manage.selected + step) % count) + count) % count;
        return true;
    }
    if ((ev->type == UI_EVENT_KEY_PRESS) && (ev->key == UI_KEY_GREEN)) {
        if (manage.selected == 0) {
            name_edit(true, 0);
        } else {
            name_edit(false, (int)manage.selected - 1);
        }
        return true;
    }
    if (ev->key == UI_KEY_RED) {
        if (ev->type == UI_EVENT_KEY_LONG) {
            ui_home();
        } else if ((ev->type == UI_EVENT_KEY_RELEASE) && !ev->long_press) {
            ui_pop();
        }
        return false;
    }
    return false;
}

static void manage_draw(void)
{
    if (manage.mode == ZM_NAME) {
        char shown[48]; // a 16 byte GB2312 name in UTF-8

        codeplug_text_name(manage.name, CODEPLUG_NAME_LENGTH, shown, sizeof(shown));
        bars_draw_title(text(TEXT_MANAGE_ZONES), NULL);
        const list_view_row_t row = {
            .icon = ICONS_ZONE,
            .name = text(TEXT_NAME),
            .value = shown,
            .selected = true,
            .cursor = text_entry_cursor(&manage.entry, 0),
        };

        list_view_draw_row(0, &row);
        bars_draw_keys(text(TEXT_UI_OK), text(TEXT_UI_CANCEL));
        return;
    }

    int count = manage_count();
    char position[16];

    snprintf(position, sizeof(position), "%d/%d", (int)(manage.selected + 1), count);
    bars_draw_title(text(TEXT_MANAGE_ZONES), position);

    for (int i = 0; i < LIST_VIEW_ROWS; i++) {
        int row = list_row_index(i, manage.selected, count);
        char name[48];

        if (row < 0) {
            break;
        }
        manage_row_name(row, name, sizeof(name));
        const list_view_row_t data = {
            .icon = (row == 0) ? ICONS_CONTACT_ADD : ICONS_ZONE,
            .name = name,
            .selected = (row == manage.selected),
        };

        list_view_draw_row(i, &data);
    }
    bars_draw_keys(text((manage.selected == 0) ? TEXT_UI_NEW : TEXT_UI_EDIT), text(TEXT_UI_BACK));
}

const ui_screen_t zone_manage_screen = {
    .enter = manage_enter,
    .leave = manage_leave,
    .handle = manage_handle,
    .draw = manage_draw,
};
