# SuperVox V2 OBS Bridge Installer Bundle Plan

Date: 2026-06-23

## Goal

SuperVox installer installs the minimal 2ch bridge as part of the SuperVox install flow. The user does not download, manage, or learn a separate bridge product. After installation, the system exposes a device named `SuperVox Bridge` or an approved equivalent.

## Non-Goals

- No virtual mixer.
- No routing control panel.
- No multi-channel device manager.
- No system-audio capture driver.
- No extra product UI beyond normal device selection.

## macOS Plan

Preferred technical path after license clearance:

1. Build or receive a vendor-approved 2ch CoreAudio HAL bridge.
2. Sign and notarize the bridge installer.
3. Install bridge into:

```text
/Library/Audio/Plug-Ins/HAL
```

4. Restart CoreAudio or reboot if the installer requires it.
5. Verify device exists after install.
6. Launch SuperVox Standalone normally.
7. User selects `SuperVox Bridge` as output.

Installer behavior:

- Requires administrator authorization because HAL driver install writes to `/Library`.
- Must fail gracefully if bridge install fails.
- Must not block installing SuperVox app/plugin formats if the bridge step fails.
- Must display a short failure message: bridge install failed, SuperVox still installed, OBS Bridge unavailable.
- Must log exact bridge install result for support.

Signing/notarization:

- macOS package must be signed.
- Any custom BlackHole-derived build must have explicit license permission before signing/notarization under Super Audio / SuperVox identity.
- Bundle identifiers must be unique and must not collide with upstream BlackHole or other devices.

Name conflict avoidance:

- Before installing, enumerate CoreAudio devices.
- If `SuperVox Bridge` already exists, validate bundle identifier/version.
- If another vendor/device has the same name, install should stop and report conflict rather than overwrite.

Uninstall:

- SuperVox uninstaller should offer bridge removal.
- If bridge is independent/vendor-owned, follow vendor uninstaller.
- Manual fallback for HAL-style driver is remove the driver bundle from `/Library/Audio/Plug-Ins/HAL` and restart CoreAudio, but product uninstall should avoid requiring manual terminal work.

## Windows Plan

Preferred commercial path after license clearance:

1. Obtain vendor-approved redistributable 2ch virtual audio cable installer.
2. Include it in the SuperVox installer package.
3. Run with administrator elevation.
4. Reboot if vendor installer requires it.
5. Verify playback and recording endpoints exist after install.
6. SuperVox Standalone selects cable playback/output endpoint.
7. OBS selects cable recording/input endpoint.

Installer behavior:

- Requires administrator permission.
- Must handle driver signing warnings as a release blocker.
- Must not silently continue if Windows blocks driver install.
- If bridge fails, SuperVox installation may complete, but OBS Bridge status is shown as unavailable.

Driver signing:

- Use only a signed driver package from vendor or a properly signed OEM package.
- Do not ship unsigned driver builds.
- Do not modify vendor binaries unless explicitly licensed.

Name conflict avoidance:

- Detect existing endpoint names before install.
- If `SuperVox Bridge` exists, validate it belongs to SuperVox/vendor-approved package.
- If VB-CABLE generic endpoints are used, keep vendor names unless an OEM agreement permits rebranding.

Uninstall:

- SuperVox uninstaller must offer to remove the bridge if SuperVox installed it.
- If vendor requires reboot after uninstall, prompt clearly.
- Do not remove user-installed generic VB-CABLE unless the SuperVox installer installed that exact copy and the license permits removal.

## Failure Behavior

Bridge install failure must leave SuperVox usable:

- Standalone still opens.
- AU/VST3/plugin installation is unaffected.
- Output device list simply does not include `SuperVox Bridge`.
- Quick setup doc tells user Bridge unavailable until install succeeds.

Support log should include:

- OS version.
- Installer version.
- Bridge package version.
- Admin/elevation result.
- Driver install exit code.
- Device enumeration after install.
- Reboot-required flag.

## Verification

Post-install checks:

```bash
system_profiler SPAudioDataType
```

Expected macOS result:

- Device name: `SuperVox Bridge` or approved vendor-visible equivalent.
- Input Channels: 2.
- Output Channels: 2.
- Current SampleRate: 48000.
- Transport: Virtual.

Manual app checks:

1. Open SuperVox Standalone.
2. Select output: `SuperVox Bridge`.
3. Open OBS.
4. Add Audio Input Capture.
5. Select input: `SuperVox Bridge`.
6. Speak into microphone.
7. Confirm OBS meter movement.
8. Confirm no feedback loop.
9. Restart computer if required and verify device persists.

## Release Gate

Do not ship public SuperVox V2 installer with hidden bridge until all are true:

- License permission is in writing.
- Branding/renaming permission is in writing.
- Installer signing/notarization passes.
- Device appears after fresh install.
- Device survives reboot if expected.
- SuperVox Standalone output selection works.
- OBS input selection works.
- End-to-end audio pass is manually confirmed.
- Uninstall behavior is tested.
