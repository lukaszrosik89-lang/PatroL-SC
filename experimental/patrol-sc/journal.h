/* SPDX-License-Identifier: MIT
 * Host-only patrol journal. Single writer; no device I/O.
 */
#ifndef PATROL_SC_JOURNAL_H
#define PATROL_SC_JOURNAL_H
#include "schedule.h"
#include <stddef.h>

#define PSC_JOURNAL_BYTES 60u
typedef enum {
    PSC_J_EMPTY, PSC_J_RESERVED, PSC_J_COMPLETED, PSC_J_FAILED, PSC_J_INTERRUPTED
} psc_j_state;
typedef enum {
    PSC_J_OK, PSC_J_ABSENT, PSC_J_IO, PSC_J_CORRUPT, PSC_J_MISMATCH,
    PSC_J_BUSY, PSC_J_INVALID, PSC_J_EXISTS
} psc_j_rc;
typedef struct {
    uint64_t revision;
    psc_schedule schedule;
    uint64_t generation;
    uint64_t due_s;
    psc_j_state state;
} psc_j_record;

/* load: 0 = full record, 1 = definitely absent, 2 = malformed, other = I/O.
 * commit: 0 only AFTER durable atomic replacement (data AND metadata);
 * nonzero means unknown/failed. Store must be serialized externally and
 * never silently restore an older committed record. */
typedef struct {
    void *ctx;
    int (*load)(void *, uint8_t out[PSC_JOURNAL_BYTES]);
    int (*commit)(void *, const uint8_t in[PSC_JOURNAL_BYTES]);
} psc_j_store;
typedef struct {
    psc_j_store store;
    psc_j_record record;
    int usable;
    int owned_reservation; /* true only after successful begin in this process */
} psc_journal;

psc_j_rc psc_journal_encode(const psc_j_record *, uint8_t out[PSC_JOURNAL_BYTES]);
psc_j_rc psc_journal_decode(const uint8_t in[PSC_JOURNAL_BYTES], psc_j_record *);
/* Open NEVER creates a missing journal. Provision only on explicit schedule
 * creation, never as automatic recovery from missing/corrupt state. */
psc_j_rc psc_journal_open(psc_journal *, psc_j_store, uint64_t revision, psc_schedule);
psc_j_rc psc_journal_provision(psc_journal *, psc_j_store, uint64_t revision, psc_schedule);
/* If a restart finds RESERVED, mark it interrupted before considering a future slot.
 * This is not a physical recovery or proof of a clip; caller must restore safe state.
 * An in-process active reservation cannot be recovered as if it were a crash. */
psc_j_rc psc_journal_recover(psc_journal *);
/* Begin permits side effects ONLY if return == PSC_J_OK AND out->decision == PSC_READY.
 * A storage error poisons this handle until a fresh open and recovery.
 * The observation's last_reserved_due_s is ignored in favor of durable state. */
psc_j_rc psc_journal_begin(psc_journal *, psc_observation, psc_result *out);
psc_j_rc psc_journal_finish(psc_journal *, uint64_t due_s, psc_j_state);
#endif
