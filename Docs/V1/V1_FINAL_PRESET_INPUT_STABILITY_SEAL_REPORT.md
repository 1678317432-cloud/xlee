# Super Vox V1 Final Preset Input Stability Seal Report

Date: 2026-06-20
Scope: final seal pass for preset display names, top selector readability, Standalone microphone permission, low-buffer/open-delay validation, and safe cleanup.

## 1. Final Music Preset Names

Implemented in `Source/Core/SuperVoxPreset.h` as `displayNameCn` only:

1. 热单主唱
2. 明媚甜嗓
3. 透亮空气
4. 贴脸主唱
5. 硬核说唱
6. 炸场喊麦
7. 舞台主唱
8. 复古胶感

## 2. Final Streamer Preset Names

Implemented in `Source/Core/SuperVoxPreset.h` as `displayNameCn` only:

1. 开播即用
2. 原声主播
3. 电台主播
4. 亮声穿透
5. 干净直播
6. 开黑低延迟

## 3. Preset Name Implementation Location

`Source/Core/SuperVoxPreset.h`

Only Chinese display metadata changed. Preset IDs, order, parameter snapshots, APVTS ranges, routing, gain behavior, and DSP values were not changed.

Verification:

`SuperVoxPresetBugfixSanityProbe` returned `preset_bugfix_sanity_probe=PASS`, with `final_music_cn_names=1` and `final_streamer_cn_names=1`.

## 4. Top Mode/Preset Text Size/Brightness Changes

`Source/PluginEditor.cpp`

Changes:

- Added `MODE_SELECTOR` component name so Mode and Preset selectors can share the top selector font path.
- Increased top Mode/Preset ComboBox font from the old smaller selector path to `jlimit(13.0f, 15.8f, height * 0.390f)`.
- Raised ComboBox text colour alpha to `0.99f`.

No control bounds, layout, rail geometry, dropdown behavior, GO, or Phase3 motion structure were changed.

## 5. Default Startup State Validation

`SuperVoxModeStateMemoryProbe` returned:

- `fresh_streamer_live_ready=1`
- `first_music_hit_vocal=1`
- `streamer_state_restored=1`
- `music_state_restored=1`
- `host_restore_respected=1`
- `mode_state_memory_probe=PASS`

Result: default startup/state restore path is passing.

## 6. Standalone Input-No-Sound Root Cause

The generated Standalone app did not previously declare macOS microphone permission.

Evidence before fix:

- `Builds/Mac/SuperVox_artefacts/JuceLibraryCode/Info.txt` had empty `MICROPHONE_PERMISSION_ENABLED` and `MICROPHONE_PERMISSION_TEXT`.
- Without `NSMicrophoneUsageDescription`, macOS Standalone microphone access can fail or never prompt correctly.

Processor input buses were already present and AU validation reports input layouts passing.

## 7. Standalone Input Fix

`CMakeLists.txt`

Added:

- `MICROPHONE_PERMISSION_ENABLED TRUE`
- `MICROPHONE_PERMISSION_TEXT "Super Vox needs microphone access to process your live voice in Standalone mode."`

Verification after rebuild:

- Standalone Info.plist now prints `NSMicrophoneUsageDescription`.
- Standalone executable launched and stayed running for 5 seconds without crash.

Manual validation still required:

- Launch the rebuilt Standalone.
- Grant microphone permission if macOS prompts.
- Confirm the input meter moves and live voice passes audio.

## 8. Low Buffer Audit Result

Build targets compiled:

- `SuperVoxLowBufferProbe`
- `SuperVoxLowBufferRealtimeStressProbe`

Runtime results:

- `SuperVoxLowBufferProbe` exited 0.
- `SuperVoxLowBufferRealtimeStressProbe` returned `low_buffer_realtime_stress_probe=PASS`.

The stress probe covered 32, 64, 128, 256, and 512 sample blocks across music, streamer, one-sided mic, true stereo, noisy, extreme, and silence/breath-gap scenarios.

## 9. Plugin Open Delay Root Cause/Fix

No new open-delay code change was needed in this pass.

Current validation:

- AU validation cold open: 29.484 ms.
- AU validation warm open: 4.822 ms.
- First initialization: 0.052 ms.
- Standalone launch stayed alive for 5 seconds.

Result: open delay is not blocking this seal pass.

## 10. Safe Code Cleanup List

Only unused/debug/temp code was cleaned:

- `Source/PluginEditor.cpp`: removed unused local helper functions `fract`, `smootherStep`, `hashWave`, `liquidNoise`, `drawMeterScale`, and `loadImageIfPresent`.
- `Source/PluginEditor.cpp`: guarded `blueprintOverlayAlpha` behind `SHOW_BLUEPRINT_OVERLAY`.
- `Source/PluginEditor.cpp`: removed unused `this` capture from a local lambda.
- `Source/UI/SuperVoxChrome.cpp`: removed unused local helpers `twoPi`, `fract`, `hash`, `smoothNoise`, `drawRotatingCore`, and unused local variable `baseOrb`.

No drawMeterPanel layout, IN/OUT geometry, GO shape, or Phase3 motion logic was rewritten.

## 11. Build Result

Command:

`make -C Builds/Mac -j8`

Result: PASS, exit code 0.

Remaining output is warnings only, mostly existing JUCE/header and float-conversion/deprecated text-width warnings. No build errors.

## 12. AU Validation Result

Command:

`auval -v aufx SVox SuAu`

Result: PASS.

Final line:

`AU VALIDATION SUCCEEDED.`

## 13. Standalone Validation Result

Validation performed:

- Built Standalone app contains `NSMicrophoneUsageDescription`.
- Standalone executable launched and stayed running for 5 seconds.
- No crash in Standalone log.

Not fully verified by Codex:

- Live microphone permission grant and input meter/audio movement require interactive macOS permission and real input signal.

## 14. Confirm No Unrelated DSP/Routing/APVTS/Phase3 Motion Changes

Confirmed for this pass:

- No DSP retune.
- No Air/EQ parameter retune.
- No APVTS ID/range change.
- No preset sound value change.
- No routing change.
- No meter source change.
- No gain behavior change.
- No PluginProcessor code edit.
- No Phase3 motion redesign or GO rectangle work.

The only `Source/Core` change was requested preset display metadata.

## 15. V1 Seal Status

NOT READY.

Code/build/AU validation are clean, but live Standalone mic signal movement was not automatically verifiable in this session.

## 16. Exact Blocker If Not Ready

Blocker: the user must launch the rebuilt Standalone, grant macOS microphone permission, and confirm the input meter/audio responds to a real microphone signal.

