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
} // namespace

int main()
{
    constexpr auto zeroLagIndex = 5;
    const auto& zeroLag = supervox::core::kStreamerPresets[zeroLagIndex];
    const auto zeroLagSnapshotOk = juce::String(zeroLag.id) == "streamer_zero_lag_game"
        && zeroLag.parameters.beastMode
        && zeroLag.parameters.smartMicLevelProfile == 1
        && zeroLag.parameters.spaceAmount <= 0.061f
        && zeroLag.parameters.delayMix <= 0.041f
        && zeroLag.parameters.reverbLengthSec <= 0.851f;

    auto otherStreamerBeast = false;
    for (std::size_t i = 0; i < supervox::core::kStreamerPresets.size(); ++i)
    {
        if (static_cast<int>(i) == zeroLagIndex)
            continue;

        otherStreamerBeast = otherStreamerBeast || supervox::core::kStreamerPresets[i].parameters.beastMode;
    }

    auto musicBeast = false;
    for (const auto& preset : supervox::core::kMusicPresets)
        musicBeast = musicBeast || preset.parameters.beastMode;

    SuperVoxAudioProcessor processor;
    auto& apvts = processor.getApvts();

    setParameter(apvts, supervox::params::MODE_SELECT, 0.0f);
    setParameter(apvts, supervox::params::PRESET_SELECT, static_cast<float>(zeroLagIndex));
    processor.applyCurrentPresetToParameters();

    const auto zeroLagBeastValue = getParameter(apvts, supervox::params::BEAST_MODE);
    const auto zeroLagSpaceValue = getParameter(apvts, supervox::params::SPACE_AMOUNT);
    const auto zeroLagDelayValue = getParameter(apvts, supervox::params::DELAY_AMOUNT);
    const auto zeroLagReverbLength = getParameter(apvts, supervox::params::REVERB_LENGTH);
    const auto zeroLagSmartMicProfile = getParameter(apvts, supervox::params::SMART_MIC_LEVEL_PROFILE);
    const auto zeroLagApplied = zeroLagBeastValue >= 0.5f
        && std::abs(zeroLagSmartMicProfile - 1.0f) < 0.1f
        && std::abs(zeroLagSpaceValue - zeroLag.parameters.spaceAmount) < 0.002f
        && std::abs(zeroLagDelayValue - zeroLag.parameters.delayMix) < 0.002f;

    setParameter(apvts, supervox::params::PRESET_SELECT, 0.0f);
    processor.applyCurrentPresetToParameters();
    const auto liveReadyBeastOff = getParameter(apvts, supervox::params::BEAST_MODE) < 0.5f;
    const auto liveReadySmartMicModerate = std::abs(getParameter(apvts, supervox::params::SMART_MIC_LEVEL_PROFILE) - 2.0f) < 0.1f;

    setParameter(apvts, supervox::params::PRESET_SELECT, 4.0f);
    processor.applyCurrentPresetToParameters();
    const auto noiseSafeSmartMicConservative = std::abs(getParameter(apvts, supervox::params::SMART_MIC_LEVEL_PROFILE) - 3.0f) < 0.1f;

    setParameter(apvts, supervox::params::MODE_SELECT, 1.0f);
    setParameter(apvts, supervox::params::PRESET_SELECT, 0.0f);
    processor.applyCurrentPresetToParameters();
    const auto musicBeastOff = getParameter(apvts, supervox::params::BEAST_MODE) < 0.5f;
    const auto musicSmartMicOff = getParameter(apvts, supervox::params::SMART_MIC_LEVEL_PROFILE) < 0.1f;

    std::cout << "zero_lag_id=" << zeroLag.id << "\n";
    std::cout << "zero_lag_snapshot_beast=" << zeroLag.parameters.beastMode << "\n";
    std::cout << "zero_lag_snapshot_space=" << zeroLag.parameters.spaceAmount << "\n";
    std::cout << "zero_lag_snapshot_delay=" << zeroLag.parameters.delayMix << "\n";
    std::cout << "zero_lag_snapshot_reverb_length=" << zeroLag.parameters.reverbLengthSec << "\n";
    std::cout << "zero_lag_applied_beast_value=" << zeroLagBeastValue << "\n";
    std::cout << "zero_lag_applied_space=" << zeroLagSpaceValue << "\n";
    std::cout << "zero_lag_applied_delay=" << zeroLagDelayValue << "\n";
    std::cout << "zero_lag_applied_reverb_length=" << zeroLagReverbLength << "\n";
    std::cout << "zero_lag_smart_mic_profile=" << zeroLagSmartMicProfile << "\n";
    std::cout << "other_streamer_beast=" << otherStreamerBeast << "\n";
    std::cout << "music_beast=" << musicBeast << "\n";
    std::cout << "live_ready_beast_off_after_apply=" << liveReadyBeastOff << "\n";
    std::cout << "live_ready_smart_mic_moderate=" << liveReadySmartMicModerate << "\n";
    std::cout << "noise_safe_smart_mic_conservative=" << noiseSafeSmartMicConservative << "\n";
    std::cout << "music_beast_off_after_apply=" << musicBeastOff << "\n";
    std::cout << "music_smart_mic_off=" << musicSmartMicOff << "\n";

    const auto pass = zeroLagSnapshotOk
        && zeroLagApplied
        && ! otherStreamerBeast
        && ! musicBeast
        && liveReadyBeastOff
        && liveReadySmartMicModerate
        && noiseSafeSmartMicConservative
        && musicBeastOff
        && musicSmartMicOff;

    std::cout << "zero_lag_preset_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
