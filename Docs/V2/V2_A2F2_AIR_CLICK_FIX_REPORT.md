# Super Vox V2 A2-F2 Air Click Fix Report

Date: 2026-06-22
Branch: supervox-v2-dev

## Scope

A2-F2 fixes the high-frequency click artifact reported when Air is enabled, while preserving the accepted A2-F Air tone and intensity.

Protected scope:
- No UI, preset, parameter ID, Special FX sound, Space, Limiter, Tube, Tape, or main Compressor retuning.
- No rollback of the A2-F two-zone Air design.
- No global Air intensity reduction.

## Root Cause

The failure was not caused by nonfinite samples, crashes, block reset behavior, UI/preset state, or Special FX.

The primary click source was the A2-F strong high-air additive path. With Air enabled, very short 10 kHz+ bursts could be magnified by the high-air band plus sheen path before the hidden de-esser had a chance to treat only sibilance-band excess. Air Off removed this high-air additive path, which matched the user symptom.

A secondary discontinuity risk was found in the hidden Air-linked De-Esser: its split-band attenuation used an instantaneous reduction target. That did not create a crash or full-band clamp, but it could make event correction too abrupt at the exact high-frequency edge.

Pre-fix focused probe evidence during the investigation:
- `v2_a2f2_air_click_probe=FAIL`
- `click_pass=0`
- `all_finite=1`
- `boundary_pass=1`
- `air_strength_pass=1`
- `deess_event_pass=1`
- `transient_pass=1`
- Representative failing high-air burst: `air100_highair_high_jump` about `0.04149`, `air100_highair_boundary_jump` about `0.03184`, with high-air retention still about `12.75 dB`.

## Fix

Files changed for A2-F2:
- `Source/DSP/SuperDSPBase.h`
- `Source/DSP/SuperDSPBase.cpp`
- `CMakeLists.txt`
- `Tools/v2_a2f2_air_click_probe.cpp`
- `Tools/v2_a2f2_air_click_listening_render.cpp`
- `Tests/V2_A2F2_AirClick_UserAudio/Listening_Package/`

DSP changes:
- Added a per-channel Air click guard envelope in `processAirExciter`.
- The guard only acts on very short spike-over-envelope events in the high-air additive contribution.
- The guard affects only the high-air additive term, not the dry signal, not vocal body/mids, and not the mid-air presence path.
- The guard does not reduce static Air targets, EQ curves, or Air 100 intensity.
- Added per-sample reduction smoothing in the hidden Air-linked De-Esser.
- Hidden de-ess remains split-band and event-based; it does not perform full-band gain reduction.

Probe/listening additions:
- Added `SuperVoxV2A2F2AirClickProbe`.
- Added `SuperVoxV2A2F2AirClickListeningRenderer`.
- Generated A2-F2 listening package with Air Off, Air 50, Air 100, AI Natural Air 100, synthetic sibilant/non-sibilant/high-air burst material, user audio renders, and previous A2-F references where available.

## Air Intensity

Air intensity was not intentionally reduced.

Post-fix A2-F Air probe:
- `air100_high_delta_db=8.0016`
- `air100_ultra_delta_db=8.6417`
- `air100_air_over_sibilance_db=9.8905`
- `air_response_pass=1`

Post-fix A2-F2 click probe high-air retention:
- block 32: `highair_retention_db=12.595216`
- block 64: `highair_retention_db=12.587044`
- block 128: `highair_retention_db=12.580667`
- block 256: `highair_retention_db=12.415446`

Conclusion: Air 100 remains strong and clearly present in 10 kHz+ content. The fix only trims click-prone micro-spikes.

## Hidden De-Esser Behavior

Hidden Air-linked De-Esser behavior after A2-F2:
- Still Air-linked.
- Still event-based.
- Still split-band/sibilance-band only.
- No sustained clamp added.
- No broad full-band RMS reduction added.
- Reduction control is now smoothed per sample to avoid abrupt event correction.

Relevant probe results:
- A2-F2 click probe: `sibilance_band_delta_db` around `-1.21 dB` to `-1.24 dB`.
- A2-F Air probe: `air100_sibilance_delta_db=-1.8889`, `hidden_deess_pass=1`.
- Non-sibilant transient preservation remained within probe limits.

## Validation

Build:
- Command: `make -C Builds/Mac -j8`
- Result: PASS
- Final targets included `SuperVox_AU`, `SuperVox_VST3`, `SuperVox_Standalone`, `SuperVoxV2A2F2AirClickProbe`, and `SuperVoxV2A2F2AirClickListeningRenderer`.

AU validation:
- Command: `auval -v aufx SVox SuAu`
- Result: PASS
- Final line: `AU VALIDATION SUCCEEDED.`

A2-F2 click probe:
- Command: `Builds/Mac/SuperVoxV2A2F2AirClickProbe`
- Result: PASS
- Summary:
  - `all_finite=1`
  - `click_pass=1`
  - `boundary_pass=1`
  - `air_strength_pass=1`
  - `deess_event_pass=1`
  - `transient_pass=1`
  - `v2_a2f2_air_click_probe=PASS`

A2-F Air probe:
- Command: `Builds/Mac/SuperVoxV2A2FAirBlackboxDeEssProbe`
- Result: PASS
- Summary:
  - `air_response_pass=1`
  - `hidden_deess_pass=1`
  - `music_ai_pass=1`
  - `v2_a2f_air_blackbox_deess_probe=PASS`

Low-buffer validation:
- Command: `Builds/Mac/SuperVoxLowBufferProbe`
- Result: PASS by exit code 0; this probe is silent on success.
- Command: `Builds/Mac/SuperVoxLowBufferRealtimeStressProbe`
- Result: PASS
- Summary:
  - `low_buffer_realtime_stress_probe=PASS`
  - no nonfinite samples reported in stress scenarios
  - previous failing `noisy_music_assist` and `extreme_music_assist` scenarios now pass at tested block sizes

Regression probes:
- `Builds/Mac/SuperVoxV2A2DMusicAiProbe`: PASS
- `Builds/Mac/SuperVoxV2A2EMusicDeEssMuteUiProbe`: PASS

Whitespace:
- Command: `git diff --check`
- Result: PASS

Listening package:
- Path: `Tests/V2_A2F2_AirClick_UserAudio/Listening_Package`
- File count: 73

## Known Listening Risks

Machine checks pass, but user listening is still required.

Areas to check by ear:
- Air 100 should remain intense and penetrating.
- 10 kHz+ air should remain present after hidden de-ess events.
- S/T/SH events should lose click/sharpness without lisp.
- Non-sibilant attacks should not become dull.
- No post-event clamp or pumping should be audible.

## Final Status

A2-F2 is implemented and verified at the required engineering gates. Listening approval is not claimed.
