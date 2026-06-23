# SuperVox V2 OBS Bridge Minimal License Report

Date: 2026-06-23

Scope: minimal hidden 2-channel app-to-OBS audio bridge bundled with SuperVox. This is not an AI Console, virtual mixer, routing platform, system-audio capture product, or multi-channel virtual soundcard manager.

## Decision

Best macOS technical POC candidate: BlackHole 2ch customized as a 2-channel SuperVox Bridge, but only after commercial/non-GPL license permission from Existential Audio.

Best Windows commercial candidate: VB-CABLE, but only if SuperVox follows VB-Audio distribution/licensing rules or buys volume/professional licensing. VB-CABLE can be distributed with another product under stated conditions, but hiding/rebranding it as SuperVox Bridge needs explicit permission.

Commercial bundle readiness today: NEED PERMISSION.

Do not bundle GPL BlackHole into closed commercial SuperVox without legal clearance.

## Sources Checked

- BlackHole official repository and README: https://github.com/ExistentialAudio/BlackHole
- BlackHole GPL/license text and branding notice: https://github.com/ExistentialAudio/BlackHole/blob/master/LICENSE
- VB-Audio VB-CABLE product page: https://vb-audio.com/Cable/
- VB-Audio licensing/distribution page: https://vb-audio.com/Services/licensing.htm
- Virtual Audio Cable product page: https://vac.muzychenko.net/en/
- Virtual Audio Cable license text: https://vac.muzychenko.net/en/license.txt
- Virtual Audio Cable purchase page: https://vac.muzychenko.net/en/purchase.htm

## Candidate Matrix

| Candidate | OS | Official source | License | Redistribute bundled with commercial SuperVox? | Silent/embed installer? | Admin permission needed? | Reboot needed? | Expected device name | Rename/brand as SuperVox Bridge? | Sample rates | Channels | Uninstall method | Risks |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| BlackHole 2ch | macOS | https://github.com/ExistentialAudio/BlackHole | GPL-3.0 by default; README says non-GPL projects need a license from Existential Audio | NEED PERMISSION | NEED PERMISSION; technical installer flow exists, but commercial bundling must be licensed | YES, installs CoreAudio HAL driver under `/Library/Audio/Plug-Ins/HAL` | Installer says restart when prompted; manual install can restart CoreAudio | `BlackHole 2ch` or customized build name | NEED PERMISSION; source supports renaming constants, but license/branding clearance is required | Official README lists 8 kHz through 768 kHz and custom sample-rate constants | Official README supports 2, 16, 64, 128, 256 channel builds; use 2ch only | Official uninstaller or remove HAL driver and restart CoreAudio | GPL contamination risk for closed SuperVox, trademark/branding restrictions, macOS package signing/notarization required |
| VB-CABLE | macOS / Windows | https://vb-audio.com/Cable/ | Donationware; professional/volume licensing rules apply | YES / NEED PERMISSION depending model. VB-Audio states VB-CABLE package may be distributed or embedded with another app if donationware model remains visible; professional hidden deployment needs paid volume licensing | YES / NEED PERMISSION; VB-Audio explicitly mentions embedded/silent installation for VB-CABLE under conditions | YES on Windows; macOS package installer likely requires admin | Windows page says reboot after install/uninstall; macOS page lists regular package in DMG | `VB-CABLE`, `CABLE Input`, `CABLE Output` depending platform | NEED PERMISSION. Hidden/rebranded SuperVox Bridge conflicts with requirement that users can identify VB-CABLE origin/donationware unless VB-Audio grants a custom/OEM deal | VB-CABLE page does not publish full list in checked page; Hi-Fi Cable supports up to 384 kHz, but that is a different product | Simple virtual cable; intended for connecting two applications | Vendor uninstaller/package uninstall; Windows reboot after uninstall | Donationware visibility may conflict with hidden bundled UX; additional VB-CABLE A+B/C+D cannot be bundled; branding/OEM needs vendor approval |
| Virtual Audio Cable (VAC) | Windows | https://vac.muzychenko.net/en/ | Commercial shareware with Home/Business licenses | NEED PERMISSION for broad SuperVox bundling. Business license allows commercial use per copy, but full package copies are backup-only; trial can be bundled but commercial use prohibited | UNKNOWN / NEED PERMISSION | YES, Windows audio driver install | likely YES/UNKNOWN; validate with vendor installer | VAC cable devices, vendor-defined | NEED PERMISSION / UNKNOWN | Product supports virtual cables for audio streams; exact sample-rate list not confirmed in checked source | configurable virtual cables; not scoped to hidden 2ch only by default | Vendor uninstaller | Per-seat licensing and redistribution restrictions make it awkward for frictionless SuperVox installer bundling |
| Pro Tools Audio Bridge 2-A | macOS local-only stand-in | Installed on current machine | Avid product, not a redistributable SuperVox dependency | NO for SuperVox bundling unless Avid/OEM agreement exists | NO | already installed locally | N/A | `Pro Tools Audio Bridge 2-A` | NO | current machine reports 48 kHz | 2 in / 2 out | Avid/Pro Tools uninstall | Good local functional stand-in, bad product dependency |

## Selected POC Candidate

For SuperVox V2 product planning, select BlackHole 2ch as the macOS POC candidate because it is technically closest to a minimal 2ch hidden bridge and supports customized channel count, device name, input/output visibility, latency, and sample-rate constants.

This is a technical POC selection only. It is not a commercial redistribution approval.

For Windows, select VB-CABLE as the first commercial-discussion candidate because VB-Audio publishes explicit distribution and volume-licensing language for VB-CABLE. A hidden/rebranded SuperVox Bridge still needs vendor permission or an OEM agreement.

## Current Machine Probe

Command used:

```bash
system_profiler SPAudioDataType
ls -la /Library/Audio/Plug-Ins/HAL
mdfind 'kMDItemCFBundleIdentifier == "com.obsproject.obs-studio"'
```

Result:

- `SuperVox Bridge`: not installed.
- `BlackHole`: not installed.
- `VB-CABLE`: not installed.
- OBS exists at `/Applications/OBS.app`.
- Installed virtual/bridge-like devices include `Pro Tools Audio Bridge 2-A`, `Pro Tools Audio Bridge 2-B`, `Pro Tools Audio Bridge 16`, `Pro Tools Audio Bridge 32`, `Pro Tools Audio Bridge 64`, `Pro Tools Audio Bridge 6`, `OrayVirtualAudioDevice`, and `WeMeet Audio Device`.
- Current default sample rate for the detected bridge-like devices is 48 kHz.

Because no target SuperVox/BlackHole/VB-CABLE bridge is installed, end-to-end SuperVox -> Bridge -> OBS audio was not claimed.

## Permission Request Draft: Existential Audio / BlackHole

Subject: Commercial license request for bundled 2ch SuperVox OBS Bridge based on BlackHole

Hello Existential Audio team,

We are developing SuperVox, a commercial AI live-streamer voice optimizer. We would like to license a minimal 2-channel macOS virtual audio bridge based on BlackHole for a bundled installer flow.

Intended behavior:

- SuperVox Standalone outputs processed stereo audio to a hidden/simple virtual device.
- OBS receives that device as an audio input.
- No mixer UI, no multi-app router, no system audio capture, and no multi-channel product.
- Desired public device name: `SuperVox Bridge` or `SuperVox OBS Bridge`.

Could you confirm whether you offer a commercial/non-GPL license that permits:

- redistribution inside a paid SuperVox installer,
- custom device/driver naming and bundle identifiers,
- signing/notarization under our developer account or an agreed process,
- silent or bundled install/uninstall steps,
- 2-channel-only configuration at 48 kHz preferred,
- use in both trial and paid versions of SuperVox?

Please also share pricing, attribution requirements, trademark requirements, and any technical constraints for a customized build.

Thank you.

## Permission Request Draft: VB-Audio / VB-CABLE

Subject: OEM/distribution permission request for SuperVox bundled OBS Bridge

Hello VB-Audio team,

We are developing SuperVox, a commercial AI live-streamer voice optimizer. We would like to evaluate VB-CABLE as the bundled 2-channel bridge between SuperVox Standalone and OBS.

Intended behavior:

- SuperVox Standalone outputs processed stereo audio to a simple virtual cable.
- OBS receives that virtual cable as an audio input.
- No mixer UI, no multi-routing, no system-audio capture.
- Desired user-facing name: `SuperVox Bridge` or `SuperVox Virtual Mic`.

Could you confirm the licensing and technical terms for:

- bundling VB-CABLE with a commercial SuperVox installer,
- silent or embedded installation,
- volume/professional licensing for end users who should not manage separate donationware payment,
- whether the device can be renamed/rebranded or co-branded,
- uninstall requirements,
- Windows and macOS support and signing requirements?

If rebranding is not allowed, please confirm the exact attribution and user-visible donationware/license wording required.

Thank you.

## Permission Request Draft: Virtual Audio Cable

Subject: Redistribution/OEM license request for bundled SuperVox OBS Bridge

Hello,

We are developing SuperVox, a commercial AI live-streamer voice optimizer. We need a minimal 2-channel Windows virtual audio cable so SuperVox Standalone can send processed audio to OBS.

Could you confirm whether Virtual Audio Cable can be licensed for OEM redistribution inside the SuperVox installer, including:

- per-user or volume licensing,
- silent install/uninstall,
- custom device naming such as `SuperVox Bridge`,
- driver signing requirements,
- use in trial and paid versions,
- required attribution and EULA terms?

Thank you.
