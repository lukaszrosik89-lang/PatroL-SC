# Hardware test session — first pass

> Historical design notes. The [current development plan](PLAN.md) supersedes this document's sequencing and status; detailed design remains for reference.

Status: scheduled, no test observations yet. Starting point: original factory
camera, unmodified settings, stock recording card left alone. No firmware
installation or replacement is part of this session.

## Phase 1 — identification and native read-only evidence (15–20 min)
- Confirm model/article and firmware version against the owner-facing settings.
  Record only model and version in project notes; no device IDs, MACs, Wi-Fi
  details, secrets, or home images in GitHub.
- Attempt official authorized Tuya read-only device model / instruction set
  access without re-pairing or resetting. Compare standard automation actions
  to the full supported function model, paying particular attention to PTZ,
  memory positions, patrol schedule and wake state.
- If the account cannot be linked safely, mark the API route blocked;
  no guessing commands or attempting to bypass permissions.

## Phase 2 — sleep and wake characteristics (15–25 min)
- Observe initial idle/sleep behavior and only the named device on the local
  network. Record time to sleep and evidence of wake; do not assume a missing
  ping equals processor shutdown.
- Where official read-only telemetry is available, compare wake state and
  recorded timestamps. With explicit owner approval, test one reversible
  native scheduled action with the vendor app closed, then restore the
  previous setting. A status change alone does not establish that the video
  processor woke. Observe actual result without reactivating the preview early.
- Test duration is bounded; do not poll a sleeping device continuously.

## Phase 3 — feasibility decision (10–15 min)
If native scheduled patrol and position commands exist, prioritize native
integration; verify individually before movement and capture. If only native
wake is available, assess a supported extension that preserves monitoring.
If unavailable, evaluate OpenLSC no-flash rehearsal route based on exact
fingerprint evidence and recovery prerequisites; do not use unmatched builds.
Actual SD writing requires separate approval and a spare card with no
recordings, as well as a tested recovery strategy. No firmware flashing.

## Stop conditions
Uncertain identity, incompatible firmware, battery low, memory card fault,
unavailable authorization, or inability to protect the existing monitoring
configuration. Never force a test through a failed safety gate.

## Output
A capability matrix with VERIFIED / UNVERIFIED / UNSUPPORTED / BLOCKED
labels; measured wake observations (if possible); the next safe technical
decision. The first session is diagnostic, not a promise of a working Android
APK. Full application and native patrol tests continue after this gate.
