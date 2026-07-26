#include "DSP/SuperDSPBase.h"

#include <algorithm>
#include <array>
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

double dbToGain(double db)
{
    return std::pow(10.0, db / 20.0);
}

double gainToDb(double gain)
{
    return gain > 1.0e-12 ? 20.0 * std::log10(gain) : -240.0;
}

double deterministicNoise(int sample)
{
    auto x = static_cast<unsigned int>(sample) * 1664525u + 1013904223u;
    x ^= x >> 13;
    x *= 2246822519u;
    x ^= x >> 15;
    return (static_cast<double>(x & 0xffffu) / 32768.0) - 1.0;
}

double gaussianEnvelope(int sample, int centre, double sigmaSamples)
{
    const auto x = (static_cast<double>(sample) - static_cast<double>(centre)) / sigmaSamples;
    return std::exp(-0.5 * x * x);
}

juce::AudioBuffer<float> makeSibilantClickProbe()
{
    constexpr int sampleCount = static_cast<int>(2.25 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    const std::array<int, 6> centres {{ 4096, 8192, 12288, 24576, 32768, 49152 }};
    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        auto event = 0.0;
        for (const auto centre : centres)
        {
            const auto env = gaussianEnvelope(sample, centre, 38.0);
            const auto clickGuard = gaussianEnvelope(sample, centre + 12, 8.0);
            event += env * dbToGain(-28.5)
                * (0.82 * std::sin(2.0 * pi * 6450.0 * t)
                   + 0.70 * std::sin(2.0 * pi * 7750.0 * t)
                   + 0.26 * std::sin(2.0 * pi * 11800.0 * t))
                + clickGuard * dbToGain(-39.0) * std::sin(2.0 * pi * 15500.0 * t);
        }

        const auto voice = dbToGain(-35.0)
            * (std::sin(2.0 * pi * 190.0 * t)
               + 0.30 * std::sin(2.0 * pi * 380.0 * t)
               + 0.13 * std::sin(2.0 * pi * 2100.0 * t));
        const auto breath = dbToGain(-72.0) * deterministicNoise(sample + 311);
        const auto value = static_cast<float>(voice + event + breath);
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }

    return buffer;
}

juce::AudioBuffer<float> makeNonSibilantTransientProbe()
{
    constexpr int sampleCount = static_cast<int>(2.25 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    const std::array<int, 5> centres {{ 4096, 12288, 24576, 32768, 49152 }};
    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        auto event = 0.0;
        for (const auto centre : centres)
        {
            const auto env = gaussianEnvelope(sample, centre, 45.0);
            event += env * dbToGain(-24.5)
                * (0.78 * std::sin(2.0 * pi * 1400.0 * t)
                   + 0.42 * std::sin(2.0 * pi * 2800.0 * t)
                   + 0.16 * std::sin(2.0 * pi * 4300.0 * t)
                   + 0.030 * std::sin(2.0 * pi * 12200.0 * t));
        }

        const auto value = static_cast<float>(event + dbToGain(-78.0) * deterministicNoise(sample + 907));
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }

    return buffer;
}

juce::AudioBuffer<float> makeHighAirBurstProbe()
{
    constexpr int sampleCount = static_cast<int>(2.25 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    const std::array<int, 5> centres {{ 4096, 8192, 16384, 32768, 49152 }};
    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        auto event = 0.0;
        for (const auto centre : centres)
        {
            const auto env = gaussianEnvelope(sample, centre, 42.0);
            event += env * dbToGain(-34.0)
                * (0.58 * std::sin(2.0 * pi * 10400.0 * t)
                   + 0.46 * std::sin(2.0 * pi * 13800.0 * t)
                   + 0.34 * std::sin(2.0 * pi * 16800.0 * t));
        }

        const auto value = static_cast<float>(event + dbToGain(-80.0) * deterministicNoise(sample + 1701));
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }

    return buffer;
}

supervox::dsp::RealtimeState airState(float airMix)
{
    supervox::dsp::RealtimeState state;
    state.goAmount = 1.0f;
    state.eqEnable = false;
    state.compEnable = false;
    state.airExciterEnable = airMix > 0.001f;
    state.airFreqHz = 11000.0f;
    state.airMix = airMix;
    state.smartEqMix = 0.0f;
    state.crushAmount = 0.0f;
    state.colorDrive = 0.0f;
    state.parallelCompAmount = 0.0f;
    state.widenerAmount = 0.0f;
    state.spaceAmount = 0.0f;
    state.reverbMix = 0.0f;
    state.delayAmount = 0.0f;
    state.tubeMod1 = false;
    state.tubeMod2 = false;
    return state;
}

juce::AudioBuffer<float> renderDsp(const juce::AudioBuffer<float>& input,
                                   int blockSize,
                                   const std::vector<float>& airByBlock)
{
    supervox::dsp::SuperDSPBase dsp;
    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(blockSize), channels };
    dsp.prepare(spec);
    dsp.reset();

    juce::AudioBuffer<float> output(channels, input.getNumSamples());
    juce::AudioBuffer<float> block(channels, blockSize);
    int blockIndex = 0;
    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);

        const auto air = airByBlock.empty()
            ? 1.0f
            : airByBlock[static_cast<std::size_t>(std::min(blockIndex, static_cast<int>(airByBlock.size()) - 1))];
        dsp.process(block, airState(air));

        for (int channel = 0; channel < channels; ++channel)
            output.copyFrom(channel, pos, block, channel, 0, n);
        ++blockIndex;
    }

    return output;
}

juce::AudioBuffer<float> renderDsp(const juce::AudioBuffer<float>& input, float airMix, int blockSize)
{
    return renderDsp(input, blockSize, std::vector<float> { airMix });
}

std::vector<double> highBandSeries(const juce::AudioBuffer<float>& buffer, double lowHz)
{
    const auto coeff = 1.0 - std::exp(-2.0 * pi * lowHz / sampleRate);
    std::vector<double> series(static_cast<std::size_t>(buffer.getNumSamples()), 0.0);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto low = 0.0;
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const auto x = static_cast<double>(buffer.getSample(channel, sample));
            low += coeff * (x - low);
            series[static_cast<std::size_t>(sample)] += (x - low) / static_cast<double>(buffer.getNumChannels());
        }
    }

    return series;
}

double maxAdjacentJump(const std::vector<double>& x, int start = 1, int end = -1)
{
    if (end < 0 || end > static_cast<int>(x.size()))
        end = static_cast<int>(x.size());

    auto maxJump = 0.0;
    for (int i = std::max(1, start); i < end; ++i)
        maxJump = std::max(maxJump, std::abs(x[static_cast<std::size_t>(i)] - x[static_cast<std::size_t>(i - 1)]));
    return maxJump;
}

double maxBoundaryJump(const std::vector<double>& x, int blockSize)
{
    auto maxJump = 0.0;
    for (int pos = blockSize; pos < static_cast<int>(x.size()); pos += blockSize)
        maxJump = std::max(maxJump, std::abs(x[static_cast<std::size_t>(pos)] - x[static_cast<std::size_t>(pos - 1)]));
    return maxJump;
}

double maxNonBoundaryJump(const std::vector<double>& x, int blockSize)
{
    auto maxJump = 0.0;
    for (int i = 1; i < static_cast<int>(x.size()); ++i)
    {
        const auto distanceToBoundary = std::min(i % blockSize, blockSize - (i % blockSize));
        if (distanceToBoundary <= 2)
            continue;
        maxJump = std::max(maxJump, std::abs(x[static_cast<std::size_t>(i)] - x[static_cast<std::size_t>(i - 1)]));
    }
    return maxJump;
}

int nonfiniteCount(const juce::AudioBuffer<float>& buffer)
{
    auto count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            if (! std::isfinite(buffer.getSample(channel, sample)))
                ++count;
    return count;
}

double bandRmsDb(const juce::AudioBuffer<float>& buffer, double lowHz, double highHz, double startSeconds, double endSeconds)
{
    const auto start = std::max(0, static_cast<int>(startSeconds * sampleRate));
    const auto end = std::min(buffer.getNumSamples(), static_cast<int>(endSeconds * sampleRate));
    const auto lowCoeff = 1.0 - std::exp(-2.0 * pi * lowHz / sampleRate);
    const auto highCoeff = highHz >= sampleRate * 0.49 ? 0.0 : 1.0 - std::exp(-2.0 * pi * highHz / sampleRate);
    auto sum = 0.0;
    auto count = 0;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto low = 0.0;
        auto high = 0.0;
        for (int sample = 0; sample < end; ++sample)
        {
            const auto x = static_cast<double>(buffer.getSample(channel, sample));
            low += lowCoeff * (x - low);
            if (highHz < sampleRate * 0.49)
                high += highCoeff * (x - high);

            if (sample >= start)
            {
                const auto band = highHz >= sampleRate * 0.49 ? x - low : high - low;
                sum += band * band;
                ++count;
            }
        }
    }

    return gainToDb(std::sqrt(sum / static_cast<double>(std::max(1, count))));
}

double rmsDb(const juce::AudioBuffer<float>& buffer, double startSeconds, double endSeconds)
{
    const auto start = std::max(0, static_cast<int>(startSeconds * sampleRate));
    const auto end = std::min(buffer.getNumSamples(), static_cast<int>(endSeconds * sampleRate));
    auto sum = 0.0;
    auto count = 0;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = start; sample < end; ++sample)
        {
            const auto x = static_cast<double>(buffer.getSample(channel, sample));
            sum += x * x;
            ++count;
        }

    return gainToDb(std::sqrt(sum / static_cast<double>(std::max(1, count))));
}

struct ClickMetrics
{
    double highJump = 0.0;
    double boundaryJump = 0.0;
    double nonBoundaryJump = 0.0;
    int nonfinite = 0;
};

ClickMetrics clickMetrics(const juce::AudioBuffer<float>& buffer, int blockSize)
{
    const auto high = highBandSeries(buffer, 10000.0);
    return {
        maxAdjacentJump(high),
        maxBoundaryJump(high, blockSize),
        maxNonBoundaryJump(high, blockSize),
        nonfiniteCount(buffer)
    };
}

void printMetrics(const char* label, const ClickMetrics& m)
{
    std::cout << label << "_high_jump=" << m.highJump << "\n"
              << label << "_boundary_jump=" << m.boundaryJump << "\n"
              << label << "_nonboundary_jump=" << m.nonBoundaryJump << "\n"
              << label << "_nonfinite=" << m.nonfinite << "\n";
}
} // namespace

int main()
{
    const auto sibilant = makeSibilantClickProbe();
    const auto nonsibilant = makeNonSibilantTransientProbe();
    const auto highAir = makeHighAirBurstProbe();

    auto allFinite = true;
    auto clickPass = true;
    auto boundaryPass = true;
    auto airStrengthPass = true;
    auto deEssEventPass = true;
    auto transientPass = true;

    std::cout << std::fixed << std::setprecision(6);

    for (const auto blockSize : std::array<int, 4> { 32, 64, 128, 256 })
    {
        const auto sibilant0 = renderDsp(sibilant, 0.0f, blockSize);
        const auto sibilant25 = renderDsp(sibilant, 0.25f, blockSize);
        const auto sibilant50 = renderDsp(sibilant, 0.50f, blockSize);
        const auto sibilant75 = renderDsp(sibilant, 0.75f, blockSize);
        const auto sibilant100 = renderDsp(sibilant, 1.0f, blockSize);
        const auto nonsibilant100 = renderDsp(nonsibilant, 1.0f, blockSize);
        const auto highAir0 = renderDsp(highAir, 0.0f, blockSize);
        const auto highAir100 = renderDsp(highAir, 1.0f, blockSize);

        std::vector<float> togglePattern(static_cast<std::size_t>(sibilant.getNumSamples() / blockSize + 2), 0.0f);
        const auto eventAlignedToggleBlock = 4096 / blockSize;
        for (std::size_t i = static_cast<std::size_t>(eventAlignedToggleBlock); i < togglePattern.size(); ++i)
            togglePattern[i] = 1.0f;
        const auto toggle100 = renderDsp(sibilant, blockSize, togglePattern);

        const auto s0 = clickMetrics(sibilant0, blockSize);
        const auto s25 = clickMetrics(sibilant25, blockSize);
        const auto s50 = clickMetrics(sibilant50, blockSize);
        const auto s75 = clickMetrics(sibilant75, blockSize);
        const auto s100 = clickMetrics(sibilant100, blockSize);
        const auto n100 = clickMetrics(nonsibilant100, blockSize);
        const auto h0 = clickMetrics(highAir0, blockSize);
        const auto h100 = clickMetrics(highAir100, blockSize);
        const auto sw = clickMetrics(toggle100, blockSize);

        const auto sibilantClickRatio = s100.highJump / std::max(1.0e-9, s0.highJump);
        const auto deEssClickBias = s100.highJump / std::max(1.0e-9, n100.highJump);
        const auto boundaryExcess = s100.boundaryJump - s100.nonBoundaryJump;
        const auto toggleBoundaryRatio = sw.boundaryJump / std::max(1.0e-9, s0.boundaryJump);
        const auto highAirRetention = bandRmsDb(highAir100, 10000.0, 20000.0, 0.06, 1.80)
            - bandRmsDb(highAir0, 10000.0, 20000.0, 0.06, 1.80);
        const auto sibilanceAttenuation = bandRmsDb(sibilant100, 5600.0, 9200.0, 0.07, 1.70)
            - bandRmsDb(sibilant0, 5600.0, 9200.0, 0.07, 1.70);
        const auto transientFullDelta = rmsDb(nonsibilant100, 0.07, 1.70) - rmsDb(renderDsp(nonsibilant, 0.0f, blockSize), 0.07, 1.70);

        std::cout << "block=" << blockSize << "\n";
        printMetrics("air0_sibilant", s0);
        printMetrics("air25_sibilant", s25);
        printMetrics("air50_sibilant", s50);
        printMetrics("air75_sibilant", s75);
        printMetrics("air100_sibilant", s100);
        printMetrics("air100_nonsibilant", n100);
        printMetrics("air100_highair", h100);
        printMetrics("air_toggle", sw);
        std::cout << "sibilant_click_ratio=" << sibilantClickRatio << "\n"
                  << "deess_click_bias=" << deEssClickBias << "\n"
                  << "boundary_excess=" << boundaryExcess << "\n"
                  << "toggle_boundary_ratio=" << toggleBoundaryRatio << "\n"
                  << "highair_retention_db=" << highAirRetention << "\n"
                  << "sibilance_band_delta_db=" << sibilanceAttenuation << "\n"
                  << "transient_full_delta_db=" << transientFullDelta << "\n";

        allFinite = allFinite
            && s0.nonfinite == 0
            && s25.nonfinite == 0
            && s50.nonfinite == 0
            && s75.nonfinite == 0
            && s100.nonfinite == 0
            && n100.nonfinite == 0
            && h0.nonfinite == 0
            && h100.nonfinite == 0
            && sw.nonfinite == 0;
        clickPass = clickPass
            && s100.highJump < 0.080
            && h100.highJump < 0.075
            && s100.boundaryJump <= s100.nonBoundaryJump + 0.003
            && h100.boundaryJump <= h100.nonBoundaryJump + 0.003;
        boundaryPass = boundaryPass
            && boundaryExcess < 0.010
            && toggleBoundaryRatio < 4.50;
        airStrengthPass = airStrengthPass && highAirRetention > 4.80;
        deEssEventPass = deEssEventPass
            && sibilanceAttenuation < 3.00
            && highAirRetention - sibilanceAttenuation > 8.0;
        transientPass = transientPass && transientFullDelta > -0.20;
    }

    std::cout << "all_finite=" << allFinite << "\n"
              << "click_pass=" << clickPass << "\n"
              << "boundary_pass=" << boundaryPass << "\n"
              << "air_strength_pass=" << airStrengthPass << "\n"
              << "deess_event_pass=" << deEssEventPass << "\n"
              << "transient_pass=" << transientPass << "\n";

    const auto pass = allFinite && clickPass && boundaryPass && airStrengthPass && deEssEventPass && transientPass;
    std::cout << "v2_a2f2_air_click_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
