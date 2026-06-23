# Super Vox V2 A4-O Final Stability / Realtime / Fast Open Report

## Scope

A4-O was a stability-only refactor. No visible UI redesign, preset naming/content change, parameter ID change, or sound retune was made intentionally.

Protected systems left unchanged:
- Factory preset names, descriptions, ordering, and hidden Robot/Electric compatibility behavior.
- UI1 preset selector visible typography/text/interactions.
- AI denoise, Air, hidden Air-linked De-Esser, A3 EQ/Comp/Tape, Space, Limiter, IN/OUT, and normal preset sound.

## Confirmed Crash Root Cause

The unsafe chain was confirmed in the editor preset lifecycle:

`JUCE ComboBox/PopupMenu completion -> presetSelector.onChange -> preset load/state replace -> refreshAfterPresetLoad -> refreshControlsFromApvts -> rebuildLocalizedChoices -> rebuildPresetChoices -> presetSelector.clear()`

This meant the preset ComboBox could be cleared/rebuilt while JUCE was still unwinding the popup completion/menu stack. The same pattern was possible from mode/language refresh paths, and editor destruction still had active callbacks/timer/popup lifetime hazards.

## Preset Lifecycle Fix

Preset ComboBox changes now only capture the selected ID and queue a `PendingPresetAction` through `juce::AsyncUpdater`.

The deferred action path handles:
- factory preset selection
- user preset selection
- save user preset command
- open preset folder command
- mode switch preset-memory restore

Preset/localized/control refreshes are coalesced behind pending flags and are flushed only after the deferred preset action has completed.

## Editor / Popup Destruction Safety

Editor destruction now:
- marks `isDestroying`
- stops the timer
- cancels pending async updates
- clears pending preset action state
- closes this editor's own ComboBox popups with `hidePopup()`
- clears button/ComboBox callbacks
- detaches LookAndFeel pointers

The previous broad/global active popup dismissal expectation was removed from the stability probes because A4-O specifically avoids global popup manipulation during editor teardown.

## Audio-Thread Realtime Fix

Special FX mode switching no longer calls heavy reset paths from the audio callback:
- `SpecialFxProcessor::process()` no longer calls `resetModeState()` on mode changes.
- `processCleanPitchBlock()` no longer resets the clean pitch engine from the block-processing path.

The realtime path keeps the existing transition smoothing/click guard and updates mode state without large clears or engine resets inside `process()`.

## Fast Editor Open

Initial red-probe timing before A4-O production fixes:
- processor: 0.167 ms
- prepare: 0.121 ms
- createEditor: 114.267 ms
- firstPaint: 130.413 ms

Final A4-O probe timing:
- processor: 0.390 ms
- prepare: 0.351 ms
- createEditor: 100.894 ms
- firstPaint: 123.555 ms

The final first-frame path remains under the A4-O target.

## Dead / Duplicate Code Removed

- Removed popup-stack direct preset execution from `presetSelector.onChange`.
- Removed direct mode-switch refresh from `modeSelector.onChange`.
- Removed broad/global `juce::PopupMenu::dismissAllActiveMenus()` dependency from the editor lifecycle and updated older stability probes to the local `hidePopup()` rule.
- Removed audio-thread heavy Special FX reset calls from mode-change processing.
- Added user preset list caching to avoid repeated directory scanning while rebuilding preset choices.
- Removed an unused helper from the new A4-O probe.

## Validation Results

Build:
- `make -C Builds/Mac -j8`: PASS

AU validation:
- `auval -v aufx SVox SuAu`: PASS

Standalone paired check:
- Standalone launched for 5 seconds and was closed cleanly.
- Remaining process check: none.
- Log excerpt: empty.

A4-O final stability probe:
- `SuperVoxV2A4OFinalStabilityFastOpenProbe`: PASS
- popup deferred action checks: PASS
- editor destruction checks: PASS
- realtime Special FX transition checks: PASS
- low-buffer checks: PASS
- output regression/no DSP retune checks: PASS

Preset/lifecycle compatibility:
- `SuperVoxV2A4HPresetMappingV1RestoreProbe`: PASS
- `SuperVoxV2A4NFactoryPresetSnapshotReplaceProbe`: PASS

Logic/AU automated stability:
- `SuperVoxV2A4C2LogicAuStabilityProbe`: PASS
- Manual Logic project live-click test was not performed in this pass.

Audio regression probes:
- `SuperVoxV2A2F2AirClickProbe`: PASS
- `SuperVoxV2A2FAirBlackboxDeEssProbe`: PASS
- `SuperVoxV2A3EqCompTapeProbe`: PASS
- `SuperVoxV2A2DMusicAiProbe`: PASS
- `SuperVoxV2A2EMusicDeEssMuteUiProbe`: PASS

Low-buffer / realtime stress:
- `SuperVoxLowBufferProbe`: PASS (exit 0)
- `SuperVoxLowBufferRealtimeStressProbe`: PASS
- No nonfinite samples reported by A4-O and realtime stress probes.

Sanitizer:
- No separate ASan/TSan build was run.
- Lifecycle/no-use-after-free/editor stress coverage was provided by A4-O and A4-C2 automated probes.

## Sound / UI Preservation

UI/text/interaction unchanged: YES.

Audio/sound unchanged: YES for intended tuning. A4-O changed lifecycle and realtime reset timing only; it did not change accepted DSP constants, curves, preset snapshots, or visible special-mode set.

## Known Risks

- Manual Logic Pro project interaction was not performed; automated AU validation and editor open/close stability probes passed.
- Build still emits existing JUCE/project warnings, mostly precision/deprecation warnings outside the A4-O logic.
- The AU build step may print macOS ad-hoc signature/resource warnings while replacing local bundles, but the final build target and `auval` completed successfully.
