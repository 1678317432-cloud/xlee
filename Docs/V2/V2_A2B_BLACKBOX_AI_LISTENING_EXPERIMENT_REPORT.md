# Super Vox V2 A2-B Blackbox AI Listening Experiment Report

## 1. User Audio Files Processed

- `streamer_clean_dry_2_gansheng`: Streamer clean/dry close mic (streamer) from `/Users/warsx/X-Lee/plugin design by xlee/Super Vox/测试黑盒/2-干声.wav`
- `streamer_demo_vv_demo`: Streamer/demo voice (streamer) from `/Volumes/xlee1/xwars 1/合作/2026.5.15 with axer Heavy/vv demo.wav`
- `music_unfixed_zhi_ai_yu_shi`: Music noisy/unfixed vocal (natural) from `/Users/warsx/X-Lee/X-Lee project/止爱于世/修音/未修_1.wav`
- `music_main_voice_yongsheng`: Music main vocal (natural) from `/Users/warsx/X-Lee/X-Lee project/永生永世都要在一起 /永生永世都要在一起  人声 分轨/主voice_1.wav`
- `music_drop_main_vocal_yongyuan`: Music drop main vocal / sibilance check (natural) from `/Users/warsx/X-Lee/X-Lee project/永远不会忘记/永远不会忘记 人声分轨/drop main vocal_1.wav`

Reference zip inspected/listed: `/Users/warsx/X-Lee/plugin design by xlee/Super Vox/reference/归档.zip`.

## 2. Rendered Comparison Files

- Rendered WAV count: 25
- Render folder: `/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/SuperVox_V2_DEV_FROM_V1_1.0.0/Tests/V2_A2B_UserAudio/Rendered`
- Listening package: `/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/SuperVox_V2_DEV_FROM_V1_1.0.0/Tests/V2_A2B_UserAudio/Listening_Package`

## 3. Level Matching Method

The renderer builds a voice-active mask from the AI_OFF input, then matches each AI/candidate render to the reference voice-region RMS with gain limited to +/-1.5 dB. This avoids loudness bias without mastering, limiting, or broadband enhancement.

## 4. Sibilance Analysis Method

The analysis detects S/T/SH-like bursts by comparing 4-9 kHz energy against low-band, broadband, and 12k+ air energy. It reports 4-6, 6-9, 9-12, and 12k+ changes, plus vocal RMS, crest, onset, and tail deltas.

## 5. Streamer AI Observations

- Current A2 average vocal change: 0.000 dB.
- Streamer-strong candidate average sibilance-band change: -0.969 dB.
Streamer-strong is an offline audition target only; it uses existing noiseSafe profile rendering and does not change the plugin.

## 6. Music AI Observations

- Current A2 average onset change: -0.072 dB.
- Music-smooth candidate average onset change: -0.052 dB.
Music-smooth reduces the effective A2 wet difference for listening, intended to audition less high-frequency/compression-feel movement.

## 7. Sibilance / Air Retention Observations

- Current A2 average sibilance-band change: -1.469 dB.
- Sibilance-safe candidate average sibilance-band change: -1.613 dB.
- Sibilance-safe candidate average 12k+ outside-burst air change: -1.606 dB.

## 8. Candidate Variants

- `AI_ON_A2_SIBILANCE_SAFE`: offline dynamic de-ess candidate, 4-9 kHz event-only attenuation.
- `AI_ON_A2_MUSIC_SMOOTH`: offline dry-protected smoother candidate.
- `AI_ON_A2_STREAMER_STRONG`: offline stronger noise-safe candidate.

## 9. Recommended Next Action

User should audition AI_OFF vs AI_ON_A2 first, then compare candidate variants only where current A2 feels too bright, compressed, noisy, or sibilant. Do not merge any candidate into production until the listening notes are explicit.

## 10. Whether Production AI Code Changed

NO. `Source/AI/AiFrontend.cpp` and `.h` were not changed in A2-B.

## 11. Build / AU Result

Production DSP was not changed, so AU validation was not required by the A2-B instruction. The offline renderer target was built and used for this package.

## Analysis Outputs

- `/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/SuperVox_V2_DEV_FROM_V1_1.0.0/Tests/V2_A2B_UserAudio/analysis_summary.json`
- `/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/SuperVox_V2_DEV_FROM_V1_1.0.0/Tests/V2_A2B_UserAudio/analysis_summary.md`
- `/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/SuperVox_V2_DEV_FROM_V1_1.0.0/Docs/V2/V2_A2B_AI_DENOISE_RESEARCH_NOTES.md`
