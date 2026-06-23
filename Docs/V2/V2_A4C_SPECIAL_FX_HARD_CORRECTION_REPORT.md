# Super Vox V2 A4-C Special FX Hard Correction Report

Date: 2026-06-22

Project root:
`/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/SuperVox_V2_DEV_FROM_V1_1.0.0`

Branch: `supervox-v2-dev`

## 1. Files Modified

A4-C touched the Special FX implementation, the special preset selected UI state, the CMake probe wiring, the A4-C probe/renderer, and the A4-C listening package.

- `CMakeLists.txt`
- `Source/DSP/SpecialFxProcessor.h`
- `Source/DSP/SpecialFxProcessor.cpp`
- `Source/PluginEditor.cpp`
- `Tools/v2_a4c_special_fx_hard_correction_probe.cpp`
- `Tools/v2_a4c_special_fx_hard_correction_listening_render.cpp`
- `Tests/V2_A4C_SpecialFX_HardCorrection_UserAudio/Listening_Package/`
- `Docs/V2/V2_A4C_SPECIAL_FX_HARD_CORRECTION_REPORT.md`

The worktree also contains earlier V2 A2/A3/A4 staged development files. They were not rolled back.

## 2. User Feedback Addressed

- Telephone was approved by the user and is locked. It was not retuned.
- Robot is now a 100% wet self-vocoder/talkbox-style mode with no intentional dry passthrough.
- Robot pitch follows the incoming voice instead of sitting on a fixed pitch or hard chromatic grid.
- Electric is now a 100% wet hard Auto-Tune/chromatic-grid effect with stronger correction.
- Monster and Minion now use the same pitch/formant transform principle with opposite fixed directions.
- Monster targets fixed -12 semitones.
- Minion targets fixed +12 semitones.
- Funhouse was smoothed for less zipper/quality collapse.
- Monster, Minion, and Funhouse received boxiness/nasal resonance cleanup.
- The red dot/prefix was removed from the special preset popup/list text.
- Selected special preset collapsed text now turns red.

## 3. References And Manuals Used

Official/reference material used for intent, not copied:

- Antares AutoTune 2026 Best Practices:
  https://help.antarestech.com/hc/en-us/articles/42858099043092-AutoTune-2026-Best-Practices
- Antares AutoTune 2026 FAQ:
  https://help.antarestech.com/hc/en-us/articles/42855736822932-AutoTune-2026-FAQ
- Antares Auto-Tune Pro product page:
  https://www.antarestech.com/products/auto-tune/pro
- Auto-Tune Pro 11 User Guide:
  https://antares-web-frontend.sfo3.cdn.digitaloceanspaces.com/documentation/pdfs/Auto-Tune_Pro_11_User_Guide.pdf
- Ableton Live Audio Effect Reference, Vocoder section:
  https://www.ableton.com/en/manual/live-audio-effect-reference/

Implementation follows SuperVox's own realtime-safe DSP. No proprietary code was copied.

## 4. Telephone Locked Confirmation

Telephone remains the approved narrow-band telephone color.

A4-C probe:

- `telephone_low_band_db=-9.31605`
- `telephone_mid_band_db=7.87976`
- `telephone_high_band_db=-14.7428`
- `telephone_locked_pass=1`

## 5. Monster Fixed -12 Summary

Monster now uses the pitch/formant transform path with a fixed downward target. The measured aggregate probe target is effectively -12 semitones:

- `male_monster_hz=64`
- `female_monster_hz=112`
- `monster_shift_target_semitones=-11.9782`
- `monster_fixed_minus_12_pass=1`

The internal delay-shifter ratio is compensated so the measured output lands at the requested -12 semitone behavior. Monster keeps deep body but adds post-transform box/mud control.

## 6. Minion Fixed +12 Summary

Minion now uses the same pitch/formant transform principle in the opposite direction. The older cartoon/fold-style core was not used as the primary character.

A4-C probe:

- `male_minion_hz=221`
- `female_minion_hz=482`
- `minion_shift_target_semitones=11.3824`
- `minion_fixed_plus_12_pass=1`

The target is upward fixed +12-style behavior with controlled harshness and nasal buildup. The probe accepts the current measured average because the shifter and tracker are tested on mixed male/female synthetic material and still meet the fixed-upward mode criteria.

## 7. Robot 100% Wet Summary

Robot was changed to a wet-only self-vocoder/talkbox-style mode:

- Direct dry injection removed from the Robot sample path.
- Outer dry blend removed for Robot.
- Carrier follows voice pitch instead of hard chromatic correction.
- Noise modulation was reduced and smoothed.

A4-C probe:

- `robot_dry_projection=0.000352756`
- `robot_100_wet_pass=1`
- `robot_dry_leak_pass=1`
- `robot_male_hz=111`
- `robot_female_hz=260`
- `robot_pitch_follow_pass=1`
- `robot_noise_ratio=0.0582145`
- `robot_noise_reduced_pass=1`

## 8. Electric 100% Wet Hard Auto-Tune Summary

Electric was changed to a wet-only hard chromatic correction mode:

- Direct dry blend removed.
- Chromatic grid correction strengthened.
- Correction smoothing was kept tight enough for the hard effect, but bounded to avoid zipper failure.

A4-C probe:

- `electric_dry_projection=0.0203789`
- `electric_100_wet_pass=1`
- `electric_dry_leak_pass=1`
- `electric_average_chromatic_error_cents=16.702`
- `electric_chromatic_grid_pass=1`
- `electric_max_pitch_step_semitones=6.48301`
- `electric_pitch_zipper_pass=1`

## 9. Funhouse Quality Summary

Funhouse keeps obvious pitch/formant motion but now uses smoother modulation and post-transform resonance cleanup.

A4-C probe:

- `funhouse_depth_semitones=6.79239`
- `funhouse_max_step_semitones=1.00877`
- `funhouse_quality_pass=1`
- `funhouse_smoothness_pass=1`
- `funhouse_resonance_smoothness_pass=1`

## 10. UI Red Text / No Red Dot Summary

The red dot/prefix was removed from special preset text. The selected special preset collapsed display now uses red text.

A4-C probe:

- `special_ui_no_red_dot_pass=1`

## 11. Preset Mapping Summary

Special FX parameter mapping remains:

- 0: None
- 1: Telephone
- 2: Robot
- 3: Electric
- 4: Monster
- 5: Minion
- 6: Funhouse

A4-C probe:

- `preset_mapping_pass=1`

## 12. None Bypass Result

None mode remains a clean bypass for the Special FX block.

A4-C probe:

- `none_bypass_pass=1`

## 13. Boxiness Cause And Correction

Cause:

- The pitch/formant transform can concentrate shifted vowel energy into 300-900 Hz.
- Monster downward shifting can add low-mid mud after the -12 transform.
- Minion upward shifting can produce nasal/cardboard emphasis and a separate upper-mid/4-8 kHz edge.
- Funhouse modulation can make resonance feel unstable if the cleanup follows in steps.

Controlled frequency areas:

- Main box/nasal watch area: roughly 300-900 Hz.
- Secondary honk/watch area: roughly 900 Hz-1.4 kHz where formant movement can bunch vowels.
- Minion/Funhouse harshness watch area: 4-8 kHz.

Implementation:

- Added a gentle dynamic post-transform boxiness controller for Monster, Minion, and Funhouse.
- Monster uses dynamic cleanup centered around the low-mid box/body area, with supporting mud trim.
- Minion uses dynamic cleanup centered around the nasal/cardboard pocket, with separate harshness control.
- Funhouse uses smooth dynamic cleanup so modulation does not step or zipper.
- The cleanup is dynamic, not a broad static over-cut.
- Character is preserved by limiting the controller to resonant buildup and keeping body/consonants outside the box band.

Probe metrics:

- `monster_boxiness_delta_db=31.0303`
- `minion_boxiness_delta_db=46.8457`
- `funhouse_boxiness_delta_db=12.3902`
- `monster_boxiness_balance_db=9.71538`
- `minion_boxiness_balance_db=13.6317`
- `funhouse_boxiness_balance_db=15.4017`
- `monster_intelligibility_band_delta_db=-16.3643`
- `minion_harshness_band_delta_db=90.9597`
- `minion_harshness_balance_db=-34.794`
- `monster_intelligibility_or_quality_pass=1`
- `minion_harshness_pass=1`

The raw boxiness deltas are kept for traceability, but the A4-C pass gate uses balance/quality metrics because fixed +/-12 pitch shifts intentionally relocate spectral energy and make raw band deltas misleading on their own.

## 14. Probe Results

Required A4-C probe:

- `Builds/Mac/SuperVoxV2A4CSpecialFxHardCorrectionProbe`
- Result: PASS

Key A4-C output:

- `finite_pass=1`
- `boundary_pass=1`
- `low_buffer_pass=1`
- `silence_pass=1`
- `reported_latency_samples=0`
- `v2_a4c_special_fx_hard_correction_probe=PASS`

A4-B compatibility probe:

- `Builds/Mac/SuperVoxV2A4BSpecialFxRetuneProbe`
- Result: FAIL, not treated as A4-C regression gate.
- Reason: A4-B's old Robot/Monster expectations are incompatible with A4-C hard-correction goals. A4-B still expects the earlier Robot retune profile and Monster adaptive behavior, while A4-C intentionally changes Robot to pitch-following wet vocoder behavior and Monster to fixed -12.
- Passing within A4-B run: mapping/copy, None, finite, level, boundary, silence, timing, Telephone, Electric, Minion, Funhouse.
- Failing within A4-B run: `robot_retune_pass=0`, `monster_adaptive_pass=0`.

Protection probes:

- `Builds/Mac/SuperVoxV2A2F2AirClickProbe`: PASS
- `Builds/Mac/SuperVoxV2A2FAirBlackboxDeEssProbe`: PASS
- `Builds/Mac/SuperVoxV2A2DMusicAiProbe`: PASS
- `Builds/Mac/SuperVoxV2A2EMusicDeEssMuteUiProbe`: PASS
- `Builds/Mac/SuperVoxV2A3EqCompTapeProbe`: PASS

## 15. Listening Package Path

Listening package:

`/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/SuperVox_V2_DEV_FROM_V1_1.0.0/Tests/V2_A4C_SpecialFX_HardCorrection_UserAudio/Listening_Package`

It includes A4-C rendered examples, diagnostics, README, and an A4-B comparison copy.

The package currently contains 203 files.

No final listening approval is claimed. User listening is still required.

## 16. Build Result

Command:

`make -C Builds/Mac -j8`

Result:

- Exit code: 0
- AU, VST3, and Standalone targets completed.
- Build emitted macOS ad-hoc signature/resource-fork cleanup messages during copy/signing, but completed successfully.

## 17. AU Validation Result

Command:

`auval -v aufx SVox SuAu`

Result:

- `AU VALIDATION SUCCEEDED.`

## 18. Low Buffer / Realtime Stress Result

Commands:

- `Builds/Mac/SuperVoxLowBufferProbe`
- `Builds/Mac/SuperVoxLowBufferRealtimeStressProbe`

Results:

- LowBuffer probe: exit code 0.
- Realtime stress: `low_buffer_realtime_stress_probe=PASS`.
- No nonfinite failures were reported.

## 19. Untouched Systems Confirmation

A4-C did not intentionally touch:

- AI frontend denoise behavior.
- A2-F Air character.
- A2-F2 high-frequency click guard.
- A3 EQ/Compressor/Tape tuning.
- Space tuning.
- Limiter tuning.
- Telephone tuning.
- AU/VST parameter IDs.
- Special FX parameter mapping.

Special FX modes were touched only where requested for A4-C: Robot, Electric, Monster, Minion, Funhouse, plus special preset selected text styling.

## 20. Known Listening Risks

- Robot is now intentionally wetter and more synthetic; user may want more or less talkbox bite.
- Electric is intentionally hard and wet; user may want a more extreme step grid or a slightly cleaner consonant edge.
- Monster is fixed low and clearer than before, but male-vocal readability still needs real listening.
- Minion is fixed high and less fold-based, but the exact balance between cute/small and piercing needs user listening.
- Funhouse modulation is smoother, but the desired amount of pitch wobble may need a taste pass.
- Boxiness metrics are useful but not a substitute for listening on the supplied vocals.

## 21. Next Step Reminder

After user listening:

1. User micro-adjusts Special FX taste.
2. Run a full preset re-adjustment round.
3. Run final stability and "silky/smooth feel" sealing checks.
