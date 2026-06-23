# Super Vox V2 A2 AI Frontend Denoise Upgrade Report

## 1. Current AI Root Cause Audit

- AI currently does not call a real external RNNoise or AGC model; `RNNoise::process()` and `LoudnessControl::processAGC()` are stubs.
- The audible AI behavior comes from internal adaptive noise-floor tracking, wet/dry detail reduction, adaptive high-cut, Music spectral cleanup, and low-level cleanup gain.
- AI does not add EQ boost, Air boost, or upward gain normalization. Loudness safety trim is one-way attenuation only.
- Brighter/compression-like perception can come from uneven spectral cleanup and cleanup-gain restoration after noisy regions, which can change high-band balance and envelope movement.
- Streamer and Music differ through `CleanupProfile` settings: Streamer uses stronger low-level cleanup; Music/Natural uses slower assist detection, adaptive high-cut, and Music spectral cleanup.
- Latency remains zero samples. Buffers and vectors are prepared in `prepare()`; audio processing uses existing allocated state.

## 2. Files Changed

- `CMakeLists.txt`
- `Source/AI/AiFrontend.cpp`
- `Tools/v2_a2_ai_denoise_probe.cpp`
- `Docs/V2/V2_A2_AI_FRONTEND_DENOISE_UPGRADE_REPORT.md`

## 3. Streamer AI V2 Changes

- Kept Streamer voice path conservative and avoided global denoise boost.
- Added slower cleanup restore for Streamer so voice/noise transitions do not jump as sharply.
- A2 probe result: noise-only `-5.1129 dB`, voice region `-0.4528 dB`, high-band `-0.5039 dB`, max reduction jump `0.8529 dB`.

## 4. Music AI V2 Changes

- Smoothed Music cleanup and spectral gain curves.
- Added stronger protection for vocal/onset/breath/tail-like material before applying Music spectral cleanup.
- Reduced Music high-band modulation and raised the spectral floor compared with the previous aggressive cleanup branch.
- A2 probe result: extreme noisy Music noise region `-3.4650 dB`, voice region `-0.1109 dB`, high-band `-0.2486 dB`, crest change `+0.0021 dB`, max reduction jump `0.4732 dB`.

## 5. Tone Damage Avoidance

- No EQ/Air/Tube/De-Esser/Comp/Space/Limiter retuning.
- No gain boost or post-denoise compensation was added.
- Protected content now reduces spectral cleanup strength before sample gain is applied.
- Clean Music input remains close: `clean_music_delta_db=-0.0872`, `clean_high_delta_db=-0.0921`.

## 6. High-Frequency / Compression-Feel Mitigation

- High-band energy is not boosted in A2 probe.
- Music spectral high-band modulation was softened from the previous stronger reduction curve.
- Cleanup restore is smoothed to reduce block-to-block pumping/compression feel.
- A2 probe crest change is near neutral: `music_crest_delta_db=0.0021`.

## 7. Realtime Safety Notes

- No allocation, locks, file I/O, sleeps, JSON/XML parsing, model loading, or debug spam was added to the audio callback.
- New probe code is offline tooling only.
- Existing AI buffers remain allocated in `prepare()`.

## 8. Probe Results

PASS:

- `SuperVoxV2A2AiDenoiseProbe`: `v2_a2_ai_denoise_probe=PASS`
- `SuperVoxStreamerAiNoiseProfileProbe`: generated `Docs/Phase4/streamer_ai_noise_profile_probe.json`

Observed legacy Music probe failures:

- `SuperVoxMusicNoiseAssistProbe`: `music_noise_assist_probe=FAIL`
- `SuperVoxMusicExtremeNoiseAssistProbe`: `music_extreme_noise_assist_probe=FAIL`
- `SuperVoxMusicNoiseEffectivenessProbe`: `music_noise_effectiveness_probe=FAIL`

The failures are concentrated in older onset/breath/quiet-singing thresholds. A2's focused probe passes the requested numeric sanity checks, but these legacy failures should be treated as residual listening/probe risk rather than final listening approval.

## 9. Build Result

PASS.

Command:

```sh
make -C Builds/Mac -j8
```

Result: exit code 0.

## 10. AU Validation Result

PASS.

Command:

```sh
auval -v aufx SVox SuAu
```

Result: `AU VALIDATION SUCCEEDED.`

## 11. What Still Requires User Listening Approval

- Streamer noisy mic
- Streamer clean mic
- Music noisy vocal
- Music clean vocal
- AI OFF vs ON comparison
- Whether any remaining high-frequency, compression-feel, breath, or onset behavior is acceptable

No final listening approval is claimed.

## 12. Special FX Sound Not Tuned

Confirmed. `SpecialFxProcessor` sound was not changed in A2.

## 13. No UI / V1 / OBS / Windows Work Changed

Confirmed. A2 did not touch UI, V1 sealed branch, OBS, VST2, or Windows work.
