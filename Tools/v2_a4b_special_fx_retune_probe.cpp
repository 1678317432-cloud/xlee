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
        double e0 = 0.0;
        double e1 = 0.0;
        for (int i = start + lag; i < end; ++i)
        {
            corr += static_cast<double>(x[i]) * x[i - lag];
            e0 += static_cast<double>(x[i]) * x[i];
            e1 += static_cast<double>(x[i - lag]) * x[i - lag];
        }
        const auto score = corr / std::sqrt(std::max(1.0e-14, e0 * e1));
        if (score > bestScore)
        {
            bestScore = score;
            bestLag = lag;
        }
    }

    return bestLag > 0 ? kSampleRate / static_cast<double>(bestLag) : 0.0;
}

double estimateDominantFrequency(const juce::AudioBuffer<float>& buffer)
{
    return estimateFrequencyWindow(buffer, static_cast<int>(0.24 * kSampleRate), static_cast<int>(0.52 * kSampleRate));
}

double spectralPeakFrequency(const juce::AudioBuffer<float>& buffer, double minHz, double maxHz)
{
    const auto* x = buffer.getReadPointer(0);
    const auto start = static_cast<int>(0.24 * kSampleRate);
    const auto length = std::min(static_cast<int>(0.46 * kSampleRate), buffer.getNumSamples() - start);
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

std::vector<double> estimateFramePitches(const juce::AudioBuffer<float>& buffer, int frameSamples, int hopSamples)
{
    std::vector<double> pitches;
    for (int start = static_cast<int>(0.10 * kSampleRate); start + frameSamples < buffer.getNumSamples(); start += hopSamples)
    {
        const auto hz = estimateFrequencyWindow(buffer, start, frameSamples);
        if (hz > 45.0 && hz < 700.0)
            pitches.push_back(hz);
    }
    return pitches;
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

bool mappingAndCopyPass()
{
    const auto& streamer = supervox::core::kStreamerPresets;
    if (streamer.size() < 12)
        return false;

    const auto specialBase = 6;
    const std::array<supervox::core::SpecialFxType, 6> expected {
        supervox::core::SpecialFxType::telephone,
        supervox::core::SpecialFxType::robot,
        supervox::core::SpecialFxType::electric,
        supervox::core::SpecialFxType::monster,
        supervox::core::SpecialFxType::minion,
        supervox::core::SpecialFxType::funhouse
    };
    const std::array<const char*, 6> ids {
        "streamer_fx_telephone",
        "streamer_fx_robot",
        "streamer_fx_electric",
        "streamer_fx_monster",
        "streamer_fx_minion",
        "streamer_fx_funhouse"
    };

    auto ok = true;
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        const auto& preset = streamer[static_cast<std::size_t>(specialBase) + i];
        ok = ok
            && juce::String(preset.id) == ids[i]
            && preset.presetCategory == supervox::core::PresetCategory::specialFx
            && preset.specialFxType == expected[i]
            && preset.uiColorHint == supervox::core::PresetUiColorHint::red
            && juce::String(preset.descriptionEn).isNotEmpty()
            && ! juce::String(preset.descriptionEn).containsIgnoreCase("placeholder");
    }

    ok = ok && juce::String(streamer[7].descriptionEn).containsIgnoreCase("talkbox");
    ok = ok && juce::String(streamer[8].descriptionEn).containsIgnoreCase("Auto-Tune");
    ok = ok && juce::String(juce::CharPointer_UTF8(streamer[11].displayNameCn))
        == juce::String(juce::CharPointer_UTF8(reinterpret_cast<const char*>(u8"哈哈镜")));
    return ok;
}
} // namespace

int main()
{
    const std::vector<std::string> inputs { "silence", "speech", "sibilant", "transient", "vowel", "slide", "male", "female" };
    const std::vector<int> blocks { 32, 64, 128 };
    const std::vector<std::pair<const char*, supervox::core::SpecialFxType>> modes {
        { "telephone", supervox::core::SpecialFxType::telephone },
        { "robot", supervox::core::SpecialFxType::robot },
        { "electric", supervox::core::SpecialFxType::electric },
        { "monster", supervox::core::SpecialFxType::monster },
        { "minion", supervox::core::SpecialFxType::minion },
        { "funhouse", supervox::core::SpecialFxType::funhouse }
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
            Stats noneStats;
            const auto none = render(supervox::core::SpecialFxType::none, input, block, noneStats);
            noneBypassPass = noneBypassPass && diffRms(input, none) == 0.0;

            for (const auto& mode : modes)
            {
                Stats stats;
                const auto output = render(mode.second, input, block, stats);
                juce::ignoreUnused(output);
                finitePass = finitePass && stats.nonfinite == 0;
                levelPass = levelPass && stats.peak < 0.985 && stats.rms < 0.50;
                boundaryPass = boundaryPass && stats.boundaryJump < 0.18 && stats.maxJump < 0.48;
                timingPass = timingPass && stats.elapsedMs < 70.0;
                if (inputName == "silence")
                    silencePass = silencePass && stats.rms < 1.0e-6 && stats.peak < 1.0e-5;
            }
        }
    }

    const auto telephoneLowDb = sineResponse(supervox::core::SpecialFxType::telephone, 150.0);
    const auto telephoneMidDb = sineResponse(supervox::core::SpecialFxType::telephone, 1200.0);
    const auto telephoneHighDb = sineResponse(supervox::core::SpecialFxType::telephone, 5200.0);
    const auto telephoneLockedPass = telephoneLowDb < -8.0 && telephoneMidDb > 5.5 && telephoneHighDb < -10.0;

    const auto speech = makeInput("speech");
    Stats robotStats;
    const auto robot = render(supervox::core::SpecialFxType::robot, speech, 64, robotStats);
    const auto robotDelta = diffRms(speech, robot);
    const auto robotHighRatio = highBandProxy(robot) / std::max(1.0e-9, highBandProxy(speech));
    const auto robotHz = estimateDominantFrequency(robot);
    const auto robotPass = robotDelta > 0.025
        && robotStats.rms > 0.006
        && robotHighRatio < 1.02
        && robotHz > 75.0
        && robotHz < 260.0
        && robotStats.nonfinite == 0;

    const auto slide = makeInput("slide");
    Stats electricStats;
    const auto electric = render(supervox::core::SpecialFxType::electric, slide, 64, electricStats);
    const auto electricDelta = diffRms(slide, electric);
    const auto electricPitches = estimateFramePitches(electric, 4096, 2048);
    double averageChromaticError = 999.0;
    double maxElectricStep = 0.0;
    if (! electricPitches.empty())
    {
        double sumError = 0.0;
        for (std::size_t i = 0; i < electricPitches.size(); ++i)
        {
            sumError += nearestChromaticErrorCents(electricPitches[i]);
            if (i > 0)
                maxElectricStep = std::max(maxElectricStep, std::abs(12.0 * std::log2(electricPitches[i] / electricPitches[i - 1])));
        }
        averageChromaticError = sumError / static_cast<double>(electricPitches.size());
    }
    const auto electricPass = electricDelta > 0.065
        && averageChromaticError < 42.0
        && maxElectricStep < 4.2
        && electricStats.boundaryJump < 0.18
        && electricStats.nonfinite == 0;

    const auto male = makeInput("male");
    const auto female = makeInput("female");
    Stats maleMonsterStats;
    Stats femaleMonsterStats;
    const auto maleMonster = render(supervox::core::SpecialFxType::monster, male, 64, maleMonsterStats);
    const auto femaleMonster = render(supervox::core::SpecialFxType::monster, female, 64, femaleMonsterStats);
    const auto maleMonsterHz = estimateDominantFrequency(maleMonster);
    const auto femaleMonsterHz = estimateDominantFrequency(femaleMonster);
    const auto maleMonsterRatio = maleMonsterHz / 110.0;
    const auto femaleMonsterRatio = femaleMonsterHz / 260.0;
    const auto monsterPass = maleMonsterHz > 62.0
        && maleMonsterHz < 105.0
        && femaleMonsterHz < 155.0
        && femaleMonsterRatio < maleMonsterRatio - 0.08
        && maleMonsterStats.nonfinite == 0
        && femaleMonsterStats.nonfinite == 0;

    Stats maleMinionStats;
    Stats femaleMinionStats;
    const auto maleMinion = render(supervox::core::SpecialFxType::minion, male, 64, maleMinionStats);
    const auto femaleMinion = render(supervox::core::SpecialFxType::minion, female, 64, femaleMinionStats);
    const auto maleMinionHz = spectralPeakFrequency(maleMinion, 120.0, 360.0);
    const auto femaleMinionHz = spectralPeakFrequency(femaleMinion, 260.0, 620.0);
    const auto maleMinionRatio = maleMinionHz / 110.0;
    const auto femaleMinionRatio = femaleMinionHz / 260.0;
    const auto minionPass = maleMinionHz > 172.0
        && femaleMinionHz > 340.0
        && femaleMinionHz < 520.0
        && maleMinionRatio > femaleMinionRatio + 0.10
        && maleMinionStats.nonfinite == 0
        && femaleMinionStats.nonfinite == 0;

    Stats funhouseStats;
    const auto funhouse = render(supervox::core::SpecialFxType::funhouse, makeInput("vowel"), 64, funhouseStats);
    const auto funhousePitches = estimateFramePitches(funhouse, 4096, 2048);
    auto funhouseDepth = 0.0;
    auto funhouseMaxStep = 0.0;
    if (funhousePitches.size() >= 4)
    {
        const auto [lo, hi] = std::minmax_element(funhousePitches.begin(), funhousePitches.end());
        funhouseDepth = 12.0 * std::log2(*hi / *lo);
        for (std::size_t i = 1; i < funhousePitches.size(); ++i)
            funhouseMaxStep = std::max(funhouseMaxStep, std::abs(12.0 * std::log2(funhousePitches[i] / funhousePitches[i - 1])));
    }
    const auto funhousePass = funhouseDepth > 4.5
        && funhouseMaxStep < 3.8
        && funhouseStats.boundaryJump < 0.18
        && funhouseStats.nonfinite == 0;

    const auto mappingPass = mappingAndCopyPass();

    std::cout << "preset_mapping_and_copy_pass=" << mappingPass << "\n";
    std::cout << "none_bypass_pass=" << noneBypassPass << "\n";
    std::cout << "finite_pass=" << finitePass << "\n";
    std::cout << "level_pass=" << levelPass << "\n";
    std::cout << "boundary_pass=" << boundaryPass << "\n";
    std::cout << "silence_pass=" << silencePass << "\n";
    std::cout << "timing_pass=" << timingPass << "\n";
    std::cout << "telephone_low_db=" << telephoneLowDb << "\n";
    std::cout << "telephone_mid_db=" << telephoneMidDb << "\n";
    std::cout << "telephone_high_db=" << telephoneHighDb << "\n";
    std::cout << "telephone_locked_pass=" << telephoneLockedPass << "\n";
    std::cout << "robot_delta_rms=" << robotDelta << "\n";
    std::cout << "robot_high_ratio=" << robotHighRatio << "\n";
    std::cout << "robot_estimated_hz=" << robotHz << "\n";
    std::cout << "robot_retune_pass=" << robotPass << "\n";
    std::cout << "electric_delta_rms=" << electricDelta << "\n";
    std::cout << "electric_average_chromatic_error_cents=" << averageChromaticError << "\n";
    std::cout << "electric_max_pitch_step_semitones=" << maxElectricStep << "\n";
    std::cout << "electric_retune_pass=" << electricPass << "\n";
    std::cout << "male_monster_hz=" << maleMonsterHz << "\n";
    std::cout << "female_monster_hz=" << femaleMonsterHz << "\n";
    std::cout << "male_monster_ratio=" << maleMonsterRatio << "\n";
    std::cout << "female_monster_ratio=" << femaleMonsterRatio << "\n";
    std::cout << "monster_adaptive_pass=" << monsterPass << "\n";
    std::cout << "male_minion_hz=" << maleMinionHz << "\n";
    std::cout << "female_minion_hz=" << femaleMinionHz << "\n";
    std::cout << "male_minion_ratio=" << maleMinionRatio << "\n";
    std::cout << "female_minion_ratio=" << femaleMinionRatio << "\n";
    std::cout << "minion_adaptive_pass=" << minionPass << "\n";
    std::cout << "funhouse_depth_semitones=" << funhouseDepth << "\n";
    std::cout << "funhouse_max_step_semitones=" << funhouseMaxStep << "\n";
    std::cout << "funhouse_pass=" << funhousePass << "\n";
    std::cout << "reported_latency_samples=0\n";

    const auto pass = mappingPass
        && noneBypassPass
        && finitePass
        && levelPass
        && boundaryPass
        && silencePass
        && timingPass
        && telephoneLockedPass
        && robotPass
        && electricPass
        && monsterPass
        && minionPass
        && funhousePass;

    std::cout << "v2_a4b_special_fx_retune_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
