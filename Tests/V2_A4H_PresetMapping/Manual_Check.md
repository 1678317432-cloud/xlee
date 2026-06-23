# Super Vox V2 A4-H Preset Manual Check Note

Date: 2026-06-23

Manual/source check status:

- Preset dropdown opens: YES by restored V1 `PresetComboBox::showPopup()` / `juce::ComboBox::showPopup()` path and A4-H/A4-C2 probes. No screenshot was captured in this pass.
- Collapsed selector: source confirms only `getPresetDisplayText(preset)` is added as the ComboBox item text.
- V1 menu descriptions: source confirms V1-style `setPopupItemText(itemId, getPresetMenuText(preset))`.
- Font/layout: no custom collapsed summary/subtitle/dot code remains; existing V1 ComboBox label path is used.
- Special selected text: source confirms same ComboBox/Label text colour switches to `specialPresetRed()` only.
- Electric: source confirms hidden preset remains `visibleInPresetMenu=false` and is skipped by the menu loop.
- Visible special modes: Telephone, Robot, Monster, Minion, and Funhouse remain visible factory presets.
- Logic/editor lifetime: A4-C2 editor open/close stress passed, popup cleanup is still `juce::PopupMenu::dismissAllActiveMenus()`.

Remaining manual risk:

- A real host screenshot/click was not captured here. User should visually confirm final typography and popup feel inside Logic.
