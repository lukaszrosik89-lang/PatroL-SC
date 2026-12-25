/* SPDX-License-Identifier: MIT
 * Host-testable schedule decisions; no device I/O or motor control.
 */
#ifndef PATROL_SC_SCHEDULE_H
#define PATROL_SC_SCHEDULE_H
#include <stdint.h>

typedef enum {
    PSC_WAIT, PSC_READY, PSC_EXPIRED, PSC_CLOCK_UNKNOWN,
    PSC_BATTERY_UNKNOWN, PSC_LOW_BATTERY, PSC_BUSY, PSC_INVALID,
    PSC_CLOCK_BACKWARD, PSC_CLOCK_FORWARD
} psc_decision;

typedef struct {
    uint64_t first_due_s;
    uint32_t interval_s;
    uint32_t grace_s;
    uint8_t min_battery_pct;
} psc_schedule;

typedef struct {
    uint64_t now_s;
    uint64_t last_reserved_due_s;
    int clock_valid;
    int battery_pct; /* -1 means unavailable */
    int busy; /* ongoing recording, PIR event or a patrol */
} psc_observation;

typedef struct {
    psc_decision decision;
    uint64_t due_s;
} psc_result;

/* The caller must durably reserve READY's due_s before any side effects.
 * State and configuration must be bound to the same schedule revision.
 * Persist a slot as consumed before starting work: after a crash, never
 * silently retry or claim completion. Stale slots are not replayed.
 */
psc_result psc_schedule_decide(psc_schedule schedule, psc_observation obs);
#endif
