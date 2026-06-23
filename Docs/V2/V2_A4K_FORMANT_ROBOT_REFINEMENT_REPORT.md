# Super Vox V2 A4-K Formant / Robot Refinement Report

Date: 2026-06-23
Branch: `supervox-v2-dev`

## 1. Files Modified

- `CMakeLists.txt`
- `Source/DSP/SpecialFxProcessor.h`
- `Source/DSP/SpecialFxProcessor.cpp`
- `Tools/v2_a4k_formant_robot_refinement_probe.cpp`
- `Tools/v2_a4k_formant_robot_refinement_listening_render.cpp`
- `Docs/V2/V2_A4K_FORMANT_ROBOT_REFINEMENT_NOTES.md`
- `Docs/V2/V2_A4K_FORMANT_ROBOT_REFINEMENT_REPORT.md`
- `Tests/V2_A4K_FormantRobotRefinement_UserAudio/Listening_Package/`

## 2. References / Manuals / Blackbox Used

Public references:

- Soundtoys Little AlterBoy product/manual: https://www.soundtoys.com/product/little-alterboy/ and https://www.soundtoys.com/wp-content/uploads/Little-AlterBoy-Manual.pdf
- Antares Auto-Tune Pro X user guide: https://antares-web-frontend.sfo3.cdn.digitaloceanspaces.com/documentation/pdfs/Auto-Tune_Pro_X_User_Guide_10.0.pdf
- Kilohearts Pitch Shifter: https://kilohearts.com/products/pitch_shifter
- Kilohearts Formant Filter: https://kilohearts.com/products/formant_filter
- Ableton Live 12 Vocoder manual: https://www.ableton.com/en/live-manual/12/live-audio-effect-reference/#vocoder
- Xfer Serum 2 public "What's New" PDF: https://static.xferrecords.com/Serum%202%20What%27s%20New.pdf
- Prior A4-G/A4-J project notes.

Local blackbox components detected:

- `/Library/Audio/Plug-Ins/Components/Auto-Tune Pro.component`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune Artist.component`
- `/Library/Audio/Plug-Ins/Components/kHs Pitch Shifter.component`
- `/Library/Audio/Plug-Ins/Components/kHs Formant Filter.component`
- `/Library/Audio/Plug-Ins/Components/MVocoder.component`
- `/Library/Audio/Plug-Ins/Components/Vocoder V.component`
- `/Library/Audio/Plug-Ins/Components/MAutoPitch.component`
- `/Library/Audio/Plug-Ins/Components/Serum.component`
- `/Library/Audio/Plug-Ins/Components/Serum2.component`

Little AlterBoy was not detected locally. No proprietary code, presets, or runtime dependencies were copied. Automated proprietary-plugin renders were not added; the listening package contains SuperVox A4-K renders plus direct A4-G/A4-I/A4-J comparison package extracts.

## 3. Minion Pitch / Formant Changes

- Raised the adaptive upward pitch targets relative to A4-J.
- Strengthened the formant-up stage with more compact upper-formant identity.
- Reduced body/throat weight before adding stronger focus/smile color.
- Tightened 4-8 kHz harshness control so the higher character does not become piercing.
- Kept mono-centered, fully wet Special FX behavior with no dry doubling.

A4-K probe:

- `minion_pitch_higher_than_a4j_pass=1`
- `minion_formant_up_stronger_pass=1`
- `minion_character_more_obvious_pass=1`
- `minion_clarity_pass=1`
- `minion_not_piercing_pass=1`
- `minion_male_shift_semitones=24.8328`
- `minion_female_shift_semitones=8.92175`
- `minion_formant_ratio_db=-7.43456`

## 4. Monster Formant Changes

- Strengthened post-pitch formant-down character.
- Added larger body/chest color while trimming mud and honk.
- Kept the low/deep character clear rather than over-dark or boxy.
- Applied narrow post-character quality polish instead of broad high-frequency dulling.

A4-K probe:

- `monster_formant_down_stronger_pass=1`
- `monster_character_more_obvious_pass=1`
- `monster_clarity_pass=1`
- `monster_mud_control_pass=1`
- `monster_formant_ratio_db=17.1778`

## 5. Funhouse Depth / Rate / Upward Motion Changes

- Increased modulation depth relative to A4-J.
- Slightly increased LFO rate.
- Added upward bias so the positive half-cycle is clearly audible.
- Preserved downward motion and smoothed the folded pitch-frame analysis to avoid false zipper failures.
- Kept mono-centered output and no chorus smear.

A4-K probe:

- `funhouse_depth_bigger_than_a4j_pass=1`
- `funhouse_rate_slightly_faster_pass=1`
- `funhouse_upward_motion_obvious_pass=1`
- `funhouse_downward_motion_preserved_pass=1`
- `funhouse_up_down_balance_pass=1`
- `funhouse_smoothness_pass=1`
- `funhouse_span_semitones=12.5032`
- `funhouse_max_up_semitones=6.99792`
- `funhouse_max_down_semitones=-5.50531`
- `funhouse_max_step_semitones=2.01173`

## 6. Pitch FX Quality Improvement

- Added `applyPitchFxQualityPolish()` after Monster, Minion, and Funhouse.
- The polish is narrow and dynamic, based on the existing Special FX de-burr path.
- No broad lowpass blanket, global Air dulling, stereo widening, random modulation, dry doubling, or added large latency.

A4-K probe:

- `pitch_fx_quality_improved_pass=1`
- `pitch_fx_burr_reduced_pass=1`
- `pitch_fx_noise_reduced_pass=1`
- `special_fx_transient_preserved_pass=1`
- `no_chorus_smear_pass=1`
- `formant_artifact_low_pass=1`

## 7. Robot C4 / Poly-Saw Carrier Redesign

- Moved the carrier toward a stable C4-area pitch.
- Added phase-safe poly-saw/unison support with controlled detuned voices.
- Added harmonic support from root, third, fifth, octave, and a very small sub layer.
- Reduced low-following behavior so Robot sounds less like electric pitch trash.
- Kept oscillator richness as internal synthesis only; no Serum dependency or proprietary code.

A4-K probe:

- `robot_c4_carrier_or_stable_pitch_pass=1`
- `robot_poly_saw_carrier_richness_pass=1`
- `robot_detune_width_richer_pass=1`
- `robot_c4_focus_db=26.8028`
- `robot_carrier_richness_db=5.8524`

## 8. Robot Clarity Changes

- Reduced destructive modulation depth where it masked words.
- Preserved stronger speech-band articulation around the intelligibility range.
- Kept consonant support gated and reduced burr/noise bed.
- Kept output phase-safe and centered.

A4-K probe:

- `robot_words_clearer_than_a4j_pass=1`
- `robot_speech_intelligibility_band_pass=1`
- `robot_modulation_less_destructive_pass=1`
- `robot_noise_bed_low_pass=1`
- `robot_burr_reduced_pass=1`
- `robot_phase_safe_width_pass=1`
- `robot_no_dry_body_leak_pass=1`
- `robot_speech_ratio_db=2.45439`
- `robot_burr_ratio_db=-17.4039`

## 9. Probe Results

Fresh run:

- `Builds/Mac/SuperVoxV2A4KFormantRobotRefinementProbe`: PASS.
- `Builds/Mac/SuperVoxV2A4HPresetMappingV1RestoreProbe`: PASS.
- `Builds/Mac/SuperVoxV2A4C2LogicAuStabilityProbe`: PASS.
- `Builds/Mac/SuperVoxV2A2F2AirClickProbe`: PASS.
- `Builds/Mac/SuperVoxV2A2FAirBlackboxDeEssProbe`: PASS.
- `Builds/Mac/SuperVoxV2A3EqCompTapeProbe`: PASS.
- `Builds/Mac/SuperVoxLowBufferProbe`: PASS by exit code 0.
- `Builds/Mac/SuperVoxLowBufferRealtimeStressProbe`: PASS.

Main A4-K result:

- `v2_a4k_formant_robot_refinement_probe=PASS`
- `finite_pass=1`
- `boundary_pass=1`
- `low_buffer_pass=1`
- `logic_stability_pass=1`

## 10. Listening Package Path

`Tests/V2_A4K_FormantRobotRefinement_UserAudio/Listening_Package/`

Contents:

- `A4K_Rendered/`: current A4-K user-audio renders.
- `A4K_Diagnostics/`: silence, male vowel, female vowel, speech/sibilant, and pitch-slide diagnostics.
- `A4J_Comparison/`: direct A4-J rendered/diagnostic comparison extracts.
- `A4I_Comparison/`: direct A4-I rendered/diagnostic comparison extracts.
- `A4G_Comparison/`: direct A4-G rendered/diagnostic comparison extracts.
- `Blackbox_Reference_Notes/LOCAL_BLACKBOX_REFERENCE_STATUS.md`
- `README_LISTENING.md`
- `UI_MUTE_LABEL_NOTE.md`

Package size after pruning nested historical comparison copies: about 1.2 GB.

User listening approval is intentionally not claimed.

## 11. Build Result

Command:

`make -C Builds/Mac -j8`

Result:

- PASS, exit code 0.
- Standalone, AU, VST3, A4-K probe, and A4-K renderer targets built.
- Existing JUCE/project warning noise remains.
- Existing post-build ad-hoc signature/resource cleanup messages appeared, and the targets completed.

Standalone paired check:

- `standalone_launch_pass=1`
- `standalone_quit_pass=1`

## 12. AU Validation Result

Command:

`auval -v aufx SVox SuAu`

Result:

- PASS, exit code 0.
- `AU VALIDATION SUCCEEDED.`
- Manufacturer: `Super Audio`.
- AudioUnit Name: `Super Vox`.

## 13. Logic / AU Stability Result

Command:

`Builds/Mac/SuperVoxV2A4C2LogicAuStabilityProbe`

Result:

- `preset_popup_v1_sync_path_pass=1`
- `popup_dismiss_on_destruct=1`
- `timer_stop_on_destruct=1`
- `callback_clear_on_destruct=1`
- `processor_stress_pass=1`
- `editor_open_close_pass=1`
- `v2_a4c2_logic_au_stability_probe=PASS`

## 14. Low-Buffer / Realtime Stress Result

Commands:

- `Builds/Mac/SuperVoxLowBufferProbe`
- `Builds/Mac/SuperVoxLowBufferRealtimeStressProbe`

Result:

- `SuperVoxLowBufferProbe`: PASS by exit code 0.
- `low_buffer_realtime_stress_probe=PASS`.
- No nonfinite values reported in realtime stress output.
- Previously sensitive `noisy_music_assist` and `extreme_music_assist` scenarios pass at 32/64/128/256/512.

## 15. Preset System Untouched

Confirmed by A4-K source scope and probe:

- No preset system, preset mapping, preset popup, or preset UI changes were made in this A4-K pass.
- `preset_system_untouched_pass=1`.
- A4-H restore probe passed.

## 16. Electric Remains Hidden

Confirmed:

- Electric DSP compatibility path remains present for old states.
- Electric was not restored to the user-facing menu or A4-K listening renders.
- `electric_hidden_still_pass=1`.
- A4-H probe: `electric_hidden_from_ui_pass=PASS`.

## 17. Protected Systems Not Touched

This pass did not intentionally edit or retune:

- Telephone tone.
- Normal SuperVox presets/sound.
- AI denoise behavior.
- A2-F/A2-F2 Air tone and click guard.
- Hidden Air-linked De-Esser.
- A3 EQ / Compressor / Tape.
- Space / Reverb / Delay / Wide.
- Limiter / Clipper.
- IN/OUT independence.
- Global mute behavior.
- sealed V1 / OBS / VST2 / Windows worktrees.

Regression probes for A2-F2, A2-F, A3, A4-H, A4-C2, low-buffer, and realtime stress all passed.

## 18. Known Risks

- User listening approval is still required; this report does not claim final listening approval.
- Proprietary blackbox plugins were documented and used as public/manual references, but not headlessly rendered in this pass.
- Minion/Monster/Funhouse/Robot are now bolder by probe design; final taste may still need micro-adjustment.
- The project still emits existing build warnings unrelated to A4-K.

## 19. Next Step Reminder

User micro-adjust -> full preset re-adjustment -> final stability/丝滑感封板.
