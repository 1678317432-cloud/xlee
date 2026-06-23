# SuperVox V2 OBS Bridge Minimal Tech Plan

Date: 2026-06-23

## Goal

Add a minimal 2-channel audio bridge path for SuperVox V2:

```text
Microphone -> SuperVox Standalone processing -> SuperVox Bridge -> OBS Audio Input Capture
```

This plan deliberately excludes virtual mixer UI, multi-app routing, system-audio capture, plugin hosting, and multi-channel virtual soundcard behavior.

## MVP Behavior

- User installs SuperVox.
- Installer also installs a simple 2ch bridge if licensing/permission is cleared.
- User opens SuperVox Standalone.
- User selects input device: microphone or audio interface.
- User selects output device: `SuperVox Bridge`.
- User opens OBS.
- User adds `Audio Input Capture`.
- User selects `SuperVox Bridge`.
- OBS receives the processed stereo output from SuperVox.

## SuperVox Standalone Requirements

- No DSP changes.
- No APVTS changes.
- No preset changes.
- No plugin-format changes.
- No additional routing UI for MVP.
- Existing Standalone output-device selection is enough if it can target the bridge device.
- Optional separate monitor output can be planned later, but must not delay MVP.

## Device Requirements

- 2 channels.
- 48 kHz preferred default.
- Stereo output from SuperVox appears as stereo input in OBS.
- Low enough latency for live streaming.
- No default feedback loop.
- No visible bridge control panel required.
- User-facing device name should be one of:
  - `SuperVox Bridge`
  - `SuperVox Virtual Mic`
  - `SuperVox OBS Bridge`

## macOS Candidate Architecture

Candidate: customized BlackHole 2ch, pending commercial permission.

Technical shape:

- Build 2ch-only CoreAudio HAL driver.
- Use unique bundle identifier, for example `com.superaudio.supervox.bridge`.
- User-visible device name: `SuperVox Bridge`.
- Install driver bundle to `/Library/Audio/Plug-Ins/HAL`.
- Restart CoreAudio or reboot if required by installer flow.
- Verify with `system_profiler SPAudioDataType` or CoreAudio enumeration.

Why this fits technically:

- BlackHole supports 2-channel builds.
- BlackHole supports custom channel count, latency, device visibility, input/output behavior, and sample rates.
- BlackHole supports app-to-app route: sending app output to BlackHole, receiving app input from BlackHole.

Blocker:

- BlackHole is GPL-3.0 by default; closed commercial SuperVox needs explicit non-GPL/commercial license permission before bundling or shipping.

## Windows Candidate Architecture

Candidate: VB-CABLE with vendor permission / volume licensing, or another OEM-licensable Windows virtual cable.

Technical shape:

- Include vendor-approved cable installer in SuperVox installer.
- Run driver installation with administrator elevation.
- Reboot if required by vendor installer.
- Detect playback/recording endpoint after install.
- In SuperVox Standalone, user selects the cable playback/output endpoint.
- In OBS, user selects the cable recording/input endpoint.

Blocker:

- Hidden/rebranded bundled distribution requires explicit vendor approval. VB-Audio allows VB-CABLE distribution under stated donationware/visibility conditions, but SuperVox's desired hidden branded bridge requires a clearer OEM agreement.

## Current SuperVox State

Current V2 worktree:

```text
/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/SuperVox_V2_DEV_FROM_V1_1.0.0
```

The current generated Standalone app exists:

```text
Builds/Mac/SuperVox_artefacts/Release/Standalone/Super Vox.app
```

Its bundle identifier is:

```text
com.superaudio.supervox
```

It includes microphone permission text:

```text
Super Vox needs microphone access to process your live voice in Standalone mode.
```

No bridge-specific code change is needed for MVP unless the Standalone wrapper fails to expose output-device selection to the user.

## Current Machine Status

Detected by `system_profiler SPAudioDataType` on 2026-06-23:

- `SuperVox Bridge`: absent.
- `BlackHole`: absent.
- `VB-CABLE`: absent.
- OBS installed at `/Applications/OBS.app`.
- Local virtual devices present:
  - `Pro Tools Audio Bridge 2-A` - 2 input / 2 output, 48 kHz.
  - `Pro Tools Audio Bridge 2-B` - 2 input / 2 output, 48 kHz.
  - `OrayVirtualAudioDevice` - 2 input / 2 output, 48 kHz.
  - `WeMeet Audio Device` - 2 input / 2 output, 48 kHz.

These local devices can be useful as manual route stand-ins, but they are not SuperVox bundling candidates.

## POC Steps

### POC A: If BlackHole/SuperVox Bridge is installed later

1. Enumerate audio devices:

```bash
system_profiler SPAudioDataType
```

2. Confirm `SuperVox Bridge` is present with 2 input and 2 output channels at 48 kHz.
3. Launch SuperVox Standalone.
4. Select microphone/audio interface as input.
5. Select `SuperVox Bridge` as output.
6. Launch OBS.
7. Add Audio Input Capture.
8. Select `SuperVox Bridge`.
9. Speak into the mic and confirm OBS meter receives processed audio.
10. Check for no feedback loop, no crash, and acceptable latency.

### POC B: Local stand-in only

If using `Pro Tools Audio Bridge 2-A` only as a local stand-in:

1. Do not describe it as SuperVox Bridge.
2. Use it only to prove the generic app-output-to-OBS-input path.
3. Document it as local-only and non-redistributable.
4. Still require real SuperVox Bridge licensing before product shipment.

## Completion Criteria For MVP

- Commercial/license permission is recorded.
- Bridge installer is bundled or called by SuperVox installer.
- Device appears after install as `SuperVox Bridge` or approved equivalent.
- SuperVox Standalone can select it as output.
- OBS can select it as input.
- Processed audio reaches OBS meter.
- 48 kHz works.
- Stereo works.
- No feedback loop by default.
- Uninstall removes the bridge or clearly offers bridge removal.
