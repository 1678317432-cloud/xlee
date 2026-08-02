#include "PluginProcessor.h"
#include "Parameters/SuperVoxParameters.h"

#include <cmath>
#include <iostream>
#include <memory>
#include <vector>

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

bool dry(const juce::AudioProcessorValueTreeState& apvts)
{
    auto& mutableApvts = const_cast<juce::AudioProcessorValueTreeState&>(apvts);
    return getParameter(mutableApvts, supervox::params::SPACE_AMOUNT) <= 0.001f
        && getParameter(mutableApvts, supervox::params::REVERB_MIX) >= 0.999f
        && getParameter(mutableApvts, supervox::params::DELAY_AMOUNT) <= 0.001f
        && getParameter(mutableApvts, supervox::params::DELAY_FEEDBACK) <= 0.001f;
}

float tailRmsDb(SuperVoxAudioProcessor& processor,
                std::vector<float>* capturedTail = nullptr)
{
    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 512;
    constexpr double pi = 3.1415926535897932384626433832795;

    processor.prepareToPlay(sampleRate, blockSize);
    juce::AudioBuffer<float> buffer(2, blockSize);
    juce::MidiBuffer midi;
    double tailSum = 0.0;
    int tailCount = 0;
    if (capturedTail != nullptr)
        capturedTail->clear();

    for (int block = 0; block < 220; ++block)
    {
        buffer.clear();
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto globalSample = block * blockSize + sample;
            const auto t = static_cast<double>(globalSample) / sampleRate;
            const auto active = t > 0.05 && t < 0.45;
            const auto x = active ? 0.08f * static_cast<float>(std::sin(2.0 * pi * 180.0 * t)) : 0.0f;
            buffer.setSample(0, sample, x);
            buffer.setSample(1, sample, x);
        }

        processor.processBlock(buffer, midi);
        const auto blockStart = static_cast<double>(block * blockSize) / sampleRate;
        if (blockStart > 0.90)
        {
            for (int channel = 0; channel < 2; ++channel)
            {
                const auto* data = buffer.getReadPointer(channel);
                for (int sample = 0; sample < blockSize; ++sample)
                {
                    tailSum += static_cast<double>(data[sample]) * data[sample];
                    ++tailCount;
                    if (capturedTail != nullptr)
                        capturedTail->push_back(data[sample]);
                }
            }
        }
    }

    const auto rms = std::sqrt(tailSum / static_cast<double>(std::max(1, tailCount)));
    return rms > 1.0e-12 ? static_cast<float>(20.0 * std::log10(rms)) : -240.0f;
}

float differenceRmsDb(const std::vector<float>& first,
                      const std::vector<float>& second)
{
    if (first.size() != second.size() || first.empty())
        return 0.0f;
    double sum = 0.0;
    for (std::size_t index = 0; index < first.size(); ++index)
    {
        const auto difference = static_cast<double>(first[index]) - second[index];
        sum += difference * difference;
    }
    const auto rms = std::sqrt(sum / static_cast<double>(first.size()));
    return rms > 1.0e-12 ? static_cast<float>(20.0 * std::log10(rms)) : -240.0f;
}
} // namespace

int main()
{
    SuperVoxAudioProcessor processor;
    auto& apvts = processor.getApvts();

    const auto freshDryParams = dry(apvts);
    std::vector<float> freshTail;
    const auto freshTailDb = tailRmsDb(processor, &freshTail);

    SuperVoxAudioProcessor legacyMixComparison;
    setParameter(legacyMixComparison.getApvts(),
                 supervox::params::REVERB_MIX, 0.0f);
    std::vector<float> legacyMixZeroTail;
    const auto legacyMixZeroTailDb = tailRmsDb(
        legacyMixComparison, &legacyMixZeroTail);
    const auto mixChangeTailDifferenceDb = differenceRmsDb(
        freshTail, legacyMixZeroTail);

    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    const auto uiOpenDryParams = dry(apvts);
    const auto uiOpenTailDb = tailRmsDb(processor);
    editor.reset();

    setParameter(apvts, supervox::params::MODE_SELECT, 0.0f);
    setParameter(apvts, supervox::params::PRESET_SELECT, 0.0f);
    processor.applyCurrentPresetToParameters();
    const auto reselectDryParams = dry(apvts);
    const auto reselectTailDb = tailRmsDb(processor);

    setParameter(apvts, supervox::params::SPACE_AMOUNT, 0.222f);
    processor.switchToMode(1);
    processor.switchToMode(0);
    const auto userChangedStreamerPreserved = getParameter(apvts, supervox::params::SPACE_AMOUNT) > 0.20f;

    std::cout << "fresh_live_ready_dry_params=" << freshDryParams << "\n";
    std::cout << "fresh_tail_rms_db=" << freshTailDb << "\n";
    std::cout << "legacy_mix_zero_tail_rms_db=" << legacyMixZeroTailDb << "\n";
    std::cout << "mix_change_tail_difference_rms_db="
              << mixChangeTailDifferenceDb << "\n";
    std::cout << "ui_open_dry_params=" << uiOpenDryParams << "\n";
    std::cout << "ui_open_tail_rms_db=" << uiOpenTailDb << "\n";
    std::cout << "reselect_live_ready_dry_params=" << reselectDryParams << "\n";
    std::cout << "reselect_tail_rms_db=" << reselectTailDb << "\n";
    std::cout << "user_changed_streamer_preserved=" << userChangedStreamerPreserved << "\n";

    const auto pass = freshDryParams
        && uiOpenDryParams
        && reselectDryParams
        && freshTailDb < -60.0f
        && uiOpenTailDb < -60.0f
        && reselectTailDb < -60.0f
        // Subtracting the deterministic Mix=0 render isolates any tail added
        // by the normalized Mix=1 preset while preserving the existing chain.
        && mixChangeTailDifferenceDb < -95.0f
        && std::abs(uiOpenTailDb - freshTailDb) < 0.1f
        && std::abs(reselectTailDb - freshTailDb) < 0.1f
        && userChangedStreamerPreserved;
    std::cout << "live_ready_dry_open_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
