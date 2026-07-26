#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>

namespace
{
std::filesystem::path sourcePath(const std::filesystem::path& relativePath)
{
    return std::filesystem::path(SUPERVOX_SOURCE_DIR) / relativePath;
}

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

} // namespace

int main()
{
    const auto types = readFile(sourcePath("Source/Core/SpecialFxTypes.h"));
    const auto presets = readFile(sourcePath("Source/Core/SuperVoxPreset.h"));
    const auto processor = readFile(sourcePath("Source/DSP/SpecialFxProcessor.cpp"))
        + readFile(sourcePath("Source/DSP/SpecialFxProcessor.h"));
    const auto parameters = readFile(sourcePath("Source/Parameters/SuperVoxParameters.cpp"));

    const auto enumStart = types.find("enum class SpecialFxType");
    const auto enumEnd = enumStart == std::string::npos ? std::string::npos : types.find("};", enumStart);
    const auto enumBlock = enumStart == std::string::npos || enumEnd == std::string::npos
        ? std::string {}
        : types.substr(enumStart, enumEnd - enumStart);
    const auto enumPass = contains(enumBlock, "none = 0")
        && contains(enumBlock, "telephone = 1")
        && ! contains(enumBlock, " = 2")
        && ! contains(enumBlock, " = 3")
        && ! contains(enumBlock, " = 4")
        && ! contains(enumBlock, " = 5")
        && ! contains(enumBlock, " = 6");
    const auto processorPass = contains(processor, "processTelephone")
        && contains(processor, "type == core::SpecialFxType::telephone")
        && contains(processor, "nextTransitionMix")
        && ! contains(processor, "processCleanPitchBlock")
        && ! contains(processor, "polySawCarrier");
    const auto specialPresetPosition = presets.find("PresetCategory::specialFx");
    const auto presetPass = contains(presets, "std::array<SuperVoxPreset, 7> kStreamerPresets")
        && contains(presets, "streamer_fx_telephone")
        && specialPresetPosition != std::string::npos
        && presets.find("PresetCategory::specialFx", specialPresetPosition + 1) == std::string::npos;
    const auto compatibilityPass = contains(parameters,
                                             "\"None\", \"Telephone\", \"Removed\", \"Removed\", \"Removed\", \"Removed\", \"Removed\"")
        && contains(types, "sanitizeReleasedV2SpecialFxType");

    std::cout << "telephone_only_enum_pass=" << enumPass << "\n";
    std::cout << "telephone_only_processor_pass=" << processorPass << "\n";
    std::cout << "telephone_only_preset_pass=" << presetPass << "\n";
    std::cout << "legacy_value_fallback_contract_pass=" << compatibilityPass << "\n";

    const auto pass = enumPass && processorPass && presetPass && compatibilityPass;
    std::cout << "v2_telephone_only_special_fx_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
