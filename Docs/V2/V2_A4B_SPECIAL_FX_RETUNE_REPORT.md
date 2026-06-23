# Super Vox V2 A4-B Special FX Retune Report

Date: 2026-06-22
Branch: supervox-v2-dev

## 1. Files Modified

- `CMakeLists.txt`
- `Source/Core/SpecialFxTypes.h`
- `Source/Core/SuperVoxPreset.h`
- `Source/Parameters/SuperVoxParameters.cpp`
- `Source/DSP/RealtimeState.cpp`
- `Source/DSP/SpecialFxProcessor.h`
- `Source/DSP/SpecialFxProcessor.cpp`
- `Source/PluginEditor.cpp`
- `Tools/v2_a4b_special_fx_retune_probe.cpp`
- `Tools/v2_a4b_special_fx_retune_listening_render.cpp`
- `Tools/v2_a4_special_fx_probe.cpp`
- `Docs/V2/V2_A4B_SPECIAL_FX_RETUNE_NOTES.md`
- `Docs/V2/V2_A4B_SPECIAL_FX_RETUNE_REPORT.md`
- `Tests/V2_A4B_SpecialFX_Retune_UserAudio/Listening_Package/`

## 2. Research / Manual / Web References Used

- Antares AutoTune 2026 Best Practices: https://help.antarestech.com/hc/en-us/articles/42858099043092-AutoTune-2026-Best-Practices
- Antares AutoTune 2026 FAQ: https://help.antarestech.com/hc/en-us/articles/42855736822932-AutoTune-2026-FAQ
- Antares Auto-Tune Pro product page: https://www.antarestech.com/products/auto-tune/pro
- Auto-Tune Pro 11 User Guide PDF: https://antares-web-frontend.sfo3.cdn.digitaloceanspaces.com/documentation/pdfs/Auto-Tune_Pro_11_User_Guide.pdf
- Soundtoys Little AlterBoy product page: https://www.soundtoys.com/product/little-alterboy/
- Soundtoys Little AlterBoy Manual PDF: https://www.soundtoys.com/wp-content/uploads/Little-AlterBoy-Manual.pdf
- Ableton Live Audio Effect Reference, Vocoder: https://www.ableton.com/en/manual/live-audio-effect-reference/
- Electro-Harmonix Stereo Talking Machine Manual PDF: https://www.ehx.com/wp-content/uploads/2021/01/stereo-talking-machine-manual.pdf
- Roland FANTOM 1.50 Supplementary Manual vocoder explanation: https://static.roland.com/assets/media/pdf/FANTOM-6_7_8_v150_eng01_W.pdf

No proprietary source code, private algorithm, preset, or blackbox clone was copied.

## 3. Plugin Doctor / Reference Plug-In Availability

Detected locally:

- `/Applications/PluginDoctor.app`
- `/Library/Audio/Plug-Ins/Components/PluginDoctor.component`
- `/Library/Audio/Plug-Ins/VST3/PluginDoctor.vst3`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune Pro.component`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune Artist.component`
- `/Library/Audio/Plug-Ins/Components/MVocoder.component`
- `/Library/Audio/Plug-Ins/Components/Vocoder V.component`
- `/Applications/Arturia/Vocoder V.app`

Little AlterBoy was not found in the scanned AU/VST/VST3/Application paths.

Plugin Doctor is installed, but no reliable CLI/export path was available in this setup. A4-B therefore does not claim Plugin Doctor captures. Repeatable validation is via the internal probes and listening package.

## 4. Telephone Locked Confirmation

Telephone DSP was intentionally left unchanged. Its filter/saturation path was not retuned.

Probe confirmation:

- `telephone_low_db=-9.31605`
- `telephone_mid_db=7.87976`
- `telephone_high_db=-14.7428`
- `telephone_locked_pass=1`

## 5. Robot Root Issue And Redesign Summary

Root issue: the A4 Robot leaned too much on fixed-carrier/noise-like behavior, which made it weird, noisy, and less musical.

A4-B redesign:

- pitch-tracked self-vocoder / talkbox-style carrier
- phase-continuous harmonic carrier from the input pitch when confidence is available
- voice band envelopes shape the carrier
- noise/unvoiced support is reduced to a small consonant helper
- dry intelligibility is retained

Probe confirmation:

- `robot_delta_rms=0.0639125`
- `robot_high_ratio=0.940937`
- `robot_estimated_hz=152.381`
- `robot_retune_pass=1`

## 6. Electric Root Issue And Redesign Summary

Root issue: the A4 Electric was not close enough to a serious hard-tune/autotune effect and had insufficient pitch-lock identity.

A4-B redesign:

- lightweight monophonic pitch tracker
- chromatic target grid
- octave-guarded pitch smoothing
- fast hard-tune correction path
- pitch-shifted body plus locked electronic carrier
- confidence fallback to avoid random jumping

Probe confirmation:

- `electric_delta_rms=0.0659974`
- `electric_average_chromatic_error_cents=23.1818`
- `electric_max_pitch_step_semitones=1.03003`
- `electric_retune_pass=1`

## 7. Monster Adaptive Pitch Logic

Monster remains in the downward pitch/formant family, but now adapts by detected source pitch:

- lower/male voices get controlled downward shift to avoid mud
- higher/female voices get stronger downward shift so they become more obviously monster-like
- body and growl are kept while avoiding excessive harshness

Probe confirmation:

- `male_monster_hz=92.6641`
- `female_monster_hz=124.352`
- `male_monster_ratio=0.842401`
- `female_monster_ratio=0.478278`
- `monster_adaptive_pass=1`

## 8. Minion Corrected Principle

Minion now uses the same internal pitch/formant-transform family as Monster, but shifted upward instead of using the old fold/cartoon mechanism as the core sound.

Probe confirmation:

- `male_minion_hz=267`
- `female_minion_hz=372`
- `male_minion_ratio=2.42727`
- `female_minion_ratio=1.43077`
- `minion_adaptive_pass=1`

The older A4 probe was also updated so its Minion gate checks adaptive male/female upward behavior instead of a stale single fixed-frequency threshold.

## 9. Funhouse New Mode

Added `Funhouse` / `哈哈镜` as `SpecialFxType::funhouse`.

Implementation summary:

- same pitch/formant-transform family
- smooth LFO plus slight drift
- audible comedic pitch warp
- no stepped pitch jumps
- no new latency

Probe confirmation:

- `funhouse_depth_semitones=6.69595`
- `funhouse_max_step_semitones=0.870824`
- `funhouse_pass=1`

## 10. Special Preset Red Marking And Description Copy

Special streamer presets now receive visible special marking in the preset selector:

- red-dot prefix in collapsed/menu text
- red-tinted popup menu text for special preset entries
- normal presets remain unmarked

Special preset descriptions were replaced with actual copy instead of placeholder/blank intro text.

## 11. Preset Mapping

Special preset mapping:

- `电话音` / Telephone -> `SpecialFxType::telephone`
- `机器人` / Robot -> `SpecialFxType::robot`
- `电音` / Electric -> `SpecialFxType::electric`
- `怪兽音` / Monster -> `SpecialFxType::monster`
- `小黄人` / Minion -> `SpecialFxType::minion`
- `哈哈镜` / Funhouse -> `SpecialFxType::funhouse`

Probe confirmation:

- `preset_mapping_and_copy_pass=1`
- AU parameter `Special FX Type` reports 7 strings: None, Telephone, Robot, Electric, Monster, Minion, Funhouse.
- AU preset parameter reports Slot 1 through Slot 12.

## 12. None Bypass

`SpecialFxType::none` remains a hard bypass in the special FX processor.

Probe confirmation:

- `none_bypass_pass=1`

## 13. Probe Results

Passed:

- `Builds/Mac/SuperVoxV2A4BSpecialFxRetuneProbe`
  - `v2_a4b_special_fx_retune_probe=PASS`
  - finite/level/boundary/silence/timing all pass
- `Builds/Mac/SuperVoxV2A4SpecialFxProbe`
  - `v2_a4_special_fx_probe=PASS`
  - updated old Minion test now checks adaptive male/female upward behavior
- `Builds/Mac/SuperVoxV2A3EqCompTapeProbe`
  - `v2_a3_eq_comp_tape_probe=PASS`
- `Builds/Mac/SuperVoxV2A2F2AirClickProbe`
  - `v2_a2f2_air_click_probe=PASS`
- `Builds/Mac/SuperVoxV2A2FAirBlackboxDeEssProbe`
  - `v2_a2f_air_blackbox_deess_probe=PASS`

`git diff --check` passed.

## 14. Listening Package Path

Listening package:

`Tests/V2_A4B_SpecialFX_Retune_UserAudio/Listening_Package`

Contents:

- `A4B_Rendered/`
- `A4B_Diagnostics/`
- `A4_PreRetune_Reference/`
- `README_LISTENING.md`

File count: 132.

The package is for user listening only. No final listening approval is claimed.

## 15. Build Result

Command:

`make -C Builds/Mac -j8`

Result: PASS, exit code 0.

Final build targets included:

- `SuperVox_AU`
- `SuperVox_VST3`
- `SuperVox_Standalone`
- all added A4-B probe/listening-render targets

## 16. AU Validation Result

Command:

`auval -v aufx SVox SuAu`

Result: PASS.

Final line:

`AU VALIDATION SUCCEEDED.`

## 17. Low-Buffer / Realtime Stress Result

Passed:

- `Builds/Mac/SuperVoxLowBufferProbe`
- `Builds/Mac/SuperVoxLowBufferRealtimeStressProbe`
  - `low_buffer_realtime_stress_probe=PASS`

The prior A2-F realtime stress boundary behavior remains protected.

## 18. Protected Systems Not Touched By A4-B

This A4-B patch did not retune or intentionally edit:

- AI denoise / AI Enhance behavior
- A2-F / A2-F2 Air tone
- hidden Air-linked de-esser
- A3 EQ / compressor / tape tuning
- Space / Delay / Reverb / Wide tuning
- limiter / clipper
- IN / OUT gain behavior
- global input mute
- normal preset sound
- sealed V1 / OBS / VST2 / Windows targets

Note: this branch already contains prior accepted A2/A3 work in the working tree. The A4-B scope was limited to Special FX, special preset metadata/marking/copy, probes, docs, and the listening package.

## 19. Known Listening Risks

- Robot is now much less noisy and more musical, but exact talkbox/Daft Punk taste still needs user listening.
- Electric is more clearly hard-tuned, but key/scale-aware musicality is still approximated by chromatic correction.
- Monster/Minion adaptive curves may still need micro-adjustment for specific male/female source ranges.
- Funhouse depth is intentionally obvious; user may want it more comedic or smoother after listening.
- No final listening approval is claimed.

## 20. Report Path

`Docs/V2/V2_A4B_SPECIAL_FX_RETUNE_REPORT.md`

## 21. Next Step Reminder

After user listening:

1. User micro-adjust special modes.
2. Full preset re-adjustment round.
3. Final stability / smoothness / 丝滑感 sealing check.
