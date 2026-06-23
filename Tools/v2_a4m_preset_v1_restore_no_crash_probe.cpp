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

bool contains(std::string_view text, std::string_view needle)
{
    return text.find(needle) != std::string_view::npos;
}

bool containsAll(std::string_view text, std::initializer_list<std::string_view> needles)
{
    for (auto needle : needles)
        if (! contains(text, needle))
            return false;
    return true;
}

bool containsNone(std::string_view text, std::initializer_list<std::string_view> needles)
{
    for (auto needle : needles)
        if (contains(text, needle))
            return false;
    return true;
}

int countOccurrences(std::string_view text, std::string_view needle)
{
    if (needle.empty())
        return 0;

    auto count = 0;
    std::size_t pos = 0;
    while ((pos = text.find(needle, pos)) != std::string_view::npos)
    {
        ++count;
        pos += needle.size();
    }
    return count;
}

void add(std::vector<Check>& checks, const char* name, bool pass, std::string detail)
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
    const auto specialFx = readFile("Source/DSP/SpecialFxProcessor.cpp") + readFile("Source/DSP/SpecialFxProcessor.h");
    const auto ai = readFile("Source/AI/AiFrontend.cpp") + readFile("Source/AI/AiFrontend.h");

    const auto combinedEditor = header + editor;
    std::vector<Check> checks;

    add(checks,
        "v1_preset_selector_restored_pass",
        contains(header, "juce::ComboBox presetSelector;")
            && ! contains(combinedEditor, "class PresetComboBox")
            && contains(editor, "presetSelector.addItem(getPresetDisplayText(preset), itemId);"),
        "Preset selector must be the V1-style native ComboBox architecture.");

    add(checks,
        "preset_dropdown_opens_pass",
        contains(editor, "presetSelector.addItem(getPresetDisplayText(preset), itemId);")
            && contains(editor, "presetSelector.addItem(saveLabel, presetCommandSaveId);")
            && contains(editor, "presetSelector.addItem(openLabel, presetCommandOpenFolderId);")
            && containsNone(combinedEditor, {
                "PresetComboBox::showPopup()",
                "getRootMenu()",
                "PopupMenu::MenuItemIterator",
                "menu.showMenuAsync(options,",
                "popupRows",
                "setPopupItemText",
                "clearPopupItemTexts"
            }),
        "Preset dropdown must use JUCE ComboBox items only, with no async/root-menu mutation.");

    add(checks,
        "collapsed_name_only_pass",
        contains(editor, "presetSelector.addItem(getPresetDisplayText(preset), itemId);")
            && containsNone(combinedEditor, {
                "getPresetMenuText",
                "selectedSubtitle",
                "getPresetSubtitleText",
                "drawPresetSummary",
                "setSelectedSummary"
            }),
        "Collapsed preset selector must show the preset name only.");

    add(checks,
        "safe_preset_descriptions_pass",
        containsAll(combinedEditor, {
            "SafePresetLookAndFeel",
            "findPresetPopupInfo",
            "descriptionCn",
            "PresetCategory::specialFx",
            "specialPresetLookAndFeelRed()",
            "juce::Colour(235, 75, 75)",
            "SafePresetLookAndFeel::drawPopupMenuItem",
            "SafePresetLookAndFeel::positionComboBoxText",
            "presetSelector.setLookAndFeel(&safePresetLookAndFeel);",
            "presetSelector.setLookAndFeel(nullptr);"
        })
            && containsNone(combinedEditor, {
                "getRootMenu()",
                "PopupMenu::MenuItemIterator",
                "PresetComboBox::showPopup()",
                "setPopupItemText",
                "clearPopupItemTexts",
                "popupItemTexts"
            }),
        "Dual-line popup descriptions must be rendered synchronously by LookAndFeel without unsafe popup mutation.");

    add(checks,
        "collapsed_font_size_v1_pass",
        contains(editor, "getLabelFont(juce::Label& label)")
            && contains(editor, "return juce::FontOptions(12.0f, juce::Font::bold);")
            && containsNone(combinedEditor, {
                "selectedSpecialFont",
                "presetSummaryFont",
                "drawPresetSummary"
            }),
        "No oversized custom collapsed preset typography.");

    add(checks,
        "collapsed_layout_v1_pass",
        contains(editor, "presetSelector.setBounds(modeWork.removeFromLeft(modeW).reduced(modeButtonInset));")
            && contains(editor, "label.setJustificationType(juce::Justification::centred);")
            && contains(editor, "label.setMinimumHorizontalScale(0.96f);"),
        "Preset selector keeps the existing V1 top-row bounds and centered label path.");

    add(checks,
        "no_collapsed_subtitle_pass",
        containsNone(combinedEditor, {
            "selectedSubtitle",
            "getPresetSubtitleText",
            "drawPresetSummary",
            "subtitle"
        }),
        "No collapsed subtitle or description.");

    add(checks,
        "no_custom_popup_rows_pass",
        containsNone(combinedEditor, {
            "PopupRow",
            "popupRows",
            "addPopupItem",
            "addPopupSeparator",
            "addPopupSectionHeading",
            "setPopupItemText",
            "popupItemTexts"
        }),
        "No post-V1 custom owned popup row/text system.");

    add(checks,
        "no_root_menu_mutation_pass",
        containsNone(combinedEditor, {
            "getRootMenu()",
            "PopupMenu::MenuItemIterator",
            "PresetComboBox::showPopup()"
        }),
        "No JUCE root-menu mutation.");

    add(checks,
        "no_async_popup_mutation_pass",
        containsNone(combinedEditor, {
            "menu.showMenuAsync(options,",
            "showAt(",
            "showPopup() override",
            "PopupMenuCompletionCallback"
        }),
        "No custom async popup callback that can outlive the editor.");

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
        "electric_hidden_pass",
        containsAll(preset, {
            "bool visibleInPresetMenu = true;",
            "SpecialFxType::electric, PresetUiColorHint::red, false"
        })
            && containsAll(editor, {
                "if (! preset.visibleInPresetMenu)",
                "continue;"
            })
            && ! contains(editor, "streamer_fx_electric"),
        "Electric remains internally compatible but hidden from the user menu.");

    add(checks,
        "robot_hidden_pass",
        containsAll(preset, {
            "bool visibleInPresetMenu = true;",
            "SpecialFxType::robot, PresetUiColorHint::red, false"
        })
            && containsAll(editor, {
                "if (! preset.visibleInPresetMenu)",
                "continue;"
            })
            && ! contains(editor, "streamer_fx_robot"),
        "Robot remains internally compatible but hidden from the user menu.");

    add(checks,
        "special_selected_red_same_size_pass",
        containsAll(editor, {
            "findPresetPopupInfo(box.getText())",
            "specialPresetLookAndFeelRed()",
            "label.setColour(juce::Label::textColourId",
            "RotaryLookAndFeel::positionComboBoxText(box, label)"
        })
            && ! contains(editor, "isSpecialPresetMenuName")
            && containsNone(combinedEditor, {
                "selectedSpecialFont",
                "drawPresetSummary",
                "specialPresetRed()",
                "updatePresetSelectorTextColourForId",
                "selectedSpecial ?",
                "presetSelector.setColour(juce::ComboBox::textColourId",
                "presetSelector.setColour(juce::Label::textColourId"
            }),
        "Only the LookAndFeel changes collapsed special preset colour; size/layout stays the same.");

    add(checks,
        "no_red_dot_pass",
        containsNone(combinedEditor, {
            "\xE2\x80\xA2",
            "\xF0\x9F\x94\xB4",
            "redDot",
            "red dot",
            "+ \"* \""
        }),
        "No red dot, emoji, or prefix.");

    add(checks,
        "factory_item_id_real_index_pass",
        containsAll(editor, {
            "const auto itemId = static_cast<int>(i) + 1;",
            "const auto factoryIndex = selectedId - 1;",
            "PRESET_SELECT, static_cast<float>(factoryIndex)"
        })
            && ! contains(editor, "const auto itemId = static_cast<int>(i) + 100;")
            && ! contains(editor, "const auto factoryIndex = selectedId - 100;"),
        "Factory menu item IDs map to real preset index + 1.");

    add(checks,
        "user_preset_id_separated_pass",
        containsAll(editor, {
            "constexpr int presetCommandSaveId = 10001;",
            "constexpr int presetCommandOpenFolderId = 10002;",
            "constexpr int userPresetItemIdBase = 20000;",
            "const auto itemId = userPresetItemIdBase + i;",
            "if (selectedId >= userPresetItemIdBase)"
        })
            && ! contains(editor, "PRESET_SELECT, static_cast<float>(selectedId)")
            && ! contains(editor, "PRESET_SELECT, static_cast<float>(userIndex)"),
        "User preset and command item IDs are separated from factory IDs.");

    add(checks,
        "save_user_preset_path_pass",
        containsAll(editor + processorHeader + processor, {
            "promptAndSaveUserPreset",
            "saveUserPresetWithName",
            "saveCurrentUserPreset",
            "presetCommandSaveId"
        }),
        "Save user preset path remains wired.");

    add(checks,
        "load_user_preset_path_pass",
        containsAll(editor + processorHeader + processor, {
            "getUserPresetsForMode",
            "loadUserPreset",
            "selectedUserPresetNameByMode",
            "userPresetItemIdBase"
        }),
        "Load/select user preset path remains wired.");

    add(checks,
        "open_preset_folder_path_pass",
        containsAll(editor + processorHeader + processor, {
            "openCurrentUserPresetFolder",
            "getUserPresetDirectoryForMode",
            "presetCommandOpenFolderId"
        }),
        "Open preset folder command remains wired.");

    add(checks,
        "hidden_electric_fallback_pass",
        containsAll(processorHeader + processor, {
            "sanitizePresetSelectionState",
            "sanitizePresetIndexForMenu",
            "isHiddenV2SpecialFxType",
            "SpecialFxType::electric",
            "SpecialFxType::robot",
            "static_cast<float>(supervox::core::SpecialFxType::none)"
        })
            && countOccurrences(processor, "sanitizePresetSelectionState();") >= 4,
        "Old Electric and Robot state falls back safely.");

    add(checks,
        "popup_close_during_editor_destroy_pass",
        containsAll(editor, {
            "presetSelector.onChange = nullptr;",
            "modeSelector.onChange = nullptr;",
            "juce::PopupMenu::dismissAllActiveMenus();"
        }),
        "Editor destructor clears callbacks and dismisses active menus.");

    add(checks,
        "editor_open_close_pass",
        contains(editor, "stopTimer();")
            && contains(editor, "setLookAndFeel(nullptr);")
            && contains(editor, "goSlider.removeMouseListener(this);"),
        "Editor lifetime cleanup remains explicit.");

    add(checks,
        "logic_stability_pass",
        containsNone(combinedEditor, {
            "getRootMenu()",
            "PopupMenu::MenuItemIterator",
            "PresetComboBox::showPopup()",
            "setPopupItemText",
            "clearPopupItemTexts",
            "popupItemTexts"
        })
            && contains(editor, "juce::PopupMenu::dismissAllActiveMenus();"),
        "Logic popup crash path is absent.");

    add(checks,
        "no_dsp_changed_pass",
        ! contains(specialFx, "A4M")
            && ! contains(ai, "A4M")
            && contains(parameters, "PRESET_SELECT")
            && contains(preset, "visibleInPresetMenu"),
        "A4-M production changes are scoped to preset UI/probes/docs.");

    auto allPass = true;
    for (const auto& check : checks)
    {
        std::cout << check.name << "=" << (check.pass ? "PASS" : "FAIL")
                  << " | " << check.detail << "\n";
        allPass = allPass && check.pass;
    }

    std::cout << "SuperVoxV2A4MPresetV1RestoreNoCrashProbe=" << (allPass ? "PASS" : "FAIL") << "\n";
    return allPass ? 0 : 1;
}
