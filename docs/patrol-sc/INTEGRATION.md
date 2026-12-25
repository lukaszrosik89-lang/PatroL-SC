# Camera integration design (not implemented)

> Historical design notes. The [current development plan](PLAN.md) supersedes this document's sequencing and status; detailed design remains for reference.

This document follows the upstream source of the fork's base commit. No camera
commands or installation are involved in this stage.

## Wake gate

OpenLSC's AV100 branch of `firmware/core/main.c` initializes the AIC/power link,
then invokes `power_timer_wake()` on a timer wake before starting the media
pipeline. The existing timer path reports telemetry and normally sleeps again.
That gives the future patrol implementation a single explicit decision gate:
use normal wake behavior unless a validated, durably reserved patrol slot is
due. The RTC and battery freshness must be measured first; fail closed if
unknown. Keep heartbeat and existing power/recovery logic intact, including
bounded hold windows and low-battery handling. Do not require Wi-Fi for an
otherwise local scheduled task.

## Media and motor coordination

- Existing `ptz_init` starts once the stream is up. Use confirmed, calibrated
  coordinates, worker-idle acknowledgement and durable position state.
  Do not initiate a patrol when coordinates are invalid; keep the existing
  sleep reservation interlock.
- Existing SD recording in `rec.h` / `rec.c` is event-oriented, with preroll,
  writer queue, and bounded sync on sleep. A manually initiated continuous
  patrol clip is a new feature, not an already-supported stock command.
  Design a bounded recording session with the existing writer queue,
  storage-health checks, and confirmed final close. No automatic formatting;
  never touch the stock recording card during the rehearsal. A retention
  policy requires clear opt-in and must never delete pre-existing files.
- Existing clip-list/file transfer is loopback-only for the relay. The
  companion needs a deliberately authenticated interface, not an exposed
  raw port. Live playback, talk, logs, event notifications and manual
  controls must be verified independently.
- If motion/PIR monitoring needs the camera, yield or defer patrol, not
  leave the home unmonitored. Enforce timeouts, validate the final return
  position and record a distinct failed/interrupted outcome.

## Validation checkpoints

Host scheduling logic is in `experimental/patrol-sc` and is not linked into
the firmware. Before integrating, get compatible firmware evidence and
measure the stock unit's natural/remote wake. Before device trials, test
missing/readonly SD, invalid clock, low battery, encoder startup failure,
uncalibrated PTZ, cancellation, reboot and power cut. Use a separate card
for any authorized non-flash rehearsal. The result must not claim success
unless a completed media file and confirmed final position exist.

Full Android application remains a separate product target, as described
in ROADMAP.md, with independent feature verification and a clear local-vs-remote
connection model. No claim of feature parity until actually tested.
