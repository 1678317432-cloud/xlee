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

    juce::MemoryBlock dualModeState;
    processor.getStateInformation(dualModeState);
    SuperVoxAudioProcessor dualModeHostLoaded;
    dualModeHostLoaded.setStateInformation(dualModeState.getData(), static_cast<int>(dualModeState.getSize()));
    auto& dualModeApvts = dualModeHostLoaded.getApvts();
    const auto activeMusicRestoredAfterReload = close(getParameter(dualModeApvts, supervox::params::MODE_SELECT), 1.0f)
        && close(getParameter(dualModeApvts, supervox::params::GO_AMOUNT), 0.777f)
        && close(getParameter(dualModeApvts, supervox::params::SPACE_AMOUNT), 0.123f);
    dualModeHostLoaded.switchToMode(0);
    const auto inactiveStreamerRestoredAfterReload = close(getParameter(dualModeApvts, supervox::params::MODE_SELECT), 0.0f)
        && close(getParameter(dualModeApvts, supervox::params::GO_AMOUNT), 0.314f)
        && close(getParameter(dualModeApvts, supervox::params::SPACE_AMOUNT), 0.027f);
    dualModeHostLoaded.switchToMode(1);
    const auto musicStillRestoredAfterModeRoundTrip = close(getParameter(dualModeApvts, supervox::params::GO_AMOUNT), 0.777f)
        && close(getParameter(dualModeApvts, supervox::params::SPACE_AMOUNT), 0.123f);

    SuperVoxAudioProcessor peakSafetyProcessor;
    auto& peakApvts = peakSafetyProcessor.getApvts();
    setParameter(peakApvts, supervox::params::INPUT_GAIN_DB, 12.0f);
    setParameter(peakApvts, supervox::params::OUTPUT_GAIN_DB, 12.0f);
    setParameter(peakApvts, supervox::params::GO_AMOUNT, 1.0f);
    peakSafetyProcessor.prepareToPlay(48000.0, 64);
    juce::AudioBuffer<float> peakBuffer(2, 64);
    juce::MidiBuffer midi;
    auto phase = 0.0;
    auto maximumOutputPeak = 0.0f;
    for (int block = 0; block < 240; ++block)
    {
        for (int sample = 0; sample < peakBuffer.getNumSamples(); ++sample)
        {
            const auto value = 0.92f * static_cast<float>(std::sin(phase));
            phase += juce::MathConstants<double>::twoPi * 997.0 / 48000.0;
            peakBuffer.setSample(0, sample, value);
            peakBuffer.setSample(1, sample, value);
        }
        peakSafetyProcessor.processBlock(peakBuffer, midi);
        maximumOutputPeak = juce::jmax(maximumOutputPeak,
                                       peakBuffer.getMagnitude(0, peakBuffer.getNumSamples()));
    }
    peakSafetyProcessor.releaseResources();
    const auto finalOutputPeakProtected = maximumOutputPeak <= 0.9995f;
    const auto& brightCut = supervox::core::kStreamerPresets[3];
    const auto& lowLatency = supervox::core::kStreamerPresets[5];
    const auto& vintageGlue = supervox::core::kMusicPresets[7];
    const auto replacementPresetMapping = close(brightCut.parameters.airMix, 0.93600005f)
        && close(brightCut.parameters.eqFrequencyHz[3], 6367.0f)
        && close(brightCut.parameters.eqGainDb[3], 3.4000003f)
        && close(brightCut.parameters.eqGainDb[4], 6.1000004f)
        && close(lowLatency.parameters.airMix, 0.57900006f)
        && close(lowLatency.parameters.compThresholdDb, -30.6000004f)
        && close(lowLatency.parameters.tubeAmount, 0.29700002f)
        && close(lowLatency.parameters.parallelCompAmount, 0.83500004f)
        && close(lowLatency.parameters.parallelCompAttackMs, 1.5f)
        && close(lowLatency.parameters.parallelCompReleaseMs, 507.0f)
        && close(lowLatency.parameters.wideAmount, 0.23200001f);
    const auto vintageGlueReplacementMapping = close(vintageGlue.parameters.goAmount, 0.822000027f)
        && vintageGlue.parameters.smartMicLevelProfile == 0
        && close(vintageGlue.parameters.eqFrequencyHz[0], 260.0f)
        && close(vintageGlue.parameters.eqFrequencyHz[3], 3503.0f)
        && close(vintageGlue.parameters.eqFrequencyHz[4], 13002.0f)
        && close(vintageGlue.parameters.eqGainDb[0], -2.0999999f)
        && close(vintageGlue.parameters.eqGainDb[3], -2.5999999f)
        && close(vintageGlue.parameters.eqGainDb[4], 9.10000038f)
        && close(vintageGlue.parameters.compThresholdDb, -19.5f)
        && close(vintageGlue.parameters.compAttackMs, 35.7000008f)
        && close(vintageGlue.parameters.compReleaseMs, 263.0f)
        && close(vintageGlue.parameters.compGainDb, 5.80000019f)
        && close(vintageGlue.parameters.airFrequencyHz, 12682.0f)
        && close(vintageGlue.parameters.airMix, 0.917000055f)
        && close(vintageGlue.parameters.smartEqMix, 0.153000012f)
        && close(vintageGlue.parameters.tapeAmount, 1.0f)
        && close(vintageGlue.parameters.tubeAmount, 0.864000022f)
        && close(vintageGlue.parameters.parallelCompAmount, 0.717000008f)
        && close(vintageGlue.parameters.parallelCompAttackMs, 3.70000005f)
        && close(vintageGlue.parameters.parallelCompReleaseMs, 64.0f)
        && close(vintageGlue.parameters.wideAmount, 0.559000015f)
        && close(vintageGlue.parameters.spaceAmount, 0.091000009f)
        && close(vintageGlue.parameters.reverbLengthSec, 1.92999995f)
        && close(vintageGlue.parameters.reverbPredelayMs, 26.8999996f)
        && close(vintageGlue.parameters.delayLeftMs, 142.0f)
        && close(vintageGlue.parameters.delayRightMs, 214.0f)
        && close(vintageGlue.parameters.delayFeedback, 0.24000001f)
        && close(vintageGlue.parameters.delayMix, 0.210000008f)
        && vintageGlue.parameters.routeOrder == std::array<int, 5> {{ 1, 0, 2, 3, 4 }}
        && vintageGlue.parameters.routingOrder == 1;

    std::cout << "fresh_streamer_live_ready=" << freshStreamer << "\n";
    std::cout << "first_music_hit_vocal=" << firstMusicHitVocal << "\n";
    std::cout << "factory_preset_kept_inout=" << factoryPresetKeptInOut << "\n";
    std::cout << "streamer_state_restored=" << streamerRestored << "\n";
    std::cout << "music_state_restored=" << musicRestored << "\n";
    std::cout << "host_restore_respected=" << hostRestoreRespected << "\n";
    std::cout << "active_music_restored_after_reload=" << activeMusicRestoredAfterReload << "\n";
    std::cout << "inactive_streamer_restored_after_reload=" << inactiveStreamerRestoredAfterReload << "\n";
    std::cout << "music_round_trip_after_reload=" << musicStillRestoredAfterModeRoundTrip << "\n";
    std::cout << "maximum_output_peak=" << maximumOutputPeak << "\n";
    std::cout << "final_output_peak_protected=" << finalOutputPeakProtected << "\n";
    std::cout << "replacement_preset_mapping=" << replacementPresetMapping << "\n";
    std::cout << "vintage_glue_replacement_mapping=" << vintageGlueReplacementMapping << "\n";

    const auto pass = freshStreamer
        && firstMusicHitVocal
        && factoryPresetKeptInOut
        && streamerRestored
        && musicRestored
        && hostRestoreRespected
        && activeMusicRestoredAfterReload
        && inactiveStreamerRestoredAfterReload
        && musicStillRestoredAfterModeRoundTrip
        && finalOutputPeakProtected
        && replacementPresetMapping
        && vintageGlueReplacementMapping;
    std::cout << "mode_state_memory_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
