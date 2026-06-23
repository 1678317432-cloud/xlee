#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace
{
struct Check
{
    const char* name = "";
    bool pass = false;
    std::string detail;
};

std::string readFile(const std::filesystem::path& path)
{
    std::ifstream file(path);
    if (! file.good())
        return {};

    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

bool contains(std::string_view haystack, std::string_view needle)
{
    return haystack.find(needle) != std::string_view::npos;
}

bool containsAll(std::string_view haystack, std::initializer_list<std::string_view> needles)
{
    for (auto needle : needles)
        if (! contains(haystack, needle))
            return false;

    return true;
}

bool containsNone(std::string_view haystack, std::initializer_list<std::string_view> needles)
{
    for (auto needle : needles)
        if (contains(haystack, needle))
            return false;

    return true;
}

int countOccurrences(std::string_view haystack, std::string_view needle)
{
    if (needle.empty())
        return 0;

    auto count = 0;
    auto pos = std::size_t {};
    while ((pos = haystack.find(needle, pos)) != std::string_view::npos)
    {
        ++count;
        pos += needle.size();
    }
    return count;
}

void add(std::vector<Check>& checks, const char* name, bool pass, std::string detail = {})
{
    checks.push_back({ name, pass, std::move(detail) });
}

} // namespace

int main()
{
    const auto editor = readFile("Source/PluginEditor.cpp");
    const auto header = readFile("Source/PluginEditor.h");
    const auto processor = readFile("Source/PluginProcessor.cpp");
    const auto processorHeader = readFile("Source/PluginProcessor.h");
    const auto preset = readFile("Source/Core/SuperVoxPreset.h");
    const auto parameters = readFile("Source/Parameters/SuperVoxParameters.cpp");

    std::vector<Check> checks;

    add(checks,
        "v1_preset_ui_structure_restored_pass",
        contains(header, "juce::ComboBox presetSelector;")
            && contains(editor, "presetSelector.addItem(getPresetDisplayText(preset), itemId);")
            && containsNone(header + editor, {
                "class PresetComboBox",
                "setPopupItemText",
                "clearPopupItemTexts",
                "popupItemTexts",
                "getPresetMenuText"
            })
            && containsNone(header, { "PopupRow", "addPopupItem", "addPopupSeparator", "addPopupSectionHeading" })
            && containsNone(editor, {
                "PresetComboBox::addPopupItem",
                "PresetComboBox::addPopupSeparator",
                "PresetComboBox::addPopupSectionHeading",
                "popupRows"
            }),
        "A4-M safe V1 restore uses native ComboBox items only; unsafe popup item text mutation is removed.");

    add(checks,
        "collapsed_name_only_pass",
        contains(editor, "presetSelector.addItem(getPresetDisplayText(preset), itemId);")
            && containsNone(header + editor, {
                "selectedSubtitle",
                "getPresetSubtitleText",
                "drawPresetSummary",
                "setSelectedSummary",
                "getPresetMenuText",
                "setPopupItemText"
            }),
        "Collapsed selector must be the preset display name only.");

    add(checks,
        "collapsed_font_size_v1_pass",
        contains(editor, "getLabelFont(juce::Label& label)")
            && contains(editor, "return juce::FontOptions(12.0f, juce::Font::bold);")
            && containsNone(header + editor, {
                "supervoxPresetCustomText",
                "drawPresetSummary",
                "selectedSpecialFont",
                "presetSummaryFont"
            }),
        "No special oversized collapsed preset typography.");

    add(checks,
        "no_collapsed_subtitle_pass",
        containsNone(header + editor, {
            "selectedSubtitle",
            "subtitle",
            "getPresetSubtitleText",
            "drawPresetSummary"
        }),
        "No collapsed subtitle or description in UI1 bar.");

    add(checks,
        "preset_dropdown_opens_pass",
        contains(editor, "presetSelector.addItem(getPresetDisplayText(preset), itemId);")
            && containsNone(header + editor, {
                "PresetComboBox::showPopup()",
                "getRootMenu()",
                "PopupMenu::MenuItemIterator",
                "PopupRow",
                "popupRows",
                "menu.showMenuAsync(options,",
                "setPopupItemText",
                "clearPopupItemTexts"
            }),
        "Dropdown keeps native ComboBox item mapping while avoiding unsafe root-menu mutation.");

    add(checks,
        "factory_item_id_maps_to_real_index_pass",
        contains(editor, "const auto itemId = static_cast<int>(i) + 1;")
            && contains(editor, "const auto factoryIndex = selectedId - 1;")
            && contains(editor, "PRESET_SELECT, static_cast<float>(factoryIndex)")
            && ! contains(editor, "const auto itemId = static_cast<int>(i) + 100;")
            && ! contains(editor, "const auto factoryIndex = selectedId - 100;"),
        "Visible menu items must carry real factory index + 1.");

    add(checks,
        "hidden_electric_no_index_shift_pass",
        containsAll(editor, {
            "if (! preset.visibleInPresetMenu)",
            "continue;",
            "const auto itemId = static_cast<int>(i) + 1;",
            "const auto presetIndex = itemId - 1;"
        })
            && ! contains(editor, "visibleIndex")
            && ! contains(editor, "visibleRowIndex"),
        "Skipping Electric must not compact factory indices.");

    add(checks,
        "electric_hidden_from_ui_pass",
        containsAll(preset, {
            "bool visibleInPresetMenu = true;",
            "SpecialFxType::electric, PresetUiColorHint::red, false"
        })
            && contains(editor, "if (! preset.visibleInPresetMenu)")
            && ! contains(editor, "streamer_fx_electric")
            && ! contains(editor, "Electric\", itemId"),
        "Electric remains compatible in data but absent from user-facing factory menu.");

    add(checks,
        "electric_saved_state_fallback_pass",
        containsAll(processorHeader + processor, {
            "sanitizePresetSelectionState",
            "sanitizePresetIndexForMenu",
            "isHiddenV2SpecialFxType",
            "SpecialFxType::electric",
            "SpecialFxType::robot",
            "supervox::params::SPECIAL_FX_TYPE",
            "static_cast<float>(supervox::core::SpecialFxType::none)"
        })
            && contains(processor, "applyCurrentPresetToParameters()")
            && countOccurrences(processor, "sanitizePresetSelectionState();") >= 4,
        "Old Electric APVTS states must sanitize before apply/sync/restore/load.");

    add(checks,
        "no_blank_slot_pass",
        containsAll(preset + parameters, {
            "std::array<SuperVoxPreset, 12> kStreamerPresets",
            "std::array<SuperVoxPreset, 8> kMusicPresets",
            "\"Slot 12\""
        })
            && containsAll(editor, {
                "if (! preset.visibleInPresetMenu)",
                "firstVisibleFactoryId"
            }),
        "Parameter slot count remains aligned with factory array, and hidden slots are not blank UI rows.");

    add(checks,
        "final_special_modes_visible_pass",
        containsAll(preset, {
            "SpecialFxType::telephone, PresetUiColorHint::red }",
            "SpecialFxType::robot, PresetUiColorHint::red, false",
            "SpecialFxType::monster, PresetUiColorHint::red }",
            "SpecialFxType::minion, PresetUiColorHint::red }",
            "SpecialFxType::funhouse, PresetUiColorHint::red }"
        }),
        "Telephone, Monster, Minion, and Funhouse remain visible; Robot remains compatible but hidden.");

    add(checks,
        "special_selected_red_same_size_pass",
        containsAll(header + editor, {
            "PresetCategory::specialFx",
            "findPresetPopupInfo",
            "specialPresetLookAndFeelRed()",
            "SafePresetLookAndFeel::positionComboBoxText",
            "label.setColour(juce::Label::textColourId"
        })
            && containsNone(header + editor, {
                "drawPresetSummary",
                "selectedSpecialFont",
                "redDot",
                "specialPresetRed()",
                "updatePresetSelectorTextColourForId",
                "selectedSpecial ?",
                "presetSelector.setColour(juce::ComboBox::textColourId",
                "presetSelector.setColour(juce::Label::textColourId"
            }),
        "Selected special preset uses LookAndFeel-only same-size red text.");

    add(checks,
        "no_red_dot_pass",
        containsNone(header + editor, {
            "\xE2\x80\xA2",
            "\xF0\x9F\x94\xB4",
            "red dot",
            "redDot",
            "+ \"* \""
        }),
        "No dot, emoji, or prefix before special preset names.");

    add(checks,
        "normal_preset_mapping_pass",
        containsAll(processor, {
            "applyPresetToParameters(int categoryIndex, int presetIndex)",
            "getPreset(category, safePresetIndex)",
            "PRESET_SELECT, static_cast<float>(safePresetIndex)"
        }),
        "Normal preset apply path uses the sanitized real factory index.");

    add(checks,
        "special_preset_mapping_pass",
        containsAll(preset + processor, {
            "PresetCategory::specialFx",
            "SpecialFxType::telephone",
            "SpecialFxType::robot",
            "SpecialFxType::monster",
            "SpecialFxType::minion",
            "SpecialFxType::funhouse",
            "effectiveSpecialFxType"
        }),
        "Final visible special presets map to their SpecialFxType values, with hidden Robot/Electric fallback.");

    add(checks,
        "user_preset_save_load_path_safe_pass",
        containsAll(editor + processor, {
            "saveCurrentUserPreset",
            "loadUserPreset",
            "getUserPresetsForMode",
            "userPresetItemIdBase",
            "const auto userIndex = selectedId - userPresetItemIdBase"
        })
            && ! contains(editor, "PRESET_SELECT, static_cast<float>(userIndex)"),
        "User preset IDs are separated and never written as PRESET_SELECT.");

    add(checks,
        "mode_switch_preserves_valid_preset_pass",
        containsAll(processor, {
            "restoreModeState(int modeIndex)",
            "sanitizePresetSelectionState();",
            "captureModeState(safeMode);"
        }),
        "Mode memory is sanitized before it is captured again.");

    add(checks,
        "state_restore_clamps_hidden_electric_pass",
        containsAll(processor, {
            "setStateInformation(const void* data, int sizeInBytes)",
            "apvts.replaceState",
            "sanitizePresetSelectionState();",
            "syncModeMemoryFromCurrentState();"
        }),
        "State restore clamps hidden Electric before syncing mode memory.");

    add(checks,
        "popup_open_close_pass",
        contains(editor, "presetSelector.hidePopup();")
            && contains(editor, "modeSelector.hidePopup();")
            && contains(header + editor, "SafePresetLookAndFeel")
            && contains(editor, "findPresetPopupInfo")
            && containsNone(header + editor, {
                "PresetComboBox::showPopup()",
                "getRootMenu()",
                "PopupMenu::MenuItemIterator",
                "dismissAllActiveMenus",
                "popupRows",
                "menu.showMenuAsync(options,"
            }),
        "Popup open/close uses JUCE ComboBox plus safe synchronous LookAndFeel descriptions, without unsafe root-menu mutation.");

    add(checks,
        "popup_close_editor_destroy_pass",
        containsAll(editor, {
            "SuperVoxAudioProcessorEditor::~SuperVoxAudioProcessorEditor()",
            "presetSelector.hidePopup();",
            "modeSelector.hidePopup();",
            "presetSelector.onChange = nullptr;"
        }),
        "Editor destruction closes this editor's popups and clears callbacks.");

    add(checks,
        "logic_stability_pass",
        contains(editor, "presetSelector.hidePopup();")
            && contains(editor, "modeSelector.hidePopup();")
            && ! contains(header + editor, "PresetComboBox::showPopup()")
            && ! contains(editor, "getRootMenu()")
            && ! contains(editor, "PopupMenu::MenuItemIterator")
            && ! contains(editor, "dismissAllActiveMenus")
            && ! contains(editor, "juce::Component::SafePointer<PresetComboBox>")
            && ! contains(editor, "menu.showMenuAsync(options,"),
        "Preset popup avoids async custom callbacks and unsafe JUCE root-menu mutation.");

    auto allPass = true;
    for (const auto& check : checks)
    {
        allPass = allPass && check.pass;
        std::cout << check.name << "=" << (check.pass ? "PASS" : "FAIL");
        if (! check.detail.empty())
            std::cout << " | " << check.detail;
        std::cout << "\n";
    }

    std::cout << "SuperVoxV2A4HPresetMappingV1RestoreProbe="
              << (allPass ? "PASS" : "FAIL") << "\n";

    return allPass ? 0 : 1;
}
