#include "PluginProcessor.h"
#include "Core/SpecialFxTypes.h"
#include "Core/SuperVoxPreset.h"
#include "DSP/SpecialFxProcessor.h"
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

    return -999.0f;
}

double rms(const juce::AudioBuffer<float>& buffer)
{
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* samples = buffer.getReadPointer(channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            sum += static_cast<double>(samples[sample]) * samples[sample];
            ++count;
        }
    }

    return std::sqrt(sum / static_cast<double>(std::max(1, count)));
}

void fillSine(juce::AudioBuffer<float>& buffer, double sampleRate, double hz, float gain)
{
    constexpr double pi = 3.1415926535897932384626433832795;
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto value = gain * static_cast<float>(std::sin(2.0 * pi * hz * static_cast<double>(sample) / sampleRate));
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, value);
    }
}

juce::AudioBuffer<float> renderOneBlock(SuperVoxAudioProcessor& processor)
{
    juce::AudioBuffer<float> buffer(2, 512);
    juce::MidiBuffer midi;
    fillSine(buffer, 48000.0, 220.0, 0.12f);
    processor.processBlock(buffer, midi);
    return buffer;
}

bool close(float a, float b, float tolerance = 0.003f)
{
    return std::abs(a - b) <= tolerance;
}

bool checkSpecialPreset(const supervox::core::SuperVoxPreset& preset,
                        const char* id,
                        supervox::core::SpecialFxType type)
{
    return juce::String(preset.id) == id
        && preset.presetCategory == supervox::core::PresetCategory::specialFx
        && preset.specialFxType == type
        && preset.uiColorHint == supervox::core::PresetUiColorHint::red;
}
} // namespace

int main()
{
    const auto& streamer = supervox::core::kStreamerPresets;
    const auto& music = supervox::core::kMusicPresets;

    auto normalStreamerMetadata = streamer.size() >= 11;
    for (std::size_t i = 0; i < 6 && i < streamer.size(); ++i)
    {
        normalStreamerMetadata = normalStreamerMetadata
            && streamer[i].presetCategory == supervox::core::PresetCategory::normal
            && streamer[i].specialFxType == supervox::core::SpecialFxType::none
            && streamer[i].uiColorHint == supervox::core::PresetUiColorHint::normal;
    }

    auto normalMusicMetadata = true;
    for (const auto& preset : music)
    {
        normalMusicMetadata = normalMusicMetadata
            && preset.presetCategory == supervox::core::PresetCategory::normal
            && preset.specialFxType == supervox::core::SpecialFxType::none
            && preset.uiColorHint == supervox::core::PresetUiColorHint::normal;
    }

    const auto specialPresetMetadata = streamer.size() >= 11
        && checkSpecialPreset(streamer[6], "streamer_fx_telephone", supervox::core::SpecialFxType::telephone)
        && checkSpecialPreset(streamer[7], "streamer_fx_robot", supervox::core::SpecialFxType::robot)
        && checkSpecialPreset(streamer[8], "streamer_fx_electric", supervox::core::SpecialFxType::electric)
        && checkSpecialPreset(streamer[9], "streamer_fx_monster", supervox::core::SpecialFxType::monster)
        && checkSpecialPreset(streamer[10], "streamer_fx_minion", supervox::core::SpecialFxType::minion);

    juce::dsp::ProcessSpec spec { 48000.0, 512, 2 };
    supervox::dsp::SpecialFxProcessor fx;
    fx.prepare(spec);
    fx.reset();
    juce::AudioBuffer<float> bypassBuffer(2, 512);
    juce::AudioBuffer<float> reference(2, 512);
    fillSine(bypassBuffer, 48000.0, 440.0, 0.15f);
    reference.makeCopyOf(bypassBuffer);
    fx.process(bypassBuffer, supervox::core::SpecialFxType::none);

    auto specialFxNoneExact = true;
    for (int channel = 0; channel < bypassBuffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < bypassBuffer.getNumSamples(); ++sample)
            specialFxNoneExact = specialFxNoneExact
                && bypassBuffer.getSample(channel, sample) == reference.getSample(channel, sample);

    SuperVoxAudioProcessor processor;
    processor.prepareToPlay(48000.0, 512);
    setParameter(processor.getApvts(), supervox::params::INPUT_GAIN_DB, 4.0f);
    setParameter(processor.getApvts(), supervox::params::OUTPUT_GAIN_DB, -3.0f);
    setParameter(processor.getApvts(), supervox::params::GLOBAL_INPUT_MUTE, 1.0f);
    setParameter(processor.getApvts(), supervox::params::MODE_SELECT, 0.0f);
    setParameter(processor.getApvts(), supervox::params::PRESET_SELECT, 6.0f);
    processor.applyCurrentPresetToParameters();

    const auto specialPresetApply = close(getParameter(processor.getApvts(), supervox::params::SPECIAL_FX_TYPE),
                                          static_cast<float>(supervox::core::SpecialFxType::telephone))
        && close(getParameter(processor.getApvts(), supervox::params::INPUT_GAIN_DB), 4.0f)
        && close(getParameter(processor.getApvts(), supervox::params::OUTPUT_GAIN_DB), -3.0f)
        && close(getParameter(processor.getApvts(), supervox::params::GLOBAL_INPUT_MUTE), 1.0f);

    setParameter(processor.getApvts(), supervox::params::PRESET_SELECT, 0.0f);
    processor.applyCurrentPresetToParameters();
    const auto normalPresetDisablesFx = close(getParameter(processor.getApvts(), supervox::params::SPECIAL_FX_TYPE),
                                              static_cast<float>(supervox::core::SpecialFxType::none))
        && close(getParameter(processor.getApvts(), supervox::params::GLOBAL_INPUT_MUTE), 1.0f);

    SuperVoxAudioProcessor muteProcessor;
    muteProcessor.prepareToPlay(48000.0, 512);
    setParameter(muteProcessor.getApvts(), supervox::params::GLOBAL_INPUT_MUTE, 0.0f);
    const auto normalRms = rms(renderOneBlock(muteProcessor));

    setParameter(muteProcessor.getApvts(), supervox::params::GLOBAL_INPUT_MUTE, 1.0f);
    auto muted = renderOneBlock(muteProcessor);
    for (int i = 0; i < 24; ++i)
        muted = renderOneBlock(muteProcessor);
    const auto mutedRms = rms(muted);

    setParameter(muteProcessor.getApvts(), supervox::params::GLOBAL_INPUT_MUTE, 0.0f);
    auto restored = renderOneBlock(muteProcessor);
    for (int i = 0; i < 24; ++i)
        restored = renderOneBlock(muteProcessor);
    const auto restoredRms = rms(restored);
    const auto globalMuteWorks = normalRms > 1.0e-5
        && mutedRms < 1.0e-6
        && restoredRms > 1.0e-5;

    std::cout << "normal_streamer_metadata=" << normalStreamerMetadata << "\n";
    std::cout << "normal_music_metadata=" << normalMusicMetadata << "\n";
    std::cout << "special_preset_metadata=" << specialPresetMetadata << "\n";
    std::cout << "special_fx_none_exact=" << specialFxNoneExact << "\n";
    std::cout << "special_preset_apply=" << specialPresetApply << "\n";
    std::cout << "normal_preset_disables_fx=" << normalPresetDisablesFx << "\n";
    std::cout << "normal_rms=" << normalRms << "\n";
    std::cout << "muted_rms=" << mutedRms << "\n";
    std::cout << "restored_rms=" << restoredRms << "\n";
    std::cout << "global_mute_works=" << globalMuteWorks << "\n";

    const auto pass = normalStreamerMetadata
        && normalMusicMetadata
        && specialPresetMetadata
        && specialFxNoneExact
        && specialPresetApply
        && normalPresetDisablesFx
        && globalMuteWorks;

    std::cout << "v2_a1_architecture_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
