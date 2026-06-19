# Super Vox V1 Preset And Performance Fix Report

Date: 2026-06-19

## 1. Preset Definition Locations Found

- Built-in preset bank: `Source/Core/SuperVoxPreset.h`
- User preset discovery/load/save: `Source/PluginProcessor.cpp`
- Preset dropdown/display binding: `Source/PluginEditor.cpp`, `Source/PluginEditor.h`
- Verification probe: `Tools/preset_bugfix_sanity_probe.cpp`

## 2. Preset Replacements Completed

The six supplied user preset files were migrated into the existing built-in preset slots while preserving existing preset IDs and parameter IDs.

Music:

- `xlee1.supervox-preset` -> `music_hit_vocal`, display `爆款市唱` / `Hit Vocal`
- `xlee2.supervox-preset` -> `music_sweet_air`, display `甜嗓空气` / `Sweet Air`
- `xlee 3.supervox-preset` -> `music_rap_forward`, display `说唱硬顶` / `Rap Forward`
- `xlee4.supervox-preset` -> `music_wide_anthem`, display `大空间主唱` / `Wide Anthem`

Streamer:

- `主播1.supervox-preset` -> `streamer_radio_body`, display `主播1` / `Streamer 1`
- `游戏1.supervox-preset` -> `streamer_zero_lag_game`, display `游戏1` / `Game 1`

The source user preset files were not deleted. Their names are now filtered from the user-preset dropdown so the migrated internal presets do not appear twice.

## 3. Preset Display Bug Root Cause

The general preset bar display bug was caused by the preset dropdown rebuild path. After loading or saving a user preset, `refreshAfterPresetLoad()` refreshed APVTS-backed controls, which rebuilt localized choices. The old rebuild logic always reselected the factory preset from `PRESET_SELECT`, so a user preset ID/name could be overwritten visually even though the user preset had loaded.

## 4. Preset Display Bug Fix

`SuperVoxAudioProcessorEditor` now keeps the selected user preset name per mode and restores it during preset choice rebuilds. Factory preset selection clears only the current mode's user preset name. User preset load/save stores the selected name for that mode.

This keeps the top preset bar bound to the actual user/factory selection instead of falling back to the factory APVTS index after a UI refresh.

## 5. Low-Buffer Audit Findings

The audio callback path was audited for low-buffer safety. `processBlock` does not perform file IO, XML parsing, image loading, preset scanning, sleeps, or mutex locking. Preset file parsing remains outside the realtime audio callback.

Existing low-buffer probes passed:

- `SuperVoxLowBufferProbe`: PASS
- `SuperVoxLowBufferRealtimeStressProbe`: PASS across 32/64/128 sample buffers for music, streamer, mono input, stereo input, noisy input, extreme input, and silence/breath-gap scenarios.

## 6. Audio-Thread Safety Changes

No DSP or audio-thread behavior changes were required for this pass.

## 7. Plugin Open Delay Root Cause

The editor open path still had avoidable synchronous UI asset decoding. `loadReferenceLayers()` decoded multiple Phase 3 reference layers even though only the blue/gold scene-energy layers are drawn in the current V1 editor.

## 8. Open-Delay Fix

The Phase 3 reference-layer load path now uses a small static cache for the actual drawn scene-energy layers and skips currently unused reference layers in the editor open path. Timing logs were added for editor construction/reference-layer loading when the path is slow enough to matter.

Motion compositor loading remains async/lazy and Phase 3 visual design was not changed.

## 9. Build Result

`make -C Builds/Mac -j8`: PASS

## 10. AU Validation Result

`auval -v aufx SVox SuAu`: PASS

Observed result:

- Cold open: `12.743 ms`
- Warm open: `4.604 ms`
- Custom UI: PASS
- Render tests: PASS
- `AU VALIDATION SUCCEEDED.`

## 11. Manual Validation Result

Standalone app launch/no-immediate-crash check: PASS

Command launched the built Standalone binary for 5 seconds. The process stayed alive and emitted no error log.

## 12. Forbidden/Unrelated Change Audit

No unrelated Air/EQ DSP algorithm changes were made in this pass.

No changes were made to:

- `Source/DSP/*`
- `Source/AI/*`
- `Source/Parameters/*`
- APVTS parameter IDs or ranges
- routing
- meter source
- gain behavior
- GO mapping/control count
- Phase 3 GO/motion visual design

`Source/PluginProcessor.cpp` was touched only for preset menu filtering of migrated user preset names. `processBlock` and audio behavior were not changed.
