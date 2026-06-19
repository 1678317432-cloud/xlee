#include "PluginProcessor.h"
#include "Parameters/SuperVoxParameters.h"

#include <cmath>
#include <iomanip>
#include <iostream>
#include <string>

namespace
{
constexpr double sampleRate = 48000.0;
constexpr int blockSize = 512;

float dbToGain(float db)
{
    return std::pow(10.0f, db / 20.0f);
}

float gainToDb(double gain)
{
    return gain > 1.0e-12 ? static_cast<float>(20.0 * std::log10(gain)) : -240.0f;
}

void setParameter(juce::AudioProcessorValueTreeState& apvts, const char* id, float value)
{
    if (auto* parameter = apvts.getParameter(id))
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

void setBool(juce::AudioProcessorValueTreeState& apvts, const char* id, bool value)
{
    if (auto* parameter = apvts.getParameter(id))
        parameter->setValueNotifyingHost(value ? 1.0f : 0.0f);
}

struct Metrics
{
    float leftRmsDb = -240.0f;
    float rightRmsDb = -240.0f;
    float rmsDiffDb = 0.0f;
    float leftPeakDb = -240.0f;
    float rightPeakDb = -240.0f;
    float correlation = 0.0f;
    int nonFinite = 0;
};

Metrics measure(const juce::AudioBuffer<float>& buffer)
{
    Metrics m;
    double sum[2] {};
    double cross = 0.0;
    float peak[2] {};
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        float safe[2] {};
        for (int channel = 0; channel < 2; ++channel)
        {
            const auto x = buffer.getSample(channel, sample);
            if (! std::isfinite(x))
                ++m.nonFinite;
            safe[channel] = std::isfinite(x) ? x : 0.0f;
            sum[channel] += static_cast<double>(safe[channel]) * safe[channel];
            peak[channel] = std::max(peak[channel], std::abs(safe[channel]));
        }
        cross += static_cast<double>(safe[0]) * safe[1];
    }

    const auto leftRms = std::sqrt(sum[0] / static_cast<double>(buffer.getNumSamples()));
    const auto rightRms = std::sqrt(sum[1] / static_cast<double>(buffer.getNumSamples()));
    m.leftRmsDb = gainToDb(leftRms);
    m.rightRmsDb = gainToDb(rightRms);
    m.rmsDiffDb = m.leftRmsDb - m.rightRmsDb;
    m.leftPeakDb = gainToDb(peak[0]);
    m.rightPeakDb = gainToDb(peak[1]);
    m.correlation = (sum[0] > 1.0e-18 && sum[1] > 1.0e-18)
        ? static_cast<float>(cross / std::sqrt(sum[0] * sum[1]))
        : 0.0f;
    return m;
}

enum class Layout
{
    monoToStereo,
    stereoToStereo
};

enum class InputKind
{
    leftOnly,
    rightOnly,
    trueStereo
};

Metrics renderCase(const std::string& name, Layout layout, InputKind inputKind, bool spaceOn, bool wideOn)
{
    SuperVoxAudioProcessor processor;
    processor.setBusesLayout(juce::AudioProcessor::BusesLayout {
        { layout == Layout::monoToStereo ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo() },
        { juce::AudioChannelSet::stereo() }
    });
    processor.prepareToPlay(sampleRate, blockSize);

    auto& apvts = processor.getApvts();
    setParameter(apvts, supervox::params::GO_AMOUNT, 0.0f);
    setParameter(apvts, supervox::params::INPUT_GAIN_DB, 0.0f);
    setParameter(apvts, supervox::params::OUTPUT_GAIN_DB, 0.0f);
    setBool(apvts, supervox::params::BEAST_MODE, true);
    setBool(apvts, supervox::params::EQ_ENABLE, false);
    setBool(apvts, supervox::params::COMP_ENABLE, false);
    setBool(apvts, supervox::params::AIR_EXCITER_ENABLE, false);
    setParameter(apvts, supervox::params::SMART_EQ_MIX, 0.0f);
    setParameter(apvts, supervox::params::COLOR_DRIVE, 0.0f);
    setParameter(apvts, supervox::params::CRUSH_AMOUNT, 0.0f);
    setParameter(apvts, supervox::params::PARALLEL_COMP_AMOUNT, 0.0f);
    setParameter(apvts, supervox::params::WIDENER_AMOUNT, wideOn ? 0.65f : 0.0f);
    setParameter(apvts, supervox::params::SPACE_AMOUNT, spaceOn ? 0.65f : 0.0f);
    setParameter(apvts, supervox::params::REVERB_MIX, spaceOn ? 0.75f : 0.0f);
    setParameter(apvts, supervox::params::DELAY_AMOUNT, spaceOn ? 0.25f : 0.0f);

    juce::AudioBuffer<float> buffer(2, static_cast<int>(sampleRate * 1.0));
    buffer.clear();
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto t = static_cast<float>(sample / sampleRate);
        const auto voice = dbToGain(-18.0f) * std::sin(2.0f * juce::MathConstants<float>::pi * 220.0f * t);
        if (inputKind == InputKind::leftOnly)
            buffer.setSample(0, sample, voice);
        else if (inputKind == InputKind::rightOnly)
            buffer.setSample(1, sample, voice);
        else
        {
            buffer.setSample(0, sample, voice);
            buffer.setSample(1, sample, dbToGain(-20.0f) * std::sin(2.0f * juce::MathConstants<float>::pi * 330.0f * t + 0.7f));
        }
    }

    juce::MidiBuffer midi;
    juce::AudioBuffer<float> block(2, blockSize);
    juce::AudioBuffer<float> output(2, buffer.getNumSamples());
    output.clear();
    for (int pos = 0; pos < buffer.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, buffer.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < 2; ++channel)
            block.copyFrom(channel, 0, buffer, channel, pos, n);
        processor.processBlock(block, midi);
        for (int channel = 0; channel < 2; ++channel)
            output.copyFrom(channel, pos, block, channel, 0, n);
    }

    const auto metrics = measure(output);
    std::cout << std::fixed << std::setprecision(4)
              << name
              << " left_rms_db=" << metrics.leftRmsDb
              << " right_rms_db=" << metrics.rightRmsDb
              << " diff_db=" << metrics.rmsDiffDb
              << " left_peak_db=" << metrics.leftPeakDb
              << " right_peak_db=" << metrics.rightPeakDb
              << " correlation=" << metrics.correlation
              << " non_finite=" << metrics.nonFinite
              << "\n";
    return metrics;
}
} // namespace

int main()
{
    const auto monoLeft = renderCase("mono_layout_physical_left_dry", Layout::monoToStereo, InputKind::leftOnly, false, false);
    const auto monoRight = renderCase("mono_layout_physical_right_dry", Layout::monoToStereo, InputKind::rightOnly, false, false);
    const auto stereoLeft = renderCase("stereo_layout_left_only_dry", Layout::stereoToStereo, InputKind::leftOnly, false, false);
    const auto stereoRight = renderCase("stereo_layout_right_only_dry", Layout::stereoToStereo, InputKind::rightOnly, false, false);
    const auto stereoRightSpace = renderCase("stereo_layout_right_only_space", Layout::stereoToStereo, InputKind::rightOnly, true, false);
    const auto stereoRightWide = renderCase("stereo_layout_right_only_wide", Layout::stereoToStereo, InputKind::rightOnly, false, true);
    const auto trueStereo = renderCase("stereo_layout_true_stereo_dry", Layout::stereoToStereo, InputKind::trueStereo, false, false);

    const auto pass = std::abs(monoLeft.rmsDiffDb) < 0.1f
        && std::abs(monoRight.rmsDiffDb) < 0.1f
        && std::abs(stereoLeft.rmsDiffDb) < 0.1f
        && std::abs(stereoRight.rmsDiffDb) < 0.1f
        && std::abs(stereoRightSpace.rmsDiffDb) < 0.5f
        && std::abs(stereoRightWide.rmsDiffDb) < 0.5f
        && std::abs(trueStereo.rmsDiffDb) > 0.5f
        && trueStereo.correlation < 0.95f
        && monoLeft.nonFinite == 0
        && monoRight.nonFinite == 0
        && stereoLeft.nonFinite == 0
        && stereoRight.nonFinite == 0
        && stereoRightSpace.nonFinite == 0
        && stereoRightWide.nonFinite == 0
        && trueStereo.nonFinite == 0;

    std::cout << "channel_routing_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
