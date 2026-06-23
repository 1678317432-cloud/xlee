# Super Vox V2 A4-M Manual Check

Date: 2026-06-23

Scope: preset system restore only. No DSP or sound tuning was changed.

## Manual Verification Summary

| Check | Result | Evidence / note |
| --- | --- | --- |
| Preset dropdown opens | PASS by source/probe | Restored to native JUCE ComboBox item path. `SuperVoxV2A4MPresetV1RestoreNoCrashProbe` and `SuperVoxV2A4HPresetMappingV1RestoreProbe` pass `preset_dropdown_opens_pass`. |
| Collapsed selector looks V1 | PASS by source/probe | No custom collapsed title/subtitle row. Bounds/font path remains the existing ComboBox path. |
| No giant font | PASS by source/probe | `collapsed_font_size_v1_pass=PASS`. Special red selection only changes text colour. |
| No collapsed subtitle | PASS | `no_collapsed_subtitle_pass=PASS`. |
| Special selected text red | PASS | Collapsed selected special preset text is red, same size as normal text. |
| No red dot | PASS | `no_red_dot_pass=PASS`. No dot, emoji, or prefix is present. |
| Electric absent | PASS | Electric remains internally compatible but hidden from the user-facing factory preset menu. |
| Special modes selectable | PASS by source/probe | Telephone, Robot, Monster, Minion, and Funhouse remain visible and mapped to their real factory indices. |
| Normal presets selectable | PASS by source/probe | Factory item IDs remain `factoryIndex + 1`, so visible normal presets map to real factory preset indices. |
| User preset selectable | PASS by source/probe | User preset IDs remain separated from factory IDs and are never written into `PRESET_SELECT`. |
| Save user preset | PASS by source/probe | Save command ID/path remains wired and separated from factory/user preset selection IDs. |
| Open preset folder | PASS by source/probe | Open-folder command ID/path remains wired and separated from preset item IDs. |
| Logic no instability alert | PASS by automated stability validation | A4-C2 Logic AU stability probe PASS and `auval` PASS. No live Logic manual project interaction was performed in this pass. |
| Close editor while popup open | PASS by source/probe | Unsafe popup callback/root-menu mutation path is removed. Editor destructor still clears callbacks and dismisses active menus. |

## Important Stability Note

The prior Logic crash path was not restored:

- no `PresetComboBox::showPopup()` override
- no `getRootMenu()` mutation
- no `PopupMenu::MenuItemIterator`
- no custom popup row system
- no async popup mutation callback that can outlive the editor

The V1 source did contain an older custom description-popup mechanism, but A4-M intentionally did not bring that code back because it overlaps the crash class seen in Logic. Stability wins over menu descriptions for this emergency restore.

## Standalone Check

The exact V2_DEV Standalone executable was launched and closed successfully:

`/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/SuperVox_V2_DEV_FROM_V1_1.0.0/Builds/Mac/SuperVox_artefacts/Release/Standalone/Super Vox.app/Contents/MacOS/Super Vox`

Log: `Tests/V2_A4M_PresetSystem/Validation_Logs/Standalone.log`
