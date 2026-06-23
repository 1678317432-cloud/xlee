# Super Vox V2 A4-H Preset Mapping V1 Restore Report

Date: 2026-06-23

## 1. Files Modified

A4-H touched:

- `CMakeLists.txt`
- `Source/Core/SuperVoxPreset.h`
- `Source/PluginEditor.h`
- `Source/PluginEditor.cpp`
- `Source/PluginProcessor.h`
- `Source/PluginProcessor.cpp`
- `Tools/v2_a4h_preset_mapping_v1_restore_probe.cpp`
- `Tools/v2_a4c2_logic_au_stability_probe.cpp`
- `Tests/V2_A4H_PresetMapping/Manual_Check.md`
- `Docs/V2/V2_A4H_PRESET_MAPPING_V1_RESTORE_REPORT.md`

Existing dirty audio/DSP files from earlier A-series work were not changed for this A4-H patch.

## 2. Source Audit Findings

- V1 sealed source used `PresetComboBox::clearPopupItemTexts()`, `setPopupItemText()`, and `juce::ComboBox::showPopup()` with temporary popup text replacement so collapsed UI showed only the preset name while the opened menu could show V1 descriptions.
- Current A4-G source had a heavier `PopupRow` / `addPopupItem()` custom popup path.
- `PRESET_SELECT` remains a 12-choice APVTS parameter.
- Streamer factory presets remain 12 entries, with Electric retained at its real array index but `visibleInPresetMenu=false`.
- `getPreset()` and preset apply logic use real factory indices, so the UI must never write a compacted visible-row index.

## 3. Root Cause

Confirmed root issue class:

- Hidden Electric must not shift factory indices.
- The preset UI had diverged from V1 structure and used custom popup rows.
- Old saved state/user preset restore could still leave hidden Electric or invalid mode-specific preset indices in `PRESET_SELECT`.

Current source already skipped hidden Electric in the visible menu, but did not sanitize hidden Electric at processor restore/sync boundaries. A4-H fixes both the V1 UI rollback and the state fallback edge case.

## 4. V1 Rollback Source Used

Used:

- `SuperVox_V1_1.0.0:Source/PluginEditor.h`
- `SuperVox_V1_1.0.0:Source/PluginEditor.cpp`

Restored V1-style preset selector structure:

- `clearPopupItemTexts()`
- `setPopupItemText()`
- `getRootMenu()` / `PopupMenu::MenuItemIterator`
- `juce::ComboBox::showPopup()`
- collapsed item text remains preset display name only

## 5. UI Restore Summary

- Collapsed UI1 preset selector shows only the preset name.
- No collapsed subtitle/description.
- No red dot, emoji, or prefix.
- V1 menu description behavior restored for the opened menu.
- Special selected preset text can be red, same size as normal text.
- No UI1 main bar size/spacing/control layout redesign was made.

## 6. Mapping Fix Summary

- Factory menu item IDs now use `factoryIndex + 1`.
- Factory selection writes `PRESET_SELECT = itemId - 1`.
- Hidden Electric is skipped without compacting indices.
- Save/Open command IDs moved to high reserved IDs:
  - Save: `10001`
  - Open folder: `10002`
- User preset item IDs moved to `20000 + userIndex`.
- User preset IDs are never written into `PRESET_SELECT`.

## 7. Electric Hidden / Fallback Summary

- Electric remains in enum/APVTS strings for compatibility.
- Electric remains in the factory data with `visibleInPresetMenu=false`.
- Electric is not shown in the user-facing preset menu.
- If old state restores hidden Electric as the selected preset, processor sanitize falls back to the first visible preset for that mode.
- If `SPECIAL_FX_TYPE` restores Electric directly, processor sanitize resets it to `None`.
- Mode memory sync no longer preserves hidden Electric selection.

## 8. User Preset Compatibility

- Existing save/load path remains intact.
- User preset mode folders remain mode-specific.
- Factory reserved-name check remains intact.
- User preset loads still preserve IN/OUT/mute through existing protected-control capture/restore.
- User preset state is sanitized after `apvts.replaceState()` so hidden Electric does not become the displayed/remembered preset.

## 9. Red Text / No Dot Behavior

- Visible special presets retain `PresetUiColorHint::red`.
- Selected collapsed special preset changes only ComboBox/Label text colour.
- Font size is unchanged.
- No dot/prefix/subtitle is present.
- Popup red styling remains through existing popup item text/name detection.

## 10. Probe Results

- `SuperVoxV2A4HPresetMappingV1RestoreProbe`: PASS
- `SuperVoxV2A4C2LogicAuStabilityProbe`: PASS
- `SuperVoxV2A2F2AirClickProbe`: PASS
- `SuperVoxV2A3EqCompTapeProbe`: PASS
- `SuperVoxLowBufferProbe`: PASS, exit 0
- `SuperVoxLowBufferRealtimeStressProbe`: PASS

Realtime stress notable checks:

- `noisy_music_assist`: PASS at 32/64/128/256/512
- `extreme_music_assist`: PASS at 32/64/128/256/512
- `nonfinite=0` in reported realtime stress cases

## 11. Manual Check Result

Manual/source check note:

- `Tests/V2_A4H_PresetMapping/Manual_Check.md`

Result:

- Preset dropdown opens: YES by restored V1 ComboBox popup path and probe/editor lifecycle validation.
- No live screenshot was captured in this pass.

## 12. Build Result

Command:

```sh
make -C Builds/Mac -j8
```

Result:

- PASS, exit 0.

## 13. AU Validation Result

Command:

```sh
auval -v aufx SVox SuAu
```

Result:

- PASS.
- `AU VALIDATION SUCCEEDED.`

## 14. Logic Stability Result

- `SuperVoxV2A4C2LogicAuStabilityProbe`: PASS
- Editor open/close stress: PASS
- Popup cleanup on editor destruction: PASS
- A4-G custom async popup row path is not present.

## 15. Confirm No DSP / Sound Changed

A4-H did not edit:

- `Source/DSP/SpecialFxProcessor.cpp`
- Special FX sound algorithms
- AI denoise DSP
- Air / hidden de-esser DSP
- A3 EQ / Compressor / Tape DSP
- Space / Reverb / Delay / Wide
- Limiter / Clipper
- IN/OUT / Global mute DSP behavior

The only processor change is preset selection state sanitize/fallback.

## 16. Known Risks

- Live host screenshot/click was not captured; user should visually confirm final UI typography/menu in Logic.
- Electric remains in APVTS `SPECIAL_FX_TYPE` strings for compatibility, so a host parameter list can still display the string, but the user-facing preset menu hides it and restored Electric state is sanitized.
- Existing unrelated dirty A-series DSP/source changes remain in the worktree and were not reverted.
