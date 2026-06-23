# Super Vox V2 A4-D Special FX Algorithm And Preset UI Restore Report

Date: 2026-06-23
Branch: supervox-v2-dev

## 1. Files Modified

A4-D modified or added:

- `CMakeLists.txt`
- `Source/Core/SuperVoxPreset.h`
- `Source/PluginEditor.h`
- `Source/PluginEditor.cpp`
- `Source/DSP/SpecialFxProcessor.h`
- `Source/DSP/SpecialFxProcessor.cpp`
- `Tools/v2_a4d_special_fx_algorithm_ui_probe.cpp`
- `Tools/v2_a4d_special_fx_algorithm_ui_listening_render.cpp`
- `Tests/V2_A4D_SpecialFX_Algorithm_UI_UserAudio/Listening_Package/`
- `Docs/V2/V2_A4D_SPECIAL_FX_ALGORITHM_AND_PRESET_UI_RESTORE_REPORT.md`

The worktree still contains earlier V2 A2/A3/A4 staged files. They were not rolled back.

## 2. Preset UI Regression Root Cause

A4-C2 correctly removed unsafe JUCE internal popup mutation to fix the Logic AU crash risk. That also removed the previous expanded preset popup text path, because the old display relied on mutating the ComboBox root `PopupMenu` item text around an async popup call.

The regression was user-facing:

- Popup/list showed simple names only.
- The small subtitle/description display was gone.
- The preset system felt visually downgraded.

The unsafe path was not reintroduced.

## 3. Safe Preset UI Restore Summary

The preset selector now restores the display without mutating JUCE popup internals:

- Popup items are added with stable text up front: `Name | Suitability | Description`.
- The existing `drawPopupMenuItem()` parser draws the title plus smaller detail text.
- The collapsed selected preset is drawn by `PresetComboBox` itself using a stable `selectedTitle` and `selectedSubtitle`.
- The internal ComboBox label is skipped only for `PRESET_SELECTOR` via the `supervoxPresetCustomText` property so it does not overdraw the custom title/subtitle.
- Editor teardown still dismisses active popup menus and clears callbacks from A4-C2.

No `getRootMenu()` or `MenuItemIterator` mutation path is used.

## 4. Special Red Text / No-Dot Summary

- No red dot/prefix was added.
- Selected special preset title is drawn directly red.
- Special popup menu rows are drawn red by safe name detection in the LookAndFeel.
- Normal preset rows remain normal color.
- Special descriptions were restored and updated for A4-D:
  - Telephone: locked approved text.
  - Robot: talkbox/vocoder copy.
  - Electric: Auto-Tune-style copy.
  - Monster: clear deep transformed voice, keeping speech clear.
  - Minion: up-shifted cartoon voice, keeping speech clear.
  - Funhouse: smooth funhouse pitch-warp copy.

## 5. Pitch Algorithm Root Issue

A4-C passed synthetic fixed +/-12 gates, but user listening showed the pitch modes were not good enough:

- Monster male voice could become unclear / too low.
- Minion was still too damaged and too fixed.
- Funhouse direction was acceptable but texture needed smoothing.

The root issue was over-optimizing to fixed pitch-shift targets and relying too much on a crude delay-modulated pitch-shift illusion at large shifts. The A4-D instruction explicitly cancels fixed +/-12 as a goal.

## 6. New Pitch/Formant Algorithm Summary

A4-D adds a shared realtime-safe `processVoicePitchCharacterSample()` path:

- Uses the existing low-latency delay-shift base, but with smaller taste-based adaptive shifts.
- Adds a per-mode clarity/consonant high-pass path so words survive the transform.
- Adds a restrained pitch guide/body layer rather than forcing huge fixed semitone moves.
- Keeps dynamic boxiness cleanup for Monster/Minion/Funhouse.
- Keeps all buffers allocated in `prepare()`.
- No locks, file IO, or UI access in audio processing.

This is not a full offline PSOLA implementation. It is a safer realtime character core for this pass, focused on less damage and clearer words.

## 7. Monster Changes

Monster no longer targets fixed -12.

A4-D behavior:

- Adaptive downward amount based on detected source pitch.
- Male voice is not over-lowered.
- Female voice still transforms downward enough to read as Monster.
- More high-mid/consonant clarity is preserved.
- Growl is reduced from the A4-C heavy version.
- Mud/box cleanup remains dynamic.

A4-D probe:

- `monster_male_hz=81`
- `monster_female_hz=172`
- `monster_male_shift=-5.29812`
- `monster_female_shift=-7.15324`
- `monster_not_too_low_pass=1`

## 8. Minion Changes

Minion no longer targets fixed +12.

A4-D behavior:

- Same adaptive character core as Monster, but upward.
- Smaller shift on already-high voices to reduce piercing/cartoon damage.
- More consonant clarity is preserved.
- Harsh trim and air limit remain in the mode path.

A4-D probe:

- `minion_male_hz=192`
- `minion_female_hz=361`
- `minion_male_shift=9.64323`
- `minion_female_shift=5.68185`
- `minion_clean_up_pass=1`

## 9. Funhouse Quality Changes

Funhouse keeps the A4 direction but uses the new shared character core:

- Slightly reduced modulation depth.
- Smoother pitch movement.
- Added clarity path.
- Reduced box/harsh cleanup depth so texture is less crushed.

A4-D probe:

- `funhouse_max_step_semitones=0.598183`
- `funhouse_pass=1`

## 10. Robot Redesign Summary

Robot was rebuilt toward clearer talkbox/self-vocoder behavior:

- Uses source pitch as carrier pitch.
- Carrier is now harmonic-rich instead of mostly sine.
- Band envelope weights favor the intelligibility region more strongly.
- Low band is reduced to avoid muddy robot output.
- Controlled consonant edge is added.
- Noise burst contribution stays low and controlled.
- Direct dry blend is still not used.

A4-D probe:

- `robot_speech_clarity_ratio_db=-12.2412`
- `robot_noise_ratio_db=-22.5947`
- `robot_pass=1`

The probe's pitch metric is supportive only; the spectral peak can be pulled by formant/harmonic energy in a talkbox-style sound.

## 11. Electric Redesign Summary

Electric was rebuilt toward a clearer hard Auto-Tune identity:

- Uses direct chromatic quantization from current raw pitch.
- Retune smoothing is faster.
- The full pitch-shifted voice remains in the output, but the chromatic carrier is stronger.
- Consonant high-pass path helps preserve speech edge.
- No random modulation or robot/vocoder band envelope path is used.

A4-D probe:

- `electric_avg_chromatic_error_cents=19.0606`
- `electric_max_pitch_step_semitones=6.88113`
- `electric_pass=1`

This is a metric-supported hard-tune pass, not final listening approval. User listening should decide whether it needs more stepped/glassy Auto-Tune bite.

## 12. Probe Results

New A4-D probe:

```text
Builds/Mac/SuperVoxV2A4DSpecialFxAlgorithmUiProbe
v2_a4d_special_fx_algorithm_ui_probe=PASS
```

Key checks:

- `preset_ui_model_pass=1`
- `special_copy_pass=1`
- `algorithm_guard_pass=1`
- `finite_pass=1`
- `boundary_pass=1`
- `low_buffer_pass=1`
- `none_bypass_pass=1`
- `invalid_enum_pass=1`
- `monster_not_too_low_pass=1`
- `minion_clean_up_pass=1`
- `robot_pass=1`
- `electric_pass=1`
- `funhouse_pass=1`

Protection probes:

- `Builds/Mac/SuperVoxV2A4C2LogicAuStabilityProbe`: PASS
- `Builds/Mac/SuperVoxV2A2F2AirClickProbe`: PASS
- `Builds/Mac/SuperVoxV2A2FAirBlackboxDeEssProbe`: PASS
- `Builds/Mac/SuperVoxV2A3EqCompTapeProbe`: PASS

A4-C fixed +/-12 probe was not used as an A4-D gate because fixed +/-12 is now explicitly obsolete.

## 13. Listening Package Path

Listening package:

`Tests/V2_A4D_SpecialFX_Algorithm_UI_UserAudio/Listening_Package/`

Package content:

- 274 files total.
- `A4D_Rendered/`: user-audio A4-D renders.
- `A4D_Diagnostics/`: silence, male/female vowel, speech/sibilant, and pitch-slide diagnostics.
- `A4C_Comparison/`: copied A4-C comparison package, 203 files.
- `README_LISTENING.md`: checklist and render order.

No final listening approval is claimed.

## 14. Build Result

Command:

```text
make -C Builds/Mac -j8
```

Result:

- PASS, exit code 0.
- AU, VST3, and Standalone targets completed.
- Existing macOS ad-hoc signing/resource messages appeared during install/signing, but build completed successfully.

## 15. AU Validation Result

Command:

```text
auval -v aufx SVox SuAu
```

Result:

```text
AU VALIDATION SUCCEEDED.
```

## 16. Logic/AU Stability Status

Automated Logic/AU stability coverage:

```text
Builds/Mac/SuperVoxV2A4C2LogicAuStabilityProbe
v2_a4c2_logic_au_stability_probe=PASS
```

Manual Logic GUI test was not run in this patch to avoid disturbing the user's current Logic session/project. The popup mutation crash vector remains removed.

## 17. Low-Buffer / Realtime Stress Result

Commands:

```text
Builds/Mac/SuperVoxLowBufferProbe
Builds/Mac/SuperVoxLowBufferRealtimeStressProbe
```

Results:

- `SuperVoxLowBufferProbe`: PASS, exit code 0.
- `SuperVoxLowBufferRealtimeStressProbe`: `low_buffer_realtime_stress_probe=PASS`.

## 18. Protected Systems Not Touched

A4-D intentionally did not retune:

- Telephone tone.
- AI denoise.
- A2-F / A2-F2 Air tone and click guard.
- Hidden Air-linked De-Esser.
- A3 EQ / Compressor / Tape.
- Space / Reverb / Delay / Wide.
- Limiter / Clipper.
- IN/OUT independence.
- Global mute.
- Normal preset sound.
- Sealed V1 / OBS / VST2 / Windows worktrees.

## 19. Known Listening Risks

- Robot should be much clearer, but exact Daft Punk/talkbox bite still needs user listening.
- Electric is harder and more chromatic, but user may want more extreme step/glass or less synthetic carrier.
- Monster is intentionally less low than A4-C for male clarity; user may want a little more darkness after listening.
- Minion is less fixed +12 and should be clearer; user may want more cartoon height.
- Funhouse is smoother; user may want deeper wobble.
- Metrics support the pass but do not replace user listening.

## 20. Next Step Reminder

Next intended sequence:

1. User micro-adjusts Special FX taste.
2. Full preset re-adjustment round.
3. Final stability and smoothness / `丝滑感` sealing check.
