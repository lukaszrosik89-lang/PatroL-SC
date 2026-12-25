# PatroL-SC — development plan

**Status:** independent experimental OpenLSC fork; host prototypes only. No
PatroL-SC firmware has run on a camera; no installation or release available.
The frozen upstream baseline is `6f00c76f36d4f551043b5bc91c2652c593acf2ef`.
Upstream capabilities are evidence, not PatroL-SC compatibility claims.

## Current state and next step

The factory firmware investigation did not establish authenticated LAN status,
presets or local patrol controls. The exact device article/revision and stock
partition fingerprints remain unverified. First identify hardware from its label;
then obtain authorized read-only evidence and establish a recovery path.
Do not infer compatibility from a firmware version or marketing name. The
[stock diagnostic](STOCK_DIAGNOSTIC_2026-12-25.md) and
[compatibility evidence checker](../../experimental/patrol-sc/compat_check.py)
document the baseline. Upstream [issue 15](https://github.com/openlsc/firmware/issues/15)
reports one no-flash rehearsal for another 6.10.42 unit; it is not proof for
every unit with that version. No dependence on new upstream contributions.

The host-only scheduler and durable journal are implemented and
[host tested](../../experimental/patrol-sc/README.md); they are not linked to
firmware. Schedule revision, clock recovery, wake timing, recording and actual
device storage integration still require validation. Native CI coverage is a
separate audit task, not evidence of device success. Standard public GitHub
runners are free; do not enable paid runners, raise cache limits or upload
firmware artifacts.

## Acceptance gates, in order

1. **Identity and recovery:** match exact original partition hashes and sizes
   against a verified hardware profile; never bypass checks. Establish safe
   recovery before any device trial. Stock backups, keys, device identifiers
   and camera images remain private. Stop if evidence is missing or unsafe.
2. **Reversible rehearsal:** only with explicit owner approval, verified
   recovery and a separate empty SD card, run a no-flash rehearsal. Never
   modify factory software or the original recording card in this phase.
   Verify video locally with an existing RTSP player, then manual PTZ/calibration,
   motion/PIR, storage, night mode, audio, battery and actual wake behavior.
   Do not claim stable support until measured.
3. **Autonomous patrol:** after gate 2, integrate the due-slot decision at the
   timer wake gate; verify fresh trustworthy time and battery, persist the
   reservation before side effects, prioritize existing motion monitoring and
   bound awake time. Upstream measured roughly 300 s then 900 s wake intervals;
   do not promise an exact minute. Confirm position, continuous recording,
   final file closure and return to #0; distinguish failed/interrupted patrols.
   Validate corrupt/missing storage, clock changes, encoder/motor faults, power
   loss and network/phone closure. No formatting or automatic deletion of
   existing recordings.
4. **Full Android companion:** only after a working no-flash rehearsal;
   authenticated local live view, manual PTZ, SD playback, snapshot, audio,
   motion alerts, battery/night/settings and autonomous scheduled patrol,
   with capability-based controls. Patrol supports configurable dwell (target
   3/5/10/15/20/30/60 s) and sequential saved positions. Return to #0 and
   completion/failure notifications. No mandatory account, paid service,
   subscription or default internet exposure. See [Android scope](ANDROID.md).
5. **Device and release verification:** test day/night, scene changes,
   battery endurance, offline operation, interruptions and recovery; verify
   complete recording and final position before reporting success. No release
   or public install instructions until device-specific gates pass and owner
   explicitly approves. Preserve upstream MIT credits and notices.

## References and retained historical detail

- [Host test report 25 December](HOST_TEST_2026-12-25.md)
- [Stock diagnostic 25 December](STOCK_DIAGNOSTIC_2026-12-25.md)
- Earlier detailed plans retained for engineering reference:
  [ROADMAP](ROADMAP.md), [COMPATIBILITY_PLAN](COMPATIBILITY_PLAN.md),
  [HARDWARE_TEST_PLAN](HARDWARE_TEST_PLAN.md), [INTEGRATION](INTEGRATION.md).
  This file replaces their sequencing and status where they differ.
- [Upstream power notes](https://github.com/openlsc/firmware/blob/main/docs/av100/power.md),
  [wake protocol](https://github.com/openlsc/firmware/blob/main/docs/av100/oslink.md).
- [Licence](../../LICENSE), [NOTICE](../../NOTICE.md),
  [third-party notices](../../THIRD_PARTY_NOTICES.md).

No upstream contact or PR is required for our independent development.
