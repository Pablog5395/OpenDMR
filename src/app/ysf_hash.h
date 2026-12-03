#ifndef DM32_YSF_HASH_H
#define DM32_YSF_HASH_H

#include <stdbool.h>

#include "ui.h"

// On a YSF home screen, two quick taps of # open the DTMF room entry instead of the DG-ID picker. The single tap's
// action is held back until the window expires, so it still works exactly as before when there is no second tap.
typedef enum {
    YSF_HASH_NO,     // not our event: let the screen handle it
    YSF_HASH_WAIT,   // first tap seen, the action is deferred
    YSF_HASH_SINGLE, // the window expired: do the single-tap action
    YSF_HASH_DOUBLE, // second tap: do the double-tap action
} ysf_hash_result_t;

// short_action: keymap_action(ev, screen) == KEYMAP_NUMBER_ENTRY, i.e. this is the event that would open the DG-ID
// picker. In the channel screen it is the # release (it has a long press); in the VFO it is the # press.
ysf_hash_result_t ysf_hash_event(const ui_event_t *ev, bool ysf, bool scan_active, bool short_action);
void ysf_hash_cancel(void);

#endif
