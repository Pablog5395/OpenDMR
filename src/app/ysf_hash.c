#include "systime.h"
#include "ysf_hash.h"

#define YSF_HASH_TAP_MS 400 // the window for the second tap

#define SIDE_KEYS (UI_MODIFIER_SK1 | UI_MODIFIER_SK2)

static uint32_t first_ms; // 0: no tap waiting

void ysf_hash_cancel(void)
{
    first_ms = 0;
    ui_timer_stop();
}

ysf_hash_result_t ysf_hash_event(const ui_event_t *ev, bool ysf, bool scan_active, bool short_action)
{
    if (!ysf || scan_active) {
        return YSF_HASH_NO;
    }
    if (ev->type == UI_EVENT_TIMER) {
        if (first_ms == 0) {
            return YSF_HASH_NO;
        }
        first_ms = 0;
        return YSF_HASH_SINGLE;
    }
    // In the VFO # has no long press, so its short action fires on KEY_PRESS. Handle that before the generic press
    // branch below, which otherwise swallowed it and left the double tap dead.
    if (short_action && (ev->key == UI_KEY_HASH) && !ev->long_press && !(ev->modifiers & SIDE_KEYS)) {
        uint32_t now = systime_get_ms();

        if (first_ms && ((now - first_ms) <= YSF_HASH_TAP_MS)) {
            ysf_hash_cancel();
            return YSF_HASH_DOUBLE;
        }
        first_ms = now;
        ui_timer_start(YSF_HASH_TAP_MS);
        return YSF_HASH_WAIT;
    }
    if ((ev->type == UI_EVENT_KEY_PRESS) || (ev->type == UI_EVENT_KEY_LONG) || (ev->type == UI_EVENT_KEY_REPEAT) ||
        (ev->type == UI_EVENT_ROTARY)) {
        if (first_ms && (ev->key != UI_KEY_HASH)) {
            ysf_hash_cancel();
        }
        return YSF_HASH_NO;
    }
    return YSF_HASH_NO;
}
