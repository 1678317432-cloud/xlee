# Super Vox V2 A4-C2 Logic AU Stability Fix Report

Date: 2026-06-22
Branch: supervox-v2-dev

## Goal

Fix the Logic Pro AU instability alert/crash without changing the accepted A4-C sound, Special FX tuning, Air/AI/EQ/Comp/Tape character, presets, UI parameter IDs, V1, OBS, VST2, or Windows work.

## Crash Evidence

The relevant fresh macOS crash report was:

`/Users/warsx/Library/Logs/DiagnosticReports/AUHostingServiceXPC_arrow-2026-06-22-214429.ips`

Key evidence:

- Process: Logic AU hosting service.
- Exception: `EXC_BAD_ACCESS / SIGSEGV`, with possible pointer authentication failure.
- Faulting thread: main thread.
- Top frame: `juce::PopupMenuCompletionCallback::modalStateFinished(int)`.
- Next frame: `juce::ModalComponentManager::handleAsyncUpdate()`.
- Loaded image included the installed `Super Vox.component`.

This points to AU UI popup/modal lifetime instability, not an audio-thread crash and not the Special FX DSP path.

Older diagnostic logs with `cpu_resource` were present, but they were not the direct crash signature for this A4-C2 issue.

## Root Cause

`SuperVoxAudioProcessorEditor::PresetComboBox::showPopup()` was mutating the JUCE ComboBox internal root `PopupMenu` immediately before calling the asynchronous/modal `juce::ComboBox::showPopup()`, then restoring the original item text immediately after the call returned.

That is unsafe in a hosted AU UI because the popup and its completion callback can outlive the synchronous call frame and can be dismissed after the editor/popup state has changed. The crash stack in Logic's AUHostingService matched this pattern: a JUCE popup completion callback fired later and dereferenced invalid or stale UI state.

Two adjacent lifecycle risks were also fixed:

- The editor destructor did not explicitly stop its timer, dismiss active popup menus, and clear UI callbacks before tearing down component state.
- Modal alert callbacks captured raw `this`, so a delayed callback could call back into a deleted editor.

Additional non-crash safety issues found during the same audit:

- Output metering iterated up to `outputChannels` instead of clamping to `buffer.getNumChannels()`.
- `SpecialFxProcessor::process()` accepted the enum value directly; APVTS already clamps normal values, but the DSP entry point had no local invalid-enum fallback for stress/fuzz conditions.

## Fix

UI/modal stability:

- Removed the internal `PopupMenu::MenuItemIterator` mutation path from `PresetComboBox::showPopup()`.
- `PresetComboBox::showPopup()` now delegates directly to `juce::ComboBox::showPopup()`.
- Preset popup item description storage is now ignored; the closed selected preset text/color remains intact.
- The editor destructor now stops the timer, dismisses active popup menus, clears high-risk `onClick`/`onChange` callbacks, then removes listeners/look-and-feel state.
- Save/overwrite modal callbacks now use `juce::Component::SafePointer<SuperVoxAudioProcessorEditor>`.

Bounds/state safety:

- Output meter loop now clamps its channel count to the actual buffer channel count.
- `SpecialFxProcessor::process()` now sanitizes invalid `SpecialFxType` values to `none`.

## Sound Impact

Sound changed: NO.

The accepted A4-C legal Special FX modes remain unchanged for valid enum values:

- Telephone approved path unchanged.
- Robot/Electric/Monster/Minion/Funhouse legal mode processing unchanged.
- Invalid/fuzzed enum values now safely resolve to `none`; normal presets/APVTS-clamped values are unaffected.
- No Air, AI, EQ, Compressor, Tape, Space, Limiter, or preset tuning was changed in this A4-C2 patch.

## UI Safety

- The selected Special FX preset still uses the collapsed red selector text color.
- No red dot/prefix was introduced.
- The opened popup no longer mutates JUCE internal menu item text to show expanded per-item descriptions; this is an intentional AU stability simplification.
- Parameter IDs and preset IDs were not changed.

## Probe Design

Added:

`Tools/v2_a4c2_logic_au_stability_probe.cpp`

The probe checks:

- Popup mutation path removed.
- Popup dismissal is present on editor teardown.
- Editor timer is stopped on teardown.
- UI callbacks are cleared on teardown.
- Modal alert callbacks use SafePointer.
- Red selected Special FX text remains supported.
- Output meter channel clamp is present.
- Special FX enum sanitizer is present.
- Special FX invalid enum stress does not produce nonfinite output.
- Processor/editor open-close stress remains stable.

Initial RED before production fix:

```text
popup_mutation_removed=0
popup_dismiss_on_destruct=0
timer_stop_on_destruct=0
callback_clear_on_destruct=0
modal_safe_pointer_pass=0
red_text_safe_pass=1
meter_channel_clamp_pass=0
special_fx_clamp_pass=0
special_fx_stress_pass=1
processor_stress_pass=1
editor_open_close_pass=1
v2_a4c2_logic_au_stability_probe=FAIL
```

Final GREEN after fix:

```text
popup_mutation_removed=1
popup_dismiss_on_destruct=1
timer_stop_on_destruct=1
callback_clear_on_destruct=1
modal_safe_pointer_pass=1
red_text_safe_pass=1
meter_channel_clamp_pass=1
special_fx_clamp_pass=1
special_fx_stress_pass=1
processor_stress_pass=1
editor_open_close_pass=1
v2_a4c2_logic_au_stability_probe=PASS
```

## Validation Results

Build:

```text
make -C Builds/Mac -j8
PASS
```

AU validation:

```text
auval -v aufx SVox SuAu
AU VALIDATION SUCCEEDED
```

A4-C2 Logic AU stability probe:

```text
Builds/Mac/SuperVoxV2A4C2LogicAuStabilityProbe
v2_a4c2_logic_au_stability_probe=PASS
```

A4-C Special FX hard correction probe:

```text
Builds/Mac/SuperVoxV2A4CSpecialFxHardCorrectionProbe
v2_a4c_special_fx_hard_correction_probe=PASS
```

A2-F2 Air click probe:

```text
Builds/Mac/SuperVoxV2A2F2AirClickProbe
v2_a2f2_air_click_probe=PASS
```

A2-F Air blackbox/de-ess probe:

```text
Builds/Mac/SuperVoxV2A2FAirBlackboxDeEssProbe
v2_a2f_air_blackbox_deess_probe=PASS
```

A3 EQ/Comp/Tape probe:

```text
Builds/Mac/SuperVoxV2A3EqCompTapeProbe
v2_a3_eq_comp_tape_probe=PASS
```

Low-buffer probe:

```text
Builds/Mac/SuperVoxLowBufferProbe
PASS, exit code 0
```

Low-buffer realtime stress probe:

```text
Builds/Mac/SuperVoxLowBufferRealtimeStressProbe
low_buffer_realtime_stress_probe=PASS
```

Diff hygiene:

```text
git diff --check
PASS
```

## Logic Manual Test

Not run. I did not open or manipulate the user's Logic Pro session/project from this patch because it could disturb the current DAW state. The automated AU-specific coverage used `auval`, custom UI validation, processor/editor open-close stress, and the new A4-C2 Logic AU stability probe.

User should still confirm by opening Logic Pro, inserting Super Vox, opening/closing the editor, opening the preset selector, selecting a Special FX preset, and quitting/reopening the project.

## Protected Systems

Confirmed not changed by this A4-C2 patch:

- A4-C sound/taste targets.
- Telephone tuning.
- Robot/Electric 100% wet behavior.
- Monster/Minion/Funhouse pitch/formant tuning and boxiness cleanup.
- AI/Air/A2-F2/A3 sound.
- Space/Limiter normal processing.
- Preset parameter IDs.
- V1 / OBS / VST2 / Windows.

## Known Risks

- Logic Pro manual GUI confirmation is still pending.
- The opened preset popup no longer shows expanded descriptive item text because the old implementation required unsafe JUCE internal popup mutation. The closed selector text and red Special FX selected text are preserved.
- If another host-specific Logic instability exists outside the popup/modal/editor-lifetime path, it may require a separate crash log after the user retries in Logic.

## Files Modified For A4-C2

- `CMakeLists.txt`
- `Source/PluginEditor.h`
- `Source/PluginEditor.cpp`
- `Source/PluginProcessor.cpp`
- `Source/DSP/SpecialFxProcessor.cpp`
- `Tools/v2_a4c2_logic_au_stability_probe.cpp`
- `Docs/V2/V2_A4C2_LOGIC_AU_STABILITY_FIX_REPORT.md`
