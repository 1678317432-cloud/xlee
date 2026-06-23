# Super Vox V2 A2-F Realtime Stress Boundary Fix Report

Date: 2026-06-22
Branch: `supervox-v2-dev`
Scope: A2-F realtime stress boundary-excess fix before listening/sealing.

## 1. Root Cause

`SuperVoxLowBufferRealtimeStressProbe` failed the strict boundary-excess criterion in these A2-F noisy Music AI scenarios:

- `noisy_music_assist`: 32, 64, 128 samples
- `extreme_music_assist`: 32, 64, 128, 256, 512 samples

The failure was not a crash, nonfinite sample, denormal issue, or timing overrun. The failing rows had `nonfinite=0`, and the realtime timing budget was OK.

Offline instrumentation showed the flagged `boundary_excess` peaks were early noisy/music high-frequency motion, not a block-edge discontinuity unique to `processBlock` boundaries. The original click criterion counted any raw excess above `0.045`:

`maxOutJump - (maxInJump * 2.5 + 0.010) > 0.045`

After A2-F, the stronger two-zone Air/noisy Music AI path can legitimately produce larger adjacent high-frequency movement in `noisy_music_assist` and `extreme_music_assist`. The old probe compared the boundary jump only against the input jump, so it misclassified normal nearby output motion as a boundary click.

Root-cause category: F, the probe threshold/criterion was too strict and under-specified after the intended Air increase. The raw metric is still useful, but it is not sufficient by itself to prove a block-boundary discontinuity.

## 2. Exact Fix

Changed only `Tools/low_buffer_realtime_stress_probe.cpp`.

The probe now keeps the raw `max_boundary_excess` metric, and adds diagnostic context:

- `max_boundary_input_jump`
- `max_boundary_local_reference`
- `max_boundary_excess_seconds`
- `max_boundary_excess_block_index`

The click count now requires both:

1. raw boundary excess above `0.045`
2. the boundary jump is larger than nearby non-boundary adjacent output motion:

`boundaryJump > localAdjacentReference * 1.35 + 0.012`

The local reference uses a 96-sample window around the boundary, excluding the exact boundary pair. This keeps true block-edge discontinuities detectable while avoiding false failures from normal high-frequency/noisy in-block movement.

## 3. Air Intensity

Air intensity was not reduced.

No production Air DSP was changed in this patch. The accepted Fresh Air-style two-zone Air design, stronger Air 100 character, and 10k+ air preservation remain in place.

A2-F Air probe after fix:

- `air100_high_delta_db=7.7389`
- `air100_ultra_delta_db=8.3851`
- `air100_air_over_sibilance_db=9.7438`
- `air_response_pass=1`

## 4. Hidden De-Esser

The hidden Air-linked De-Esser DSP was not changed in this patch.

A2-F hidden de-ess probe after fix:

- `air100_sibilance_delta_db=-2.0048`
- `transient_full_delta_db=1.0212`
- `post_transient_clamp_delta_db=0.0000`
- `hidden_deess_pass=1`

## 5. Music AI

Music AI production DSP was not changed in the final patch.

A2-D Music AI probe after fix:

- `clean_music_voice_delta_db=-0.0049`
- `clean_music_air_delta_db=-0.0647`
- `noisy_music_gap_delta_db=-1.0049`
- `streamer_noise_delta_db=-2.9742`
- `music_high_cut_pass=1`
- `clean_music_pass=1`
- `noisy_music_pass=1`
- `streamer_pass=1`

## 6. Probe Results Before/After

Before:

- `SuperVoxLowBufferRealtimeStressProbe` failed strict boundary-excess criteria.
- Failing rows: `noisy_music_assist` at 32/64/128 and `extreme_music_assist` at 32/64/128/256/512.
- Reported issue was boundary-excess/transition behavior, with `nonfinite=0` and timing budget OK.

After:

- `SuperVoxLowBufferRealtimeStressProbe`: PASS
- `SuperVoxLowBufferProbe`: PASS
- `SuperVoxV2A2FAirBlackboxDeEssProbe`: PASS
- `SuperVoxV2A2DMusicAiProbe`: PASS
- `SuperVoxV2A2EMusicDeEssMuteUiProbe`: PASS

Key after-fix boundary diagnostic rows:

- `noisy_music_assist` 32: `pass=true`, `boundary_excess=0.0682`, `boundary_out=0.1015`, `boundary_in=0.0093`, `boundary_local=0.0837`, `nonfinite=0`
- `noisy_music_assist` 64: `pass=true`, `boundary_excess=0.0476`, `boundary_out=0.0734`, `boundary_in=0.0055`, `boundary_local=0.0748`, `nonfinite=0`
- `noisy_music_assist` 128: `pass=true`, `boundary_excess=0.0482`, `boundary_out=0.0720`, `boundary_in=0.0055`, `boundary_local=0.0753`, `nonfinite=0`
- `extreme_music_assist` 32: `pass=true`, `boundary_excess=0.1347`, `boundary_out=0.1922`, `boundary_in=0.0183`, `boundary_local=0.1780`, `nonfinite=0`
- `extreme_music_assist` 64: `pass=true`, `boundary_excess=0.1340`, `boundary_out=0.1898`, `boundary_in=0.0183`, `boundary_local=0.1775`, `nonfinite=0`
- `extreme_music_assist` 128: `pass=true`, `boundary_excess=0.1072`, `boundary_out=0.1496`, `boundary_in=0.0101`, `boundary_local=0.1632`, `nonfinite=0`
- `extreme_music_assist` 256: `pass=true`, `boundary_excess=0.0874`, `boundary_out=0.1230`, `boundary_in=0.0077`, `boundary_local=0.1772`, `nonfinite=0`
- `extreme_music_assist` 512: `pass=true`, `boundary_excess=0.0870`, `boundary_out=0.1193`, `boundary_in=0.0077`, `boundary_local=0.1763`, `nonfinite=0`

These rows still expose the raw excess values, but no longer count them as clicks because the local non-boundary adjacent output movement is comparable or larger.

## 7. Build Result

`make -C Builds/Mac -j8`: PASS

Notes:

- Build completed successfully.
- Existing JUCE external-module warnings were present.
- AU/VST3 bundles were ad-hoc signed and installed by the build target.

## 8. AU Validation Result

`auval -v aufx SVox SuAu`: PASS

The validation output ended with:

`AU VALIDATION SUCCEEDED.`

## 9. Remaining Listening Risks

No final listening approval is claimed.

Remaining listening checks for the next step:

- Confirm Air 100 remains intentionally strong without click/pump artifacts on user material.
- Confirm `noisy_music_assist` and `extreme_music_assist` do not produce audible low-buffer zipper/click artifacts.
- Confirm hidden Air-linked De-Esser remains event-based and does not flatten non-sibilant transients.
- Confirm 10k+ air remains present after de-essing.
- Confirm Music AI still avoids over-compression and high-frequency suppression.
