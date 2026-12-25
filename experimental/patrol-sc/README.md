# Experimental camera-local scheduler (host only)

Independent PatroL-SC development based on frozen OpenLSC source.
This directory is not built by the firmware. No device I/O, PTZ motor,
recording, firmware installation, or camera wake control is performed.

## Time and execution

A pure-C schedule decision function consumes elapsed-time slots. The caller
supplies a trustworthy clock, current battery and a busy flag; the newest due
slot is eligible within a configurable grace period shorter than its interval.
Older missed slots are never replayed. The 960-second grace in the tests is
illustrative. Fixed daily local-time or DST settings belong in a separate
calendar conversion layer. Actual latency and battery threshold require
hardware verification.

## Durability and recovery

`journal.h` / `journal.c` bind the persisted state to a nonzero configuration
revision and the actual schedule fields. Only a successfully committed and
read-back-verified RESERVED record allows a caller to start a patrol. Explicit
provisioning is only for a new schedule, never a recovery from lost or corrupt
storage. A stopped process cannot mark a predecessor's reservation completed.
On startup, if a reservation survived, restore physical safety first, then
mark it INTERRUPTED. The slot stays consumed and is never replayed; a future
slot is eligible only after recovery. Success requires verified media final
close and verified return position outside this module.

The 60-byte versioned little-endian record includes CRC32 for accidental
corruption detection (not adversarial integrity), revision, schedule, generation,
due time, and state. Commit failure is ambiguous: poison the handle and refuse
all side effects until a fresh open and recovery. Storage backend must guarantee
durable atomic replace and external single-writer synchronization, and never
silently restore an old committed record. Do not initialize a missing or
corrupt production journal automatically. The caller must implement explicit
schedule revision migration and preserve consumed-slot history where needed.

`journal_posix.c` is a host-only reference adapter: exclusive temporary file in a
private directory, full write, fsync data, atomic rename, fsync directory.
An uncertain fsync or rename failure grants no patrol. This is not a claim that
the camera's SD filesystem or power-cut behavior meets the contract. It requires
real media tests and a bounded recovery strategy before firmware integration.
The adapter assumes one cooperative writer and a directory owned by the
application; it does not operate on a recording card.

## Host checks

```sh
cc -std=c99 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined schedule.c test_schedule.c -o /tmp/patrol-sc-schedule-test
/tmp/patrol-sc-schedule-test
cc -std=c99 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined schedule.c journal.c journal_posix.c test_journal.c -o /tmp/patrol-sc-journal-test
/tmp/patrol-sc-journal-test
```

Verified on GNU C 14.2:
- scheduler: 23 boundary checks and 40,000 trace decisions;
- journal: 102,961 assertions, 480 single-bit corruption attempts, 20,000
  wake/reboot simulation steps (1,241 unique granted slots), and real POSIX
  persistence/reopen and damaged-file checks.
- Injected pre-commit, ambiguous post-replace and readback failures all block
  execution until recovery; no hardware tested.

The next firmware gate is exact hardware identification and compatible
no-flash rehearsal with verified recovery. No dependence on new upstream
contributions; do not bypass the stock compatibility checks.
