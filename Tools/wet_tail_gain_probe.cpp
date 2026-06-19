#include "DSP/SuperDSPBase.h"

#include <cmath>
#include <iomanip>
#include <iostream>

namespace
{
constexpr double sampleRate = 48000.0;
constexpr int channels = 2;
constexpr double pi = 3.1415926535897932384626433832795;

float dbToGain(float db)
{
    return juce::Decibels::decibelsToGain(db);
}

float gainToDb(float gain)
{
    return juce::Decibels::gainToDecibels(gain, -240.0f);
}

supervox::dsp::RealtimeState tailState()
{
    supervox::dsp::RealtimeState s;
    s.goAmount = 0.78f;
    s.eqEnable = false;
    s.compEnable = false;
    s.airExciterEnable = false;
    s.smartEqMix = 0.0f;
    s.colorDrive = 0.35f;
    s.crushAmount = 0.0f;
    s.parallelCompAmount = 0.0f;
    s.widenerAmount = 0.0f;
    s.spaceAmount = 0.45f;
    s.reverbMix = 1.0f;
    s.reverbLengthSec = 3.8f;
    s.reverbPredelayMs = 40.0f;
    s.delayAmount = 0.28f;
    s.delayFeedback = 0.42f;
    s.spaceRouting = supervox::params::SpaceRouting::delayIntoReverb;
    return s;
}

float inputSample(double t)
{
    if (t >= 0.20 && t < 1.20)
    {
        const auto tail = t > 1.0 ? static_cast<float>((1.20 - t) / 0.20) : 1.0f;
        return dbToGain(-20.0f) * tail
            * (std::sin(2.0 * pi * 155.0 * t)
               + 0.35f * std::sin(2.0 * pi * 310.0 * t)
               + 0.12f * std::sin(2.0 * pi * 2440.0 * t));
    }

    return 0.0f;
}

double rmsDb(const juce::AudioBuffer<float>& buffer, double startSeconds, double endSeconds)
{
    const auto start = juce::jlimit(0, buffer.getNumSamples(), static_cast<int>(startSeconds * sampleRate));
    const auto end = juce::jlimit(0, buffer.getNumSamples(), static_cast<int>(endSeconds * sampleRate));
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* samples = buffer.getReadPointer(channel);
        for (int sample = start; sample < end; ++sample)
        {
            sum += static_cast<double>(samples[sample]) * samples[sample];
            ++count;
        }
    }
    return gainToDb(static_cast<float>(std::sqrt(sum / static_cast<double>(std::max(1, count)))));
}

struct TailResult
{
    float autoGainAtSpeechEnd = 1.0f;
    float autoGainAtTail1s = 1.0f;
    float autoGainAtTail25s = 1.0f;
    double speechDb = -240.0;
    double tailEarlyDb = -240.0;
    double tailLateDb = -240.0;
};

TailResult render(int blockSize)
{
    const int samples = static_cast<int>(sampleRate * 5.0);
    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(blockSize), channels };
    supervox::dsp::SuperDSPBase dsp;
    dsp.prepare(spec);
    dsp.reset();

    juce::AudioBuffer<float> out(channels, samples);
    out.clear();
    juce::AudioBuffer<float> block(channels, blockSize);
    auto state = tailState();

    TailResult result;
    for (int pos = 0; pos < samples; pos += blockSize)
    {
        const auto n = std::min(blockSize, samples - pos);
        block.clear();
        for (int sample = 0; sample < n; ++sample)
        {
            const auto t = static_cast<double>(pos + sample) / sampleRate;
            const auto x = inputSample(t);
            block.setSample(0, sample, x);
            block.setSample(1, sample, x);
        }
        dsp.process(block, state);
        for (int channel = 0; channel < channels; ++channel)
            out.copyFrom(channel, pos, block, channel, 0, n);

        const auto time = static_cast<double>(pos + n) / sampleRate;
        if (time <= 1.25)
            result.autoGainAtSpeechEnd = dsp.getLastAutoGainOffset();
        if (time <= 2.20)
            result.autoGainAtTail1s = dsp.getLastAutoGainOffset();
        if (time <= 3.70)
            result.autoGainAtTail25s = dsp.getLastAutoGainOffset();
    }

    result.speechDb = rmsDb(out, 0.35, 1.05);
    result.tailEarlyDb = rmsDb(out, 1.45, 2.20);
    result.tailLateDb = rmsDb(out, 2.60, 4.20);
    return result;
}
} // namespace

int main()
{
    const auto block32 = render(32);
    const auto block512 = render(512);
    const auto autoGainTailDropDb = gainToDb(block32.autoGainAtTail25s / block32.autoGainAtSpeechEnd);
    const auto tailDeltaVs512 = block32.tailLateDb - block512.tailLateDb;

    std::cout << std::fixed << std::setprecision(4)
              << "block32_auto_gain_speech_end=" << block32.autoGainAtSpeechEnd << "\n"
              << "block32_auto_gain_tail_1s=" << block32.autoGainAtTail1s << "\n"
              << "block32_auto_gain_tail_2p5s=" << block32.autoGainAtTail25s << "\n"
              << "block32_auto_gain_tail_drop_db=" << autoGainTailDropDb << "\n"
              << "block32_speech_db=" << block32.speechDb << "\n"
              << "block32_tail_early_db=" << block32.tailEarlyDb << "\n"
              << "block32_tail_late_db=" << block32.tailLateDb << "\n"
              << "tail_late_delta_32_vs_512_db=" << tailDeltaVs512 << "\n";

    const auto pass = autoGainTailDropDb > -0.25f
        && std::abs(tailDeltaVs512) < 1.5
        && block32.tailEarlyDb > block32.tailLateDb
        && std::isfinite(block32.tailLateDb);
    std::cout << "wet_tail_gain_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
