# Super Vox V2 A4-E Special FX Open-Source Rebuild And UI Fix Report

## 1. Files Modified

A4-E relevant files:

- `CMakeLists.txt`
- `Source/PluginEditor.h`
- `Source/PluginEditor.cpp`
- `Source/DSP/SpecialFxProcessor.h`
- `Source/DSP/SpecialFxProcessor.cpp`
- `ThirdParty/signalsmith-stretch/signalsmith-stretch.h`
- `ThirdParty/signalsmith-stretch/LICENSE.txt`
- `ThirdParty/signalsmith-stretch/signalsmith-linear/stft.h`
- `ThirdParty/signalsmith-stretch/signalsmith-linear/fft.h`
- `ThirdParty/signalsmith-stretch/signalsmith-linear/LICENSE.txt`
- `Tools/v2_a4e_special_fx_algorithm_rebuild_probe.cpp`
- `Tools/v2_a4e_special_fx_open_source_rebuild_listening_render.cpp`
- `Docs/V2/V2_A4E_OPEN_SOURCE_ALGORITHM_REVIEW.md`
- `Docs/V2/V2_A4E_SPECIAL_FX_OPEN_SOURCE_REBUILD_AND_UI_FIX_REPORT.md`
- `Tests/V2_A4E_SpecialFX_OpenSourceRebuild_UserAudio/Listening_Package/`

The checkout still contains earlier V2 work from A1-A4-D; this report lists the files relevant to the A4-E patch.

## 2. UI1 Preset Bar Regression Root Cause

A4-D added collapsed-menu subtitle drawing in `PresetComboBox::drawPresetSummary()` through `selectedSubtitle`. That placed preset suitability/descriptive text inside the UI1 top preset selector, causing the collapsed bar to show more than the preset name.

## 3. UI1 Fix Summary

The collapsed UI1 preset selector now stores/draws only `selectedTitle`. `PresetComboBox::setSelectedSummary()` now accepts the preset title and special flag only. Preset descriptions remain available in the opened popup menu through the existing safe popup drawing path.

No unsafe JUCE popup root mutation was reintroduced.

## 4. Open-Source Algorithm Review Summary

Review document: `Docs/V2/V2_A4E_OPEN_SOURCE_ALGORITHM_REVIEW.md`

Reviewed public sources:

- Signalsmith Stretch: https://github.com/Signalsmith-Audio/signalsmith-stretch
- Signalsmith Stretch docs: https://signalsmith-audio.co.uk/code/stretch/
- Signalsmith Linear: https://github.com/Signalsmith-Audio/linear
- Rubber Band: https://breakfastquay.com/rubberband/
- WORLD: https://github.com/mmorise/World
- ReIm: https://github.com/nakakq/reim
- Auto-Tune Pro X manual concepts for Electric reference: https://antares-web-frontend.sfo3.cdn.digitaloceanspaces.com/documentation/pdfs/Auto-Tune_Pro_X_User_Guide_Version_10.3.1.pdf

The review found that the old hand-rolled modulation-delay pitch path was the likely source of chorus smear, unstable pitch/formant identity, and poor consonant clarity. A real spectral pitch/formant engine was needed for Monster, Minion, Funhouse, and Electric.

## 5. License Decision

Chosen integration:

- Signalsmith Stretch: MIT.
- Signalsmith Linear dependency: MIT.

Not integrated:

- Rubber Band: strong candidate, but GPL build is not suitable for direct source integration here without a commercial license path.
- WORLD: permissive, but heavier and better treated as a later voice-analysis/resynthesis research lane.
- ReIm: MIT and interesting for future robot/vocoder work, but not the best one-pass pitch/formant replacement for A4-E.

No proprietary code was copied.

## 6. Chosen Pitch/Formant Engine

A4-E integrates Signalsmith Stretch as the internal pitch/formant engine for the pitch/formant special FX path.

Implementation points:

- Linked stereo processing is used to avoid independent-channel chorus smear.
- Pitch/formant transforms are run through a shared block path, not per-channel delay tricks.
- Mode changes reset Special FX state to avoid stale engine state.
- Scratch buffers are kept on the processor object for stable low-buffer operation.

## 7. Monster Rebuild Summary

Monster now uses the clean pitch/formant engine with a downward character target, post-transform resonance/body cleanup, and transient/intelligibility preservation. It keeps the deep character while reducing the old muddy/boxy delay-transform artifacts.

Probe highlights:

- `monster_male_hz=76`
- `monster_female_hz=178`
- `monster_male_shift=-6.40119`
- `monster_female_shift=-6.55961`
- `monster_clarity_pass=1`

## 8. Minion Rebuild Summary

Minion now uses the same pitch/formant engine with an upward character target, plus post-transform box/nasal and harshness control. It is no longer a cartoon-fold style delay effect.

Probe highlights:

- `minion_male_hz=197`
- `minion_female_hz=375`
- `minion_male_shift=10.0883`
- `minion_female_shift=6.34055`
- `minion_clarity_pass=1`

## 9. Funhouse Rebuild Summary

Funhouse now uses smooth engine-driven pitch/formant motion instead of unstable stepped delay modulation. The motion remains obvious but is smoothed to avoid zippering and quality collapse.

Probe highlights:

- `funhouse_max_step_semitones=1.7147`
- `funhouse_smooth_quality_pass=1`

## 10. Electric Rebuild Summary

Electric now uses pitch analysis plus chromatic hard-tune correction through the clean pitch engine, with a small tuned harmonic anchor to make the lock audible without returning to the old noisy/strange layer.

Probe highlights:

- `electric_chromatic_error_cents=17.5186`
- `electric_max_pitch_step_semitones=6.76955`
- `electric_hardtune_pass=1`

## 11. Robot Rebuild Summary

Robot remains a processed-only self-vocoder/talkbox style path, with clearer speech-target behavior and reduced noise-bed dominance from the A4-D direction. A4-E did not replace it with Signalsmith because Robot is not primarily a pitch/formant octave transform.

Probe highlights:

- `robot_speech_clarity_ratio_db=-12.1891`
- `robot_noise_ratio_db=-20.131`
- `robot_pitch_hz=195`
- `robot_intelligibility_pass=1`
- `robot_noise_pass=1`

## 12. Probe Results

Required probe results:

- `SuperVoxV2A4ESpecialFxAlgorithmRebuildProbe`: PASS.
- `SuperVoxV2A4C2LogicAuStabilityProbe`: PASS.
- `SuperVoxV2A2F2AirClickProbe`: PASS.
- `SuperVoxV2A2FAirBlackboxDeEssProbe`: PASS.
- `SuperVoxV2A3EqCompTapeProbe`: PASS.
- `SuperVoxLowBufferProbe`: PASS by exit code 0.
- `SuperVoxLowBufferRealtimeStressProbe`: PASS.

A4-E probe key gates:

- `ui1_no_collapsed_subtitle_pass=1`
- `special_selected_text_red_pass=1`
- `no_red_dot_pass=1`
- `pitch_engine_license_ok=1`
- `pitch_engine_quality_pass=1`
- `finite_pass=1`
- `boundary_pass=1`
- `low_buffer_pass=1`
- `stereo_chorus_smear_pass=1`
- `v2_a4e_special_fx_algorithm_rebuild_probe=PASS`

## 13. Listening Package Path

Listening package:

`Tests/V2_A4E_SpecialFX_OpenSourceRebuild_UserAudio/Listening_Package/`

Generated file count:

- `548`

The package includes A4-E renders and copied A4-C/A4-D comparison material.

## 14. Build Result

Command:

`make -C Builds/Mac -j8`

Result:

- PASS, exit code 0.
- AU, VST3, and Standalone targets built.
- The build emitted existing JUCE warning noise; no A4-E build failure.

## 15. AU Validation Result

Command:

`auval -v aufx SVox SuAu`

Result:

- PASS.
- Output ended with `AU VALIDATION SUCCEEDED`.

## 16. Logic/AU Stability Result

Command:

`Builds/Mac/SuperVoxV2A4C2LogicAuStabilityProbe`

Result:

- PASS.
- `popup_mutation_removed=1`
- `modal_safe_pointer_pass=1`
- `special_fx_stress_pass=1`
- `processor_stress_pass=1`
- `editor_open_close_pass=1`
- `v2_a4c2_logic_au_stability_probe=PASS`

## 17. Low-Buffer/Realtime Stress Result

Commands:

- `Builds/Mac/SuperVoxLowBufferProbe`
- `Builds/Mac/SuperVoxLowBufferRealtimeStressProbe`

Results:

- `SuperVoxLowBufferProbe`: PASS by exit code 0.
- `SuperVoxLowBufferRealtimeStressProbe`: PASS.
- `noisy_music_assist` passed at 32/64/128/256/512.
- `extreme_music_assist` passed at 32/64/128/256/512.
- All stress rows reported `nonfinite=0`.

## 18. Protected Systems Not Touched

A4-E intentionally did not change:

- Special FX enum/parameter ID.
- Air/EQ parameter IDs.
- Tube tuning.
- Main compressor tuning.
- Space/Delay/Reverb tuning.
- Limiter tuning.
- Preset APVTS identity.
- OBS/VST2/Windows/sealed V1 paths.

The only UI change was the requested UI1 collapsed preset-summary rollback/red special text behavior. The Special FX DSP change was limited to the requested A4-E rebuild path.

## 19. Known Listening Risks

The metrics prove stability and remove the old implementation failure class, but user listening is still required.

Remaining subjective risks:

- Monster/Minion pitch amounts may still need final user micro-adjustment for exact character.
- Electric hard-tune lock may need taste tuning against real vocal phrases.
- Funhouse motion is smoother, but the exact modulation feel may need one more listening pass.
- Signalsmith spectral quality is far cleaner than the old delay trick, but formant color is still a taste decision.

No final listening approval is claimed here.

## 20. Next Step Reminder

Stop after A4-E.

Next order:

1. User micro-adjust.
2. Full preset re-adjustment.
3. Final stability / smoothness seal.
