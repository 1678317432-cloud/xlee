# Super Vox V2 A4-J Formant / Robot Quality Report

Date: 2026-06-23
Branch: `supervox-v2-dev`

## 1. Files Modified

- `CMakeLists.txt`
- `Source/DSP/SpecialFxProcessor.h`
- `Source/DSP/SpecialFxProcessor.cpp`
- `Tools/v2_a4j_formant_robot_quality_probe.cpp`
- `Tools/v2_a4j_formant_robot_quality_listening_render.cpp`
- `Docs/V2/V2_A4J_FORMANT_ROBOT_QUALITY_BLACKBOX_NOTES.md`
- `Docs/V2/V2_A4J_FORMANT_ROBOT_QUALITY_REPORT.md`
- `Tests/V2_A4J_FormantRobotQuality_UserAudio/Listening_Package/`

## 2. References / Manuals / Blackbox Used

Public references:

- Soundtoys Little AlterBoy product/manual: https://www.soundtoys.com/product/little-alterboy/ and https://www.soundtoys.com/wp-content/uploads/Little-AlterBoy-Manual.pdf
- Antares Auto-Tune Pro X user guide: https://antares-web-frontend.sfo3.cdn.digitaloceanspaces.com/documentation/pdfs/Auto-Tune_Pro_X_User_Guide_10.0.pdf
- Kilohearts Pitch Shifter: https://kilohearts.com/products/pitch_shifter
- Kilohearts Formant Filter: https://kilohearts.com/products/formant_filter
- Ableton Live 12 Vocoder manual: https://www.ableton.com/en/live-manual/12/live-audio-effect-reference/#vocoder
- Prior A4-G kHs notes: `Docs/V2/V2_A4G_KHS_PITCH_SHIFTER_BLACKBOX_NOTES.md`

Local blackbox components detected:

- `/Library/Audio/Plug-Ins/Components/Auto-Tune Pro.component`
- `/Library/Audio/Plug-Ins/Components/Auto-Tune Artist.component`
- `/Library/Audio/Plug-Ins/Components/kHs Pitch Shifter.component`
- `/Library/Audio/Plug-Ins/Components/kHs Formant Filter.component`
- `/Library/Audio/Plug-Ins/Components/MVocoder.component`
- `/Library/Audio/Plug-Ins/Components/Vocoder V.component`
- `/Library/Audio/Plug-Ins/Components/MAutoPitch.component`

No proprietary code, presets, or runtime dependencies were copied into SuperVox. Automated proprietary-plugin renders were not added in this pass; local availability is documented for manual PluginDoctor/DAW A-B.

## 3. Auto-Tune Formant Blackbox Result

Auto-Tune Pro/Artist are locally available. A4-J used public Auto-Tune Pro X documentation for the pitch/formant/throat split: pitch changes fundamental pitch, while formant/throat behavior changes perceived vocal size and identity.

No Auto-Tune hard-tune/Electric work was done in A4-J, and Electric remains hidden from V2 user-facing presets.

## 4. Little AlterBoy Availability / Reference Notes

Little AlterBoy was not found as a local installed plugin. Its public product/manual documentation was used only as a conceptual reference: pitch and formant are separate controls, and Monster/Minion character should come from pitch plus formant movement rather than pitch shift alone.

## 5. kHs Pitch Reference Notes

kHs Pitch Shifter and kHs Formant Filter are locally available. A4-J continues the A4-G decision: use kHs Pitch Shifter as a clean pitch-quality reference and add a separate SuperVox formant-character layer on top. SuperVox does not depend on kHs at runtime.

## 6. Monster Formant / Pitch Changes

Monster keeps the mono-centered clean pitch-down core and adds `applyMonsterFormantCharacter()`:

- adds low/body formant color around the lower vocal formant region;
- adds a small chest component;
- trims honk/nasal buildup;
- runs dynamic box control and narrow de-burr after the formant stage;
- no stereo widening, random modulation, dry doubling, or Telephone change.

A4-J probe:

- `monster_formant_down_character_pass=1`
- `monster_clarity_pass=1`
- `monster_formant_ratio_db=15.6352`

## 7. Minion Formant / Pitch Changes

Minion keeps the mono-centered clean pitch-up core and adds `applyMinionFormantCharacter()`:

- reduces body weight;
- increases upper formant focus and small/smile character;
- adds more obvious Minion-like formant-up identity;
- controls harshness/burr after the character stage;
- no cartoon fold as the main mechanism.

A4-J probe:

- `minion_formant_up_character_pass=1`
- `minion_character_more_obvious_pass=1`
- `minion_clarity_pass=1`
- `minion_formant_ratio_db=-33.81`

## 8. Funhouse Quality Changes

Funhouse keeps A4-I faster/deeper up/down pitch motion and adds `applyFunhouseFormantPolish()`:

- gentle formant-follow focus;
- small body reduction to keep motion clearer;
- dynamic box control and narrow de-burr;
- no zipper, no stereo smear, and no broad high-frequency dulling.

A4-J probe:

- `funhouse_quality_pass=1`
- `funhouse_up_down_motion_pass=1`
- `funhouse_artifact_low_pass=1`
- `funhouse_smoothness_pass=1`
- `funhouse_span_semitones=12.0872`
- `funhouse_max_step_semitones=1.12214`

## 9. Robot Clarity / Vocoder Changes

Robot stays a self-contained vocoder/talkbox path:

- voice input remains the modulator;
- richer poly-saw carrier adds root, slight detune, third, fifth, octave, and small sub support;
- speech-band envelope weights are increased;
- low-band mush is reduced;
- gated consonant edge remains controlled;
- `applyRobotClarityVocoder()` adds speech-band clarity floor and per-band envelope depth;
- `applySpecialFxDeBurr()` reduces high burr without a constant noise bed.

A4-J probe:

- `robot_words_clearer_pass=1`
- `robot_speech_intelligibility_band_pass=1`
- `robot_modulation_less_mushy_pass=1`
- `robot_noise_bed_low_pass=1`
- `robot_burr_reduced_pass=1`
- `robot_carrier_richness_pass=1`
- `robot_phase_safe_width_pass=1`
- `robot_speech_ratio_db=-4.61978`
- `robot_carrier_richness_db=-2.15909`
- `robot_burr_ratio_db=-24.1916`

## 10. Global Special FX De-Burr Pass

Applied only to Robot, Monster, Minion, and Funhouse:

- narrow dynamic burr-band suppression;
- envelope-smoothed and event/reactive;
- no full-band lowpass blanket;
- no Air suppression;
- no normal-chain processing change;
- Telephone remains excluded.

A4-J probe:

- `special_fx_burr_reduced_pass=1`
- `special_fx_air_not_dulled_pass=1`
- `special_fx_transient_preserved_pass=1`
- `special_fx_quality_pass=1`
- `formant_artifact_low_pass=1`
- `no_chorus_smear_pass=1`

## 11. Probe Results

`Builds/Mac/SuperVoxV2A4JFormantRobotQualityProbe`

- `electric_hidden_still_pass=1`
- `preset_system_untouched_pass=1`
- `telephone_untouched_pass=1`
- `monster_formant_down_character_pass=1`
- `minion_formant_up_character_pass=1`
- `minion_character_more_obvious_pass=1`
- `monster_clarity_pass=1`
- `minion_clarity_pass=1`
- `funhouse_quality_pass=1`
- `funhouse_up_down_motion_pass=1`
- `robot_words_clearer_pass=1`
- `robot_speech_intelligibility_band_pass=1`
- `robot_noise_bed_low_pass=1`
- `robot_burr_reduced_pass=1`
- `robot_carrier_richness_pass=1`
- `finite_pass=1`
- `boundary_pass=1`
- `low_buffer_pass=1`
- `logic_stability_pass=1`
- `v2_a4j_formant_robot_quality_probe=PASS`

Additional required probes:

- `SuperVoxV2A4HPresetMappingV1RestoreProbe=PASS`
- `v2_a4c2_logic_au_stability_probe=PASS`
- `v2_a2f2_air_click_probe=PASS`
- `v2_a2f_air_blackbox_deess_probe=PASS`
- `v2_a3_eq_comp_tape_probe=PASS`
- `SuperVoxLowBufferProbe`: PASS by exit code 0
- `low_buffer_realtime_stress_probe=PASS`

## 12. Listening Package Path

`Tests/V2_A4J_FormantRobotQuality_UserAudio/Listening_Package/`

Contents:

- `A4J_Rendered/`: current user-audio renders for baseline, Telephone, Robot, Monster, Minion, and Funhouse.
- `A4J_Diagnostics/`: silence, male vowel, female vowel, sibilant speech, and pitch slide diagnostics.
- `A4G_Comparison/`: copied previous A4-G package when present.
- `A4I_Comparison/`: copied previous A4-I package when present.
- `Blackbox_Reference_Notes/LOCAL_BLACKBOX_REFERENCE_STATUS.md`
- `README_LISTENING.md`

User listening approval is intentionally not claimed.

## 13. Build Result

Command:

`make -C Builds/Mac -j8`

Result:

- PASS, exit code 0.
- Standalone, AU, VST3, A4-J probe, and A4-J renderer targets built.
- Existing JUCE/project warning noise remains.
- Existing post-build ad-hoc signature/resource cleanup messages appeared, and the targets completed.

## 14. AU Validation Result

Command:

`auval -v aufx SVox SuAu`

Result:

- PASS, exit code 0.
- `AU VALIDATION SUCCEEDED.`

Standalone check required by user rule:

- Launched `Builds/Mac/SuperVox_artefacts/Release/Standalone/Super Vox.app`.
- `standalone_launch_pass=1`
- `standalone_quit_pass=1`

## 15. Logic / AU Stability Result

`Builds/Mac/SuperVoxV2A4C2LogicAuStabilityProbe`

- `preset_popup_v1_sync_path_pass=1`
- `popup_dismiss_on_destruct=1`
- `timer_stop_on_destruct=1`
- `callback_clear_on_destruct=1`
- `modal_safe_pointer_pass=1`
- `red_text_safe_pass=1`
- `meter_channel_clamp_pass=1`
- `special_fx_clamp_pass=1`
- `special_fx_stress_pass=1`
- `processor_stress_pass=1`
- `editor_open_close_pass=1`
- `v2_a4c2_logic_au_stability_probe=PASS`

## 16. Low-Buffer / Realtime Stress Result

`Builds/Mac/SuperVoxLowBufferProbe`

- PASS by exit code 0.

`Builds/Mac/SuperVoxLowBufferRealtimeStressProbe`

- `low_buffer_realtime_stress_probe=PASS`
- `noisy_music_assist` passed at block sizes 32, 64, 128, 256, and 512.
- `extreme_music_assist` passed at block sizes 32, 64, 128, 256, and 512.
- nonfinite count remained 0 in reported scenarios.

## 17. Confirm Preset System Untouched

Confirmed by source scope and A4-H probe:

- no preset selector/UI edit in A4-J;
- no preset mapping edit in A4-J;
- no factory index compaction;
- no blank Electric slot;
- Electric remains hidden but state-compatible.

## 18. Confirm Electric Remains Hidden

A4-J did not bring Electric back.

Probe evidence:

- `electric_hidden_still_pass=1`
- A4-J listening package intentionally omits Electric user renders.

## 19. Confirm Protected Systems Not Touched

Not intentionally touched in A4-J:

- Telephone tone;
- preset system / preset mapping / preset popup / preset UI;
- Electric visibility;
- normal SuperVox presets/sound;
- AI denoise;
- A2-F/A2-F2 Air tone and click guard;
- hidden Air-linked De-Esser;
- A3 EQ / Compressor / Tape;
- Space / Reverb / Delay / Wide;
- Limiter / Clipper;
- IN/OUT independence;
- Global mute behavior;
- sealed V1 / OBS / VST2 / Windows worktrees.

## 20. Known Risks

- User listening approval is not claimed.
- Automated headless proprietary-plugin renders were not produced; local plugin availability and public manuals are documented instead.
- Monster/Minion/Funhouse still use the existing legal Signalsmith-based pitch core plus SuperVox formant shaping; final taste may still require user micro-adjust.
- Robot clarity and carrier richness improved by probe metrics, but the exact robot/talkbox taste remains a listening decision.
- Build still emits existing warning noise and post-build signing/resource cleanup messages before successful completion.

## 21. Next Step Reminder

User micro-adjust -> full preset re-adjustment -> final stability/smoothness sealing.
