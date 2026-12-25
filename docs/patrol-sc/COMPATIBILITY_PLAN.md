# Independent hardware compatibility work

OpenLSC is a frozen starting point, not a dependency for future feature work.
PatroL-SC owns its own compatibility analysis, tests and patches on its
development branch, with the original upstream credit and licence retained.

## Current decision
The factory diagnostic did not establish a working local device-control API.
Do not repeat uncontrolled polling or infer motor/patrol capabilities from
an open TCP port. Stock device software remains untouched. Generic model name
and factory version 6.10.42 were observed; exact physical model and partition
fingerprints are not independently established.

## Own engineering gates (in order)
1. Identify physical article number, board revision and unmodified firmware
   version from owner-visible label and existing documented device information.
2. Review the frozen OpenLSC AV100 support and its fingerprint guard. Build a
   host test fixture for matching/rejecting exact model and partition identities.
   Do not add a fingerprint based on the marketing name or version string alone.
3. Establish an authorized, read-only means of obtaining the required original
   fingerprint evidence and prove recovery prerequisites. Actual device data
   remains local, never upload stock dumps, credentials or other identifying
   details to this public fork. If safe read-only evidence is unavailable,
   stop hardware work; keep simulator and app work independent.
4. Implement our own compatible board definition/patch only if the evidence
   establishes it. Test positive and negative host fixtures; preserve the
   checksum guard. Review boot and rollback behavior against the frozen code.
5. With specific owner approval, an independent empty SD card and a verified
   recovery path, perform a no-flash rehearsal. No changes to the original
   card, no flash, no reset, no distribution of vendor firmware.
6. Verify existing live video, manual PTZ, SD recording, PIR, power, night and
   audio before introducing local patrol. Then integrate the host schedule
   decision and journal with actual timer wake, recording and position
   confirmation; require tests with phone closed, network interruption, low
   battery, corrupt/missing storage and power loss.

For scheduling we can progress immediately: the journal and POSIX reference
adapter are host-only. Their storage durability assumptions must be validated on
the actual device before use. Android UI can be designed and developed against
capability contracts with simulated hardware before real integration.

## Implemented host evidence gate

`experimental/patrol-sc/compat_check.py` compares only an explicitly supplied local JSON evidence manifest (size and SHA-256 for SPL, DTB, KERNEL, APP2) with the frozen `compose.py` baseline without importing it. It reports match/mismatch per partition and never writes an image or authorizes boot or flashing. Nine synthetic unit tests plus positive/negative comparison with the frozen source pass. Actual owner fingerprints remain unknown; no new board profile is approved.

## Reported 6.10.42 profile (25 December 2026)

[OpenLSC issue 15, one-device report](https://github.com/openlsc/firmware/issues/15#issuecomment-8041398381) describes a rehearsal on article 3225730, including four SHA-256 values and a changed ISP file name. It reports RTSP and MQTT, but not verified restore, battery behaviour, night/IR, or full PTZ. The checker now recognizes the reported complete tuple (using the frozen partition size table) and emits `REPORTED_6.10.42_MATCH` with exit code 3, not success. Mixed tuples, altered sizes, or unknown hashes remain unverified. This profile is **not** authorized in the composer. The original verified stock allowlist is unchanged. Before preparing any rehearsal artifact, confirm the physical label, independently obtain local evidence and review recovery and the rehearsal's complete write paths. No request to or dependency on upstream.
