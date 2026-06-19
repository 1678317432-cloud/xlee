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
    auto& apvts = processor.getApvts();

    const auto freshStreamer = close(getParameter(apvts, supervox::params::MODE_SELECT), 0.0f)
        && close(getParameter(apvts, supervox::params::PRESET_SELECT), 0.0f)
        && close(getParameter(apvts, supervox::params::LANGUAGE_CN), 1.0f)
        && close(getParameter(apvts, supervox::params::GO_AMOUNT), supervox::core::kStreamerPresets[0].parameters.goAmount)
        && close(getParameter(apvts, supervox::params::SPACE_AMOUNT), 0.0f);

    setParameter(apvts, supervox::params::GO_AMOUNT, 0.314f);
    setParameter(apvts, supervox::params::SPACE_AMOUNT, 0.027f);
    setParameter(apvts, supervox::params::INPUT_GAIN_DB, 3.0f);
    setParameter(apvts, supervox::params::OUTPUT_GAIN_DB, -2.0f);
    processor.switchToMode(1);

    const auto firstMusicHitVocal = close(getParameter(apvts, supervox::params::MODE_SELECT), 1.0f)
        && close(getParameter(apvts, supervox::params::PRESET_SELECT), 0.0f)
        && close(getParameter(apvts, supervox::params::GO_AMOUNT), supervox::core::kMusicPresets[0].parameters.goAmount)
        && close(getParameter(apvts, supervox::params::SPACE_AMOUNT), supervox::core::kMusicPresets[0].parameters.spaceAmount)
        && close(getParameter(apvts, supervox::params::INPUT_GAIN_DB), 3.0f)
        && close(getParameter(apvts, supervox::params::OUTPUT_GAIN_DB), -2.0f);

    setParameter(apvts, supervox::params::INPUT_GAIN_DB, 6.0f);
    setParameter(apvts, supervox::params::OUTPUT_GAIN_DB, -3.0f);
    setParameter(apvts, supervox::params::PRESET_SELECT, 2.0f);
    processor.applyCurrentPresetToParameters();
    const auto factoryPresetKeptInOut = close(getParameter(apvts, supervox::params::INPUT_GAIN_DB), 6.0f)
        && close(getParameter(apvts, supervox::params::OUTPUT_GAIN_DB), -3.0f);

    setParameter(apvts, supervox::params::GO_AMOUNT, 0.777f);
    setParameter(apvts, supervox::params::SPACE_AMOUNT, 0.123f);
    setParameter(apvts, supervox::params::INPUT_GAIN_DB, 4.5f);
    setParameter(apvts, supervox::params::OUTPUT_GAIN_DB, -4.5f);
    processor.switchToMode(0);
    const auto streamerRestored = close(getParameter(apvts, supervox::params::MODE_SELECT), 0.0f)
        && close(getParameter(apvts, supervox::params::GO_AMOUNT), 0.314f)
        && close(getParameter(apvts, supervox::params::SPACE_AMOUNT), 0.027f)
        && close(getParameter(apvts, supervox::params::INPUT_GAIN_DB), 4.5f)
        && close(getParameter(apvts, supervox::params::OUTPUT_GAIN_DB), -4.5f);

    processor.switchToMode(1);
    const auto musicRestored = close(getParameter(apvts, supervox::params::MODE_SELECT), 1.0f)
        && close(getParameter(apvts, supervox::params::GO_AMOUNT), 0.777f)
        && close(getParameter(apvts, supervox::params::SPACE_AMOUNT), 0.123f)
        && close(getParameter(apvts, supervox::params::INPUT_GAIN_DB), 4.5f)
        && close(getParameter(apvts, supervox::params::OUTPUT_GAIN_DB), -4.5f);

    SuperVoxAudioProcessor restored;
    auto& restoredApvts = restored.getApvts();
    setParameter(restoredApvts, supervox::params::MODE_SELECT, 1.0f);
    setParameter(restoredApvts, supervox::params::PRESET_SELECT, 3.0f);
    setParameter(restoredApvts, supervox::params::LANGUAGE_CN, 0.0f);
    setParameter(restoredApvts, supervox::params::GO_AMOUNT, 0.456f);
    setParameter(restoredApvts, supervox::params::SPACE_AMOUNT, 0.234f);
    setParameter(restoredApvts, supervox::params::INPUT_GAIN_DB, 5.0f);
    setParameter(restoredApvts, supervox::params::OUTPUT_GAIN_DB, -6.0f);
    juce::MemoryBlock state;
    restored.getStateInformation(state);

    SuperVoxAudioProcessor hostLoaded;
    hostLoaded.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    auto& hostApvts = hostLoaded.getApvts();
    const auto hostRestoreRespected = close(getParameter(hostApvts, supervox::params::MODE_SELECT), 1.0f)
        && close(getParameter(hostApvts, supervox::params::PRESET_SELECT), 3.0f)
        && close(getParameter(hostApvts, supervox::params::LANGUAGE_CN), 0.0f)
        && close(getParameter(hostApvts, supervox::params::GO_AMOUNT), 0.456f)
        && close(getParameter(hostApvts, supervox::params::SPACE_AMOUNT), 0.234f)
        && close(getParameter(hostApvts, supervox::params::INPUT_GAIN_DB), 5.0f)
        && close(getParameter(hostApvts, supervox::params::OUTPUT_GAIN_DB), -6.0f);

    std::cout << "fresh_streamer_live_ready=" << freshStreamer << "\n";
    std::cout << "first_music_hit_vocal=" << firstMusicHitVocal << "\n";
    std::cout << "factory_preset_kept_inout=" << factoryPresetKeptInOut << "\n";
    std::cout << "streamer_state_restored=" << streamerRestored << "\n";
    std::cout << "music_state_restored=" << musicRestored << "\n";
    std::cout << "host_restore_respected=" << hostRestoreRespected << "\n";

    const auto pass = freshStreamer && firstMusicHitVocal && factoryPresetKeptInOut && streamerRestored && musicRestored && hostRestoreRespected;
    std::cout << "mode_state_memory_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
