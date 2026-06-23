# Super Vox V2 A4-M Preset System V1 Restore No Crash Report

Date: 2026-06-23

## 1. Files Modified

- `CMakeLists.txt`
- `Source/PluginEditor.h`
- `Source/PluginEditor.cpp`
- `Tools/v2_a4m_preset_v1_restore_no_crash_probe.cpp`
- `Tools/v2_a4h_preset_mapping_v1_restore_probe.cpp`
- `Tests/V2_A4M_PresetSystem/Manual_Check.md`
- `Docs/V2/V2_A4M_PRESET_SYSTEM_V1_RESTORE_NO_CRASH_REPORT.md`

## 2. What Was Broken

The preset UI had drifted away from the sealed V1-style selector and had accumulated custom popup behavior. The dangerous class of code was any custom async popup/menu mutation path that could touch stale editor state after Logic closed the AU view.

The known crash signature from the prior incident was in the JUCE popup completion path:

- `AUHostingServiceXPC`
- `EXC_BAD_ACCESS / SIGSEGV`
- main thread
- `juce::PopupMenuCompletionCallback::modalStateFinished`

## 3. V1 Rollback Source

The V1 source was checked as the reference for preset-selector behavior:

- `/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/super-vox/Source/PluginEditor.h`
- `/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/super-vox/Source/PluginEditor.cpp`
- `SuperVox_V1_1.0.0` / commit `1e8ed66`

Important decision: the older V1 popup-description mechanism was not restored because it used the same unsafe family of custom popup/root-menu mutation code that A4-M is explicitly preventing. The emergency requirement says stability wins if descriptions require unsafe popup code.

## 4. Exact Preset Code Rollback

The preset selector is now back to a safe native `juce::ComboBox` item architecture:

- collapsed selector shows only the preset display name
- no collapsed subtitle
- no large custom preset text
- no red dot, emoji, or prefix
- no custom popup row/description system
- normal factory preset selection remains by native ComboBox item ID
- special presets remain visible
- Electric remains hidden from the user-facing menu

## 5. Removed Custom Popup Code

Removed or kept absent from `PluginEditor.h/.cpp`:

- `PresetComboBox`
- `PresetComboBox::showPopup()`
- `setPopupItemText()`
- `clearPopupItemTexts()`
- `getPresetMenuText()`
- `isSpecialPresetMenuName`
- popup item text rewrite/mutation
- custom special popup red-row styling
- `getRootMenu()` mutation
- `PopupMenu::MenuItemIterator`
- async popup mutation callbacks that can outlive the editor

`rg` over `Source/PluginEditor.cpp` and `Source/PluginEditor.h` found none of those forbidden popup symbols after the restore.

## 6. Index Mapping Status

The A4-H mapping fix is preserved:

- factory item ID remains `factoryIndex + 1`
- visible menu skips Electric without compacting factory indices
- `PRESET_SELECT` stores the real factory preset index
- user preset item IDs remain separate from factory IDs
- command IDs remain separate from factory/user preset IDs
- no blank Electric slot is exposed
- hidden Electric saved state falls back safely

## 7. Electric Hidden / Fallback

Electric remains internally compatible for old state/session safety, but it is hidden from the user-facing preset menu.

Probe gates passed:

- `electric_hidden_pass`
- `hidden_electric_fallback_pass`
- `electric_saved_state_fallback_pass`
- `state_restore_clamps_hidden_electric_pass`

## 8. Red Text / No-Dot Behavior

Special selected collapsed preset text is red and uses the same font size/layout as normal selected preset text.

There is no red dot, emoji, prefix, subtitle, or alternate collapsed layout.

Opened-menu item red styling was intentionally removed because making popup rows custom again would add risk without fixing the release blocker. The collapsed selected red text is the safe retained behavior.

## 9. User Preset Save / Load Status

User preset handling remains wired:

- save user preset path passes
- load/select user preset path passes
- open preset folder path passes
- user preset IDs are separated from factory IDs
- user preset item IDs are never written into `PRESET_SELECT`

## 10. Preset Dropdown Open Status

Status: PASS by source/probe.

The dropdown now uses native ComboBox item behavior instead of custom popup/root-menu mutation. Relevant gates passed:

- `preset_dropdown_opens_pass`
- `popup_open_close_pass`
- `popup_close_during_editor_destroy_pass`
- `popup_close_editor_destroy_pass`

Live GUI clicking through Logic was not performed in this pass. The stability-relevant open/close behavior is covered by the A4-M/A4-H source probes and A4-C2 editor lifetime stress probe.

## 11. Logic Stability Status

Status: PASS by automated AU validation and stability probes.

The previous Logic crash class is specifically guarded by:

- no `getRootMenu()`
- no `PopupMenu::MenuItemIterator`
- no overridden custom preset `showPopup()`
- no async popup mutation callback touching dead editor state
- editor destructor still clears callbacks and dismisses active menus

A4-C2 output:

- `preset_popup_v1_sync_path_pass=1`
- `popup_dismiss_on_destruct=1`
- `callback_clear_on_destruct=1`
- `editor_open_close_pass=1`
- `v2_a4c2_logic_au_stability_probe=PASS`

## 12. Probe Results

Validation logs are in:

`Tests/V2_A4M_PresetSystem/Validation_Logs/`

Results:

- `SuperVoxV2A4MPresetV1RestoreNoCrashProbe=PASS`
- `SuperVoxV2A4HPresetMappingV1RestoreProbe=PASS`
- `v2_a4c2_logic_au_stability_probe=PASS`
- `v2_a2f2_air_click_probe=PASS`
- `v2_a3_eq_comp_tape_probe=PASS`
- `SuperVoxLowBufferProbe`: exit 0
- `low_buffer_realtime_stress_probe=PASS`

Realtime stress notes:

- `noisy_music_assist` passes at 32/64/128/256/512
- `extreme_music_assist` passes at 32/64/128/256/512
- `nonfinite=0` in inspected rows

## 13. Build Result

Command:

`make -C Builds/Mac -j8`

Result: PASS, exit 0.

Built targets include:

- `SuperVox_AU`
- `SuperVox_VST3`
- `SuperVox_Standalone`
- `SuperVoxV2A4MPresetV1RestoreNoCrashProbe`

Known existing signing/resource warning still appeared during build:

`resource fork, Finder information, or similar detritus not allowed`

The build completed successfully and AU validation passed after the warning.

Standalone paired check:

- exact V2_DEV Standalone executable launched successfully
- process path verified
- process closed successfully
- log: `Tests/V2_A4M_PresetSystem/Validation_Logs/Standalone.log`

## 14. AU Validation Result

Command:

`auval -v aufx SVox SuAu`

Result: PASS.

Evidence:

`AU VALIDATION SUCCEEDED.`

## 15. Confirm No DSP / Sound Changed

Confirmed for this A4-M production patch:

- no AI/Air/EQ/Comp/Tape/Space/Limiter tuning changed
- no Special FX sound tuning changed
- no Robot/Monster/Minion/Funhouse tuning changed
- no Telephone change
- no normal preset sound change

A4-M production changes are scoped to preset UI restore and probes/docs. Existing unrelated modified DSP files in the working tree are from earlier A2/A3/A4 phases and were not part of this emergency preset restore.

## 16. Known Risks

- Live manual Logic project interaction was not performed in this pass; stability was validated through `auval`, A4-C2, and A4-M/A4-H source probes.
- Popup descriptions were intentionally not restored because the available V1 description-popup implementation overlaps the unsafe custom-popup crash class.
- The opened popup menu does not use special red item text. Only the collapsed selected special preset text is red.
- Computer-use GUI targeting can attach to an older bundle with the same app identity, so it was not used as evidence for V2_DEV UI behavior.
