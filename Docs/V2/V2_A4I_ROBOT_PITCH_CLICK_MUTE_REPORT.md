# Super Vox V2 A4-I Robot / Pitch / Click / Mute Report

Date: 2026-06-23
Branch: `supervox-v2-dev`

## Files Modified

- `CMakeLists.txt`
- `Source/DSP/SpecialFxProcessor.h`
- `Source/DSP/SpecialFxProcessor.cpp`
- `Source/AI/AiFrontend.h`
- `Source/AI/AiFrontend.cpp`
- `Source/PluginEditor.cpp`
- `Tools/v2_a4i_robot_pitch_click_mute_probe.cpp`
- `Tools/v2_a4i_robot_pitch_click_mute_listening_render.cpp`
- `Tests/V2_A4I_RobotPitchClickMute_UserAudio/Listening_Package/`
- `Docs/V2/V2_A4I_ROBOT_PITCH_CLICK_MUTE_REPORT.md`

## UI Mute Label

Chinese mode global mute now displays `静音`.
English mode global mute displays `Mute`.

No preset selector typography, preset mapping, preset IDs, menu structure, red selected-special text behavior, or Electric hidden state was changed.

## Robot Rebuild

Robot was moved away from the previous self-vocoder/noise-support direction toward a mono-centered classic vocoder/talkbox layout:

- Voice remains the modulator/envelope source.
- Internal poly-saw harmonic carrier is the carrier source.
- Carrier uses continuous phase root, slight mono detune, fifth, and octave components.
- Carrier pitch follows detected voice pitch when confident and falls back to a held stable pitch when confidence drops.
- No random modulation is used.
- No white-noise bed is mixed as core tone.
- Consonant support is high-passed and gated only, with no dry body leak.
- Output remains mono-centered for duplicated mono/stereo host input.

## Pitch Shift Refinement

Monster, Minion, and Funhouse still use the existing legal Signalsmith Stretch path, now with a finer kHs-style quality configuration:

- Larger analysis block: about 34 ms.
- Higher overlap: interval `blockSamples / 6`.
- Slightly wider high-frequency pitch-processing aperture.
- Per-mode smoothing tuned to reduce grain/warble without reverting to chorus/wide smear.
- Mono-centered single-path processing remains intact.

No GPL pitch-shift code was added.

Minion was raised again for A4-I:

- Male diagnostic shift: `minion_male_shift_semitones=11.602`.
- Female diagnostic shift: `minion_female_shift_semitones=7.45786`.
- Harshness protection remains in the Minion post-filter path so the higher character does not become piercing by default.

## Funhouse

Funhouse pitch motion was increased versus A4-G while keeping smoothness:

- LFO rate target increased to `1.08 Hz`.
- Depth design target increased to `5.55 semitones`, with a moderated smoothed effective depth to avoid zipper/step artifacts.
- A4-I probe measured octave-folded `funhouse_span_semitones=12.0872`.
- A4-I probe measured `funhouse_max_up_semitones=5.15444`.
- A4-I probe measured `funhouse_max_down_semitones=-6.93277`.
- A4-I probe measured `funhouse_max_step_semitones=1.12214`.

## Extreme Click Guard

Added a conservative AI-front-end extreme mouth/saliva click guard:

- Runs after AI cleanup / air restoration and before output loudness safety trim.
- Targets isolated 1-8 ms style outlier spikes only.
- Uses local-neighbor interpolation and very fast release.
- No full-band compression.
- No sustained clamp.
- No new UI parameter.
- Preserves clean consonants and 10k+ air in probe checks.

A4-I probe click metrics:

- `extreme_click_before=0.999991`
- `extreme_click_after=0.105594`
- `consonant_preservation_pass=1`
- `air_band_preservation_pass=1`
- `clean_transparency_pass=1`

## Listening Package

Path:

`Tests/V2_A4I_RobotPitchClickMute_UserAudio/Listening_Package/`

Contents:

- `A4I_Rendered/`: A4-I user-audio renders for Robot, Monster, Minion, Funhouse, Telephone, and baseline.
- `A4I_Diagnostics/`: synthetic silence, male/female vowel, sibilant speech, and pitch slide renders.
- `A4I_Click_Guard/`: clean and extreme click before/after examples.
- `A4G_Comparison/`: copied previous A4-G package when present.
- `UI_MUTE_LABEL_NOTE.md`: EN/CN mute label note.
- `Blackbox_Reference_Notes/`: reference availability notes.

Electric is intentionally absent from user-facing A4-I renders.

## Probe Results

`Builds/Mac/SuperVoxV2A4IRobotPitchClickMuteProbe`

- `mute_label_cn_pass=1`
- `mute_label_en_pass=1`
- `preset_system_untouched_pass=1`
- `electric_hidden_still_pass=1`
- `robot_voice_is_modulator_pass=1`
- `robot_poly_saw_is_carrier_pass=1`
- `robot_band_envelope_transfer_pass=1`
- `robot_words_clearer_pass=1`
- `robot_articulation_band_pass=1`
- `robot_noise_bed_low_pass=1`
- `robot_no_random_modulation_pass=1`
- `robot_mono_center_pass=1`
- `robot_no_dry_body_leak_pass=1`
- `robot_consonant_support_controlled_pass=1`
- `monster_artifact_reduced_pass=1`
- `minion_pitch_higher_pass=1`
- `minion_character_more_obvious_pass=1`
- `minion_artifact_reduced_pass=1`
- `funhouse_up_motion_increased_pass=1`
- `funhouse_down_motion_preserved_pass=1`
- `funhouse_up_down_motion_pass=1`
- `funhouse_rate_increased_pass=1`
- `funhouse_depth_increased_pass=1`
- `funhouse_smoothness_pass=1`
- `special_fx_mono_center_pass=1`
- `no_chorus_smear_pass=1`
- `extreme_click_reduction_pass=1`
- `consonant_preservation_pass=1`
- `air_band_preservation_pass=1`
- `no_new_click_pass=1`
- `clean_transparency_pass=1`
- `finite_pass=1`
- `boundary_pass=1`
- `low_buffer_pass=1`
- `logic_stability_pass=1`
- `v2_a4i_robot_pitch_click_mute_probe=PASS`

Additional required probes:

- `SuperVoxV2A4HPresetMappingV1RestoreProbe=PASS`
- `v2_a4c2_logic_au_stability_probe=PASS`
- `v2_a2f2_air_click_probe=PASS`
- `v2_a2f_air_blackbox_deess_probe=PASS`
- `v2_a3_eq_comp_tape_probe=PASS`
- `SuperVoxLowBufferProbe`: exit code 0
- `low_buffer_realtime_stress_probe=PASS`

## Build And AU Validation

Build command:

`make -C Builds/Mac -j8`

Result:

- Exit code 0.
- `SuperVox`, AU, VST3, and Standalone targets built.
- Existing bundle signing/resource metadata warnings appeared during post-build replacement, but the targets completed and AU validation passed.
- Standalone was launched from `Builds/Mac/SuperVox_artefacts/Release/Standalone/Super Vox.app`, confirmed as a running `Super Vox` process, then closed.

AU validation command:

`auval -v aufx SVox SuAu`

Result:

- `AU VALIDATION SUCCEEDED.`
- Exit code 0.

## Protected Scope Confirmation

Untouched by A4-I:

- Telephone tone.
- Preset system, except the global mute label text.
- Electric hidden behavior.
- A2-F/A2-F2 Air tone and hidden Air-linked De-Esser.
- A3 EQ / Compressor / Tape.
- Space / Reverb / Delay / Wide.
- Limiter / Clipper.
- IN/OUT independence.
- sealed V1 / OBS / VST2 / Windows worktrees.

## Known Risks

- Human listening approval is not claimed.
- Robot now follows the requested poly-saw vocoder direction, but the exact Daft Punk/talkbox taste may still need user micro-adjust.
- Monster/Minion/Funhouse are refined within the existing legal Signalsmith path; a proprietary kHs render is not embedded or copied.
- The click guard is intentionally extreme-only; it should not be expected to remove every soft mouth noise.
- Build had bundle signature/resource metadata warnings before successful target completion; `auval` passed afterward.

## Next Step

User micro-adjust -> full preset re-adjustment -> final stability/丝滑感封板.
