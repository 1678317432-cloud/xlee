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

supervox::dsp::RealtimeState makeState(float spaceAmount)
{
    supervox::dsp::RealtimeState s;
    s.goAmount = 0.78f;
    s.eqEnable = true;
    s.compEnable = true;
    s.airExciterEnable = true;
    s.smartEqMix = 0.72f;
    s.colorDrive = 0.58f;
    s.crushAmount = 0.42f;
    s.parallelCompAmount = 0.50f;
    s.widenerAmount = 0.38f;
    s.spaceAmount = spaceAmount;
    s.reverbMix = 1.0f;
    s.reverbLengthSec = 3.6f;
    s.reverbPredelayMs = 48.0f;
    s.reverbHighCutHz = 7600.0f;
    s.reverbLowCutHz = 720.0f;
    s.delayAmount = 0.24f;
    s.delayFeedback = 0.40f;
    s.spaceRouting = supervox::params::SpaceRouting::delayIntoReverb;
    return s;
}

float inputSample(double t)
{
    const auto active = (t >= 0.25 && t < 1.75) || (t >= 2.10 && t < 3.20);
    if (! active)
        return 0.0f;

    const auto phraseEnd = (t > 1.50 && t < 1.75) ? static_cast<float>((1.75 - t) / 0.25)
                        : (t > 3.00 && t < 3.20) ? static_cast<float>((3.20 - t) / 0.20)
                                                  : 1.0f;
    return dbToGain(-22.0f) * phraseEnd
        * static_cast<float>(std::sin(2.0 * pi * 150.0 * t)
                             + 0.38 * std::sin(2.0 * pi * 300.0 * t)
                             + 0.16 * std::sin(2.0 * pi * 2300.0 * t)
                             + 0.07 * std::sin(2.0 * pi * 6200.0 * t));
}

struct Result
{
    float gainAt1s = 1.0f;
    float gainAt2sTail = 1.0f;
    float gainAt3s = 1.0f;
    float gainAt4sTail = 1.0f;
};

Result render(float spaceAmount, int blockSize)
{
    const int samples = static_cast<int>(sampleRate * 5.0);
    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(blockSize), channels };
    supervox::dsp::SuperDSPBase dsp;
    dsp.prepare(spec);
    dsp.reset();

    juce::AudioBuffer<float> block(channels, blockSize);
    auto state = makeState(spaceAmount);
    Result result;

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
        const auto time = static_cast<double>(pos + n) / sampleRate;
        if (time <= 1.00)
            result.gainAt1s = dsp.getLastAutoGainOffset();
        if (time <= 2.00)
            result.gainAt2sTail = dsp.getLastAutoGainOffset();
        if (time <= 3.00)
            result.gainAt3s = dsp.getLastAutoGainOffset();
        if (time <= 4.20)
            result.gainAt4sTail = dsp.getLastAutoGainOffset();
    }

    return result;
}

float maxGainDiffDb(const Result& a, const Result& b)
{
    auto maxDiff = 0.0f;
    maxDiff = juce::jmax(maxDiff, std::abs(gainToDb(a.gainAt1s / b.gainAt1s)));
    maxDiff = juce::jmax(maxDiff, std::abs(gainToDb(a.gainAt2sTail / b.gainAt2sTail)));
    maxDiff = juce::jmax(maxDiff, std::abs(gainToDb(a.gainAt3s / b.gainAt3s)));
    maxDiff = juce::jmax(maxDiff, std::abs(gainToDb(a.gainAt4sTail / b.gainAt4sTail)));
    return maxDiff;
}
} // namespace

int main()
{
    const auto space0 = render(0.0f, 32);
    const auto space15 = render(0.15f, 32);
    const auto space50 = render(0.50f, 32);

    const auto maxDiff0To15 = maxGainDiffDb(space0, space15);
    const auto maxDiff0To50 = maxGainDiffDb(space0, space50);
    const auto tailMovementDb = std::abs(gainToDb(space50.gainAt4sTail / space50.gainAt3s));

    std::cout << std::fixed << std::setprecision(5)
              << "space0_gain_1s=" << space0.gainAt1s << "\n"
              << "space15_gain_1s=" << space15.gainAt1s << "\n"
              << "space50_gain_1s=" << space50.gainAt1s << "\n"
              << "space0_gain_2s_tail=" << space0.gainAt2sTail << "\n"
              << "space15_gain_2s_tail=" << space15.gainAt2sTail << "\n"
              << "space50_gain_2s_tail=" << space50.gainAt2sTail << "\n"
              << "space0_gain_3s=" << space0.gainAt3s << "\n"
              << "space15_gain_3s=" << space15.gainAt3s << "\n"
              << "space50_gain_3s=" << space50.gainAt3s << "\n"
              << "space0_gain_4s_tail=" << space0.gainAt4sTail << "\n"
              << "space15_gain_4s_tail=" << space15.gainAt4sTail << "\n"
              << "space50_gain_4s_tail=" << space50.gainAt4sTail << "\n"
              << "max_gain_diff_space0_to_15_db=" << maxDiff0To15 << "\n"
              << "max_gain_diff_space0_to_50_db=" << maxDiff0To50 << "\n"
              << "space50_tail_gain_movement_db=" << tailMovementDb << "\n";

    const auto pass = maxDiff0To15 < 0.01f
        && maxDiff0To50 < 0.01f
        && tailMovementDb < 0.12f
        && std::isfinite(space50.gainAt4sTail);
    std::cout << "dry_referenced_auto_gain_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
