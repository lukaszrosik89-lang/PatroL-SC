/* SPDX-License-Identifier: MIT */
#include "schedule.h"

psc_result psc_schedule_decide(psc_schedule s, psc_observation o)
{
    psc_result r = { PSC_INVALID, 0 };
    if (s.first_due_s == 0 || s.interval_s == 0 ||
        s.grace_s >= s.interval_s || s.min_battery_pct > 100)
        return r;
    if (!o.clock_valid || o.now_s == 0) {
        r.decision = PSC_CLOCK_UNKNOWN;
        return r;
    }
    r.decision = PSC_WAIT;
    if (o.now_s < s.first_due_s) return r;
    /* Subtract only after checking order. Multiplication and addition
     * cannot overflow because this due time is no greater than now_s. */
    const uint64_t elapsed = o.now_s - s.first_due_s;
    r.due_s = s.first_due_s + (elapsed / s.interval_s) * s.interval_s;
    if (r.due_s <= o.last_reserved_due_s) return r;
    if (o.now_s - r.due_s > s.grace_s) {
        r.decision = PSC_EXPIRED;
        return r;
    }
    if (o.battery_pct < 0 || o.battery_pct > 100) {
        r.decision = PSC_BATTERY_UNKNOWN;
        return r;
    }
    if (o.battery_pct < s.min_battery_pct) {
        r.decision = PSC_LOW_BATTERY;
        return r;
    }
    if (o.busy) {
        r.decision = PSC_BUSY;
        return r;
    }
    r.decision = PSC_READY;
    return r;
}
