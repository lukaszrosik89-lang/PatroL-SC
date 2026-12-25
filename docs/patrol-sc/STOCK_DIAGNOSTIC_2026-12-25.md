# Stock firmware diagnostic — 25 December 2026

Scope: one owner-authorized LSC Smart Solar Outdoor PTZ Camera running factory V1.0.0 (6.10.42). Physical article number and partition fingerprint are not yet independently verified. This is a limited observation, not a compatibility guarantee. No vendor firmware, keys, account details, camera images, network addresses, identifiers or raw logs are included.

## Measurements

| Capability | Result | Interpretation |
|---|---|---|
| Local IP connectivity | VERIFIED: ping replies | Network presence, not proof of control or CPU wake |
| Factory app live view | VERIFIED with owner | Existing normal operation preserved |
| Standard web/RTSP ports | NOT AVAILABLE in tested awake session | TCP 80/443/554/8000/8080/8554 refused or timed out; no stock RTSP endpoint confirmed |
| Tuya LAN TCP transport | VERIFIED: 6668 open during live view | Closed/timed out in earlier idle observations; transport is not equivalent to functionality |
| Authorized Tuya account link | VERIFIED via Home Assistant QR using existing account | Device record matched, LAN key available, no separate developer account, no paid subscription |
| Authorized cloud function metadata | UNVERIFIED: empty function/status model from sharing SDK | Cannot infer absence of underlying firmware functions |
| LAN status query | BLOCKED in tests | TinyTuya 3.3/3.4/3.5 did not return authenticated status; a single later 3.4 retry also failed. Version 3.2 attempt was stopped before completion |
| Passive device advertisement | NOT OBSERVED | 30 s, UDP 6666/6667/7000, filtered to target, no outgoing packets; no version inferred |
| Native preset/patrol/read-only power model | UNVERIFIED | Vendor scene UI does not expose positioning or a patrol action; no device commands written |
| SD rehearsal / firmware replacement | NOT TESTED | No SD writes, no reset, no firmware installation |

Sessions were bounded and stopped after the last passive test. A temporary loss of Internet during testing was reported and the owner confirmed normal stock live view recovered. No configuration change, PTZ movement or recording operation was performed. There is no evidence that the present LAN approach supplies a complete camera interface or can execute autonomous patrol.

## Decision

Prioritize OpenLSC-based local firmware and camera-native scheduling over repeated attempts to use the factory Tuya LAN protocol. Keep stock API as an optional compatibility path, not the primary architecture or a claim that the hardware supports it.

1. Reconfirm exact physical model and stock partition fingerprint. Compare against upstream [issue #15](https://github.com/openlsc/firmware/issues/15) and current supported board definitions. Unknown/mismatched fingerprints are a hard stop, not an invitation to bypass the guard.
2. Keep the existing installation and original SD card untouched. Establish recovery prerequisites and a verified no-flash SD rehearsal compatible with the exact model. Separate owner approval required for any card write; no flash or reset implied.
3. Continue host-only C scheduler and durable reservation/commit tests, then integrate the timer wake decision only after compatibility is demonstrated. Preserve existing PIR, sleep, low battery, recording and PTZ safety interlocks.
4. Only after a verified rehearsal, test the baseline OpenLSC camera functions independently (PIR, live, manual PTZ, SD recording, night/audio, power and return to stock) before adding patrol.
5. The Android companion remains a full camera UI; use authenticated local transport and capability gates. No mandatory paid subscription, no promise of factory feature parity until each feature passes real tests.

Upstream remains the basis. No claim of tested autonomous scheduling, no public binary or installation procedure, and no upstream PR until real device evidence and a human-reviewed contribution.

AI-assisted documented diagnostic; all device-specific secrets excluded.
