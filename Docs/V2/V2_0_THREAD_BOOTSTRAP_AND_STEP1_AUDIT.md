# Super Vox V2 - Thread Bootstrap And Step 1 Audit

## 1. Worktree / Branch Confirmation

- Worktree path: `/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/SuperVox_V2_DEV_FROM_V1_1.0.0`
- Branch: `supervox-v2-dev`
- HEAD: `1e8ed66844179b7a9761ea8408679accb6aeb398`
- `git status --short`: clean before this audit document was added
- V1 sealed worktree remains separate at `/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/super-vox`
- OBS filter worktree remains separate at `/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/SuperVox_OBS_FILTER_DEV_FROM_V1_1.0.0`
- VST2/OBS experiment worktree remains separate at `/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/SuperVox_VST2_BUILD_FROM_V1_1.0.0`

V1 sealed branch/tag was not modified by this audit.

## 2. Rules Confirmed

- V1 UI is closed. Do not keep fixing V1 UI issues in this V2 sound/DSP thread.
- GO/module-edge visual limitation is deferred to V2 UI/visual work, not this DSP architecture pass.
- V1 sealed release must not be changed.
- IN/OUT are independent calibration controls, not preset-scoped sound-design controls.
- Realtime safety remains mandatory: no file IO, preset XML/JSON parsing, image/UI loading, allocation-heavy rebuilds, locks/heavy waits, sleeps, network, or debug-log spam in `processBlock`.
- V2-1 is audit/planning only here. No AI denoise tuning, special FX sound implementation, preset renaming, UI work, or V1 branch edits.

## 3. V1 Chain Confirmation

The uploaded V1 chain diagram matches the current V1 code path:

```text
Audio Input
-> Channel Prep
-> IN Trim + Smart Mic
-> AI Frontend
-> Tube + De-Esser
-> Layer 2 Matrix
-> Parallel Sends / Returns
-> Post-Space Glue
-> Gold Clip
-> Limiter + AutoGain
-> OUT Trim + Output
```

Control/state path:

```text
Layer 1 UI
-> APVTS Handles
-> RealtimeState
-> SuperVoxAudioEngine
-> SuperDSPBase
```

## 4. Current Chain Implementation Locations

- Channel prep / mono centering / true-stereo preservation: `Source/PluginProcessor.cpp`, `SuperVoxAudioProcessor::processBlock(...)`, before realtime-state read.
- Realtime state snapshot: `Source/PluginProcessor.cpp`, `processBlock(...)`, calls `supervox::dsp::readRealtimeState(parameterHandles)`.
- IN trim: `Source/PluginProcessor.cpp`, `applySmoothedTrim(... inputGainSmoothed, state.inputGainDb)`.
- Smart Mic: `Source/PluginProcessor.cpp`, `smartMicLevel.process(...)`.
- AI Frontend entry: `Source/DSP/SuperVoxAudioEngine.cpp`, `SuperVoxAudioEngine::process(...)`, calls `aiFrontend.process(buffer, state.beastMode, state.aiCleanupProfile)`.
- Core DSP entry: `Source/DSP/SuperVoxAudioEngine.cpp`, then `dspBase.process(buffer, state)`.
- Tube Mic / De-Esser / Layer 2 Matrix / parallel returns / clip / limiter / auto gain: `Source/DSP/SuperDSPBase.cpp`, `SuperDSPBase::process(...)`.
- OUT trim: `Source/PluginProcessor.cpp`, `applySmoothedTrim(... outputGainSmoothed, state.outputGainDb)`.

## 5. Current AI Frontend Implementation

- Public interface: `Source/AI/AiFrontend.h`
- Implementation: `Source/AI/AiFrontend.cpp`
- Existing profiles: `natural`, `streamer`, `noiseSafe`, `lowLatency`
- Current profile selection:
  - Music mode maps to `CleanupProfile::natural`.
  - Streamer preset index 4 maps to `noiseSafe`.
  - Streamer preset index 5 maps to `lowLatency`.
  - Other Streamer presets map to `streamer`.
- Current low-latency / AI-enhance behavior: `beastMode` causes `AiFrontend::process(...)` to return immediately.
- Existing V1 AI already has noise-floor tracking, adaptive thresholding, music noise assist, adaptive high-cut state, and low-level cleanup logic.

## 6. Current RealtimeState Structure

- `Source/DSP/RealtimeState.h` owns the audio-thread state struct.
- `Source/DSP/RealtimeState.cpp` reads atomics from `supervox::params::ParameterHandles`.
- The state already carries mode, preset index, input/output gain, AI cleanup profile, routing, EQ, comp, Air, Smart EQ, Tube, Space, Delay, and parallel return values.
- This is the correct place to add realtime-readable V2 state fields if new APVTS parameters are introduced.

## 7. Current Preset Definition And Apply Path

- Built-in preset data: `Source/Core/SuperVoxPreset.h`
- Built-in folders:
  - Streamer: `kStreamerPresets`
  - Music: `kMusicPresets`
- Preset application root: `Source/PluginProcessor.cpp`, `SuperVoxAudioProcessor::applyPresetToParameters(...)`.
- User preset save/load root: `Source/PluginProcessor.cpp`, `saveCurrentUserPreset(...)` and `loadUserPreset(...)`.
- UI dropdown binding exists in `Source/PluginEditor.cpp`, but this V2 DSP audit does not propose UI work.

## 8. IN/OUT Independence Location

- APVTS IDs:
  - `supervox::params::INPUT_GAIN_DB`
  - `supervox::params::OUTPUT_GAIN_DB`
- Parameter layout: `Source/Parameters/SuperVoxParameters.cpp`
- Preset independence:
  - `Source/PluginProcessor.cpp` has `captureInOutTrims(...)` and `restoreInOutTrims(...)`.
  - `loadUserPreset(...)` captures IN/OUT before `apvts.replaceState(...)` and restores afterward.
  - `restoreModeState(...)` captures IN/OUT before mode-state restore and restores afterward.
  - `applyPresetToParameters(...)` intentionally skips applying preset snapshot IN/OUT values.
- Host/session restore still restores APVTS state, including IN/OUT.

## 9. Best Global Input Mute Insertion Point

Recommended insertion point:

```text
PluginProcessor::processBlock(...)
after channel prep / mono centering
before input meter calculation
before IN trim, Smart Mic, AI, DSP, OUT trim
```

Reason:

- It behaves as true input mute: downstream AI/DSP receives silence.
- It avoids output-only mute behavior.
- It avoids wasting most downstream CPU if implemented with an early silent-buffer path later.
- It keeps the implementation outside `SuperDSPBase`, so core tone modules do not need a mute special case.

Recommended V2-1 state:

- Add `GLOBAL_INPUT_MUTE` as a boolean APVTS parameter.
- Add `bool globalInputMute` to `RealtimeState`.
- Read it from `ParameterHandles`.
- In `processBlock`, clear the prepared input buffer when enabled.

Open decision:

- Whether input meters should show silence while muted or continue showing pre-mute incoming level. The pure "input mute turns input into silence" interpretation favors silence.

## 10. Best AI Frontend V2 Insertion Point

Recommended insertion point:

- Extend `Source/AI/AiFrontend.h/.cpp` behind the existing `AiFrontend::process(...)` interface.
- Keep `SuperVoxAudioEngine::process(...)` ordering unchanged for V2-1: AI before special FX before core DSP.
- Use existing `CleanupProfile` and `RealtimeState` mode/preset data as the first control surface.

Recommended architecture:

- Add internal detector/state helpers inside AI frontend for:
  - dry voice / main voice body confidence
  - background/non-dry component confidence
  - streamer adaptive noise threshold
  - music extreme-noise protection curve
- Preserve V1 tone by default. Normal/clean cases must converge to unity or current V1 behavior.
- Avoid adding user-facing APVTS AI controls in V2-1 unless a later UI/spec explicitly requires them.

## 11. Best Special FX Slot Insertion Point

Recommended insertion point:

```text
SuperVoxAudioEngine::process(...)
aiFrontend.process(...)
specialFx.process(...)
dspBase.process(...)
```

This places special effects after AI cleanup and before Tube + De-Esser / Layer 2 DSP, matching the requested chain.

Recommended files:

- `Source/DSP/SuperVoxAudioEngine.h/.cpp` to own/call the special FX slot.
- New `Source/DSP/SpecialFxProcessor.h/.cpp` or `Source/FX/SuperVoxSpecialFx.h/.cpp` for the actual processor.
- `Source/DSP/RealtimeState.h/.cpp` for `specialFxType`.
- `Source/Parameters/SuperVoxParameters.h/.cpp` for realtime parameter handles if APVTS-backed.
- `Source/Core/SuperVoxPreset.h` for special preset metadata/snapshot values.

## 12. Special FX Bypass / Activation Plan

Normal modes and normal presets:

- `specialFxType = none`.
- Processor returns immediately.
- No tone change.
- No additional latency.
- No heavy CPU.
- No allocation or preset lookup in the audio callback.

Special Streamer presets:

- Each special preset maps to a specific `specialFxType`.
- Proposed enum:
  - `none`
  - `telephone`
  - `monster`
  - `minion`
  - `electric`
  - `robot`
- Do not make all special presets share a generic effect.
- Sound design is explicitly deferred; this audit only defines routing and state.

## 13. APVTS / State Impact

Recommended APVTS additions for V2-1:

- `GLOBAL_INPUT_MUTE`: boolean, default false.
- `SPECIAL_FX_TYPE`: choice/int, default none.

Optional later additions, not required for V2-1:

- `SPECIAL_FX_AMOUNT` or per-effect macro amount if UI automation is later needed.
- AI adaptive denoise strength controls if the product later exposes them.

Recommended no-new-APVTS for V2-1:

- AI adaptive denoise profile controls. Use existing mode/preset profile selection first, to reduce host-state churn and preset compatibility risk.

Preset metadata:

- Add special FX type to preset snapshots or preset metadata.
- Normal V1 presets must explicitly map to `none`.
- New special Streamer presets can set their specific effect type.

Compatibility risk:

- Adding APVTS parameters changes saved host state shape but is normal for V2.
- Existing V1 presets should load with defaults for new parameters.
- User preset loads must preserve IN/OUT and should safely default missing V2 parameters.

## 14. Realtime Safety Risks

- Do not parse preset files or XML in audio callback.
- Do not call `core::getPreset(...)` from the audio callback if it leads to mutable or non-atomic behavior; prefer APVTS -> ParameterHandles -> RealtimeState.
- Do not allocate in special FX processing. Prepare buffers in `prepare(...)`.
- Do not introduce lookahead latency for normal/special-bypassed paths.
- Do not make special FX active for Music mode or normal Streamer presets.
- Do not let AI V2 adaptive denoise alter high-frequency brightness/compression feel in normal clean cases.
- Low buffer sizes 32/64/128 need targeted probes after implementation.

## 15. Recommended V2-1 Implementation Order

1. Add `GLOBAL_INPUT_MUTE` APVTS/state plumbing only.
2. Add input-mute processing at the proposed `processBlock` point.
3. Add `SpecialFxType` enum and state plumbing with default `none`.
4. Add a `SpecialFxProcessor` shell that prepares/resets/processes and returns immediately when `none`.
5. Insert the shell after AI and before `dspBase`.
6. Add preset metadata/snapshot mapping for special FX type, with all existing presets set to `none`.
7. Add tests/probes proving normal presets are bit-identical or effectively unchanged when `specialFxType = none`.
8. Only after the shell is proven, implement one special effect at a time.
9. Extend AI frontend V2 detector logic behind existing profile behavior.
10. Add AI-specific probes for clean voice, noisy streamer, extreme noisy music, low buffer, and V1 normal-preset regression.

## 16. Files Proposed For V2-1

Likely code files:

- `Source/Parameters/SuperVoxParameters.h`
- `Source/Parameters/SuperVoxParameters.cpp`
- `Source/DSP/RealtimeState.h`
- `Source/DSP/RealtimeState.cpp`
- `Source/DSP/SuperVoxAudioEngine.h`
- `Source/DSP/SuperVoxAudioEngine.cpp`
- `Source/Core/SuperVoxPreset.h`
- `Source/PluginProcessor.cpp`
- New `Source/DSP/SpecialFxProcessor.h`
- New `Source/DSP/SpecialFxProcessor.cpp`

Possible build/test files:

- `CMakeLists.txt`
- New low-buffer / bypass / preset-compatibility probes under `Tools/`

Must not touch for V2-1 audit/plumbing unless separately requested:

- V1 sealed worktree/tag
- OBS worktree
- VST2/OBS experiment worktree
- UI/Phase3 visual files
- PluginEditor UI layout
- Existing V1 preset sound values except explicit special-FX metadata defaulting to none

## 17. Questions / Blockers Before Coding

- Confirm whether global mute should silence input meters or leave meters showing the physical incoming signal.
- Confirm whether special FX presets will be added as new Streamer slots or replace/extend existing Streamer preset inventory.
- Confirm whether special FX type should be host-automatable APVTS or preset-metadata-only. Recommendation: APVTS-backed type for session restore and future automation, while keeping UI hidden until requested.

## 18. Step 1 Decision

V2-1 can proceed after user confirmation on the three questions above.

No sound tuning, special FX sound implementation, UI work, preset renaming, or V1 sealed branch changes were performed in this audit.
