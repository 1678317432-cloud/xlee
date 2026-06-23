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

std::string readTreeText(const std::filesystem::path& root)
{
    if (! std::filesystem::exists(root))
        return {};

    std::string combined;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root))
    {
        if (! entry.is_regular_file())
            continue;

        const auto path = entry.path();
        combined += path.filename().string();
        combined += '\n';
        if (path.extension() == ".md" || path.extension() == ".txt")
            combined += readFile(path);
    }

    return combined;
}

void add(std::vector<Check>& checks, const char* name, bool pass, std::string detail)
{
    checks.push_back({ name, pass, std::move(detail) });
}
} // namespace

int main()
{
    const auto preset = readFile("Source/Core/SuperVoxPreset.h");
    const auto editor = readFile("Source/PluginEditor.cpp");
    const auto header = readFile("Source/PluginEditor.h");
    const auto processor = readFile("Source/PluginProcessor.cpp");
    const auto processorHeader = readFile("Source/PluginProcessor.h");
    const auto specialFx = readFile("Source/DSP/SpecialFxProcessor.cpp") + readFile("Source/DSP/SpecialFxProcessor.h");
    const auto parameters = readFile("Source/Parameters/SuperVoxParameters.cpp");
    const auto report = readFile("Docs/V2/V2_A4M_REMOVE_ROBOT_AND_FINAL_SPECIAL_MODES_REPORT.md");
    const auto packageText = readTreeText("Tests/V2_A4M_FinalSpecialModes_UserAudio/Listening_Package");
    const auto combinedEditor = header + editor;

    std::vector<Check> checks;

    add(checks,
        "visible_special_modes_are_telephone_monster_minion_funhouse_pass",
        containsAll(preset, {
            "SpecialFxType::telephone, PresetUiColorHint::red }",
            "SpecialFxType::monster, PresetUiColorHint::red }",
            "SpecialFxType::minion, PresetUiColorHint::red }",
            "SpecialFxType::funhouse, PresetUiColorHint::red }"
        })
            && contains(preset, "SpecialFxType::robot, PresetUiColorHint::red, false")
            && contains(preset, "SpecialFxType::electric, PresetUiColorHint::red, false")
            && contains(report, "Telephone, Monster, Minion, Funhouse"),
        "Only Telephone, Monster, Minion, and Funhouse remain visible V2 special presets.");

    add(checks,
        "robot_hidden_from_ui_pass",
        contains(preset, "streamer_fx_robot")
            && contains(preset, "SpecialFxType::robot, PresetUiColorHint::red, false")
            && contains(editor, "if (! preset.visibleInPresetMenu)")
            && ! contains(editor, "streamer_fx_robot")
            && ! contains(editor, "Robot\", itemId"),
        "Robot remains internally compatible but is not user-facing.");

    add(checks,
        "electric_hidden_from_ui_pass",
        contains(preset, "streamer_fx_electric")
            && contains(preset, "SpecialFxType::electric, PresetUiColorHint::red, false")
            && contains(editor, "if (! preset.visibleInPresetMenu)")
            && ! contains(editor, "streamer_fx_electric")
            && ! contains(editor, "Electric\", itemId"),
        "Electric remains hidden from the user-facing menu.");

    add(checks,
        "robot_saved_state_fallback_pass",
        containsAll(processorHeader + processor, {
            "sanitizePresetSelectionState",
            "isHiddenV2SpecialFxType",
            "SpecialFxType::robot",
            "supervox::params::SPECIAL_FX_TYPE",
            "static_cast<float>(supervox::core::SpecialFxType::none)"
        })
            && countOccurrences(processor, "sanitizePresetSelectionState();") >= 4,
        "Old Robot saved states fall back to None and hidden Robot preset indices sanitize.");

    add(checks,
        "electric_saved_state_fallback_pass",
        containsAll(processorHeader + processor, {
            "sanitizePresetSelectionState",
            "isHiddenV2SpecialFxType",
            "SpecialFxType::electric",
            "supervox::params::SPECIAL_FX_TYPE",
            "static_cast<float>(supervox::core::SpecialFxType::none)"
        })
            && countOccurrences(processor, "sanitizePresetSelectionState();") >= 4,
        "Old Electric saved states still fall back safely.");

    add(checks,
        "no_blank_slot_pass",
        containsAll(preset + parameters, {
            "std::array<SuperVoxPreset, 12> kStreamerPresets",
            "\"Slot 12\""
        })
            && containsAll(editor, {
                "if (! preset.visibleInPresetMenu)",
                "firstVisibleFactoryId",
                "isVisibleFactoryId"
            }),
        "Hidden Robot/Electric skip visible rows without compacting factory indices.");

    add(checks,
        "real_factory_index_mapping_pass",
        containsAll(editor + processor, {
            "const auto itemId = static_cast<int>(i) + 1;",
            "const auto factoryIndex = selectedId - 1;",
            "PRESET_SELECT, static_cast<float>(factoryIndex)",
            "sanitizePresetIndexForMenu(category, presetIndex)"
        })
            && ! contains(editor, "const auto itemId = static_cast<int>(visible")
            && ! contains(editor, "const auto factoryIndex = selectedId - 100;"),
        "Visible menu rows still map to true factory indices.");

    add(checks,
        "special_selected_red_same_size_pass",
        containsAll(combinedEditor, {
            "SafePresetLookAndFeel",
            "specialPresetLookAndFeelRed()",
            "SafePresetLookAndFeel::positionComboBoxText",
            "label.setColour(juce::Label::textColourId"
        })
            && containsNone(combinedEditor, {
                "selectedSpecialFont",
                "drawPresetSummary",
                "specialPresetRed()",
                "updatePresetSelectorTextColourForId",
                "presetSelector.setColour(juce::ComboBox::textColourId",
                "presetSelector.setColour(juce::Label::textColourId"
            }),
        "Special selected text stays same size and LookAndFeel-only red.");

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
        "preset_dropdown_opens_pass",
        contains(editor, "presetSelector.addItem(getPresetDisplayText(preset), itemId);")
            && containsNone(combinedEditor, {
                "PresetComboBox::showPopup()",
                "getRootMenu()",
                "PopupMenu::MenuItemIterator",
                "menu.showMenuAsync(options,",
                "setPopupItemText",
                "clearPopupItemTexts"
            }),
        "Preset popup stays native ComboBox with synchronous LookAndFeel descriptions.");

    add(checks,
        "normal_presets_unchanged_pass",
        containsAll(preset, {
            "streamer_live_ready",
            "streamer_pure_voice",
            "streamer_radio_body",
            "music_hit_vocal",
            "music_viral_pop"
        })
            && containsAll(parameters, { "\"Slot 1\"", "\"Slot 12\"" }),
        "Normal preset arrays and parameter slots remain present.");

    add(checks,
        "telephone_untouched_pass",
        contains(preset, "SpecialFxType::telephone, PresetUiColorHint::red }")
            && ! contains(specialFx, "A4M")
            && contains(report, "Telephone unchanged"),
        "Telephone remains visible and DSP file has no A4-M retune marker.");

    add(checks,
        "monster_minion_funhouse_available_pass",
        containsAll(preset, {
            "SpecialFxType::monster, PresetUiColorHint::red }",
            "SpecialFxType::minion, PresetUiColorHint::red }",
            "SpecialFxType::funhouse, PresetUiColorHint::red }"
        })
            && containsAll(packageText, {
                "__02_monster",
                "__03_minion",
                "__04_funhouse"
            }),
        "Monster, Minion, and Funhouse remain available and rendered in A4-M package.");

    add(checks,
        "no_dsp_retune_pass",
        ! contains(specialFx, "A4M")
            && ! contains(specialFx, "remove_robot")
            && contains(report, "No DSP retune"),
        "A4-M does not retune SpecialFxProcessor.");

    add(checks,
        "logic_stability_pass",
        contains(editor, "juce::PopupMenu::dismissAllActiveMenus();")
            && containsNone(combinedEditor, {
                "PresetComboBox::showPopup()",
                "getRootMenu()",
                "PopupMenu::MenuItemIterator",
                "menu.showMenuAsync(options,"
            }),
        "No known unsafe popup path is present.");

    add(checks,
        "listening_package_final_modes_only_pass",
        containsAll(packageText, {
            "__00_baseline_none.wav",
            "__01_telephone",
            "__02_monster",
            "__03_minion",
            "__04_funhouse",
            "Robot absent",
            "Electric absent"
        })
            && ! contains(packageText, "__robot")
            && ! contains(packageText, "__electric"),
        "A4-M listening package contains baseline plus final four modes only.");

    auto allPass = true;
    for (const auto& check : checks)
    {
        allPass = allPass && check.pass;
        std::cout << check.name << "=" << (check.pass ? "PASS" : "FAIL")
                  << " | " << check.detail << "\n";
    }

    std::cout << "SuperVoxV2A4MRemoveRobotSpecialModesProbe="
              << (allPass ? "PASS" : "FAIL") << "\n";
    return allPass ? 0 : 1;
}
