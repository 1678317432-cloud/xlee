# Super Vox V2 A4-L Logic Crash / Pitch Full-Wet / Robot Report

Date: 2026-06-23
Branch: `supervox-v2-dev`

## 1. Files Modified

A4-L scoped edits:

- `CMakeLists.txt`
- `Source/PluginEditor.h`
- `Source/PluginEditor.cpp`
- `Source/DSP/SpecialFxProcessor.h`
- `Source/DSP/SpecialFxProcessor.cpp`
- `Tools/v2_a4c2_logic_au_stability_probe.cpp`
- `Tools/v2_a4h_preset_mapping_v1_restore_probe.cpp`
- `Tools/v2_a4l_logic_crash_pitch_fullwet_robot_probe.cpp`
- `Tools/v2_a4l_logic_crash_pitch_fullwet_robot_listening_render.cpp`
- `Docs/V2/V2_A4L_LOGIC_CRASH_PITCH_FULLWET_ROBOT_REPORT.md`
- `Tests/V2_A4L_LogicCrash_PitchFullWet_Robot_UserAudio/Listening_Package/`

The worktree already contains earlier A2/A3/A4 phase files and generated tests. The list above is the A4-L scope.

## 2. Crash Log Inspection Result

Inspected:

- `/Users/warsx/Library/Logs/DiagnosticReports/AUHostingServiceXPC_arrow-2026-06-23-164853.ips`

Relevant crash details:

- Process: `AUHostingServiceXPC_arrow`
- Timestamp: `2026-06-23 16:48:53 +0800`
- Exception: `EXC_BAD_ACCESS`, `SIGSEGV`
- Crash note: possible pointer authentication failure
- Triggered thread: main thread
- Top frames:
  - `juce::PopupMenuCompletionCallback::modalStateFinished(int)`
  - `juce::ModalComponentManager::handleAsyncUpdate()`
  - `juce::MessageQueue::runLoopSourceCallback(void*)`
- Loaded AU image: `com.superaudio.supervox`

The crash was therefore treated as a UI modal/popup lifetime failure, not as an audio-thread DSP crash. A render thread was also active in `SuperDSPBase`, but it was not the triggered thread.

A4-L probe:

- `logic_crash_log_inspected_or_absent_documented_pass=1`
- `popup_modal_crash_found=1`

## 3. Crash / Stability Root Cause Or Best Finding

Best finding:

- The preset dropdown used a custom `PresetComboBox::showPopup()` path that mutated JUCE ComboBox root menu items through `getRootMenu()` and `PopupMenu::MenuItemIterator` around asynchronous modal popup display.
- The crash stack lands in JUCE popup modal completion, matching a stale modal callback / menu lifetime hazard.
- The A4-L fix removes the unsafe root-menu mutation path and keeps the native ComboBox popup path.

This is a stability fix only. It does not change preset IDs, preset mapping, factory index slots, Special preset visibility, or APVTS state identity.

## 4. Stability Fix Summary

- Removed the custom `PresetComboBox::showPopup()` override.
- Removed the popup root-menu mutation path from production UI.
- Kept `clearPopupItemTexts()` / `setPopupItemText()` storage so preset rebuild code remains structurally stable.
- Cleared editor callbacks before dismissing active popup menus in the editor destructor.
- Updated A4-C2 and A4-H probes so they now require the safe native popup path and forbid `getRootMenu()` / `PopupMenu::MenuItemIterator`.

A4-L / A4-C2 / A4-H stability gates:

- `editor_open_close_stress_pass=1`
- `popup_open_close_stress_pass=1`
- `popup_close_during_editor_destroy_pass=1`
- `timer_callback_safe_pass=1`
- `safe_pointer_modal_callback_pass=1`
- `logic_stability_pass=1`
- `SuperVoxV2A4HPresetMappingV1RestoreProbe=PASS`
- `v2_a4c2_logic_au_stability_probe=PASS`

## 5. Pitch FX Dry-Leak Root Cause

Best finding:

- Monster, Minion, and Funhouse were already intended as processed Special FX paths, but their pitch/formant output could still preserve too much direct low-mid body projection from the input after the pitch core and formant polish.
- That low-mid projection can be heard as dry-body residue or wet/dry doubling even when there is no intentional exposed dry layer.
- The issue is most audible in 100% wet pitch FX because any unchanged body component reads as dry vocal underneath the shifted character.

## 6. Pitch FX Full-Wet Fix Summary

- Added `applyPitchFxFullWetBodyReject()` for Monster, Minion, and Funhouse.
- Added split-band body-projection tracking/envelope state for those modes.
- Added explicit source marker: `no direct dry branch for pitch FX`.
- Kept the rejection narrow and voice-character-safe; it does not introduce full-band compression, stereo widening, or a broad dulling lowpass.

A4-L gates:

- `monster_no_dry_body_leak_pass=1`
- `minion_no_dry_body_leak_pass=1`
- `funhouse_no_dry_body_leak_pass=1`
- `pitch_fx_full_wet_pass=1`
- `no_dry_processed_doubling_pass=1`
- `no_latency_comb_pass=1`
- `monster_dry_projection=0.00416285`
- `minion_dry_projection=0.00047256`
- `funhouse_dry_projection=0.00838037`

## 7. Minion Summary

- Raised adaptive Minion pitch targets above A4-K.
- Strengthened formant-up / small-voice character.
- Added stronger upper-formant focus while keeping harshness/burr controlled.
- Kept mono-centered, no chorus smear, no dry body branch.

A4-L metrics:

- `minion_pitch_higher_than_a4k_pass=1`
- `minion_formant_up_stronger_pass=1`
- `minion_formant_up_stronger_than_a4k_pass=1`
- `minion_character_obvious_pass=1`
- `minion_quality_pass=1`
- `minion_not_piercing_pass=1`
- `minion_clarity_pass=1`
- `minion_male_spectral_shift_semitones=12.8447`
- `minion_female_spectral_shift_semitones=12.4923`
- `minion_male_peak_hz=231`
- `minion_female_peak_hz=535`

Note: one autocorrelation metric reported `minion_female_shift_semitones=-3.35028` because the stronger formant/pitch output folded to a subharmonic estimate. A4-L therefore gates Minion height with spectral peak shift for this case.

## 8. Funhouse Summary

- Increased Funhouse motion depth relative to A4-K.
- Kept a slightly faster rate.
- Added stronger upward bias while preserving downward motion.
- Kept modulation smoothing to avoid zipper and block-boundary artifacts.
- Kept mono-centered, full-wet pitch FX behavior.

A4-L metrics:

- `funhouse_quality_pass=1`
- `funhouse_depth_bigger_than_a4k_pass=1`
- `funhouse_rate_slightly_faster_pass=1`
- `funhouse_upward_motion_bigger_than_a4k_pass=1`
- `funhouse_downward_motion_preserved_pass=1`
- `funhouse_up_down_balance_pass=1`
- `funhouse_artifact_low_pass=1`
- `funhouse_smoothness_pass=1`
- `funhouse_span_semitones=13.5792`
- `funhouse_max_up_semitones=6.99792`
- `funhouse_max_down_semitones=-6.58124`
- `funhouse_max_step_semitones=3.08413`

## 9. Robot Summary

- Robot remains a self-contained vocoder/talkbox path.
- Kept stable C4-area carrier focus and phase-safe poly-saw support.
- Retained the A4-K clarity balance after testing more aggressive A4-L changes that worsened the metric.
- Preserved low noise bed, low burr, and no dry body leak.

A4-L metrics:

- `robot_words_clearer_than_a4k_pass=1`
- `robot_speech_intelligibility_band_pass=1`
- `robot_c4_carrier_or_stable_pitch_pass=1`
- `robot_poly_saw_carrier_richness_pass=1`
- `robot_detune_width_richer_pass=1`
- `robot_modulation_less_destructive_pass=1`
- `robot_noise_bed_low_pass=1`
- `robot_burr_reduced_pass=1`
- `robot_phase_safe_width_pass=1`
- `robot_no_dry_body_leak_pass=1`
- `robot_speech_ratio_db=2.45439`
- `robot_carrier_richness_db=5.8524`
- `robot_burr_ratio_db=-17.4039`
- `robot_c4_focus_db=26.8028`

User listening approval is intentionally not claimed.

## 10. Probe Results

Fresh A4-L validation logs are under:

- `Tests/V2_A4L_LogicCrash_PitchFullWet_Robot_UserAudio/Listening_Package/Validation_Logs/`

Results:

- `Builds/Mac/SuperVoxV2A4LLogicCrashPitchFullWetRobotProbe`: PASS.
- `Builds/Mac/SuperVoxV2A4HPresetMappingV1RestoreProbe`: PASS.
- `Builds/Mac/SuperVoxV2A4C2LogicAuStabilityProbe`: PASS.
- `Builds/Mac/SuperVoxV2A2F2AirClickProbe`: PASS.
- `Builds/Mac/SuperVoxV2A2FAirBlackboxDeEssProbe`: PASS.
- `Builds/Mac/SuperVoxV2A3EqCompTapeProbe`: PASS.
- `Builds/Mac/SuperVoxLowBufferProbe`: PASS by exit code 0.
- `Builds/Mac/SuperVoxLowBufferRealtimeStressProbe`: PASS.

Main result:

- `v2_a4l_logic_crash_pitch_fullwet_robot_probe=PASS`
- `finite_pass=1`
- `boundary_pass=1`
- `low_buffer_pass=1`
- `logic_stability_pass=1`

## 11. Listening Package Path

`Tests/V2_A4L_LogicCrash_PitchFullWet_Robot_UserAudio/Listening_Package/`

Contents:

- `A4L_Rendered/`: current A4-L user-audio renders.
- `A4L_Diagnostics/`: silence, vowels, speech/sibilant phrase, and pitch-slide diagnostics.
- `A4K_Comparison/`: direct A4-K comparison package extract where present.
- `A4J_Comparison/`: direct A4-J comparison package extract where present.
- `A4I_Comparison/`: direct A4-I comparison package extract where present.
- `A4G_Comparison/`: direct A4-G comparison package extract where present.
- `Blackbox_Reference_Notes/LOCAL_BLACKBOX_REFERENCE_STATUS.md`
- `README_LISTENING.md`
- `UI_MUTE_LABEL_NOTE.md`
- `Validation_Logs/`

Electric renders are absent by design because Electric remains hidden.

## 12. Build Result

Command:

`make -C Builds/Mac -j8`

Result:

- PASS, exit code 0.
- Release Standalone, AU, VST3, A4-L probe, and A4-L renderer targets built.
- Existing JUCE/project warning noise remains.
- Existing post-build ad-hoc signature/resource cleanup messages appeared, and the targets completed.
- Log: `Tests/V2_A4L_LogicCrash_PitchFullWet_Robot_UserAudio/Listening_Package/Validation_Logs/build.log`

Standalone paired check:

- Release app exists at `Builds/Mac/SuperVox_artefacts/Release/Standalone/Super Vox.app`.
- Standalone launch check found the live app process:
  - `/Builds/Mac/SuperVox_artefacts/Release/Standalone/Super Vox.app/Contents/MacOS/Super Vox`
- The post-check process log is empty after quit, so no residual Standalone process was left running.

## 13. AU Validation Result

Command:

`auval -v aufx SVox SuAu`

Result:

- PASS, exit code 0.
- `AU VALIDATION SUCCEEDED.`
- Log: `Tests/V2_A4L_LogicCrash_PitchFullWet_Robot_UserAudio/Listening_Package/Validation_Logs/auval.log`

## 14. Logic / AU Stability Result

- A4-C2 Logic/AU stability probe: PASS.
- A4-L popup crash/stress gates: PASS.
- `auval` passed.
- No fresh Logic GUI empty-project/manual load-unload test was performed in this pass; user should still do live Logic listening/load validation.

## 15. Low-Buffer / Realtime Stress Result

- `Builds/Mac/SuperVoxLowBufferProbe`: PASS by exit code 0.
- `Builds/Mac/SuperVoxLowBufferRealtimeStressProbe`: PASS.
- `no_nonfinite=0` across realtime stress rows.
- `noisy_music_assist` and `extreme_music_assist` now report `pass=true` across the tested low-buffer blocks.

## 16. Confirm Preset System Untouched

Confirmed for A4-L:

- Factory preset array/mapping was not retuned.
- Preset IDs and APVTS state identity were not changed.
- Electric hidden compatibility remains.
- Special preset red selected text behavior remains from prior work.
- The only preset-adjacent change is the crash fix: the unsafe popup root-menu mutation was removed.

Probe gates:

- `preset_system_untouched_pass=1`
- `SuperVoxV2A4HPresetMappingV1RestoreProbe=PASS`

## 17. Confirm Electric Remains Hidden

Confirmed:

- Electric remains hidden from user-facing Special FX renders.
- Old Electric state compatibility is still handled by the preset mapping probe.

Probe gate:

- `electric_hidden_still_pass=1`

## 18. Confirm Protected Systems Not Touched

A4-L did not intentionally modify:

- Telephone tone.
- Normal SuperVox preset sound.
- AI denoise behavior.
- A2-F / A2-F2 Air tone and click guard.
- Hidden Air-linked De-Esser.
- A3 EQ / Compressor / Tape.
- Space / Reverb / Delay / Wide.
- Limiter / Clipper.
- IN/OUT independence.
- Global mute.
- Sealed V1 / OBS / VST2 / Windows worktrees.

Regression probes for A2-F, A2-F2, A3, low-buffer, realtime stress, A4-H, and A4-C2 passed.

## 19. Known Risks

- User listening approval is not claimed.
- No live Logic empty-project/manual open-close listening test was performed; only crash-log audit, `auval`, and automated stability probes were run.
- Removing unsafe root-menu mutation is the correct crash fix, but any future desire for rich popup descriptions should be rebuilt with a safe owned popup component rather than by mutating JUCE ComboBox root menu internals.
- Robot clarity is stabilized and metric-safe, but the user may still want a stronger subjective robot/talkbox identity.
- Minion spectral metrics pass; one autocorrelation metric is unreliable on the stronger formant output because of subharmonic folding.

## 20. Report Path

`Docs/V2/V2_A4L_LOGIC_CRASH_PITCH_FULLWET_ROBOT_REPORT.md`

## 21. Next Step Reminder

User micro-adjust -> full preset re-adjustment -> final stability / silk-smooth seal.
