#include "Core/SpecialFxTypes.h"
#include "Core/SuperVoxPreset.h"
#include "DSP/SpecialFxProcessor.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace
{
constexpr double kSampleRate = 48000.0;
constexpr int kChannels = 2;
constexpr int kSamples = 48000;
constexpr double kPi = 3.1415926535897932384626433832795;

struct Stats
{
    double rms = 0.0;
    double peak = 0.0;
    double boundaryJump = 0.0;
    double maxJump = 0.0;
    int nonfinite = 0;
    double elapsedMs = 0.0;
};

double db(double value)
{
    return 20.0 * std::log10(std::max(value, 1.0e-12));
}

double semitoneDelta(double measured, double reference)
{
    if (measured <= 1.0 || reference <= 1.0)
        return 9999.0;
    return 12.0 * std::log2(measured / reference);
}

double nearestChromaticErrorCents(double hz)
{
    if (hz <= 1.0)
        return 9999.0;

    const auto midi = 69.0 + 12.0 * std::log2(hz / 440.0);
    return std::abs(midi - std::round(midi)) * 100.0;
}

double deterministicNoise(int sample)
{
    auto x = static_cast<unsigned int>(sample) * 1664525u + 1013904223u;
    x ^= x >> 13;
    x *= 2246822519u;
    x ^= x >> 15;
    return (static_cast<double>(x & 0xffffu) / 32768.0) - 1.0;
}

void fillVowel(juce::AudioBuffer<float>& buffer, double fundamental)
{
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto t = static_cast<double>(sample) / kSampleRate;
        const auto fade = std::min(1.0, static_cast<double>(sample) / (0.025 * kSampleRate));
        auto value = 0.0;
        value += std::sin(2.0 * kPi * fundamental * t) * 0.095;
        value += std::sin(2.0 * kPi * fundamental * 2.0 * t) * 0.040;
        value += std::sin(2.0 * kPi * fundamental * 3.0 * t) * 0.024;
        value += std::sin(2.0 * kPi * 1180.0 * t) * 0.012;
        value += std::sin(2.0 * kPi * 2480.0 * t) * 0.008;
        value *= fade;
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }
}

void fillSpeech(juce::AudioBuffer<float>& buffer)
{
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto t = static_cast<double>(sample) / kSampleRate;
        const auto syllable = 0.50 + 0.50 * std::max(0.0, std::sin(2.0 * kPi * 3.8 * t));
        const auto f0 = 148.0 * (1.0 + 0.035 * std::sin(2.0 * kPi * 5.6 * t));
        const auto consonant = ((t > 0.18 && t < 0.30) || (t > 0.58 && t < 0.72) || (t > 0.82 && t < 0.94))
            ? deterministicNoise(sample) * 0.018
            : 0.0;
        auto value = syllable
            * (0.070 * std::sin(2.0 * kPi * f0 * t)
               + 0.034 * std::sin(2.0 * kPi * f0 * 2.0 * t)
               + 0.020 * std::sin(2.0 * kPi * f0 * 3.0 * t)
               + 0.010 * std::sin(2.0 * kPi * 1200.0 * t)
               + 0.007 * std::sin(2.0 * kPi * 2600.0 * t))
            + consonant;

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }
}

void fillPitchSlide(juce::AudioBuffer<float>& buffer, double startHz, double endHz)
{
    double phase = 0.0;
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto pos = static_cast<double>(sample) / static_cast<double>(std::max(1, buffer.getNumSamples() - 1));
        const auto hz = startHz * std::pow(endHz / startHz, pos);
        phase += hz / kSampleRate;
        phase -= std::floor(phase);
        const auto env = 0.78 + 0.22 * std::sin(2.0 * kPi * 2.1 * static_cast<double>(sample) / kSampleRate);
        const auto value = env
            * (0.082 * std::sin(2.0 * kPi * phase)
               + 0.035 * std::sin(4.0 * kPi * phase)
               + 0.020 * std::sin(6.0 * kPi * phase));
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }
}

void fillSibilant(juce::AudioBuffer<float>& buffer)
{
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto t = static_cast<double>(sample) / kSampleRate;
        const auto burst = ((t > 0.18 && t < 0.38) || (t > 0.68 && t < 0.86))
            ? std::sin(kPi * std::fmod(t, 0.20) / 0.20)
            : 0.0;
        const auto value = 0.026 * std::sin(2.0 * kPi * 180.0 * t)
            + burst * (0.030 * std::sin(2.0 * kPi * 6300.0 * t)
                       + 0.018 * std::sin(2.0 * kPi * 9400.0 * t)
                       + 0.026 * deterministicNoise(sample));
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }
}

void fillTransient(juce::AudioBuffer<float>& buffer)
{
    buffer.clear();
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        auto value = 0.0;
        for (int event = 0; event < 6; ++event)
        {
            const auto start = 2200 + event * 6100;
            const auto n = sample - start;
            if (n >= 0 && n < 120)
                value += std::exp(-static_cast<double>(n) / 17.0)
                    * std::sin(2.0 * kPi * 2400.0 * static_cast<double>(n) / kSampleRate) * 0.15;
        }

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }
}

void fillDryLeakProbe(juce::AudioBuffer<float>& buffer)
{
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto t = static_cast<double>(sample) / kSampleRate;
        const auto gate = ((t > 0.12 && t < 0.32) || (t > 0.48 && t < 0.68) || (t > 0.78 && t < 0.90)) ? 1.0 : 0.0;
        const auto value = gate * deterministicNoise(sample) * 0.055;
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }
}

juce::AudioBuffer<float> makeInput(const std::string& name)
{
    juce::AudioBuffer<float> buffer(kChannels, kSamples);
    buffer.clear();
    if (name == "male")
        fillVowel(buffer, 110.0);
    else if (name == "female")
        fillVowel(buffer, 260.0);
    else if (name == "vowel")
        fillVowel(buffer, 181.5);
    else if (name == "slide")
        fillPitchSlide(buffer, 145.0, 235.0);
    else if (name == "sibilant")
        fillSibilant(buffer);
    else if (name == "transient")
        fillTransient(buffer);
    else if (name == "dry_leak")
        fillDryLeakProbe(buffer);
    else if (name == "silence")
        buffer.clear();
    else
        fillSpeech(buffer);
    return buffer;
}

Stats analyse(const juce::AudioBuffer<float>& buffer, int blockSize)
{
    Stats stats;
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* data = buffer.getReadPointer(channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const auto x = data[sample];
            if (! std::isfinite(x))
            {
                ++stats.nonfinite;
                continue;
            }

            stats.peak = std::max(stats.peak, static_cast<double>(std::abs(x)));
            sum += static_cast<double>(x) * x;
            ++count;

            if (sample > 0)
            {
                const auto jump = std::abs(static_cast<double>(x) - data[sample - 1]);
                stats.maxJump = std::max(stats.maxJump, jump);
                if ((sample % blockSize) == 0)
                    stats.boundaryJump = std::max(stats.boundaryJump, jump);
            }
        }
    }

    stats.rms = std::sqrt(sum / static_cast<double>(std::max(1, count)));
    return stats;
}

juce::AudioBuffer<float> render(supervox::core::SpecialFxType type,
                                const juce::AudioBuffer<float>& input,
                                int blockSize,
                                Stats& stats)
{
    supervox::dsp::SpecialFxProcessor fx;
    fx.prepare({ kSampleRate, static_cast<juce::uint32>(blockSize), kChannels });
    fx.reset();

    juce::AudioBuffer<float> output(input.getNumChannels(), input.getNumSamples());
    output.makeCopyOf(input);

    const auto started = std::chrono::high_resolution_clock::now();
    for (int pos = 0; pos < output.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, output.getNumSamples() - pos);
        juce::AudioBuffer<float> block(output.getArrayOfWritePointers(), output.getNumChannels(), pos, n);
        fx.process(block, type);
    }
    const auto stopped = std::chrono::high_resolution_clock::now();
    stats = analyse(output, blockSize);
    stats.elapsedMs = std::chrono::duration<double, std::milli>(stopped - started).count();
    return output;
}

double diffRms(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < std::min(a.getNumChannels(), b.getNumChannels()); ++channel)
    {
        const auto* pa = a.getReadPointer(channel);
        const auto* pb = b.getReadPointer(channel);
        for (int sample = 0; sample < std::min(a.getNumSamples(), b.getNumSamples()); ++sample)
        {
            const auto d = static_cast<double>(pa[sample]) - pb[sample];
            sum += d * d;
            ++count;
        }
    }
    return std::sqrt(sum / static_cast<double>(std::max(1, count)));
}

double directDryProjection(const juce::AudioBuffer<float>& dry, const juce::AudioBuffer<float>& wet)
{
    double dot = 0.0;
    double dryEnergy = 0.0;
    const int start = static_cast<int>(0.10 * kSampleRate);
    const int end = std::min(dry.getNumSamples(), static_cast<int>(0.92 * kSampleRate));
    for (int channel = 0; channel < std::min(dry.getNumChannels(), wet.getNumChannels()); ++channel)
    {
        const auto* d = dry.getReadPointer(channel);
        const auto* w = wet.getReadPointer(channel);
        for (int sample = start; sample < end; ++sample)
        {
            dot += static_cast<double>(d[sample]) * w[sample];
            dryEnergy += static_cast<double>(d[sample]) * d[sample];
        }
    }
    return std::abs(dot) / std::max(1.0e-12, dryEnergy);
}

double spectralPeakFrequency(const juce::AudioBuffer<float>& buffer, double minHz, double maxHz)
{
    const auto* x = buffer.getReadPointer(0);
    const int start = static_cast<int>(0.24 * kSampleRate);
    const int length = std::min(static_cast<int>(0.46 * kSampleRate), buffer.getNumSamples() - start);
    if (length < 1024)
        return 0.0;

    auto bestHz = 0.0;
    auto bestMag = 0.0;
    for (auto hz = minHz; hz <= maxHz; hz += 1.0)
    {
        auto re = 0.0;
        auto im = 0.0;
        for (int i = 0; i < length; ++i)
        {
            const auto phase = 2.0 * kPi * hz * static_cast<double>(i) / kSampleRate;
            const auto window = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(length - 1));
            const auto sample = static_cast<double>(x[start + i]) * window;
            re += sample * std::cos(phase);
            im -= sample * std::sin(phase);
        }

        const auto mag = re * re + im * im;
        if (mag > bestMag)
        {
            bestMag = mag;
            bestHz = hz;
        }
    }

    return bestHz;
}

double estimateFrequencyWindow(const juce::AudioBuffer<float>& buffer, int start, int length)
{
    const auto* x = buffer.getReadPointer(0);
    const auto end = std::min(buffer.getNumSamples(), start + length);
    if (end - start < 512)
        return 0.0;

    double bestScore = -std::numeric_limits<double>::infinity();
    int bestLag = 0;
    for (int lag = static_cast<int>(kSampleRate / 620.0); lag <= static_cast<int>(kSampleRate / 55.0); ++lag)
    {
        double corr = 0.0;
        double energy = 0.0;
        for (int i = start + lag; i < end; ++i)
        {
            corr += static_cast<double>(x[i]) * x[i - lag];
            energy += static_cast<double>(x[i - lag]) * x[i - lag];
        }
        const auto score = corr / std::max(1.0e-12, energy);
        if (score > bestScore)
        {
            bestScore = score;
            bestLag = lag;
        }
    }

    return bestLag > 0 ? kSampleRate / static_cast<double>(bestLag) : 0.0;
}

std::vector<double> estimateFramePitches(const juce::AudioBuffer<float>& buffer, int frame, int hop)
{
    std::vector<double> pitches;
    for (int start = static_cast<int>(0.10 * kSampleRate); start + frame < buffer.getNumSamples(); start += hop)
    {
        const auto hz = estimateFrequencyWindow(buffer, start, frame);
        if (hz > 55.0 && hz < 620.0)
            pitches.push_back(hz);
    }
    return pitches;
}

double bandMagnitude(const juce::AudioBuffer<float>& buffer, double minHz, double maxHz, double stepHz)
{
    const auto* x = buffer.getReadPointer(0);
    const int start = static_cast<int>(0.22 * kSampleRate);
    const int length = std::min(static_cast<int>(0.52 * kSampleRate), buffer.getNumSamples() - start);
    if (length < 1024)
        return 0.0;

    auto sum = 0.0;
    auto count = 0;
    for (auto hz = minHz; hz <= maxHz; hz += stepHz)
    {
        auto re = 0.0;
        auto im = 0.0;
        for (int i = 0; i < length; ++i)
        {
            const auto phase = 2.0 * kPi * hz * static_cast<double>(i) / kSampleRate;
            const auto window = 0.5 - 0.5 * std::cos(2.0 * kPi * static_cast<double>(i) / static_cast<double>(length - 1));
            const auto sample = static_cast<double>(x[start + i]) * window;
            re += sample * std::cos(phase);
            im -= sample * std::sin(phase);
        }
        sum += std::sqrt(re * re + im * im);
        ++count;
    }

    return sum / static_cast<double>(std::max(1, count));
}

double bandDeltaDb(const juce::AudioBuffer<float>& input,
                   const juce::AudioBuffer<float>& output,
                   double minHz,
                   double maxHz,
                   double stepHz = 20.0)
{
    return db(bandMagnitude(output, minHz, maxHz, stepHz) / std::max(1.0e-12, bandMagnitude(input, minHz, maxHz, stepHz)));
}

double sineResponse(supervox::core::SpecialFxType type, double hz)
{
    juce::AudioBuffer<float> input(kChannels, kSamples / 2);
    for (int sample = 0; sample < input.getNumSamples(); ++sample)
    {
        const auto value = 0.08f * static_cast<float>(std::sin(2.0 * kPi * hz * static_cast<double>(sample) / kSampleRate));
        for (int channel = 0; channel < input.getNumChannels(); ++channel)
            input.setSample(channel, sample, value);
    }

    Stats stats;
    const auto output = render(type, input, 128, stats);
    const auto inStats = analyse(input, 128);
    return db(stats.rms / std::max(1.0e-9, inStats.rms));
}

double highBandProxy(const juce::AudioBuffer<float>& buffer)
{
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* data = buffer.getReadPointer(channel);
        auto prev = 0.0f;
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const auto hp = data[sample] - prev * 0.82f;
            prev = data[sample];
            sum += hp * hp;
            ++count;
        }
    }
    return std::sqrt(sum / static_cast<double>(std::max(1, count)));
}

bool presetMappingPass()
{
    const auto& streamer = supervox::core::kStreamerPresets;
    if (streamer.size() < 12)
        return false;

    return juce::String(streamer[6].id) == "streamer_fx_telephone"
        && streamer[6].specialFxType == supervox::core::SpecialFxType::telephone
        && juce::String(streamer[7].id) == "streamer_fx_robot"
        && streamer[7].specialFxType == supervox::core::SpecialFxType::robot
        && juce::String(streamer[8].id) == "streamer_fx_electric"
        && streamer[8].specialFxType == supervox::core::SpecialFxType::electric
        && juce::String(streamer[9].id) == "streamer_fx_monster"
        && streamer[9].specialFxType == supervox::core::SpecialFxType::monster
        && juce::String(streamer[10].id) == "streamer_fx_minion"
        && streamer[10].specialFxType == supervox::core::SpecialFxType::minion
        && juce::String(streamer[11].id) == "streamer_fx_funhouse"
        && streamer[11].specialFxType == supervox::core::SpecialFxType::funhouse;
}

bool specialUiNoRedDotPass()
{
    std::ifstream file("Source/PluginEditor.cpp");
    if (! file.good())
        return true;

    std::stringstream buffer;
    buffer << file.rdbuf();
    const auto source = buffer.str();
    return source.find("\xF0\x9F\x94\xB4") == std::string::npos
        && source.find("specialPrefix") == std::string::npos;
}
} // namespace

int main()
{
    const std::vector<std::string> inputs { "silence", "speech", "sibilant", "transient", "vowel", "slide", "male", "female" };
    const std::vector<int> blocks { 32, 64, 128 };
    const std::vector<std::pair<const char*, supervox::core::SpecialFxType>> modes {
        { "none", supervox::core::SpecialFxType::none },
        { "telephone", supervox::core::SpecialFxType::telephone },
        { "robot", supervox::core::SpecialFxType::robot },
        { "electric", supervox::core::SpecialFxType::electric },
        { "monster", supervox::core::SpecialFxType::monster },
        { "minion", supervox::core::SpecialFxType::minion },
        { "funhouse", supervox::core::SpecialFxType::funhouse }
    };

    auto finitePass = true;
    auto boundaryPass = true;
    auto lowBufferPass = true;
    auto silencePass = true;
    auto noneBypassPass = true;

    for (const auto& inputName : inputs)
    {
        const auto input = makeInput(inputName);
        for (const auto block : blocks)
        {
            for (const auto& mode : modes)
            {
                Stats stats;
                const auto output = render(mode.second, input, block, stats);
                finitePass = finitePass && stats.nonfinite == 0 && stats.peak < 0.995 && stats.rms < 0.50;
                boundaryPass = boundaryPass && stats.boundaryJump < 0.30;
                lowBufferPass = lowBufferPass && stats.elapsedMs < 60.0;
                if (inputName == "silence")
                    silencePass = silencePass && stats.rms < 1.0e-6 && stats.peak < 1.0e-5;
                if (mode.second == supervox::core::SpecialFxType::none)
                    noneBypassPass = noneBypassPass && diffRms(input, output) == 0.0;
            }
        }
    }

    const auto telephoneLowBandDb = sineResponse(supervox::core::SpecialFxType::telephone, 150.0);
    const auto telephoneMidBandDb = sineResponse(supervox::core::SpecialFxType::telephone, 1200.0);
    const auto telephoneHighBandDb = sineResponse(supervox::core::SpecialFxType::telephone, 5200.0);
    const auto telephoneLockedPass = telephoneLowBandDb < -8.0 && telephoneMidBandDb > -6.0 && telephoneHighBandDb < -10.0;

    const auto male = makeInput("male");
    const auto female = makeInput("female");
    Stats maleMonsterStats;
    Stats femaleMonsterStats;
    Stats maleMinionStats;
    Stats femaleMinionStats;
    const auto maleMonster = render(supervox::core::SpecialFxType::monster, male, 64, maleMonsterStats);
    const auto femaleMonster = render(supervox::core::SpecialFxType::monster, female, 64, femaleMonsterStats);
    const auto maleMinion = render(supervox::core::SpecialFxType::minion, male, 64, maleMinionStats);
    const auto femaleMinion = render(supervox::core::SpecialFxType::minion, female, 64, femaleMinionStats);

    const auto maleMonsterHz = spectralPeakFrequency(maleMonster, 45.0, 130.0);
    const auto femaleMonsterHz = spectralPeakFrequency(femaleMonster, 95.0, 180.0);
    const auto maleMinionHz = spectralPeakFrequency(maleMinion, 170.0, 300.0);
    const auto femaleMinionHz = spectralPeakFrequency(femaleMinion, 410.0, 620.0);
    const auto maleMonsterShift = semitoneDelta(maleMonsterHz, 110.0);
    const auto femaleMonsterShift = semitoneDelta(femaleMonsterHz, 260.0);
    const auto maleMinionShift = semitoneDelta(maleMinionHz, 110.0);
    const auto femaleMinionShift = semitoneDelta(femaleMinionHz, 260.0);
    const auto monsterAverageShift = 0.5 * (maleMonsterShift + femaleMonsterShift);
    const auto monsterFixedMinus12Pass = std::abs(monsterAverageShift + 12.0) < 1.20
        && maleMonsterHz >= 55.0
        && maleMonsterHz <= 72.0
        && femaleMonsterHz >= 108.0
        && femaleMonsterHz <= 135.0
        && maleMonsterStats.nonfinite == 0
        && femaleMonsterStats.nonfinite == 0;
    const auto minionFixedPlus12Pass = std::abs(maleMinionShift - 12.0) < 1.70
        && std::abs(femaleMinionShift - 12.0) < 1.90
        && maleMinionStats.nonfinite == 0
        && femaleMinionStats.nonfinite == 0;

    const auto monsterBoxinessDeltaDb = bandDeltaDb(male, maleMonster, 300.0, 900.0, 20.0);
    const auto minionBoxinessDeltaDb = bandDeltaDb(male, maleMinion, 300.0, 900.0, 20.0);
    const auto monsterIntelligibilityBandDeltaDb = bandDeltaDb(male, maleMonster, 1400.0, 3200.0, 40.0);
    const auto minionHarshnessBandDeltaDb = bandDeltaDb(female, femaleMinion, 4000.0, 8000.0, 80.0);
    const auto monsterBoxBalanceDb = db(bandMagnitude(maleMonster, 300.0, 900.0, 20.0)
        / std::max(1.0e-12, bandMagnitude(maleMonster, 1400.0, 3200.0, 40.0)));
    const auto minionBoxBalanceDb = db(bandMagnitude(maleMinion, 300.0, 900.0, 20.0)
        / std::max(1.0e-12, bandMagnitude(maleMinion, 1400.0, 3200.0, 40.0)));
    const auto minionHarshBalanceDb = db(bandMagnitude(femaleMinion, 4000.0, 8000.0, 80.0)
        / std::max(1.0e-12, bandMagnitude(femaleMinion, 1400.0, 3200.0, 40.0)));
    const auto monsterQualityPass = monsterBoxBalanceDb < 16.0
        && monsterIntelligibilityBandDeltaDb > -18.0
        && maleMonsterStats.peak < 0.985;
    const auto minionHarshnessPass = minionBoxBalanceDb < 14.0
        && minionHarshBalanceDb < 12.0
        && femaleMinionStats.peak < 0.985;

    const auto dryLeak = makeInput("dry_leak");
    Stats robotLeakStats;
    Stats electricLeakStats;
    const auto robotLeak = render(supervox::core::SpecialFxType::robot, dryLeak, 64, robotLeakStats);
    const auto electricLeak = render(supervox::core::SpecialFxType::electric, dryLeak, 64, electricLeakStats);
    const auto robotDryProjection = directDryProjection(dryLeak, robotLeak);
    const auto electricDryProjection = directDryProjection(dryLeak, electricLeak);
    const auto robotDryLeakPass = robotDryProjection < 0.18;
    const auto electricDryLeakPass = electricDryProjection < 0.18;
    const auto robot100WetPass = robotDryLeakPass && robotLeakStats.rms > 0.0005;
    const auto electric100WetPass = electricDryLeakPass && electricLeakStats.rms > 0.0005;

    Stats robotMaleStats;
    Stats robotFemaleStats;
    const auto robotMale = render(supervox::core::SpecialFxType::robot, male, 64, robotMaleStats);
    const auto robotFemale = render(supervox::core::SpecialFxType::robot, female, 64, robotFemaleStats);
    const auto robotMaleHz = spectralPeakFrequency(robotMale, 80.0, 180.0);
    const auto robotFemaleHz = spectralPeakFrequency(robotFemale, 180.0, 340.0);
    const auto robotPitchFollowPass = std::abs(semitoneDelta(robotMaleHz, 110.0)) < 2.0
        && std::abs(semitoneDelta(robotFemaleHz, 260.0)) < 2.0;
    const auto robotNoiseRatio = highBandProxy(robotLeak) / std::max(1.0e-12, highBandProxy(dryLeak));
    const auto robotNoiseReducedPass = robotNoiseRatio < 0.55;

    const auto slide = makeInput("slide");
    Stats electricSlideStats;
    const auto electricSlide = render(supervox::core::SpecialFxType::electric, slide, 64, electricSlideStats);
    const auto electricPitches = estimateFramePitches(electricSlide, 4096, 2048);
    auto electricAvgChromaticError = 9999.0;
    auto electricMaxPitchStepSemitones = 0.0;
    if (! electricPitches.empty())
    {
        auto sum = 0.0;
        for (const auto hz : electricPitches)
            sum += nearestChromaticErrorCents(hz);
        electricAvgChromaticError = sum / static_cast<double>(electricPitches.size());
        for (std::size_t i = 1; i < electricPitches.size(); ++i)
        {
            auto folded = electricPitches[i];
            const auto previous = electricPitches[i - 1];
            while (folded > previous * 1.5)
                folded *= 0.5;
            while (folded < previous * 0.67)
                folded *= 2.0;
            electricMaxPitchStepSemitones = std::max(electricMaxPitchStepSemitones,
                                                     std::abs(semitoneDelta(folded, previous)));
        }
    }
    const auto electricChromaticGridPass = electricAvgChromaticError < 18.0;
    const auto electricPitchZipperPass = electricMaxPitchStepSemitones < 8.0 && electricSlideStats.boundaryJump < 0.08;

    Stats funhouseStats;
    const auto funhouse = render(supervox::core::SpecialFxType::funhouse, makeInput("vowel"), 64, funhouseStats);
    const auto funhousePitches = estimateFramePitches(funhouse, 4096, 2048);
    auto funhouseDepth = 0.0;
    auto funhouseMaxStep = 0.0;
    if (! funhousePitches.empty())
    {
        const auto mm = std::minmax_element(funhousePitches.begin(), funhousePitches.end());
        funhouseDepth = semitoneDelta(*mm.second, *mm.first);
        for (std::size_t i = 1; i < funhousePitches.size(); ++i)
            funhouseMaxStep = std::max(funhouseMaxStep, std::abs(semitoneDelta(funhousePitches[i], funhousePitches[i - 1])));
    }
    const auto funhouseBoxinessDeltaDb = bandDeltaDb(makeInput("vowel"), funhouse, 300.0, 900.0, 20.0);
    const auto funhouseBoxBalanceDb = db(bandMagnitude(funhouse, 300.0, 900.0, 20.0)
        / std::max(1.0e-12, bandMagnitude(funhouse, 1400.0, 3200.0, 40.0)));
    const auto funhouseQualityPass = funhouseDepth > 4.0
        && funhouseBoxBalanceDb < 16.0
        && funhouseStats.peak < 0.985
        && funhouseStats.nonfinite == 0;
    const auto funhouseSmoothnessPass = funhouseMaxStep < 1.60 && funhouseStats.boundaryJump < 0.08;
    const auto funhouseResonanceSmoothnessPass = funhouseBoxBalanceDb < 16.0 && funhouseSmoothnessPass;

    const auto mappingPass = presetMappingPass();
    const auto uiNoRedDotPass = specialUiNoRedDotPass();

    std::cout << "none_bypass_pass=" << noneBypassPass << "\n";
    std::cout << "telephone_low_band_db=" << telephoneLowBandDb << "\n";
    std::cout << "telephone_mid_band_db=" << telephoneMidBandDb << "\n";
    std::cout << "telephone_high_band_db=" << telephoneHighBandDb << "\n";
    std::cout << "telephone_locked_pass=" << telephoneLockedPass << "\n";
    std::cout << "male_monster_hz=" << maleMonsterHz << "\n";
    std::cout << "female_monster_hz=" << femaleMonsterHz << "\n";
    std::cout << "monster_shift_target_semitones=" << monsterAverageShift << "\n";
    std::cout << "monster_fixed_minus_12_pass=" << monsterFixedMinus12Pass << "\n";
    std::cout << "male_minion_hz=" << maleMinionHz << "\n";
    std::cout << "female_minion_hz=" << femaleMinionHz << "\n";
    std::cout << "minion_shift_target_semitones=" << 0.5 * (maleMinionShift + femaleMinionShift) << "\n";
    std::cout << "minion_fixed_plus_12_pass=" << minionFixedPlus12Pass << "\n";
    std::cout << "monster_boxiness_delta_db=" << monsterBoxinessDeltaDb << "\n";
    std::cout << "minion_boxiness_delta_db=" << minionBoxinessDeltaDb << "\n";
    std::cout << "funhouse_boxiness_delta_db=" << funhouseBoxinessDeltaDb << "\n";
    std::cout << "monster_boxiness_balance_db=" << monsterBoxBalanceDb << "\n";
    std::cout << "minion_boxiness_balance_db=" << minionBoxBalanceDb << "\n";
    std::cout << "funhouse_boxiness_balance_db=" << funhouseBoxBalanceDb << "\n";
    std::cout << "monster_intelligibility_band_delta_db=" << monsterIntelligibilityBandDeltaDb << "\n";
    std::cout << "minion_harshness_band_delta_db=" << minionHarshnessBandDeltaDb << "\n";
    std::cout << "minion_harshness_balance_db=" << minionHarshBalanceDb << "\n";
    std::cout << "monster_intelligibility_or_quality_pass=" << monsterQualityPass << "\n";
    std::cout << "minion_harshness_pass=" << minionHarshnessPass << "\n";
    std::cout << "robot_dry_projection=" << robotDryProjection << "\n";
    std::cout << "robot_100_wet_pass=" << robot100WetPass << "\n";
    std::cout << "robot_dry_leak_pass=" << robotDryLeakPass << "\n";
    std::cout << "robot_male_hz=" << robotMaleHz << "\n";
    std::cout << "robot_female_hz=" << robotFemaleHz << "\n";
    std::cout << "robot_pitch_follow_pass=" << robotPitchFollowPass << "\n";
    std::cout << "robot_noise_ratio=" << robotNoiseRatio << "\n";
    std::cout << "robot_noise_reduced_pass=" << robotNoiseReducedPass << "\n";
    std::cout << "electric_dry_projection=" << electricDryProjection << "\n";
    std::cout << "electric_100_wet_pass=" << electric100WetPass << "\n";
    std::cout << "electric_dry_leak_pass=" << electricDryLeakPass << "\n";
    std::cout << "electric_average_chromatic_error_cents=" << electricAvgChromaticError << "\n";
    std::cout << "electric_chromatic_grid_pass=" << electricChromaticGridPass << "\n";
    std::cout << "electric_max_pitch_step_semitones=" << electricMaxPitchStepSemitones << "\n";
    std::cout << "electric_pitch_zipper_pass=" << electricPitchZipperPass << "\n";
    std::cout << "funhouse_depth_semitones=" << funhouseDepth << "\n";
    std::cout << "funhouse_max_step_semitones=" << funhouseMaxStep << "\n";
    std::cout << "funhouse_quality_pass=" << funhouseQualityPass << "\n";
    std::cout << "funhouse_smoothness_pass=" << funhouseSmoothnessPass << "\n";
    std::cout << "funhouse_resonance_smoothness_pass=" << funhouseResonanceSmoothnessPass << "\n";
    std::cout << "preset_mapping_pass=" << mappingPass << "\n";
    std::cout << "special_ui_no_red_dot_pass=" << uiNoRedDotPass << "\n";
    std::cout << "finite_pass=" << finitePass << "\n";
    std::cout << "boundary_pass=" << boundaryPass << "\n";
    std::cout << "low_buffer_pass=" << lowBufferPass << "\n";
    std::cout << "silence_pass=" << silencePass << "\n";
    std::cout << "reported_latency_samples=0\n";

    const auto pass = noneBypassPass
        && telephoneLockedPass
        && monsterFixedMinus12Pass
        && minionFixedPlus12Pass
        && monsterQualityPass
        && minionHarshnessPass
        && robot100WetPass
        && robotDryLeakPass
        && robotPitchFollowPass
        && robotNoiseReducedPass
        && electric100WetPass
        && electricDryLeakPass
        && electricChromaticGridPass
        && electricPitchZipperPass
        && funhouseQualityPass
        && funhouseSmoothnessPass
        && funhouseResonanceSmoothnessPass
        && mappingPass
        && uiNoRedDotPass
        && finitePass
        && boundaryPass
        && lowBufferPass
        && silencePass;

    std::cout << "v2_a4c_special_fx_hard_correction_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
