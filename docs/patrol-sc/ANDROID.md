# Android companion — target capabilities

This is a product design, not an available APK. The reference is the user's
existing smart-camera workflow, not a copied proprietary interface.

## Screens
1. Home: list of paired cameras, connection status, battery, last event.
2. Live: video, fullscreen, quality, microphone/talk, snapshot, recording,
   a compact direction pad and home-position control. Show only confirmed
   device capabilities.
3. Recordings: SD timeline, event list, filter and playback, export with an
   explicitly chosen destination. No implicit deletion.
4. Automation: patrol presets, dwell per point, recurring interval or
   daily time, three reference areas, battery threshold, next estimated
   wake and recent results.
5. Settings: network, time, motion/PIR, night mode, light, audio, video,
   storage, privacy, notifications, diagnostics and updates.

## Connection and notifications

Use local access as the default. Remote use is a target, but does not mean
opening an unauthenticated camera port to the internet. Prefer an owner-run
authenticated relay or an existing private VPN if the firmware supports it;
the actual mechanism requires separate threat model and energy tests.
A no-monthly-fee Android app must not promise always-on remote live view or
instant background notifications without a reachable and authenticated
delivery path. Display delayed/offline events accurately and synchronize
once a connection returns. Autonomous scheduled capture is independent of
the phone; notification delivery is a separate capability.

## UI state contract

Every control has one of: available, unsupported, offline, busy,
permission needed, or unverified. A write is shown as pending until actual
device acknowledgment; no success toast for a transport-only ACK.
Read-only data has timestamp/source; stale values are visibly stale.
Use actual completion and failure outcomes. Provide explicit retry/cancel
where meaningful. Never launch an update or flash without user consent.

## Release gate

Feature matrix signed off after real supported-device tests. Do not copy
vendor logos, artwork or UI. Do not advertise affiliation with Action or
OpenLSC maintainers. Keep the device-side fork and the Android app
independently versioned; only distribute own code and licensed dependencies.
