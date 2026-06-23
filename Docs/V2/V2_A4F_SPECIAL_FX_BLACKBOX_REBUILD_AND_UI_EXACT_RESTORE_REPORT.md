# Super Vox V2 A4-F Special FX Blackbox Rebuild And UI Exact Restore Report

## 1. Files Modified

- `CMakeLists.txt`
- `Source/PluginEditor.h`
- `Source/PluginEditor.cpp`
- `Source/DSP/SpecialFxProcessor.h`
- `Source/DSP/SpecialFxProcessor.cpp`
- `Tools/v2_a4f_special_fx_blackbox_rebuild_probe.cpp`
- `Tools/v2_a4f_special_fx_blackbox_rebuild_listening_render.cpp`
- `Docs/V2/V2_A4F_SPECIAL_FX_ALGORITHM_DECISION.md`
- `Docs/V2/V2_A4F_SPECIAL_FX_BLACKBOX_REBUILD_AND_UI_EXACT_RESTORE_REPORT.md`
- `Tests/V2_A4F_SpecialFX_BlackboxRebuild_UserAudio/Listening_Package/`

## 2. UI Exact Restore Summary

A4-F restores the UI1 collapsed preset selector to the native ComboBox label path: preset name only, original selector hierarchy, original selector font path, original selector control size, original alignment, and no collapsed subtitle.

The selected special preset color is applied through the same ComboBox/Label text color path as normal presets, so the text remains the same size and layout while changing only to the special red color.

## 3. Why A4-E UI Was Wrong

A4-E used a custom collapsed preset summary drawing path. That made the preset name read visually too large, closer to the adjacent main buttons, and it introduced a subtitle/description path that the user explicitly rejected for the collapsed UI1 bar.

A4-F removes that custom summary path.

## 4. Algorithm Decision

A4-F does not continue the rejected stereo/decorrelated integration path. The root practical problem was not only pitch algorithm choice; the Special FX path could run independently per channel, which made duplicated mono material become a wide/chorus-like image.

The selected V2 patch path is:

- keep the existing legally safer MIT Signalsmith Stretch dependency already introduced before A4-F;
- force all Special FX voice modes through one mono-centered processing path;
- duplicate the centered processed signal back to output channels;
- remove dry/processed stereo doubling behavior for these modes;
- retune Electric and Robot on top of that mono-centered path.

This avoids a new release-critical dependency change while fixing the reported stereo smear and wrong imaging.

## 5. License Decision

No GPL code was integrated. No proprietary code was copied.

Reviewed practical options are summarized in `Docs/V2/V2_A4F_SPECIAL_FX_ALGORITHM_DECISION.md`:

- Rubber Band: GPL/commercial, not integrated.
- SoundTouch: LGPL/commercial, not integrated in A4-F.
- WORLD: modified BSD and promising for future speech transformation, not integrated in this patch due size/risk.
- ReIm: MIT, promising for later robot/vocoder work, not integrated in this patch.
- AutoTalent/x42/zita-at1 family: useful references, GPL family risk, not integrated.
- Auto-Tune/MVocoder/Vocoder V: local blackbox references only, no code copied.

## 6. Blackbox References Created / Not Created

Created:

- A4-F rendered listening files.
- A4-F diagnostic renders.
- A4E/A4D/A4C comparison folders copied into the A4-F listening package where available.
- README/listening checklist in the listening package.

Not created:

- Headless proprietary Auto-Tune/MVocoder/Vocoder V reference renders. The local plugins are available, and PluginDoctor is installed, but PluginDoctor behaved as a GUI app without a usable command-line render path during this pass.

## 7. Monster Rebuild

Monster is processed through the mono-centered Special FX path, preventing duplicated mono input from becoming wide. The shifted result is no longer produced by independent left/right pitch engines.

Probe:

- `monster_male_hz=75`
- `monster_female_hz=178`
- `monster_male_shift=-6.63049`
- `monster_female_shift=-6.55961`
- `monster_clarity_pass=1`

## 8. Minion Rebuild

Minion uses the same mono-centered pitch/formant path principle as Monster, with upward character while keeping left/right output locked for mono input.

Probe:

- `minion_male_hz=194`
- `minion_female_hz=375`
- `minion_male_shift=9.82264`
- `minion_female_shift=6.34055`
- `minion_clarity_pass=1`

## 9. Funhouse Rebuild

Funhouse keeps the pitch motion but runs through the same mono-centered path and smooth transition gate.

Probe:

- `funhouse_max_step_semitones=1.68058`
- `funhouse_smooth_quality_pass=1`

## 10. Electric Rebuild

Electric was retuned toward a harder chromatic correction identity with less dry body leakage and no stereo chorus path.

Probe:

- `electric_no_dry_body_leak_pass=1`
- `electric_chromatic_error_cents=21.5852`
- `electric_chromatic_grid_pass=1`
- `electric_hardtune_identity_pass=1`
- `electric_no_chorus_pass=1`

Note: the cents metric is an offline autocorrelation estimate and is still a proxy. User listening remains required for Auto-Tune-style identity.

## 11. Robot Rebuild

Robot was retuned for clearer speech bands, lower noise bed, stable mono-centered output, and no random stereo modulation.

Probe:

- `robot_speech_clarity_ratio_db=-7.62808`
- `robot_noise_ratio_db=-19.5986`
- `robot_pitch_hz=203`
- `robot_intelligibility_pass=1`
- `robot_noise_bed_reduced_pass=1`
- `robot_no_random_modulation_pass=1`

## 12. Mono-Center / Stereo Fix

All non-none Special FX modes now use `processMonoCentered()`:

- downmix the current Special FX input block to one mono scratch buffer;
- run one centered voice effect path;
- copy that centered processed signal to all output channels.

Probe:

- `special_fx_mono_center_pass=1`
- `no_special_fx_stereo_widening_pass=1`
- `no_chorus_smear_pass=1`

## 13. Dry-Leak Status

Electric no longer keeps an obvious full dry vocal body layer after retuning. A small controlled consonant/high-frequency path remains for intelligibility and is filtered/limited to avoid restoring full dry body.

Robot remains 100% processed in the Special FX path; any consonant support is part of the robot synthesis path, not a full dry vocal body copy.

## 14. Probe Results

Final probe run:

- `SuperVoxV2A4FSpecialFxBlackboxRebuildProbe`: PASS
- `SuperVoxV2A4C2LogicAuStabilityProbe`: PASS
- `SuperVoxV2A2F2AirClickProbe`: PASS
- `SuperVoxV2A2FAirBlackboxDeEssProbe`: PASS
- `SuperVoxV2A3EqCompTapeProbe`: PASS
- `SuperVoxLowBufferProbe`: PASS by exit code 0
- `SuperVoxLowBufferRealtimeStressProbe`: PASS

A4-F gate details:

- `ui1_preset_font_size_restored_pass=1`
- `ui1_no_collapsed_subtitle_pass=1`
- `special_selected_same_size_red_pass=1`
- `no_red_dot_pass=1`
- `telephone_locked_pass=1`
- `finite_pass=1`
- `boundary_pass=1`
- `low_buffer_pass=1`
- `logic_stability_pass=1`
- `v2_a4f_special_fx_blackbox_rebuild_probe=PASS`

## 15. Listening Package Path

`Tests/V2_A4F_SpecialFX_BlackboxRebuild_UserAudio/Listening_Package/`

Package structure:

- `A4F_Rendered/`
- `A4F_Diagnostics/`
- `A4E_Comparison/`
- `A4D_Comparison/`
- `A4C_Comparison/`
- `README_LISTENING.md`

File count at final check: 74 files.

## 16. Build Result

Command:

`make -C Builds/Mac -j8`

Result: PASS, exit code 0. AU/VST3/Standalone targets built and installed.

Note: build still prints existing JUCE/old-code warnings and ad-hoc signing replacement messages; no A4-F build failure.

## 17. AU Validation Result

Command:

`auval -v aufx SVox SuAu`

Result: PASS. The final output included `AU VALIDATION SUCCEEDED`.

## 18. Logic / AU Stability Result

Command:

`Builds/Mac/SuperVoxV2A4C2LogicAuStabilityProbe`

Result: PASS.

Key A4-F-safe UI result:

- `popup_mutation_removed=1`
- `editor_open_close_pass=1`
- `v2_a4c2_logic_au_stability_probe=PASS`

## 19. Low-Buffer / Realtime Stress Result

Commands:

- `Builds/Mac/SuperVoxLowBufferProbe`
- `Builds/Mac/SuperVoxLowBufferRealtimeStressProbe`

Results:

- `SuperVoxLowBufferProbe`: PASS by exit code 0.
- `SuperVoxLowBufferRealtimeStressProbe`: PASS.

Realtime stress final line:

- `low_buffer_realtime_stress_probe=PASS`

## 20. Protected Systems Not Touched

A4-F did not intentionally retune:

- Telephone tone/filter design;
- normal SuperVox presets/sound;
- AI denoise;
- A2-F/A2-F2 Air tone and click guard;
- hidden Air-linked De-Esser;
- A3 EQ/Compressor/Tape;
- Space/Reverb/Delay/Wide;
- Limiter/Clipper;
- IN/OUT independence;
- global mute;
- sealed V1 / OBS / VST2 / Windows worktrees.

Telephone is only routed through the shared mono-centered Special FX wrapper so mono voice material remains centered; its tonal filter design was not changed.

## 21. Known Risks

- User listening is still required. The probes confirm finite output, mono-centering, no obvious stereo widening, and proxy quality gates; they do not certify final taste.
- Electric is closer to a hard-tune identity in probes, but it is not a licensed Auto-Tune clone and still needs user blackbox listening against Auto-Tune.
- Robot is clearer and quieter by probe, but the final Daft Punk/talkbox/vocoder flavor needs user approval.
- External proprietary blackbox renders were not generated headlessly because PluginDoctor did not provide a usable CLI render path in this run.
- Older A4D/A4E UI-special probes are superseded by A4-F and were not used as acceptance gates because they encode rejected UI behavior.

## 22. Next Step Reminder

User micro-adjust -> full preset re-adjustment -> final stability / silkiness sealing.
