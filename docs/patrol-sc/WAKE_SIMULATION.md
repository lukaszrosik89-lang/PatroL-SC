# P3 — wake cadence and grace-period simulation (host only)

The upstream measurements in [power.md](../av100/power.md) describe about
300 s first sleep after a non-timer wake and about 900 s after a timer wake.
This is **not** a measurement of the owner's camera, nor a guarantee that
the firmware will support autonomous patrol on it. The timer is not a
precise appointment scheduler.

Reproduce the following table using the actual `schedule.c` decision function:

```sh
cd experimental/patrol-sc
cc -std=c99 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined schedule.c simulate_wakes.c -o /tmp/patrol-sc-wakes
/tmp/patrol-sc-wakes
```

100 deterministic 30-day traces per scenario, 2 h interval, random phase,
36,000 full requested slots/scenario; one decision per wake. All four grace
periods receive the same opportunity traces. Simulated timer sleep jitter
±30 s, startup delay 3–25 s, additional awake overhead 5–35 s; a synthetic
PIR interrupt occurs with the listed probability per sleep, occupies
60–180 s, and resets the timer to 300 s. The listed busy probability is an
independent per-timer-wake draw. No retries during a busy wake. Battery and
clock assumed valid, no journal/storage failure, no additional patrol
duration/energy, and no movement/recording hardware. **Percentages are
opportunities to grant a patrol, not predicted real completed patrols.**

| Synthetic timer busy / PIR per sleep | 960 s | 1200 s | 1800 s | 2700 s |
|---|---:|---:|---:|---:|
| 0% / 0% | 99.89% | 100.00% | 100.00% | 100.00% |
| 10% / 5% | 89.59% | 92.38% | 98.30% | 99.78% |
| 30% / 20% | 69.47% | 75.83% | 89.08% | 96.50% |
| 50% / 30% | 49.92% | 56.98% | 72.69% | 86.00% |

For the 2-hour preset: propose **1800 s (30 min)** initial grace and
2700 s (45 min) optional for a high-traffic scene. In the 30%/20% scenario
these give mean delays of 662 and 778 s respectively among granted slots.
Grace must remain strictly less than interval. A missed window is never
replayed, and a busy/low-battery/untrusted-clock camera is never forced.

Actual UI wording should describe a time window rather than a precise minute.
No default is baked into hardware firmware yet; real wake and completion
measurements, including battery impact, are required before approving a
production default.
