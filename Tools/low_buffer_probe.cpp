#include "DSP/SuperVoxAudioEngine.h"

#include <array>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace
{
constexpr double sampleRate = 48000.0;
constexpr int channels = 2;
constexpr double pi = 3.1415926535897932384626433832795;

using supervox::dsp::RealtimeState;
using supervox::dsp::SuperVoxAudioEngine;

double dbToGain(double db)
{
    return std::pow(10.0, db / 20.0);
}

double gainToDb(double gain)
{
    return gain > 1.0e-12 ? 20.0 * std::log10(gain) : -240.0;
}

juce::AudioBuffer<float> makeProbeSignal()
{
    const int samples = static_cast<int>(sampleRate * 6.0);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        const auto phraseEnv = (t > 0.45 && t < 2.20) || (t > 2.75 && t < 4.80) ? 1.0 : 0.0;
        const auto consonant = (std::fmod(t, 0.71) < 0.035) ? 0.55 : 0.0;
        const auto voice = phraseEnv * dbToGain(-24.0)
            * (std::sin(2.0 * pi * 160.0 * t)
               + 0.36 * std::sin(2.0 * pi * 320.0 * t)
               + 0.18 * std::sin(2.0 * pi * 2500.0 * t)
               + consonant * std::sin(2.0 * pi * 6100.0 * t));
        const auto noise = dbToGain(-66.0) * std::sin(2.0 * pi * 997.0 * t);
        const auto value = static_cast<float>(voice + noise);
        buffer.setSample(0, i, value);
        buffer.setSample(1, i, value);
    }

    return buffer;
}

RealtimeState testState()
{
    RealtimeState state;
    state.goAmount = 0.72f;
    state.spaceAmount = 0.42f;
    state.delayAmount = 0.35f;
    state.reverbMix = 0.65f;
    state.parallelCompAmount = 0.50f;
    state.widenerAmount = 0.38f;
    state.colorDrive = 0.58f;
    state.crushAmount = 0.50f;
    return state;
}

RealtimeState stateForMode(const std::string& mode)
{
    auto state = testState();
    if (mode == "neutral_minimum_processing")
    {
        state.goAmount = 0.0f;
        state.eqEnable = false;
        state.compEnable = false;
        state.airExciterEnable = false;
        state.smartEqMix = 0.0f;
        state.colorDrive = 0.0f;
        state.crushAmount = 0.0f;
        state.parallelCompAmount = 0.0f;
        state.widenerAmount = 0.0f;
        state.spaceAmount = 0.0f;
        state.tubeMod1 = false;
        state.tubeMod2 = false;
    }
    else if (mode == "no_parallel_space_width")
    {
        state.parallelCompAmount = 0.0f;
        state.widenerAmount = 0.0f;
        state.spaceAmount = 0.0f;
    }
    else if (mode == "no_space")
    {
        state.spaceAmount = 0.0f;
        state.delayAmount = 0.0f;
        state.reverbMix = 0.0f;
    }
    else if (mode == "beast_ai_bypass")
    {
        state.beastMode = true;
    }

    return state;
}

juce::AudioBuffer<float> render(const juce::AudioBuffer<float>& input,
                                int blockSize,
                                int maximumBlockSize,
                                const RealtimeState& state,
                                double& elapsedMs)
{
    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(maximumBlockSize), static_cast<juce::uint32>(channels) };
    SuperVoxAudioEngine engine;
    engine.prepare(spec);
    engine.reset();

    juce::AudioBuffer<float> output(channels, input.getNumSamples());
    output.clear();
    juce::AudioBuffer<float> block(channels, blockSize);

    const auto startTime = std::chrono::high_resolution_clock::now();
    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);
        engine.process(block, state);
        for (int channel = 0; channel < channels; ++channel)
            output.copyFrom(channel, pos, block, channel, 0, n);
    }
    const auto endTime = std::chrono::high_resolution_clock::now();
    elapsedMs = std::chrono::duration<double, std::milli>(endTime - startTime).count();
    return output;
}

struct Metrics
{
    int nonFinite = 0;
    double peak = 0.0;
    double rms = 0.0;
    double maxStep = 0.0;
    double elapsedMs = 0.0;
    double realtimeLoadPercent = 0.0;
    double diffVs512RmsDb = 0.0;
    double diffVs512PeakDb = 0.0;
};

Metrics measure(const juce::AudioBuffer<float>& output,
                const juce::AudioBuffer<float>* reference,
                double elapsedMs)
{
    Metrics m;
    m.elapsedMs = elapsedMs;
    m.realtimeLoadPercent = (elapsedMs / 6000.0) * 100.0;

    double sum = 0.0;
    int count = 0;
    double diffSum = 0.0;
    double diffPeak = 0.0;
    for (int channel = 0; channel < output.getNumChannels(); ++channel)
    {
        float previous = 0.0f;
        for (int sample = 0; sample < output.getNumSamples(); ++sample)
        {
            const auto x = output.getSample(channel, sample);
            if (! std::isfinite(x))
                ++m.nonFinite;
            const auto safe = std::isfinite(x) ? static_cast<double>(x) : 0.0;
            m.peak = std::max(m.peak, std::abs(safe));
            m.maxStep = std::max(m.maxStep, std::abs(safe - static_cast<double>(previous)));
            previous = static_cast<float>(safe);
            sum += safe * safe;
            ++count;

            if (reference != nullptr)
            {
                const auto diff = safe - static_cast<double>(reference->getSample(channel, sample));
                diffSum += diff * diff;
                diffPeak = std::max(diffPeak, std::abs(diff));
            }
        }
    }

    m.rms = std::sqrt(sum / static_cast<double>(std::max(1, count)));
    if (reference != nullptr)
    {
        m.diffVs512RmsDb = gainToDb(std::sqrt(diffSum / static_cast<double>(std::max(1, count))));
        m.diffVs512PeakDb = gainToDb(diffPeak);
    }
    return m;
}

}

int main()
{
    const auto input = makeProbeSignal();

    std::array<int, 6> sizes { 16, 32, 64, 128, 256, 512 };
    std::array<const char*, 5> modes { "neutral_minimum_processing", "no_parallel_space_width", "no_space", "normal", "beast_ai_bypass" };
    std::vector<juce::AudioBuffer<float>> outputs;
    std::vector<Metrics> metrics;
    outputs.reserve(sizes.size());
    metrics.reserve(sizes.size());

    auto pass = true;
    std::cout << std::fixed << std::setprecision(5);
    for (size_t modeIndex = 0; modeIndex < modes.size(); ++modeIndex)
    {
        auto modeState = stateForMode(modes[modeIndex]);

        outputs.clear();
        metrics.clear();
        for (auto size : sizes)
        {
            double elapsedMs = 0.0;
            outputs.push_back(render(input, size, 16, modeState, elapsedMs));
            metrics.push_back(measure(outputs.back(), nullptr, elapsedMs));
        }

        const auto& ref512 = outputs.back();
        for (size_t i = 0; i < sizes.size(); ++i)
            metrics[i] = measure(outputs[i], i + 1 == sizes.size() ? nullptr : &ref512, metrics[i].elapsedMs);

        for (size_t i = 0; i < sizes.size(); ++i)
        {
            const auto& m = metrics[i];
            const auto finite = m.nonFinite == 0;
            const auto realtimeSafe = m.realtimeLoadPercent < 100.0;
            const auto bounded = m.peak < 16.0 && m.maxStep < 16.0;
            pass = pass && finite && realtimeSafe && bounded;
            std::cout << modes[modeIndex] << "_" << sizes[i]
                      << "_nonfinite=" << m.nonFinite
                      << " load_percent=" << m.realtimeLoadPercent
                      << " peak_db=" << gainToDb(m.peak)
                      << " diff_vs_512_rms_db=" << m.diffVs512RmsDb
                      << "\n";
        }

        double oversizeElapsedMs = 0.0;
        const auto oversizeOutput = render(input, 4096, 16, modeState, oversizeElapsedMs);
        const auto oversizeMetrics = measure(oversizeOutput, nullptr, oversizeElapsedMs);
        const auto oversizePass = oversizeMetrics.nonFinite == 0
            && oversizeMetrics.realtimeLoadPercent < 100.0
            && oversizeMetrics.peak < 16.0
            && oversizeMetrics.maxStep < 16.0;
        pass = pass && oversizePass;
        std::cout << modes[modeIndex] << "_prepared_16_actual_4096=" << (oversizePass ? "PASS" : "FAIL")
                  << " load_percent=" << oversizeMetrics.realtimeLoadPercent << "\n";
    }

    std::cout << "low_buffer_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
