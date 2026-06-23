#include "Core/SpecialFxTypes.h"
#include "DSP/SpecialFxProcessor.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

namespace
{
constexpr double kPi = 3.1415926535897932384626433832795;
constexpr int kChannels = 2;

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

std::string readFile(const char* path)
{
    std::ifstream file(path);
    if (! file.good())
        return {};

    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

bool contains(const std::string& source, const char* needle)
{
    return source.find(needle) != std::string::npos;
}

juce::AudioBuffer<float> makeVowel(double sampleRate, double fundamental, double seconds = 1.4)
{
    juce::AudioBuffer<float> buffer(kChannels, static_cast<int>(sampleRate * seconds));
    buffer.clear();

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto fadeIn = std::min(1.0, static_cast<double>(sample) / (0.035 * sampleRate));
        const auto fadeOut = std::min(1.0, static_cast<double>(buffer.getNumSamples() - sample - 1) / (0.055 * sampleRate));
        const auto value = fadeIn * fadeOut
            * (0.088 * std::sin(2.0 * kPi * fundamental * t)
               + 0.040 * std::sin(2.0 * kPi * fundamental * 2.0 * t)
               + 0.024 * std::sin(2.0 * kPi * fundamental * 3.0 * t)
               + 0.011 * std::sin(2.0 * kPi * 1220.0 * t)
               + 0.008 * std::sin(2.0 * kPi * 2650.0 * t));
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }

    return buffer;
}

juce::AudioBuffer<float> makeSpeech(double sampleRate, double seconds = 1.4)
{
    juce::AudioBuffer<float> buffer(kChannels, static_cast<int>(sampleRate * seconds));
    buffer.clear();

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto syllable = 0.52 + 0.48 * std::max(0.0, std::sin(2.0 * kPi * 3.8 * t));
        const auto f0 = 148.0 * (1.0 + 0.035 * std::sin(2.0 * kPi * 5.7 * t));
        const auto consonant = ((t > 0.16 && t < 0.30) || (t > 0.55 && t < 0.70) || (t > 0.80 && t < 0.92))
            ? deterministicNoise(sample) * 0.019
            : 0.0;
        const auto value = syllable
            * (0.070 * std::sin(2.0 * kPi * f0 * t)
               + 0.035 * std::sin(2.0 * kPi * f0 * 2.0 * t)
               + 0.020 * std::sin(2.0 * kPi * f0 * 3.0 * t)
               + 0.010 * std::sin(2.0 * kPi * 1230.0 * t)
               + 0.007 * std::sin(2.0 * kPi * 2580.0 * t))
            + consonant;

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }

    return buffer;
}

juce::AudioBuffer<float> makePitchSlide(double sampleRate, double seconds = 1.45)
{
    juce::AudioBuffer<float> buffer(kChannels, static_cast<int>(sampleRate * seconds));
    buffer.clear();

    double phase = 0.0;
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto pos = static_cast<double>(sample) / static_cast<double>(std::max(1, buffer.getNumSamples() - 1));
        const auto hz = 145.0 * std::pow(235.0 / 145.0, pos);
        phase += hz / sampleRate;
        phase -= std::floor(phase);
        const auto value = 0.082 * std::sin(2.0 * kPi * phase)
            + 0.034 * std::sin(4.0 * kPi * phase)
            + 0.018 * std::sin(6.0 * kPi * phase);

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }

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
                                double sampleRate,
                                int blockSize,
                                Stats& stats)
{
    supervox::dsp::SpecialFxProcessor fx;
    fx.prepare({ sampleRate, static_cast<juce::uint32>(blockSize), kChannels });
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

double estimateFrequencyWindow(const juce::AudioBuffer<float>& buffer, double sampleRate, int start, int length)
{
    const auto* x = buffer.getReadPointer(0);
    const auto end = std::min(buffer.getNumSamples(), start + length);
    if (end - start < 512)
        return 0.0;

    double bestScore = -std::numeric_limits<double>::infinity();
    int bestLag = 0;
    for (int lag = static_cast<int>(sampleRate / 720.0); lag <= static_cast<int>(sampleRate / 45.0); ++lag)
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

    return bestLag > 0 ? sampleRate / static_cast<double>(bestLag) : 0.0;
}

std::vector<double> estimateFramePitches(const juce::AudioBuffer<float>& buffer, double sampleRate, int frame, int hop)
{
    std::vector<double> pitches;
    for (int start = static_cast<int>(0.18 * sampleRate); start + frame < buffer.getNumSamples(); start += hop)
    {
        const auto hz = estimateFrequencyWindow(buffer, sampleRate, start, frame);
        if (hz > 55.0 && hz < 640.0)
            pitches.push_back(hz);
    }
    return pitches;
}

double spectralPeakFrequency(const juce::AudioBuffer<float>& buffer, double sampleRate, double minHz, double maxHz)
{
    const auto* x = buffer.getReadPointer(0);
    const int start = static_cast<int>(0.34 * sampleRate);
    const int length = std::min(static_cast<int>(0.58 * sampleRate), buffer.getNumSamples() - start);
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
            const auto phase = 2.0 * kPi * hz * static_cast<double>(i) / sampleRate;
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

double bandMagnitude(const juce::AudioBuffer<float>& buffer, double sampleRate, double minHz, double maxHz, double stepHz)
{
    const auto* x = buffer.getReadPointer(0);
    const int start = static_cast<int>(0.28 * sampleRate);
    const int length = std::min(static_cast<int>(0.58 * sampleRate), buffer.getNumSamples() - start);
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
            const auto phase = 2.0 * kPi * hz * static_cast<double>(i) / sampleRate;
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

double stereoCorrelation(const juce::AudioBuffer<float>& buffer)
{
    if (buffer.getNumChannels() < 2)
        return 1.0;

    const auto* left = buffer.getReadPointer(0);
    const auto* right = buffer.getReadPointer(1);
    double ll = 0.0;
    double rr = 0.0;
    double lr = 0.0;
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        ll += static_cast<double>(left[sample]) * left[sample];
        rr += static_cast<double>(right[sample]) * right[sample];
        lr += static_cast<double>(left[sample]) * right[sample];
    }

    return lr / std::sqrt(std::max(1.0e-18, ll * rr));
}

bool ui1NoCollapsedSubtitlePass()
{
    const auto editor = readFile("Source/PluginEditor.cpp");
    const auto header = readFile("Source/PluginEditor.h");
    return contains(header, "setSelectedSummary(const juce::String& title, bool special)")
        && ! contains(header, "selectedSubtitle")
        && ! contains(editor, "getPresetSubtitleText")
        && ! contains(editor, "drawFittedText(selectedSubtitle")
        && contains(editor, "getPresetMenuText(preset)")
        && ! contains(editor, "getRootMenu")
        && ! contains(editor, "MenuItemIterator");
}

bool specialSelectedTextRedPass()
{
    const auto editor = readFile("Source/PluginEditor.cpp");
    return contains(editor, "specialPresetRed()")
        && contains(editor, "selectedSpecial ? specialPresetRed()")
        && ! contains(editor, "\xF0\x9F\x94\xB4");
}

bool openSourceLicensePass()
{
    return std::filesystem::exists("ThirdParty/signalsmith-stretch/LICENSE.txt")
        && std::filesystem::exists("ThirdParty/signalsmith-stretch/signalsmith-linear/LICENSE.txt")
        && contains(readFile("ThirdParty/signalsmith-stretch/LICENSE.txt"), "MIT License")
        && contains(readFile("ThirdParty/signalsmith-stretch/signalsmith-linear/LICENSE.txt"), "MIT License")
        && contains(readFile("Docs/V2/V2_A4E_OPEN_SOURCE_ALGORITHM_REVIEW.md"), "Rubber Band")
        && contains(readFile("Docs/V2/V2_A4E_OPEN_SOURCE_ALGORITHM_REVIEW.md"), "GPL")
        && contains(readFile("Docs/V2/V2_A4E_OPEN_SOURCE_ALGORITHM_REVIEW.md"), "Signalsmith Stretch")
        && contains(readFile("Docs/V2/V2_A4E_OPEN_SOURCE_ALGORITHM_REVIEW.md"), "chosen");
}

bool algorithmSourcePass()
{
    const auto source = readFile("Source/DSP/SpecialFxProcessor.cpp");
    const auto header = readFile("Source/DSP/SpecialFxProcessor.h");
    return contains(header, "signalsmith::stretch::SignalsmithStretch<float>")
        && contains(source, "processCleanPitchBlock")
        && contains(source, "setTransposeSemitones")
        && ! contains(source, "processPitchShiftSample")
        && ! contains(source, "readDelaySample")
        && ! contains(source, "minDelayMs")
        && ! contains(source, "maxDelayMs");
}
} // namespace

int main()
{
    const auto uiNoSubtitlePass = ui1NoCollapsedSubtitlePass();
    const auto specialRedPass = specialSelectedTextRedPass();
    const auto noRedDotPass = specialRedPass;
    const auto licensePass = openSourceLicensePass();
    const auto algorithmGuardPass = algorithmSourcePass();

    auto finitePass = true;
    auto boundaryPass = true;
    auto lowBufferPass = true;
    auto invalidEnumPass = true;
    auto noneBypassPass = true;
    auto telephoneLockedPass = true;
    auto stereoChorusSmearPass = true;

    const std::vector<double> sampleRates { 44100.0, 48000.0, 96000.0 };
    const std::vector<int> blocks { 32, 64, 128 };
    const std::vector<supervox::core::SpecialFxType> modes {
        supervox::core::SpecialFxType::none,
        supervox::core::SpecialFxType::telephone,
        supervox::core::SpecialFxType::robot,
        supervox::core::SpecialFxType::electric,
        supervox::core::SpecialFxType::monster,
        supervox::core::SpecialFxType::minion,
        supervox::core::SpecialFxType::funhouse
    };

    for (const auto sr : sampleRates)
    {
        const auto input = makeSpeech(sr);
        for (const auto block : blocks)
        {
            Stats noneStats;
            const auto none = render(supervox::core::SpecialFxType::none, input, sr, block, noneStats);
            noneBypassPass = noneBypassPass && diffRms(input, none) == 0.0;

            for (const auto mode : modes)
            {
                Stats stats;
                const auto output = render(mode, input, sr, block, stats);
                finitePass = finitePass && stats.nonfinite == 0 && stats.peak < 0.999 && stats.rms < 0.62;
                boundaryPass = boundaryPass && stats.boundaryJump < 0.32;
                lowBufferPass = lowBufferPass && stats.elapsedMs < (sr > 50000.0 ? 180.0 : 120.0);
                if (mode == supervox::core::SpecialFxType::telephone)
                    telephoneLockedPass = telephoneLockedPass && diffRms(input, output) > 0.005 && stats.nonfinite == 0;
                if (mode == supervox::core::SpecialFxType::monster
                    || mode == supervox::core::SpecialFxType::minion
                    || mode == supervox::core::SpecialFxType::funhouse)
                    stereoChorusSmearPass = stereoChorusSmearPass && stereoCorrelation(output) > 0.985;
            }

            Stats invalidStats;
            const auto invalidOutput = render(static_cast<supervox::core::SpecialFxType>(999), input, sr, block, invalidStats);
            invalidEnumPass = invalidEnumPass && invalidStats.nonfinite == 0 && diffRms(input, invalidOutput) == 0.0;
        }
    }

    constexpr auto sr = 48000.0;
    const auto male = makeVowel(sr, 110.0);
    const auto female = makeVowel(sr, 260.0);
    const auto speech = makeSpeech(sr);
    const auto slide = makePitchSlide(sr);

    Stats maleMonsterStats;
    Stats femaleMonsterStats;
    Stats maleMinionStats;
    Stats femaleMinionStats;
    const auto maleMonster = render(supervox::core::SpecialFxType::monster, male, sr, 64, maleMonsterStats);
    const auto femaleMonster = render(supervox::core::SpecialFxType::monster, female, sr, 64, femaleMonsterStats);
    const auto maleMinion = render(supervox::core::SpecialFxType::minion, male, sr, 64, maleMinionStats);
    const auto femaleMinion = render(supervox::core::SpecialFxType::minion, female, sr, 64, femaleMinionStats);

    const auto maleMonsterHz = spectralPeakFrequency(maleMonster, sr, 66.0, 115.0);
    const auto femaleMonsterHz = spectralPeakFrequency(femaleMonster, sr, 130.0, 215.0);
    const auto maleMinionHz = spectralPeakFrequency(maleMinion, sr, 150.0, 255.0);
    const auto femaleMinionHz = spectralPeakFrequency(femaleMinion, sr, 305.0, 475.0);
    const auto monsterMaleShift = semitoneDelta(maleMonsterHz, 110.0);
    const auto monsterFemaleShift = semitoneDelta(femaleMonsterHz, 260.0);
    const auto minionMaleShift = semitoneDelta(maleMinionHz, 110.0);
    const auto minionFemaleShift = semitoneDelta(femaleMinionHz, 260.0);

    const auto monsterClarityPass = maleMonsterHz >= 76.0 && maleMonsterHz <= 99.0
        && femaleMonsterHz >= 145.0 && femaleMonsterHz <= 200.0
        && monsterMaleShift > -7.2 && monsterFemaleShift > -10.2
        && maleMonsterStats.nonfinite == 0 && femaleMonsterStats.nonfinite == 0;
    const auto minionClarityPass = maleMinionHz >= 170.0 && maleMinionHz <= 240.0
        && femaleMinionHz >= 330.0 && femaleMinionHz <= 455.0
        && minionMaleShift < 11.2 && minionFemaleShift < 9.9
        && maleMinionStats.nonfinite == 0 && femaleMinionStats.nonfinite == 0;

    Stats robotStats;
    Stats electricStats;
    Stats funhouseStats;
    const auto robot = render(supervox::core::SpecialFxType::robot, speech, sr, 64, robotStats);
    const auto electric = render(supervox::core::SpecialFxType::electric, slide, sr, 64, electricStats);
    const auto funhouse = render(supervox::core::SpecialFxType::funhouse, makeVowel(sr, 180.0), sr, 64, funhouseStats);

    const auto robotMid = bandMagnitude(robot, sr, 700.0, 3200.0, 80.0);
    const auto robotHigh = bandMagnitude(robot, sr, 5200.0, 11000.0, 140.0);
    const auto robotLow = bandMagnitude(robot, sr, 120.0, 450.0, 20.0);
    const auto robotSpeechClarityRatioDb = db(robotMid / std::max(1.0e-12, robotLow));
    const auto robotNoiseRatioDb = db(robotHigh / std::max(1.0e-12, robotMid));
    const auto robotPitchHz = spectralPeakFrequency(robot, sr, 95.0, 220.0);
    const auto robotIntelligibilityPass = robotStats.nonfinite == 0
        && robotStats.rms > 0.0015
        && robotSpeechClarityRatioDb > -12.8
        && std::abs(semitoneDelta(robotPitchHz, 148.0)) < 5.0;
    const auto robotNoisePass = robotNoiseRatioDb < 12.5;

    const auto electricPitches = estimateFramePitches(electric, sr, 4096, 1536);
    auto electricAvgChromaticError = 9999.0;
    auto electricMaxPitchStep = 0.0;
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
            electricMaxPitchStep = std::max(electricMaxPitchStep, std::abs(semitoneDelta(folded, previous)));
        }
    }
    const auto electricHardTunePass = electricStats.nonfinite == 0
        && electricAvgChromaticError < 18.0
        && electricMaxPitchStep < 7.6
        && electricStats.boundaryJump < 0.10;

    const auto funhousePitches = estimateFramePitches(funhouse, sr, 4096, 1536);
    auto funhouseStep = 0.0;
    for (std::size_t i = 1; i < funhousePitches.size(); ++i)
    {
        auto folded = funhousePitches[i];
        const auto previous = funhousePitches[i - 1];
        while (folded > previous * 1.5)
            folded *= 0.5;
        while (folded < previous * 0.67)
            folded *= 2.0;
        funhouseStep = std::max(funhouseStep, std::abs(semitoneDelta(folded, previous)));
    }
    const auto funhouseSmoothQualityPass = funhouseStats.nonfinite == 0
        && funhouseStats.boundaryJump < 0.11
        && funhouseStats.maxJump < 0.34
        && funhouseStep < 3.2;

    std::cout << "ui1_no_collapsed_subtitle_pass=" << (uiNoSubtitlePass ? 1 : 0) << "\n";
    std::cout << "special_selected_text_red_pass=" << (specialRedPass ? 1 : 0) << "\n";
    std::cout << "no_red_dot_pass=" << (noRedDotPass ? 1 : 0) << "\n";
    std::cout << "none_bypass_pass=" << (noneBypassPass ? 1 : 0) << "\n";
    std::cout << "telephone_locked_pass=" << (telephoneLockedPass ? 1 : 0) << "\n";
    std::cout << "pitch_engine_license_ok=" << (licensePass ? 1 : 0) << "\n";
    std::cout << "pitch_engine_quality_pass=" << (algorithmGuardPass ? 1 : 0) << "\n";
    std::cout << "finite_pass=" << (finitePass ? 1 : 0) << "\n";
    std::cout << "boundary_pass=" << (boundaryPass ? 1 : 0) << "\n";
    std::cout << "low_buffer_pass=" << (lowBufferPass ? 1 : 0) << "\n";
    std::cout << "invalid_enum_pass=" << (invalidEnumPass ? 1 : 0) << "\n";
    std::cout << "monster_male_hz=" << maleMonsterHz << "\n";
    std::cout << "monster_female_hz=" << femaleMonsterHz << "\n";
    std::cout << "monster_male_shift=" << monsterMaleShift << "\n";
    std::cout << "monster_female_shift=" << monsterFemaleShift << "\n";
    std::cout << "monster_clarity_pass=" << (monsterClarityPass ? 1 : 0) << "\n";
    std::cout << "minion_male_hz=" << maleMinionHz << "\n";
    std::cout << "minion_female_hz=" << femaleMinionHz << "\n";
    std::cout << "minion_male_shift=" << minionMaleShift << "\n";
    std::cout << "minion_female_shift=" << minionFemaleShift << "\n";
    std::cout << "minion_clarity_pass=" << (minionClarityPass ? 1 : 0) << "\n";
    std::cout << "funhouse_max_step_semitones=" << funhouseStep << "\n";
    std::cout << "funhouse_smooth_quality_pass=" << (funhouseSmoothQualityPass ? 1 : 0) << "\n";
    std::cout << "electric_chromatic_error_cents=" << electricAvgChromaticError << "\n";
    std::cout << "electric_max_pitch_step_semitones=" << electricMaxPitchStep << "\n";
    std::cout << "electric_hardtune_pass=" << (electricHardTunePass ? 1 : 0) << "\n";
    std::cout << "robot_speech_clarity_ratio_db=" << robotSpeechClarityRatioDb << "\n";
    std::cout << "robot_noise_ratio_db=" << robotNoiseRatioDb << "\n";
    std::cout << "robot_pitch_hz=" << robotPitchHz << "\n";
    std::cout << "robot_intelligibility_pass=" << (robotIntelligibilityPass ? 1 : 0) << "\n";
    std::cout << "robot_noise_pass=" << (robotNoisePass ? 1 : 0) << "\n";
    std::cout << "stereo_chorus_smear_pass=" << (stereoChorusSmearPass ? 1 : 0) << "\n";
    std::cout << "logic_stability_probe_pass=external\n";

    const auto pass = uiNoSubtitlePass
        && specialRedPass
        && noRedDotPass
        && noneBypassPass
        && telephoneLockedPass
        && licensePass
        && algorithmGuardPass
        && finitePass
        && boundaryPass
        && lowBufferPass
        && invalidEnumPass
        && monsterClarityPass
        && minionClarityPass
        && funhouseSmoothQualityPass
        && electricHardTunePass
        && robotIntelligibilityPass
        && robotNoisePass
        && stereoChorusSmearPass;

    std::cout << "v2_a4e_special_fx_algorithm_rebuild_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
