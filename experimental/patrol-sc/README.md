# Experimental schedule core (host only)

A small pure-C decision function for a future camera-local scheduler. No
firmware integration, device communication, recording, wake controls, or
persistent store is included. This directory is not built by OpenLSC.

The caller supplies a trustworthy clock, current battery and a busy flag.
The newest due slot is eligible within a configurable grace period shorter
than its interval. Older missed slots are never replayed. A durable reservation
for the schedule revision must be written before recording or motor action.
The caller must separately record the final outcome, including interrupted
runs; a reserved slot is not evidence that a patrol succeeded.

The 960-second grace in the tests is illustrative (roughly fifteen minutes
plus one minute). Actual latency and battery thresholds require hardware
verification. Fixed daily local-time or DST settings belong in a separate
calendar conversion layer, not this elapsed-interval decision function.

Host check from this directory:

```sh
cc -std=c99 -O2 -Wall -Wextra -Werror -fsanitize=undefined schedule.c test_schedule.c -o /tmp/patrol-sc-schedule-test
/tmp/patrol-sc-schedule-test
```

Expected: 23 boundary checks and 40,000 trace decisions. No camera is used.
