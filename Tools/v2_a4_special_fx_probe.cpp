#include "Core/SpecialFxTypes.h"
#include "Core/SuperVoxPreset.h"
#include "DSP/SpecialFxProcessor.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace
{
constexpr double kSampleRate = 48000.0;
constexpr int kChannels = 2;
constexpr int kSamples = 48000;
constexpr double kPi = 3.1415926535897932384626433832795;

struct RenderStats
{
    double rms = 0.0;
    double peak = 0.0;
    double maxJump = 0.0;
    double boundaryJump = 0.0;
    int nonfinite = 0;
    double elapsedMs = 0.0;
};

double db(double value)
{
    return 20.0 * std::log10(std::max(value, 1.0e-12));
}

void fillSilence(juce::AudioBuffer<float>& buffer)
{
    buffer.clear();
}

void fillVowel(juce::AudioBuffer<float>& buffer, double fundamental)
{
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto t = static_cast<double>(sample) / kSampleRate;
        const auto env = std::min(1.0, static_cast<double>(sample) / (0.02 * kSampleRate));
        auto value = 0.0;
        value += std::sin(2.0 * kPi * fundamental * t) * 0.090;
        value += std::sin(2.0 * kPi * fundamental * 2.0 * t) * 0.036;
        value += std::sin(2.0 * kPi * fundamental * 3.0 * t) * 0.022;
        value += std::sin(2.0 * kPi * 1250.0 * t) * 0.012;
        value += std::sin(2.0 * kPi * 2400.0 * t) * 0.008;
        value *= env;
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }
}

void fillSpeechLike(juce::AudioBuffer<float>& buffer)
{
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto t = static_cast<double>(sample) / kSampleRate;
        const auto syllable = 0.55 + 0.45 * std::sin(2.0 * kPi * 4.4 * t);
        const auto vibrato = 1.0 + 0.025 * std::sin(2.0 * kPi * 5.7 * t);
        const auto f0 = 150.0 * vibrato;
        auto value = 0.0;
        value += std::sin(2.0 * kPi * f0 * t) * 0.065;
        value += std::sin(2.0 * kPi * f0 * 2.0 * t) * 0.034;
        value += std::sin(2.0 * kPi * f0 * 3.0 * t) * 0.020;
        value += std::sin(2.0 * kPi * 900.0 * t) * 0.012;
        value += std::sin(2.0 * kPi * 2100.0 * t) * 0.010;
        value *= syllable;
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }
}

void fillSibilant(juce::AudioBuffer<float>& buffer)
{
    std::uint32_t seed = 0x12345678u;
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        seed = seed * 1664525u + 1013904223u;
        const auto noise = (static_cast<int>((seed >> 8) & 0xffffu) / 32768.0 - 1.0);
        const auto t = static_cast<double>(sample) / kSampleRate;
        const auto burst = (t > 0.12 && t < 0.38) ? std::sin(kPi * (t - 0.12) / 0.26) : 0.0;
        const auto tone = std::sin(2.0 * kPi * 6100.0 * t) * 0.030 + std::sin(2.0 * kPi * 9300.0 * t) * 0.018;
        const auto body = std::sin(2.0 * kPi * 180.0 * t) * 0.025;
        const auto value = body + burst * (tone + noise * 0.028);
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
        for (int event = 0; event < 5; ++event)
        {
            const auto start = 3000 + event * 7600;
            const auto n = sample - start;
            if (n >= 0 && n < 120)
                value += std::exp(-static_cast<double>(n) / 18.0) * std::sin(2.0 * kPi * 2600.0 * static_cast<double>(n) / kSampleRate) * 0.16;
        }

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }
}

juce::AudioBuffer<float> makeInput(const std::string& name)
{
    juce::AudioBuffer<float> buffer(kChannels, kSamples);
    if (name == "silence")
        fillSilence(buffer);
    else if (name == "sibilant")
        fillSibilant(buffer);
    else if (name == "transient")
        fillTransient(buffer);
    else if (name == "male")
        fillVowel(buffer, 110.0);
    else if (name == "female")
        fillVowel(buffer, 260.0);
    else if (name == "vowel")
        fillVowel(buffer, 180.0);
    else
        fillSpeechLike(buffer);
    return buffer;
}

RenderStats analyse(const juce::AudioBuffer<float>& buffer, int blockSize)
{
    RenderStats stats;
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
                                RenderStats& stats)
{
    supervox::dsp::SpecialFxProcessor fx;
    fx.prepare({ kSampleRate, static_cast<juce::uint32>(blockSize), kChannels });
    fx.reset();

    juce::AudioBuffer<float> output(input.getNumChannels(), input.getNumSamples());
    output.makeCopyOf(input);
    auto start = std::chrono::high_resolution_clock::now();
    for (int pos = 0; pos < output.getNumSamples(); pos += blockSize)
    {
        const auto todo = std::min(blockSize, output.getNumSamples() - pos);
        juce::AudioBuffer<float> block(output.getArrayOfWritePointers(), output.getNumChannels(), pos, todo);
        fx.process(block, type);
    }
    auto stop = std::chrono::high_resolution_clock::now();
    stats = analyse(output, blockSize);
    stats.elapsedMs = std::chrono::duration<double, std::milli>(stop - start).count();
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

double sineResponse(supervox::core::SpecialFxType type, double hz)
{
    juce::AudioBuffer<float> input(kChannels, kSamples / 2);
    for (int sample = 0; sample < input.getNumSamples(); ++sample)
    {
        const auto value = 0.08f * static_cast<float>(std::sin(2.0 * kPi * hz * static_cast<double>(sample) / kSampleRate));
        for (int channel = 0; channel < input.getNumChannels(); ++channel)
            input.setSample(channel, sample, value);
    }

    RenderStats stats;
    const auto output = render(type, input, 128, stats);
    const auto inStats = analyse(input, 128);
    return db(stats.rms / std::max(1.0e-9, inStats.rms));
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
    if (streamer.size() < 11)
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
        && streamer[6].uiColorHint == supervox::core::PresetUiColorHint::red
        && streamer[7].uiColorHint == supervox::core::PresetUiColorHint::red
        && streamer[8].uiColorHint == supervox::core::PresetUiColorHint::red
        && streamer[9].uiColorHint == supervox::core::PresetUiColorHint::red
        && streamer[10].uiColorHint == supervox::core::PresetUiColorHint::red;
}
} // namespace

int main()
{
    const std::vector<std::string> inputs { "silence", "speech", "sibilant", "transient", "vowel" };
    const std::vector<int> blocks { 32, 64, 128, 256 };
    const std::vector<std::pair<const char*, supervox::core::SpecialFxType>> modes {
        { "telephone", supervox::core::SpecialFxType::telephone },
        { "electric", supervox::core::SpecialFxType::electric },
        { "minion", supervox::core::SpecialFxType::minion },
        { "monster", supervox::core::SpecialFxType::monster },
        { "robot", supervox::core::SpecialFxType::robot }
    };

    auto finitePass = true;
    auto levelPass = true;
    auto boundaryPass = true;
    auto silencePass = true;
    auto timingPass = true;
    auto noneBypassPass = true;

    for (const auto& inputName : inputs)
    {
        const auto input = makeInput(inputName);
        for (const auto block : blocks)
        {
            RenderStats noneStats;
            const auto none = render(supervox::core::SpecialFxType::none, input, block, noneStats);
            noneBypassPass = noneBypassPass && diffRms(input, none) == 0.0;
            for (const auto& mode : modes)
            {
                RenderStats stats;
                const auto output = render(mode.second, input, block, stats);
                juce::ignoreUnused(output);
                finitePass = finitePass && stats.nonfinite == 0;
                levelPass = levelPass && stats.peak < 0.985 && stats.rms < 0.45;
                boundaryPass = boundaryPass && stats.boundaryJump < 0.30;
                timingPass = timingPass && stats.elapsedMs < 55.0;
                if (inputName == "silence")
                    silencePass = silencePass && stats.rms < 1.0e-6 && stats.peak < 1.0e-5;

                std::cout << mode.first << "_" << inputName << "_block" << block
                          << "_rms=" << stats.rms
                          << " peak=" << stats.peak
                          << " boundary_jump=" << stats.boundaryJump
                          << " nonfinite=" << stats.nonfinite
                          << " elapsed_ms=" << stats.elapsedMs << "\n";
            }
        }
    }

    const auto telephoneLowDb = sineResponse(supervox::core::SpecialFxType::telephone, 150.0);
    const auto telephoneMidDb = sineResponse(supervox::core::SpecialFxType::telephone, 1200.0);
    const auto telephoneHighDb = sineResponse(supervox::core::SpecialFxType::telephone, 5200.0);
    const auto telephonePass = telephoneLowDb < -8.0 && telephoneMidDb > -6.0 && telephoneHighDb < -10.0;

    const auto vowel = makeInput("vowel");
    RenderStats electricStats;
    const auto electric = render(supervox::core::SpecialFxType::electric, vowel, 64, electricStats);
    const auto electricDelta = diffRms(vowel, electric);
    const auto electricHighRatio = highBandProxy(electric) / std::max(1.0e-9, highBandProxy(vowel));
    const auto electricPass = electricDelta > 0.014 && electricHighRatio > 1.10 && electricStats.nonfinite == 0;

    RenderStats maleMinionStats;
    RenderStats femaleMinionStats;
    const auto maleMinion = render(supervox::core::SpecialFxType::minion, makeInput("male"), 64, maleMinionStats);
    const auto femaleMinion = render(supervox::core::SpecialFxType::minion, makeInput("female"), 64, femaleMinionStats);
    const auto maleMinionHz = spectralPeakFrequency(maleMinion, 120.0, 360.0);
    const auto femaleMinionHz = spectralPeakFrequency(femaleMinion, 260.0, 620.0);
    const auto maleMinionRatio = maleMinionHz / 110.0;
    const auto femaleMinionRatio = femaleMinionHz / 260.0;
    const auto minionPass = maleMinionHz > 172.0
        && femaleMinionHz > 340.0
        && femaleMinionHz < 520.0
        && maleMinionRatio > femaleMinionRatio + 0.10
        && maleMinionStats.nonfinite == 0
        && femaleMinionStats.nonfinite == 0
        && maleMinionStats.peak < 0.985
        && femaleMinionStats.peak < 0.985;

    RenderStats monsterStats;
    const auto monster = render(supervox::core::SpecialFxType::monster, vowel, 64, monsterStats);
    const auto monsterHz = spectralPeakFrequency(monster, 60.0, 180.0);
    const auto monsterPass = monsterHz > 75.0 && monsterHz < 150.0 && monsterStats.nonfinite == 0 && monsterStats.peak < 0.985;

    RenderStats robotStats;
    const auto robot = render(supervox::core::SpecialFxType::robot, makeInput("speech"), 64, robotStats);
    const auto robotDelta = diffRms(makeInput("speech"), robot);
    const auto robotHighRatio = highBandProxy(robot) / std::max(1.0e-9, highBandProxy(makeInput("speech")));
    const auto robotPass = robotDelta > 0.025 && robotHighRatio > 0.70 && robotStats.rms > 0.006 && robotStats.nonfinite == 0;

    const auto mappingPass = presetMappingPass();

    std::cout << "preset_mapping_pass=" << mappingPass << "\n";
    std::cout << "none_bypass_pass=" << noneBypassPass << "\n";
    std::cout << "finite_pass=" << finitePass << "\n";
    std::cout << "level_pass=" << levelPass << "\n";
    std::cout << "boundary_pass=" << boundaryPass << "\n";
    std::cout << "silence_pass=" << silencePass << "\n";
    std::cout << "timing_pass=" << timingPass << "\n";
    std::cout << "telephone_low_db=" << telephoneLowDb << "\n";
    std::cout << "telephone_mid_db=" << telephoneMidDb << "\n";
    std::cout << "telephone_high_db=" << telephoneHighDb << "\n";
    std::cout << "telephone_pass=" << telephonePass << "\n";
    std::cout << "electric_delta_rms=" << electricDelta << "\n";
    std::cout << "electric_high_ratio=" << electricHighRatio << "\n";
    std::cout << "electric_pass=" << electricPass << "\n";
    std::cout << "male_minion_hz=" << maleMinionHz << "\n";
    std::cout << "female_minion_hz=" << femaleMinionHz << "\n";
    std::cout << "male_minion_ratio=" << maleMinionRatio << "\n";
    std::cout << "female_minion_ratio=" << femaleMinionRatio << "\n";
    std::cout << "minion_pass=" << minionPass << "\n";
    std::cout << "monster_estimated_hz=" << monsterHz << "\n";
    std::cout << "monster_pass=" << monsterPass << "\n";
    std::cout << "robot_delta_rms=" << robotDelta << "\n";
    std::cout << "robot_high_ratio=" << robotHighRatio << "\n";
    std::cout << "robot_pass=" << robotPass << "\n";
    std::cout << "reported_latency_samples=0\n";

    const auto pass = mappingPass
        && noneBypassPass
        && finitePass
        && levelPass
        && boundaryPass
        && silencePass
        && timingPass
        && telephonePass
        && electricPass
        && minionPass
        && monsterPass
        && robotPass;

    std::cout << "v2_a4_special_fx_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
