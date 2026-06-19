#include "PluginProcessor.h"
#include "Core/SuperVoxPreset.h"
#include "Parameters/SuperVoxParameters.h"

#include <cmath>
#include <iostream>

namespace
{
void setParameter(juce::AudioProcessorValueTreeState& apvts, const char* id, float value)
{
    if (auto* parameter = apvts.getParameter(id))
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

float getParameter(juce::AudioProcessorValueTreeState& apvts, const char* id)
{
    if (auto* value = apvts.getRawParameterValue(id))
        return value->load(std::memory_order_relaxed);

    return 0.0f;
}

bool close(float a, float b, float tolerance = 0.003f)
{
    return std::abs(a - b) <= tolerance;
}
} // namespace

int main()
{
    SuperVoxAudioProcessor processor;
    const auto root = processor.getUserPresetRootDirectory();
    const auto streamerDir = root.getChildFile("Streamer");
    const auto musicDir = root.getChildFile("Music");
    streamerDir.deleteRecursively();
    musicDir.deleteRecursively();

    setParameter(processor.getApvts(), supervox::params::MODE_SELECT, 0.0f);
    setParameter(processor.getApvts(), supervox::params::GO_AMOUNT, 0.314f);
    setParameter(processor.getApvts(), supervox::params::SPACE_AMOUNT, 0.271f);
    setParameter(processor.getApvts(), supervox::params::INPUT_GAIN_DB, 4.0f);
    setParameter(processor.getApvts(), supervox::params::OUTPUT_GAIN_DB, -3.0f);

    juce::String savedName;
    juce::String error;
    const auto streamerFolderCreated = processor.ensureUserPresetFolderForMode(0, error);
    const auto musicFolderCreated = processor.ensureUserPresetFolderForMode(1, error);
    const auto saveOk = processor.saveCurrentUserPreset("Codex Probe", 0, savedName, error);
    const auto firstSavedName = savedName;
    const auto duplicateDefaultRejected = ! processor.saveCurrentUserPreset("Codex Probe", 0, savedName, error);
    const auto duplicateError = error;

    setParameter(processor.getApvts(), supervox::params::GO_AMOUNT, 0.777f);
    const auto replaceOk = processor.saveCurrentUserPreset("Codex Probe", 0, savedName, error, true);
    const auto replaceSavedSameName = savedName == "Codex Probe";

    setParameter(processor.getApvts(), supervox::params::MODE_SELECT, 1.0f);
    setParameter(processor.getApvts(), supervox::params::GO_AMOUNT, 0.618f);
    juce::String musicSavedName;
    const auto sameNameAcrossModesOk = processor.saveCurrentUserPreset("Codex Probe", 1, musicSavedName, error);

    SuperVoxAudioProcessor secondInstance;
    const auto streamerPresets = secondInstance.getUserPresetsForMode(0);
    const auto musicPresets = secondInstance.getUserPresetsForMode(1);

    int loadIndex = -1;
    auto hasDuplicate = false;
    for (int i = 0; i < streamerPresets.size(); ++i)
    {
        if (streamerPresets.getReference(i).name == "Codex Probe")
            loadIndex = i;
        if (streamerPresets.getReference(i).name == "Codex Probe 2")
            hasDuplicate = true;
    }

    auto leakedToMusic = false;
    auto musicSameNameFound = false;
    for (const auto& preset : musicPresets)
    {
        if (preset.name == "Codex Probe")
            musicSameNameFound = true;
        else if (preset.name.startsWith("Codex Probe"))
            leakedToMusic = true;
    }

    setParameter(secondInstance.getApvts(), supervox::params::GO_AMOUNT, 0.9f);
    setParameter(secondInstance.getApvts(), supervox::params::SPACE_AMOUNT, 0.9f);
    setParameter(secondInstance.getApvts(), supervox::params::INPUT_GAIN_DB, -7.0f);
    setParameter(secondInstance.getApvts(), supervox::params::OUTPUT_GAIN_DB, 2.5f);

    const auto loadOk = loadIndex >= 0 && secondInstance.loadUserPreset(streamerPresets.getReference(loadIndex), error);
    const auto goAfterLoad = getParameter(secondInstance.getApvts(), supervox::params::GO_AMOUNT);
    const auto spaceAfterLoad = getParameter(secondInstance.getApvts(), supervox::params::SPACE_AMOUNT);
    const auto inGainAfterLoad = getParameter(secondInstance.getApvts(), supervox::params::INPUT_GAIN_DB);
    const auto outGainAfterLoad = getParameter(secondInstance.getApvts(), supervox::params::OUTPUT_GAIN_DB);

    const auto restored = std::abs(goAfterLoad - 0.777f) < 0.002f
        && std::abs(spaceAfterLoad - 0.271f) < 0.002f;
    const auto userPresetKeptInOut = close(inGainAfterLoad, -7.0f)
        && close(outGainAfterLoad, 2.5f);

    auto metadataOk = true;
    for (const auto& folder : supervox::core::kPresetFolders)
    {
        for (std::size_t i = 0; i < folder.presetCount; ++i)
        {
            const auto& preset = folder.presets[i];
            metadataOk = metadataOk
                && juce::String(juce::CharPointer_UTF8(preset.displayNameCn)).isNotEmpty()
                && juce::String(preset.displayNameEn).isNotEmpty()
                && juce::String(juce::CharPointer_UTF8(preset.descriptionCn)).isNotEmpty()
                && juce::String(preset.descriptionEn).isNotEmpty()
                && juce::String(juce::CharPointer_UTF8(preset.suitabilityCn)).isNotEmpty()
                && juce::String(preset.suitabilityEn).isNotEmpty()
                && preset.category == folder.category;
        }
    }

    auto matchesFactoryNameRejected = true;
    for (const auto& folder : supervox::core::kPresetFolders)
    {
        const auto factoryName = juce::String(folder.presets[0].displayNameEn);
        juce::String factorySavedName;
        juce::String factoryError;
        matchesFactoryNameRejected = matchesFactoryNameRejected
            && ! processor.saveCurrentUserPreset(factoryName,
                                                 supervox::core::indexFromCategory(folder.category),
                                                 factorySavedName,
                                                 factoryError,
                                                 true);
    }

    const auto streamerFile = streamerDir.getChildFile("Codex Probe.supervox-preset");
    const auto streamerDuplicateFile = streamerDir.getChildFile("Codex Probe 2.supervox-preset");
    const auto musicFile = musicDir.getChildFile("Codex Probe.supervox-preset");

    std::cout << "streamer_folder_created=" << streamerFolderCreated << "\n";
    std::cout << "music_folder_created=" << musicFolderCreated << "\n";
    std::cout << "save_ok=" << saveOk << "\n";
    std::cout << "first_saved_name=" << firstSavedName << "\n";
    std::cout << "duplicate_default_rejected=" << duplicateDefaultRejected << "\n";
    std::cout << "duplicate_error=" << duplicateError << "\n";
    std::cout << "replace_ok=" << replaceOk << "\n";
    std::cout << "replace_saved_same_name=" << replaceSavedSameName << "\n";
    std::cout << "same_name_across_modes_ok=" << sameNameAcrossModesOk << "\n";
    std::cout << "music_same_name_found=" << musicSameNameFound << "\n";
    std::cout << "streamer_file_exists=" << streamerFile.existsAsFile() << "\n";
    std::cout << "streamer_duplicate_file_exists=" << streamerDuplicateFile.existsAsFile() << "\n";
    std::cout << "music_file_exists=" << musicFile.existsAsFile() << "\n";
    std::cout << "duplicate_name_found=" << hasDuplicate << "\n";
    std::cout << "streamer_preset_found=" << (loadIndex >= 0) << "\n";
    std::cout << "leaked_to_music=" << leakedToMusic << "\n";
    std::cout << "load_ok=" << loadOk << "\n";
    std::cout << "go_after_load=" << goAfterLoad << "\n";
    std::cout << "space_after_load=" << spaceAfterLoad << "\n";
    std::cout << "in_gain_after_load=" << inGainAfterLoad << "\n";
    std::cout << "out_gain_after_load=" << outGainAfterLoad << "\n";
    std::cout << "restored=" << restored << "\n";
    std::cout << "user_preset_kept_inout=" << userPresetKeptInOut << "\n";
    std::cout << "factory_metadata_ok=" << metadataOk << "\n";
    std::cout << "factory_name_rejected=" << matchesFactoryNameRejected << "\n";
    std::cout << "streamer_factory_count=" << supervox::core::kStreamerPresets.size() << "\n";
    std::cout << "music_factory_count=" << supervox::core::kMusicPresets.size() << "\n";

    const auto streamerFileExists = streamerFile.existsAsFile();
    const auto streamerDuplicateFileExists = streamerDuplicateFile.existsAsFile();
    const auto musicFileExists = musicFile.existsAsFile();

    const auto pass = streamerFolderCreated
        && musicFolderCreated
        && saveOk
        && firstSavedName == "Codex Probe"
        && duplicateDefaultRejected
        && duplicateError.containsIgnoreCase("already exists")
        && replaceOk
        && replaceSavedSameName
        && sameNameAcrossModesOk
        && musicSameNameFound
        && streamerFileExists
        && ! streamerDuplicateFileExists
        && musicFileExists
        && ! hasDuplicate
        && loadIndex >= 0
        && ! leakedToMusic
        && loadOk
        && restored
        && userPresetKeptInOut
        && metadataOk
        && matchesFactoryNameRejected;

    streamerFile.deleteFile();
    streamerDuplicateFile.deleteFile();
    musicFile.deleteFile();

    std::cout << "user_preset_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
