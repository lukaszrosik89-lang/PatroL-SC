# PatroL-SC / PatroL-SmartCamera — development scope

> Historical design notes. The [current development plan](PLAN.md) supersedes this document's sequencing and status; detailed design remains for reference.

Status: experimental, no releases, no device compatibility claims. After the [stock diagnostic](STOCK_DIAGNOSTIC_2026-12-25.md), on-camera autonomy is the primary direction; factory Tuya LAN is optional and unverified. OpenLSC is a frozen source baseline, not a dependency for future changes. [Independent compatibility plan](COMPATIBILITY_PLAN.md). This is an independent fork of OpenLSC; upstream credits, MIT licence and third-party notices are retained. The official vendor application and firmware are separate products.

## Product goal

A complete, straightforward local smart-camera companion, with Polish Android UI and scheduled patrol as a distinguishing feature. It must not be a patrol-only utility. Capability-dependent controls must be hidden or clearly disabled when not supported.

## Feature matrix (target, not verified)

| Area | Target | Upstream evidence / remaining work |
|---|---|---|
| Live view | Stream, quality selection, fullscreen, snapshot | RTSP available in OpenLSC; Android player, reconnect and snapshots need tests |
| Manual PTZ | Direction, stop, calibration, position validity and saved spots | AV100 motor support exists; UI and confirmed positions require hardware tests |
| Recordings | SD event playback, snapshots, local export and manual clips | Event recording exists; playback/export/manual continuous patrol clip need verification |
| Audio | Listen, talk, volume | Upstream RTSP audio/backchannel; hardware and Android tests required |
| Motion | PIR, motion/person detection, sensitivity, event history | Upstream partial; no unsupported detection claims |
| Settings | Battery, charging, low-power, time, night/IR, lights, alarms, privacy | Only expose supported settings; prevent accidental configuration changes |
| Notifications | Events and completed / failed patrols | Local event handling; reliable Android background notifications when delivered require test |
| Patrol | Interval or time; configurable dwell 3/5/10/15/20/30/60 s; capture continuous video and return to #0 | New feature, exact dwell support TBD; independently validate each transition and final clip |
| Orientation | Three static reference regions, day/night, confidence and freshness; stop on uncertain match | Prototype host tests only; needs real samples and resource evaluation |
| Security | Authenticated local controls; no default internet exposure; no vendor keys | Design and audit before remote use |
| Device setup | Simple supported onboarding, read-only diagnostics and capability gating | No automatic firmware changes, device reset or pairing without explicit owner approval |

## Stages and acceptance gates

1. Preserve exact upstream base `6f00c76f36d4f551043b5bc91c2652c593acf2ef`. Do not modify upstream or main. Run source/host checks without GitHub Actions until free storage permits.
2. Stage A: test stock API and actual native wake capabilities read-only. For 3225730 firmware 6.10.42, upstream issue #15 reports four unmatched stock partition fingerprints and one SD rehearsal success. Do not waive fingerprint checks. No firmware or SD writes during stock diagnosis. No stock backup, Wi-Fi secret, device identifiers or camera images in this repo.
3. Stage B: independently establish exact model/fingerprint compatibility and a safe no-flash rehearsal; develop our own compatible patch only from verified evidence, without waiting for upstream. Stock diagnostic confirmed an awake LAN port and account authorization, but no authenticated status or preset/patrol controls. Characterize existing sleep, clock, motion, motor and recording interfaces. Upstream describes fixed 5-minute then 15-minute deep-sleep wakes; not yet verified on the factory unit. Preserve the stock API path as optional, without repeated blind polling.
4. Stage C: host scheduler and durable journal now implemented and host tested in experimental/patrol-sc. Continue explicit schedule revision migration, actual device storage durability tests, motion priority and bounded timeouts before firmware integration. Timer wake can be late; do not promise exact minute. Separate failed and completed notifications; no success until physical recording and return confirmed.
5. Stage D: device integration on an explicitly approved separate SD card in a no-flash rehearsal only after exact hardware/version compatibility and safe recovery have been assessed. SD rehearsal is experimental; it must not change the original recording card.
6. Stage E: paired Android UI and tested connection; use owner-only authentication and local transport. Work with the camera's native capabilities rather than simulating taps in the vendor app. No paid service or mandatory subscription.
7. Stage F: function-by-function real hardware tests, battery endurance, day/night, rain/scene changes, network interruptions, phone closed, and safe recovery. Publish no binaries or installation instructions before verification and explicit release approval.

## Upstream references
- [Power policy](https://github.com/openlsc/firmware/blob/main/docs/av100/power.md)
- [Protocol and measured wake timings](https://github.com/openlsc/firmware/blob/main/docs/av100/oslink.md)
- [Reported stock 6.10.42 compatibility issue](https://github.com/openlsc/firmware/issues/15)
- [Contribution rules](https://github.com/openlsc/firmware/blob/main/CONTRIBUTING.md)

No upstream PR is proposed at this stage. Later upstream contributions require focused changes, tests and a human DCO sign-off. AI assistance must be disclosed honestly. No vendor firmware distribution or shared secrets.
