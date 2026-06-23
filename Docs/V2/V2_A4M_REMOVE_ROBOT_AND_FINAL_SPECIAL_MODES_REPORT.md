# Super Vox V2 A4-M Remove Robot And Final Special Modes Report

## 1. Files Modified

- `Source/Core/SuperVoxPreset.h`
- `Source/PluginProcessor.cpp`
- `Tools/v2_a4m_remove_robot_special_modes_probe.cpp`
- `Tools/v2_a4m_final_special_modes_listening_render.cpp`
- `Tools/v2_a4m_preset_v1_restore_no_crash_probe.cpp`
- `Tools/v2_a4h_preset_mapping_v1_restore_probe.cpp`
- `CMakeLists.txt`
- `Tests/V2_A4M_FinalSpecialModes_UserAudio/Listening_Package/`
- `Docs/V2/V2_A4M_REMOVE_ROBOT_AND_FINAL_SPECIAL_MODES_REPORT.md`

## 2. User Decision Summary

Robot is removed from user-facing V2 special modes. Electric remains hidden. V2 now moves forward with final special modes and preset re-adjustment rather than spending more time on Robot/Electric taste.

## 3. Visible Final V2 Special Modes

Telephone, Monster, Minion, Funhouse.

The final visible V2 special modes are:

- `电话音` / Telephone
- `怪兽音` / Monster
- `小黄人` / Minion
- `哈哈镜` / Funhouse

## 4. Robot Hidden / Fallback Behavior

Robot remains in the factory preset array and `SpecialFxType` enum for old project/session compatibility, but its preset row is marked `visibleInPresetMenu=false`.

If an old saved state restores the Robot preset index, preset sanitize falls back to the first visible preset for the mode. If an old saved state restores `SPECIAL_FX_TYPE=Robot` directly, `sanitizePresetSelectionState()` resets it to `None`.

## 5. Electric Hidden / Fallback Behavior

Electric keeps the existing V2 behavior: it remains in the enum/APVTS surface for compatibility and remains hidden from the user-facing preset menu.

If an old saved state restores Electric by preset index or direct `SPECIAL_FX_TYPE`, it falls back safely to a visible preset / `None`.

## 6. Preset Mapping / Index Safety

`PRESET_SELECT` still stores the real factory index. The visible ComboBox menu skips hidden Robot/Electric rows without compacting factory indices, so no visible item points to the wrong preset and no blank hidden slot is shown.

User preset item IDs remain separated from factory item IDs via `userPresetItemIdBase`.

## 7. Listening Package Path

`Tests/V2_A4M_FinalSpecialModes_UserAudio/Listening_Package/`

The package includes only:

- baseline / None
- Telephone
- Monster
- Minion
- Funhouse

Robot absent.
Electric absent.

## 8. Probe Results

- `SuperVoxV2A4MRemoveRobotSpecialModesProbe`: PASS
  - visible final modes are Telephone, Monster, Minion, Funhouse
  - Robot hidden from UI
  - Electric hidden from UI
  - Robot/Electric saved state fallback passes
  - no blank slot
  - factory index mapping remains real-index based
  - selected special preset stays same-size red with no dot
  - listening package contains only final modes
- `SuperVoxV2A4HPresetMappingV1RestoreProbe`: PASS
  - V1-style preset mapping remains safe
  - hidden Electric and hidden Robot do not shift visible factory indices
  - user preset ID path remains separated
  - popup path remains native ComboBox / safe LookAndFeel description path
- `SuperVoxV2A4MPresetV1RestoreNoCrashProbe`: PASS
- `SuperVoxV2A4C2LogicAuStabilityProbe`: PASS
- `SuperVoxV2A2F2AirClickProbe`: PASS
- `SuperVoxV2A2FAirBlackboxDeEssProbe`: PASS
- `SuperVoxV2A3EqCompTapeProbe`: PASS
- `SuperVoxLowBufferProbe`: PASS, exit code 0
- `SuperVoxLowBufferRealtimeStressProbe`: PASS

Obsolete Robot/Electric quality probes were not used as blocking A4-M gates, per task scope.

## 9. Build Result

`make -C Builds/Mac -j8`: PASS.

AU, VST3, and Standalone targets were built in the same run. Existing JUCE/UI warning noise did not block the build.

## 10. AU Validation Result

`auval -v aufx SVox SuAu`: PASS.

Result: `AU VALIDATION SUCCEEDED.`

Standalone paired check: the exact V2_DEV Standalone binary launched, was closed after the smoke window, and no V2_DEV Standalone process remained.

## 11. Logic / AU Stability Result

PASS.

`SuperVoxV2A4C2LogicAuStabilityProbe` passed:

- preset popup V1 sync path safe
- popup dismiss on destruct
- timer stopped on destruct
- callbacks cleared on destruct
- modal safe pointer pass
- red text safe
- meter/channel clamps pass
- special FX clamp and processor stress pass
- editor open/close pass

## 12. Low-Buffer / Realtime Stress Result

PASS.

- `SuperVoxLowBufferProbe`: PASS, exit code 0
- `SuperVoxLowBufferRealtimeStressProbe`: PASS
- no nonfinite reported in realtime stress output
- noisy/extreme music assist scenarios pass after the A2-F stress fix remains intact

## 13. Confirm No DSP Retune

No DSP retune. `Source/DSP/SpecialFxProcessor.cpp` was not modified for A4-M.

Telephone unchanged. Monster, Minion, and Funhouse DSP are preserved from the latest pitch-fix state.

## 14. Next Stage

- full preset re-adjustment round
- final stability / smoothness / 丝滑感 sealing check

## 15. Known Risks

User listening approval is not claimed. A4-M intentionally changes only user-facing availability and fallback behavior, not sound taste.
