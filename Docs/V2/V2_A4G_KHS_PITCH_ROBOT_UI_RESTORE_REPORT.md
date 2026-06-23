# Super Vox V2 A4-G kHs Pitch / Robot / UI Restore Report

## 1. Files Modified

- `CMakeLists.txt`
- `Source/PluginEditor.h`
- `Source/PluginEditor.cpp`
- `Source/Core/SuperVoxPreset.h`
- `Source/PluginProcessor.cpp`
- `Source/DSP/SpecialFxProcessor.cpp`
- `Tools/v2_a4g_pitch_robot_ui_probe.cpp`
- `Tools/v2_a4g_pitch_robot_ui_listening_render.cpp`
- `Docs/V2/V2_A4G_KHS_PITCH_SHIFTER_BLACKBOX_NOTES.md`
- `Docs/V2/V2_A4G_KHS_PITCH_ROBOT_UI_RESTORE_REPORT.md`
- `Tests/V2_A4G_KhsPitch_Robot_UI_UserAudio/Listening_Package/`

## 2. UI Rule Compliance

UI1 collapsed preset selector remains name-only. No collapsed subtitle, no description, no red dot/prefix, and no resized special-mode text were added.

The opened preset popup restores small description/usage text through `PresetComboBox` owned popup row data:

- collapsed ComboBox item text uses `getPresetDisplayText(preset)`;
- popup row text uses `getPresetMenuText(preset)`;
- popup callback uses `juce::Component::SafePointer<PresetComboBox>`;
- no JUCE internal popup root mutation path is used.

## 3. Opened Menu Description Restore

Opened menu descriptions are restored for factory presets and user preset rows. The previous unsafe popup mutation pattern remains absent:

- no `getRootMenu`;
- no `PopupMenu::MenuItemIterator`;
- no `originalTexts` restore path.

## 4. Electric Removal / Fallback

Electric is hidden from the user-facing preset menu by adding `visibleInPresetMenu = false` to the existing `streamer_fx_electric` preset entry.

Compatibility choice:

- `SpecialFxType::electric` enum/value remains for saved state and AU parameter compatibility.
- Saved/runtime Electric state is sanitised to `SpecialFxType::none` in `SpecialFxProcessor`.
- Applying the hidden Electric factory preset also writes `SPECIAL_FX_TYPE = none`.
- No blank slot appears in the opened preset menu.

The host AU parameter value string still contains Electric for compatibility, but the SuperVox UI/preset menu no longer exposes it.

## 5. kHs Pitch Shifter Blackbox Result

Local references found:

- `/Library/Audio/Plug-Ins/Components/kHs Pitch Shifter.component`
- `/Library/Audio/Plug-Ins/VST3/Kilohearts/kHs Pitch Shifter.vst3`
- `/Applications/PluginDoctor.app`

Official reference: https://kilohearts.com/products/pitch_shifter

Official behavior used:

- Pitch is semitone-based.
- Jitter adds randomness, so A4-G uses no random pitch movement.
- Grain Size affects the audio grain length.
- Mix can introduce dry signal, so A4-G stays 100 percent wet with no dry doubling.
- Correlate is described as the clearer option for many inputs, so A4-G prioritises clean, centered pitch movement.

Automated proprietary-plugin renders were not added to the build. The local plugin paths are documented for manual PluginDoctor/DAW A-B, and SuperVox does not require any proprietary plugin at runtime.

## 6. Monster Pitch Result

Monster was retuned toward a cleaner kHs-style down pitch path:

- same mono-centered clean pitch core;
- no stereo widening;
- no dry doubling;
- formant offset removed;
- post-drive reduced;
- dynamic box control retained but softened.

Probe:

- `monster_male_shift=-7.33722`
- `monster_female_shift=-5.89184`
- `monster_khs_similarity_or_quality_pass=1`

## 7. Minion Pitch Result

Minion uses the same clean pitch core upward:

- formant offset removed;
- less upper-high clamp/harshness shaping;
- no cartoon-fold core;
- no stereo widening.

Probe:

- `minion_male_shift=10.35`
- `minion_female_shift=6.20149`
- `minion_khs_similarity_or_quality_pass=1`

## 8. Funhouse Pitch Result

Funhouse keeps smooth moving pitch motion while removing extra formant modulation:

- smoother glide;
- softened post-shaping;
- no zipper;
- no stereo smear.

Probe:

- `funhouse_max_step_semitones=0.558511`
- `funhouse_quality_pass=1`

## 9. Robot Clarity Rebuild

Robot was rebuilt for clearer talkbox/vocoder speech transfer:

- speech-band envelope weights increased;
- low-band weight reduced;
- stable carrier follows the detected voice in a lower robot register;
- consonant support is high-passed and gated;
- random noise layer reduced to consonant-only support;
- output stays mono-centered.

Probe:

- `robot_speech_clarity_ratio_db=1.18283`
- `robot_noise_ratio_db=-20.2297`
- `robot_consonant_ratio_db=-11.4393`
- `robot_pitch_hz=146`
- `robot_intelligibility_pass=1`
- `robot_noise_bed_low_pass=1`
- `robot_consonant_clarity_pass=1`
- `robot_no_random_modulation_pass=1`

## 10. Mono-Center / Stereo Result

All visible special modes continue using one mono-centered voice path copied to all output channels.

Probe:

- `special_fx_mono_center_pass=1`
- `no_special_fx_widening_pass=1`
- `no_chorus_smear_pass=1`

## 11. Dry Leak / Consonant Support Status

Monster, Minion, Funhouse, and Robot are 100 percent wet special paths with no dry body parallel. Robot consonant support is controlled by high-passed/gated consonant edge plus a very low noise layer only when consonant energy is present.

Electric dry-leak tuning was stopped; Electric now falls back to None.

## 12. Probe Results

`SuperVoxV2A4GPitchRobotUiProbe`: PASS

Key gates:

- `ui1_collapsed_name_only_pass=1`
- `opened_menu_descriptions_restored_pass=1`
- `special_selected_red_same_size_pass=1`
- `no_red_dot_pass=1`
- `electric_hidden_from_ui_pass=1`
- `electric_saved_state_safe_fallback_pass=1`
- `telephone_locked_pass=1`
- `khs_pitch_blackbox_available_or_documented=1`
- `monster_khs_similarity_or_quality_pass=1`
- `minion_khs_similarity_or_quality_pass=1`
- `funhouse_quality_pass=1`
- `robot_intelligibility_pass=1`
- `finite_pass=1`
- `boundary_pass=1`
- `low_buffer_pass=1`

Other required probes:

- `SuperVoxV2A4C2LogicAuStabilityProbe`: PASS
- `SuperVoxV2A2F2AirClickProbe`: PASS
- `SuperVoxV2A2FAirBlackboxDeEssProbe`: PASS
- `SuperVoxV2A3EqCompTapeProbe`: PASS
- `SuperVoxLowBufferProbe`: PASS by exit code 0
- `SuperVoxLowBufferRealtimeStressProbe`: PASS

## 13. Listening Package Path

`Tests/V2_A4G_KhsPitch_Robot_UI_UserAudio/Listening_Package/`

Contents:

- `A4G_Rendered/`
- `A4G_Diagnostics/`
- `A4F_Comparison/` when available
- `Blackbox_Reference_Notes/`
- `README_LISTENING.md`

Electric is intentionally absent from A4-G user-facing renders.

## 14. Build Result

`make -C Builds/Mac -j8`: PASS

Build created/updated Standalone, AU, and VST3 artefacts. Existing warning noise from JUCE/project code remains; no A4-G build failure.

## 15. AU Validation Result

`auval -v aufx SVox SuAu`: PASS

Result included:

`AU VALIDATION SUCCEEDED.`

## 16. Logic / AU Stability Result

`SuperVoxV2A4C2LogicAuStabilityProbe`: PASS

Relevant gates:

- `popup_mutation_removed=1`
- `popup_dismiss_on_destruct=1`
- `modal_safe_pointer_pass=1`
- `editor_open_close_pass=1`

## 17. Low-Buffer / Realtime Stress Result

`SuperVoxLowBufferProbe`: PASS by exit code 0.

`SuperVoxLowBufferRealtimeStressProbe`: PASS.

No nonfinite values and no crash were reported. Realtime stress includes noisy/extreme music assist boundary scenarios passing.

## 18. Protected Systems Not Touched

Confirmed not intentionally touched:

- Telephone tone logic;
- normal SuperVox preset sound path beyond Electric visibility/fallback handling;
- AI denoise;
- A2-F/A2-F2 Air tone and click guard;
- hidden Air-linked De-Esser;
- A3 EQ/Compressor/Tape;
- Space/Reverb/Delay/Wide;
- Limiter/Clipper;
- IN/OUT independence;
- Global mute;
- sealed V1 / OBS / VST2 / Windows worktrees.

## 19. Known Risks

- User listening approval is not claimed.
- kHs Pitch Shifter was found locally, but automated headless proprietary-plugin renders were not produced in this pass.
- Host automation can still see the Electric parameter value string for AU state compatibility, but SuperVox UI/preset selection hides Electric and runtime maps it to None.
- Robot clarity is improved by probe metrics, but final taste still depends on user listening.

## 20. Next Step Reminder

User micro-adjust -> full preset re-adjustment -> final stability/丝滑感封板.
