# Super Vox V2 A2-F Fresh Air Style Air + Hidden De-Esser Report

## 1. Scope

A2-F upgrades the existing SuperVox Air path into a stronger two-zone Air design, adds a hidden Air-linked de-esser before the parallel sends, and slightly releases Music AI high-air suppression on clean input. The work does not claim final listening approval; the rendered package is for user listening.

## 2. Sources And Constraints

Official documentation used:

- Fresh Air manual: https://docs.slatedigital.com/FreshAir/Fresh%20Air.html
- Slate manuals landing page: https://support.slatedigital.com/hc/en-us/articles/115010616687-Slate-Digital-Eiosis-User-Manuals

Local blackbox tools used:

- PluginDoctor 2.3.3 at `/Applications/PluginDoctor.app`
- Fresh Air AU at `/Library/Audio/Plug-Ins/Components/Fresh Air.component`
- Fresh Air VST3 at `/Library/Audio/Plug-Ins/VST3/Slate Digital/Fresh Air.vst3`

Constraint: no proprietary Fresh Air code was copied. The implementation uses public functional intent, blackbox frequency observations, and SuperVox's own DSP/probe results.

## 3. Fresh Air Official Findings

The official Fresh Air documentation describes two main concepts:

- Mid Air increases high-mid frequencies for smooth presence and vocal clarity.
- High Air brings high and super-high details/brightness forward.
- The Link control matters because the combined balance of Mid Air and High Air is central to the sound.
- Output level can rise, so level staging and clipping protection matter.

SuperVox implication: the one visible Air control should not be only a static high shelf. Internally it should drive a smoother Mid-Air/presence zone plus a stronger High-Air/super-air zone.

## 4. PluginDoctor / Fresh Air Availability

PluginDoctor was available and usable. Fresh Air was available as AU and VST3. Fresh Air AU Info.plist identity observed: type `aufx`, subtype `FrAr`, manufacturer `SlDg`, name `Slate Digital: Fresh Air`, version `1.1.1`.

## 5. PluginDoctor Blackbox Measurement

PluginDoctor LinearAnalysis exports were captured here:

- `Docs/V2/Measurements/freshairmidair100.txt`
- `Docs/V2/Measurements/freshairhighair100.txt`
- `Docs/V2/Measurements/freshairboth100.txt`

Observed small-signal shape:

- Mid Air 100: smooth upper-presence-to-air ramp, about 3k +1.03 dB, 5k +2.33 dB, 10k +3.09 dB, 16k +3.23 dB.
- High Air 100: much stronger super-air lift, about 5k +6.92 dB, 10k +20.06 dB, 16k +22.42 dB, with a transition dip around 2-3k in this measurement.
- Both 100: High Air dominates the top lift while Mid Air fills forwardness, about 5k +7.49 dB, 10k +20.29 dB, 16k +22.70 dB.

The exact dB values are not used as copy targets. They informed the SuperVox shape: restrained Mid-Air plus obvious High-Air.

## 6. SuperVox Prior Air Issue

The pre-A2-F SuperVox Air probe was too restrained for the requested "高频透透 / 猛" target: high-air and 10k+ deltas were under 1 dB, and useful air was too close to the sibilance-zone behavior.

## 7. Two-Zone Air Design

SuperVox Air now maps one UI control to two internal zones:

- Mid-Air / Presence-Air: broad upper-presence clarity, intended to help vocal cut through without a narrow 6-9k spike.
- High-Air / Super-Air: 10k-16k+ shine, breath, sparkle, and controlled "兹" air.

Mapping intent:

- Low Air: mostly smooth high-air sheen.
- Mid Air: more presence and top clarity.
- High Air: stronger super-air and controlled fizz.
- Air 100: intense, but protected by hidden Air-linked de-essing.

## 8. Air DSP Implementation

Files: `Source/DSP/SuperDSPBase.h` and `Source/DSP/SuperDSPBase.cpp`.

Main changes:

- Added a dedicated Mid-Air bandpass path.
- Retuned the high-air extractor into a stronger high-pass/shelf/sheen path.
- Added a resonance tamer to avoid over-focusing 6-9k.
- Mixed dry + Mid-Air + High-Air rather than using a single high shelf.
- Preserved body and normal mids by leaving the low/mid body outside the Air boost path.

## 9. Hidden De-Esser Insertion Point

The hidden Air-linked de-esser is inserted after the five Layer 2 serial modules and before parallel sends/returns.

Current order:

1. Main input / serial layer processing.
2. Layer 2 module route 1-5.
3. Hidden Air-linked de-esser.
4. Parallel source capture.
5. Parallel Comp / Wide / Space / Tube processing.

This matches the requested placement: hidden de-esser before the parallel section.

## 10. Hidden De-Esser Transient Safety

The hidden de-esser is event-based and split-band only:

- Fast attack: catches S/T/SH spikes.
- Fast release: recovers immediately after the event.
- No sustained hold/clamp.
- No broad full-band gain reduction.
- No normal transient flattening.
- No intentional 10k+ air clamp.
- Air amount raises the possible de-ess ceiling, but detector confidence is still required.

The processed signal subtracts only a detected sibilance-band component from the post-Air signal. Dry transient/body outside that band remains intact.

## 11. Music AI Tiny Air Release

Files: `Source/AI/AiFrontend.h` and `Source/AI/AiFrontend.cpp`.

Natural/Music AI now has a low-noise air release path:

- Low noise / high voice confidence reduces unnecessary wet cleanup pressure.
- A 10k+ dry-air reference lets clean music retain slightly more super-high detail.
- Sibilance-aware gating prevents the dry-air restore from undoing confirmed de-essing.
- Low-latency de-ess behavior is kept separate from the Natural/Music AI air release.

The final intent is not an EQ boost; it is reduced unnecessary suppression when the input is already clean.

## 12. Validation / Probes

Final A2-D probe: `v2_a2d_music_ai_probe=PASS`

- clean_music_air_delta_db = -0.0647
- noisy_music_air_delta_db = -0.1641
- sibilance_band_delta_db = -0.5887
- streamer_noise_delta_db = -2.9742
- low_buffer_safe = 1

Final A2-E probe: `v2_a2e_music_deess_mute_ui_probe=PASS`

- music_sibilance_band_delta_db = -0.6075
- music_air_outside_sibilance_delta_db = -0.1627
- clean_music_air_delta_db = -0.0675
- low_latency_sibilance_band_delta_db = -0.3297
- clean_streamer_body_delta_db = -0.0543
- noisy_streamer_noise_delta_db = -4.8294
- low_buffer_safe = 1

Final A2-F probe: `v2_a2f_air_blackbox_deess_probe=PASS`

- air25_high_delta_db = +1.1363
- air50_high_delta_db = +2.5957
- air75_high_delta_db = +4.9953
- air100_high_delta_db = +7.7389
- air100_ultra_delta_db = +8.3851
- air50_mid_air_delta_db = +0.4770
- air100_mid_air_delta_db = +0.7949
- air100_body_delta_db = -0.0912
- air100_mid_delta_db = +0.2023
- air100_sibilance_delta_db = -2.0048
- air100_air_over_sibilance_db = +9.7438
- transient_full_delta_db = +1.0212
- transient_presence_delta_db = +1.0066
- post_transient_clamp_delta_db = 0.0000
- clean_music_air_delta_db = -0.0585
- noisy_music_noise_delta_db = -1.4814
- noisy_music_air_delta_db = -0.0795
- low_buffer_safe = 1

## 13. Listening Package

Listening package:

`Tests/V2_A2F_Air_UserAudio/Listening_Package`

Rendered WAV directory:

`Tests/V2_A2F_Air_UserAudio/Listening_Package/Rendered`

Generated 40 WAV files from 5 user audio sources. Each source includes:

- `__AI_OFF_RAW.wav`
- `__A2F_AIR0.wav`
- `__A2F_AIR25.wav`
- `__A2F_AIR50.wav`
- `__A2F_AIR75.wav`
- `__A2F_AIR100.wav`
- `__A2F_AI_NATURAL_ONLY.wav`
- `__A2F_AI_NATURAL_AIR100.wav`

See `Tests/V2_A2F_Air_UserAudio/Listening_Package/README_LISTENING.md`.

## 14. Build / AU / Low Buffer

Build:

- Command: `make -C Builds/Mac -j8`
- Result: exit code 0.
- Notes: build emitted existing JUCE/UI warnings. During bundle signing/install, CMake replaced invalid AU/VST3 signatures with ad-hoc signatures and installed the user AU/VST3 bundles.

AU validation:

- Command: `auval -v aufx SVox SuAu`
- Result: exit code 0.
- `AU VALIDATION SUCCEEDED` appeared.

Low buffer:

- `Builds/Mac/SuperVoxLowBufferProbe`: exit code 0.
- `Builds/Mac/SuperVoxLowBufferRealtimeStressProbe`: exit code 1.
- Stress failure details: `noisy_music_assist` failed at 32/64/128 block sizes and `extreme_music_assist` failed at 32/64/128/256/512 block sizes on boundary-excess criteria.
- Stress probe had `nonfinite=0`; max block times were below each printed budget. The failure is a strict audio-boundary criterion, not a crash or non-finite realtime failure.

## 15. Risks / User Listening Notes

Known listening risks:

- Air 100 is intentionally much more obvious; on very bright microphones it may need user taste confirmation.
- Hidden de-esser is event-based, but the user should listen for any lisp on aggressive S/T/SH material.
- PluginDoctor small-signal measurements are useful for shape, not a direct loudness target.
- Realtime stress probe still fails strict noisy/extreme music-assist boundary-excess scenarios; simple low-buffer and A2-F low-buffer checks pass.

## 16. Files Changed

A2-F main files:

- `Source/DSP/SuperDSPBase.h`
- `Source/DSP/SuperDSPBase.cpp`
- `Source/AI/AiFrontend.h`
- `Source/AI/AiFrontend.cpp`
- `Tools/v2_a2f_air_blackbox_deess_probe.cpp`
- `Tools/v2_a2f_air_listening_render.cpp`
- `CMakeLists.txt`
- `Docs/V2/V2_A2F_AIR_BLACKBOX_NOTES.md`
- `Docs/V2/V2_A2F_FRESH_AIR_STYLE_AIR_AND_HIDDEN_DEESS_REPORT.md`
- `Tests/V2_A2F_Air_UserAudio/Listening_Package/README_LISTENING.md`
- `Tests/V2_A2F_Air_UserAudio/Listening_Package/Rendered/*.wav`

No A2-F sound changes were made to Special FX types. Reverb, delay, compressor, widener, tube, preset identity, and APVTS parameter identity were not intentionally changed for A2-F Air tuning.
