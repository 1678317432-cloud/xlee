# Super Vox V2 A4 Special FX All Modes Report

Date: 2026-06-22
Branch: supervox-v2-dev

## 1. Files Modified

- `CMakeLists.txt`
- `Source/DSP/SpecialFxProcessor.h`
- `Source/DSP/SpecialFxProcessor.cpp`
- `Tools/v2_a4_special_fx_probe.cpp`
- `Tools/v2_a4_special_fx_listening_render.cpp`
- `Docs/V2/V2_A4_SPECIAL_FX_RESEARCH_AND_BLACKBOX_NOTES.md`
- `Docs/V2/V2_A4_SPECIAL_FX_ALL_MODES_REPORT.md`
- `Tests/V2_A4_SpecialFX_UserAudio/Listening_Package/`

## 2. Research / Official Sources Used

Research notes are in `Docs/V2/V2_A4_SPECIAL_FX_RESEARCH_AND_BLACKBOX_NOTES.md`.

Sources used for functional intent:

- ITU-T G.711: https://www.itu.int/rec/T-REC-G.711/
- ITU-T P.861 telephone-band 300-3400 Hz reference context: https://www.itu.int/rec/T-REC-P.861/_page.print
- Antares Auto-Tune Pro: https://www.antarestech.com/products/auto-tune/pro
- Auto-Tune Pro 11 User Guide PDF: https://antares-web-frontend.sfo3.cdn.digitaloceanspaces.com/documentation/pdfs/Auto-Tune_Pro_11_User_Guide.pdf
- Soundtoys Little AlterBoy: https://www.soundtoys.com/product/little-alterboy/
- Soundtoys Little AlterBoy manual: https://www.soundtoys.com/wp-content/uploads/Little-AlterBoy-Manual.pdf
- Ableton Live Audio Effect Reference, Vocoder section: https://www.ableton.com/en/manual/live-audio-effect-reference/

No proprietary code or private algorithms were copied.

## 3. Plugin Doctor / Blackbox Availability

Detected locally:

- `/Applications/PluginDoctor.app`
- `/Library/Audio/Plug-Ins/Components/PluginDoctor.component`
- `/Library/Audio/Plug-Ins/VST3/PluginDoctor.vst3`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune Pro.component`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune Artist.component`
- `/Library/Audio/Plug-Ins/Components/MVocoder.component`
- `/Library/Audio/Plug-Ins/Components/Vocoder V.component`
- `/Applications/Arturia/Vocoder V.app`

Little AlterBoy binary was not found in the scanned AU/VST/VST3 paths.

Plugin Doctor has no reliable CLI export path in this local setup, so A4 does not claim Plugin Doctor curve captures. SuperVox A4 was measured with the dedicated internal blackbox-style probe.

## 4. Telephone Implementation Summary

Telephone mode now uses:

- high-pass around the old voice-band lower edge
- cascaded low-pass around the upper telephone band
- mid/presence focus for intelligibility
- controlled asymmetric transmission-style saturation

Probe result:

- `telephone_low_db=-9.31605`
- `telephone_mid_db=7.87976`
- `telephone_high_db=-14.7428`
- `telephone_pass=1`

## 5. Electric Implementation Summary

Electric mode is a V2-safe AutoTune-style electronic vocal effect, not a full professional pitch-correction system.

It uses:

- lightweight monophonic pitch tracking
- chromatic quantized internal carrier
- fast retune-style smoothing
- synthetic carrier shine and controlled high texture
- dry intelligibility retained

Probe result:

- `electric_delta_rms=0.0576405`
- `electric_high_ratio=1.23969`
- `electric_pass=1`

## 6. Minion Implementation Summary

Minion mode uses:

- upward pitch-shift illusion around the requested V2-safe range
- independent upward pitch-grid carrier
- octave-up fold component for small/cartoon character
- upward formant/presence shaping
- anti-harsh high control

Probe result:

- `minion_estimated_hz=271.186`
- `minion_pass=1`

## 7. Monster Implementation Summary

Monster mode uses:

- downward pitch-shift illusion around the requested V2-safe range
- darker formant shaping
- controlled growl saturation
- low-mid mud trim
- presence compensation for intelligibility

Probe result:

- `monster_estimated_hz=114.833`
- `monster_pass=1`

## 8. Robot Implementation Summary

Robot mode uses a lightweight internal vocoder-style processor:

- 16 band-pass analysis bands for voice/modulator envelopes
- internal saw/pulse/noise carrier
- carrier band reconstruction modulated by voice envelopes
- unvoiced/noise support for consonants
- no FFT latency and no external plug-in dependency

Probe result:

- `robot_delta_rms=0.0502528`
- `robot_high_ratio=1.12874`
- `robot_pass=1`

## 9. Preset Mapping

The existing red streamer special presets were already mapped correctly and were preserved:

- `电话音` / `streamer_fx_telephone` -> Telephone
- `机器人` / `streamer_fx_robot` -> Robot
- `电音` / `streamer_fx_electric` -> Electric
- `怪兽音` / `streamer_fx_monster` -> Monster
- `小黄人` / `streamer_fx_minion` -> Minion

Probe result:

- `preset_mapping_pass=1`

## 10. Chain Insertion Confirmation

The Special FX slot remains in the required V2 position:

`AI Frontend -> Parallel Tube/Mic pre-warm -> Special FX Slot -> Main De-Esser -> Layer 2 Matrix -> Parallel Sends/Returns -> Post chain`

No chain move was made in A4.

## 11. None Bypass Result

`SpecialFxType::none` still returns without touching samples.

Probe result:

- `none_bypass_pass=1`

## 12. Probe Results

Initial RED probe against the A1 placeholders failed as intended:

- `telephone_pass=0`
- `electric_pass=0`
- `minion_pass=0`
- `monster_pass=0`
- `robot_pass=0`
- `v2_a4_special_fx_probe=FAIL`

Final A4 probe:

- `preset_mapping_pass=1`
- `none_bypass_pass=1`
- `finite_pass=1`
- `level_pass=1`
- `boundary_pass=1`
- `silence_pass=1`
- `timing_pass=1`
- `telephone_pass=1`
- `electric_pass=1`
- `minion_pass=1`
- `monster_pass=1`
- `robot_pass=1`
- `reported_latency_samples=0`
- `v2_a4_special_fx_probe=PASS`

Air regression:

- `v2_a2f2_air_click_probe=PASS`
- `v2_a2f_air_blackbox_deess_probe=PASS`

## 13. Listening Package Path

`Tests/V2_A4_SpecialFX_UserAudio/Listening_Package/`

Generated 61 files:

- user audio: baseline + Telephone/Electric/Minion/Monster/Robot
- diagnostics: silence, transient, sibilant phrase, sustained vowel, speech phrase
- `README_LISTENING.md`

## 14. Build Result

Command:

`make -C Builds/Mac -j8`

Result: PASS, exit code 0.

Built targets included:

- `SuperVox_AU`
- `SuperVox_VST3`
- `SuperVox_Standalone`
- `SuperVoxV2A4SpecialFxProbe`
- `SuperVoxV2A4SpecialFxListeningRenderer`

## 15. AU Validation Result

Command:

`auval -v aufx SVox SuAu`

Result: PASS.

Final line:

`AU VALIDATION SUCCEEDED.`

## 16. Low-Buffer / Realtime Stress Result

Commands:

- `Builds/Mac/SuperVoxLowBufferProbe`
- `Builds/Mac/SuperVoxLowBufferRealtimeStressProbe`

Results:

- `SuperVoxLowBufferProbe` passed by exit code 0; this probe is silent on success.
- `low_buffer_realtime_stress_probe=PASS`

## 17. Protected Systems Not Touched

Confirmed not intentionally changed in A4:

- AI denoise / AI frontend
- A2-F2 Air click fix
- Air tone
- hidden Air-linked De-Esser
- Main EQ
- Main Compressor
- Tape
- Space / Reverb / Delay / Wide
- Limiter / Clipper
- IN/OUT independence
- global mute
- UI visual design
- sealed V1
- OBS / VST2 / Windows worktrees

A4 source changes are scoped to `SpecialFxProcessor`, A4 probes/rendering, docs, and CMake target registration.

## 18. Known Limitations

- Electric is an AutoTune-style electronic effect, not full professional AutoTune.
- Minion/Monster are V2-quality live-safe pitch/formant effects, not final V3 AI-grade voice transformation.
- Robot is a lightweight internal vocoder-style processor, not a full external synth-sidechain vocoder.
- Plugin Doctor was available locally, but no stable CLI export was found; no Plugin Doctor screenshots/curves are claimed.
- Final listening approval is not claimed; user should listen and micro-adjust taste.

## 19. Need User Listening / Micro-Adjustment

Listen for:

- Telephone: old-phone feeling, intelligible, not too harsh.
- Electric: electronic vocal feel, no random broken pitch.
- Minion: funny/small, not stabbing.
- Monster: deep/powerful, not muddy.
- Robot: vocoder/robot, intelligible, not only bitcrush.
- No clicks, zipper, harsh bursts, or low-buffer weirdness.
- Normal presets unchanged.
