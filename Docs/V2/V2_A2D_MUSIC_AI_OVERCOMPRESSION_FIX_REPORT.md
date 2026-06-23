# Super Vox V2 A2-D Music AI Over-Compression Fix Report

## 1. Root Cause Found In AiFrontend

`Source/AI/AiFrontend.cpp` confirmed the reported Music-mode damage came from four interacting paths:

- Music/Natural adaptive high-cut could move from 20 kHz toward 16 kHz, which could remove air and make vocals feel covered.
- Music spectral cleanup could keep reducing low/mid/high bands across musical content, with the high band previously carrying the strongest continuous reduction.
- Full-band `cleanupGain` could stay below unity across phrase returns, creating a held-down or compressed feeling.
- `sibilanceSafety` was an ess-ratio full-band multiplier, so sibilance control could dull more than the S/T/SH event itself.

## 2. Music High-Cut Changes

- Music/Natural high-cut bias is now tied to high-confidence extreme-noise assist instead of normal Music activity.
- Music/Natural high-cut drop is capped to a gentle range near 20 kHz, with a 19.3 kHz minimum instead of allowing the old 16 kHz floor.
- A2-D probe measured `music_high_cut_hz=19951.4355`, so normal Music processing is no longer cutting 10k+ air.

## 3. Music Spectral Cleanup Changes

- Music spectral cleanup target was reduced and made more conservative.
- Spectral cleanup now protects vocal-like, onset-like, breath-like, tail-like, and transient-like content more strongly.
- Mid-band reduction is restricted to confirmed steady non-vocal noise and uses a high floor.
- High-band reduction is event/noise-only for high-hiss-like material, not a continuous Music-vocal reduction.
- Floors were raised: Music low floor is now around 0.72, mid floor 0.88, high floor 0.90.
- A2-D probe measured clean preservation close to dry: `clean_music_air_delta_db=-0.0729`, `clean_music_upper_mid_delta_db=-0.0463`.

## 4. Music cleanupGain / Release Changes

- Music protected content now forces `cleanupTarget` back to 1.0.
- Music protected content restores quickly, with a short protected restore path so phrase returns, transients, breaths, and tails are not held down.
- Auto denoise in Music falls faster when voice presence returns, avoiding multi-second suppression on active musical material.
- Confirmed noise gaps remain eligible for conservative reduction, but protected musical content is excluded from broad full-band cleanup.
- A2-D probe measured `noisy_music_tail_delta_db=-0.0355`, `noisy_music_crest_delta_db=-0.1334`, and `noisy_music_gap_delta_db=-1.0859`.

## 5. Sibilance Safety Changes

- The broad ess-ratio full-band safety was reduced for Music/Natural.
- Added an internal lightweight split-band AI safety de-ess in `AiFrontend`.
- The new safety de-ess targets mainly the 5.6-9.2 kHz event band with fast attack and very fast release.
- 10k+ air is protected by comparing event-band energy against air-band energy, so normal air/breath is less likely to be treated as sibilance.
- A2-D probe measured `sibilance_band_delta_db=-0.5581`, `sibilance_full_delta_db=-0.0526`, and `air_outside_sibilance_delta_db=-0.1584`.

## 6. AI Principle Applied

A2-D follows the requested principle: estimate where noise exists and apply local time-frequency gain only where needed.

For Music mode, the AI now protects harmonic/periodic vocal content, phrase tails, breaths, onsets, transients, and 10k+ air. It avoids treating all high-frequency content or all low-level musical detail as noise. Streamer mode remains more active.

## 7. Probe Results

PASS:

- `SuperVoxV2A2DMusicAiProbe`: `v2_a2d_music_ai_probe=PASS`
- `SuperVoxV2A2AiDenoiseProbe`: `v2_a2_ai_denoise_probe=PASS`
- `SuperVoxV2A2CAiAutoMuteProbe`: `v2_a2c_ai_auto_mute_probe=PASS`

Key A2-D probe values:

- `music_high_cut_hz=19951.4355`
- `clean_music_voice_delta_db=-0.0054`
- `clean_music_air_delta_db=-0.0729`
- `clean_music_upper_mid_delta_db=-0.0463`
- `noisy_music_voice_delta_db=-0.0202`
- `noisy_music_air_delta_db=-0.1836`
- `noisy_music_upper_mid_delta_db=-0.1355`
- `noisy_music_gap_delta_db=-1.0859`
- `sibilance_band_delta_db=-0.5581`
- `streamer_noise_delta_db=-2.9742`
- `streamer_voice_delta_db=-0.0531`
- `low_buffer_safe=1`

## 8. Blackbox Listening Package Path

Package:

`Tests/V2_A2D_UserAudio/Listening_Package/`

Included:

- `Rendered/`: 15 WAV files, with `AI_OFF`, `AI_ON_A2C`, and `AI_ON_A2D` for each user audio clip.
- `README_LISTENING.md`: listening checklist and coarse per-file deltas.
- `analysis_summary.md`: per-stem analysis table.
- `analysis_summary.json`: machine-readable analysis summary.

User listening approval is still required. This report does not claim final subjective approval.

## 9. Build Result

PASS.

Command:

```sh
make -C Builds/Mac -j8
```

Result: exit code 0. Existing JUCE/compiler warnings and ad-hoc signing messages appeared, but the build completed and produced Standalone, AU, and VST3 artifacts.

## 10. AU Validation Result

PASS.

Command:

```sh
auval -v aufx SVox SuAu
```

Result: `AU VALIDATION SUCCEEDED.`

## 11. Remaining Listening Risks

- A2-D intentionally reduces Music denoise aggressiveness, so some noisy Music material may retain more noise than A2-C.
- Split-band safety de-ess is stronger on detected S/T/SH, but final lisp/dullness judgment must be made by ear.
- Streamer remains more active; users should still compare clean and noisy streamer clips to confirm the new Music tuning did not harm Streamer expectations.
- Blackbox numbers confirm direction, not final taste approval.

## 12. Confirm Special FX Sound Not Touched

Confirmed. A2-D did not edit `Source/DSP/SpecialFxProcessor.cpp`, `Source/DSP/SpecialFxProcessor.h`, or `Source/Core/SpecialFxTypes.h`, and did not change Special FX sound design.

## 13. Confirm Air/EQ/Tube/Comp/Space/Limiter Not Touched

Confirmed. A2-D did not retune Air, EQ, Tube, Comp, Space, or Limiter sound values, preset sound values, UI visual design, sealed V1, OBS/VST2/Windows worktrees, or IN/OUT independence.
