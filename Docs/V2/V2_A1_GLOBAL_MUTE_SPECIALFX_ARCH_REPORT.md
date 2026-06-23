# Super Vox V2 A1 Global Mute + Special FX Architecture Report

## 1. Worktree And Branch

- Worktree: `/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/SuperVox_V2_DEV_FROM_V1_1.0.0`
- Branch: `supervox-v2-dev`
- V1 sealed worktree was not modified.

## 2. Files Changed

- `CMakeLists.txt`
- `Source/AI/AiFrontend.cpp`
- `Source/AI/AiFrontend.h`
- `Source/Core/SpecialFxTypes.h`
- `Source/Core/SuperVoxPreset.h`
- `Source/DSP/RealtimeState.cpp`
- `Source/DSP/RealtimeState.h`
- `Source/DSP/SpecialFxProcessor.cpp`
- `Source/DSP/SpecialFxProcessor.h`
- `Source/DSP/SuperDSPBase.cpp`
- `Source/DSP/SuperDSPBase.h`
- `Source/Parameters/SuperVoxParameters.cpp`
- `Source/Parameters/SuperVoxParameters.h`
- `Source/PluginProcessor.cpp`
- `Source/PluginProcessor.h`
- `Tools/v2_a1_architecture_probe.cpp`
- `Docs/V2/V2_A1_GLOBAL_MUTE_SPECIALFX_ARCH_REPORT.md`

## 3. Global Input Mute Implementation

Added `GLOBAL_INPUT_MUTE` as an APVTS boolean parameter with a realtime handle in `SuperVoxParameters` and `RealtimeState`. `SuperVoxAudioProcessor::processBlock()` reads it early and applies a smoothed gain ramp before channel prep, IN trim, Smart Mic, AI, and DSP processing.

## 4. Meter Behavior

Input metering remains post-global-mute because the mute is applied before the existing meter calculation path. When global input mute is enabled, the input meter falls to silence after the short smoothing ramp.

## 5. AI V2 Hooks Added

`AiFrontend` now has internal V2 hook state for dry voice confidence, background noise confidence, adaptive threshold/noise floor tracking, streamer denoise potential, music extreme noise potential, and smooth curve amount. A1 only stores/updates hook values and does not alter AI sound tuning.

## 6. SpecialFxProcessor Architecture

Added `SpecialFxProcessor` with `prepare()`, `reset()`, and realtime-safe `process()` routing for `none`, `telephone`, `robot`, `electric`, `monster`, and `minion`. `none` is an exact bypass. Non-none modes are A1 route-proof placeholders only; final tone design is deferred.

## 7. Exact Chain Insertion Point

The hidden Special FX slot is inserted in `SuperDSPBase::process()` after `processTubePreWarm(...)` and before `processMainDeEsser(...)`.

Current V2 A1 chain segment:

`AI Frontend V2 -> Parallel Tube/Mic pre-warm -> Special FX Slot -> Main De-Esser`

## 8. Tube/De-Esser Split Required

YES. The V1 combined Tube/Mic + De-Esser region had to be split so the Special FX slot could sit after Tube/Mic pre-warm and before the Main De-Esser.

## 9. Special Preset Metadata

Added `PresetCategory`, `PresetUiColorHint`, and `SpecialFxType` metadata to factory presets. Added five streamer special presets with red UI hints:

- `streamer_fx_telephone`
- `streamer_fx_robot`
- `streamer_fx_electric`
- `streamer_fx_monster`
- `streamer_fx_minion`

The first six normal streamer presets remain normal presets.

## 10. Special FX Bypass / Null Behavior

`SpecialFxType::none` returns without touching the buffer. `SuperVoxV2A1ArchitectureProbe` verified exact sample equality for the none path.

## 11. IN/OUT Independence

Preset application maps special preset metadata to `SPECIAL_FX_TYPE` but does not overwrite protected global controls: `IN Gain`, `OUT Gain`, or `GLOBAL_INPUT_MUTE`. Existing user preset probe also verified IN/OUT preservation.

## 12. Realtime Safety

A1 Special FX processing uses prepared state, no audio-thread allocation, no locks, and no file I/O. Global input mute uses a prepared `juce::SmoothedValue<float>` and simple buffer multiplication.

## 13. Build Result

PASS.

Command:

```sh
make -C Builds/Mac -j8
```

Result: exit code 0. AU, VST3, and Standalone targets built.

## 14. AU Validation Result

PASS.

Command:

```sh
auval -v aufx SVox SuAu
```

Result: `AU VALIDATION SUCCEEDED.`

## 15. Low-Buffer / Probe Result

PASS.

Verified probes:

- `SuperVoxV2A1ArchitectureProbe`: `v2_a1_architecture_probe=PASS`
- `SuperVoxPresetBugfixSanityProbe`: `preset_bugfix_sanity_probe=PASS`
- `SuperVoxUserPresetProbe`: `user_preset_probe=PASS`
- `SuperVoxLowBufferProbe`: exit code 0
- `SuperVoxLowBufferRealtimeStressProbe`: `low_buffer_realtime_stress_probe=PASS`

## 16. What Was Intentionally Not Tuned Yet

- No final Telephone FX tone tuning.
- No final Robot/Electric/Monster/Minion FX tone tuning.
- No UI redesign or red visual treatment implementation beyond preset metadata.
- No V1 sealed worktree changes.
- No OBS/VST2/Windows work.

## 17. Next Recommended Pass

A2 Telephone FX: turn the A1 telephone route placeholder into the first production special effect, then probe bypass/null behavior, preset mapping, realtime safety, low-buffer behavior, and AU validation again.
