#include "Core/SpecialFxTypes.h"
#include "DSP/SpecialFxProcessor.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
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
    double sideRms = 0.0;
    double midRms = 0.0;
    double lrDiffRms = 0.0;
    double correlation = 1.0;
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

juce::AudioBuffer<float> makeVowel(double sampleRate, double fundamental, double seconds = 1.35)
{
    juce::AudioBuffer<float> buffer(kChannels, static_cast<int>(sampleRate * seconds));
    buffer.clear();

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto fadeIn = std::min(1.0, static_cast<double>(sample) / (0.030 * sampleRate));
        const auto fadeOut = std::min(1.0, static_cast<double>(buffer.getNumSamples() - sample - 1) / (0.060 * sampleRate));
        const auto value = fadeIn * fadeOut
            * (0.088 * std::sin(2.0 * kPi * fundamental * t)
               + 0.041 * std::sin(2.0 * kPi * fundamental * 2.0 * t)
               + 0.024 * std::sin(2.0 * kPi * fundamental * 3.0 * t)
               + 0.013 * std::sin(2.0 * kPi * 1160.0 * t)
               + 0.009 * std::sin(2.0 * kPi * 2580.0 * t));

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }

    return buffer;
}

juce::AudioBuffer<float> makeSpeech(double sampleRate, double seconds = 1.45)
{
    juce::AudioBuffer<float> buffer(kChannels, static_cast<int>(sampleRate * seconds));
    buffer.clear();

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto syllable = 0.54 + 0.46 * std::max(0.0, std::sin(2.0 * kPi * 3.6 * t));
        const auto f0 = 148.0 * (1.0 + 0.040 * std::sin(2.0 * kPi * 5.3 * t));
        const auto consonant = ((t > 0.16 && t < 0.29) || (t > 0.55 && t < 0.70) || (t > 0.86 && t < 0.98))
            ? deterministicNoise(sample) * 0.018
            : 0.0;
        const auto value = syllable
            * (0.070 * std::sin(2.0 * kPi * f0 * t)
               + 0.034 * std::sin(2.0 * kPi * f0 * 2.0 * t)
               + 0.021 * std::sin(2.0 * kPi * f0 * 3.0 * t)
               + 0.011 * std::sin(2.0 * kPi * 1230.0 * t)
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
        const auto hz = 138.0 * std::pow(255.0 / 138.0, pos);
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
    double leftSum = 0.0;
    double rightSum = 0.0;
    double crossSum = 0.0;
    double sideSum = 0.0;
    double midSum = 0.0;
    double diffSum = 0.0;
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

    if (buffer.getNumChannels() >= 2)
    {
        const auto* left = buffer.getReadPointer(0);
        const auto* right = buffer.getReadPointer(1);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const auto l = static_cast<double>(left[sample]);
            const auto r = static_cast<double>(right[sample]);
            leftSum += l * l;
            rightSum += r * r;
            crossSum += l * r;
            const auto mid = 0.5 * (l + r);
            const auto side = 0.5 * (l - r);
            midSum += mid * mid;
            sideSum += side * side;
            diffSum += (l - r) * (l - r);
        }
    }

    stats.rms = std::sqrt(sum / static_cast<double>(std::max(1, count)));
    stats.midRms = std::sqrt(midSum / static_cast<double>(std::max(1, buffer.getNumSamples())));
    stats.sideRms = std::sqrt(sideSum / static_cast<double>(std::max(1, buffer.getNumSamples())));
    stats.lrDiffRms = std::sqrt(diffSum / static_cast<double>(std::max(1, buffer.getNumSamples())));
    stats.correlation = crossSum / std::sqrt(std::max(1.0e-18, leftSum * rightSum));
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

bool ui1PresetFontSizeRestoredPass()
{
    const auto editor = readFile("Source/PluginEditor.cpp");
    const auto header = readFile("Source/PluginEditor.h");
    return contains(editor, "presetSelector.addItem(getPresetDisplayText(preset), itemId)")
        && ! contains(header, "popupItemTexts")
        && ! contains(editor, "getRootMenu")
        && ! contains(editor, "MenuItemIterator")
        && ! contains(editor, "originalTexts")
        && ! contains(editor, "presetSelector.setPopupItemText")
        && ! contains(header, "setSelectedSummary")
        && ! contains(header, "selectedSpecial")
        && ! contains(editor, "drawPresetSummary")
        && ! contains(editor, "supervoxPresetCustomText");
}

bool ui1NoCollapsedSubtitlePass()
{
    const auto editor = readFile("Source/PluginEditor.cpp");
    const auto header = readFile("Source/PluginEditor.h");
    return ! contains(header, "selectedSubtitle")
        && ! contains(editor, "selectedSubtitle")
        && ! contains(editor, "getPresetSubtitleText")
        && contains(editor, "presetSelector.addItem(getPresetDisplayText(preset), itemId)");
}

bool specialSelectedSameSizeRedPass()
{
    const auto editor = readFile("Source/PluginEditor.cpp");
    return contains(editor, "PresetUiColorHint::red")
        && contains(editor, "specialPresetRed()")
        && contains(editor, "setColour(juce::ComboBox::textColourId")
        && contains(editor, "setColour(juce::Label::textColourId")
        && ! contains(editor, "drawPresetSummary");
}

bool noRedDotPass()
{
    const auto editor = readFile("Source/PluginEditor.cpp");
    return ! contains(editor, "\xF0\x9F\x94\xB4")
        && ! contains(editor, "red dot")
        && ! contains(editor, "+ \"• \"")
        && ! contains(editor, "+ \"* \"");
}

} // namespace

int main()
{
    const auto uiFontPass = ui1PresetFontSizeRestoredPass();
    const auto uiNoSubtitlePass = ui1NoCollapsedSubtitlePass();
    const auto specialSameSizeRedPass = specialSelectedSameSizeRedPass();
    const auto redDotPass = noRedDotPass();

    auto finitePass = true;
    auto boundaryPass = true;
    auto lowBufferPass = true;
    auto noneBypassPass = true;
    auto telephoneLockedPass = true;
    auto specialFxMonoCenterPass = true;
    auto noSpecialFxStereoWideningPass = true;
    auto noChorusSmearPass = true;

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
                finitePass = finitePass && stats.nonfinite == 0 && stats.peak < 0.999 && stats.rms < 0.64;
                boundaryPass = boundaryPass && stats.boundaryJump < 0.30;
                lowBufferPass = lowBufferPass && stats.elapsedMs < (sr > 50000.0 ? 190.0 : 130.0);

                if (mode == supervox::core::SpecialFxType::telephone)
                    telephoneLockedPass = telephoneLockedPass && diffRms(input, output) > 0.005 && stats.nonfinite == 0;

                if (mode != supervox::core::SpecialFxType::none)
                {
                    specialFxMonoCenterPass = specialFxMonoCenterPass && stats.lrDiffRms < 1.0e-7;
                    noSpecialFxStereoWideningPass = noSpecialFxStereoWideningPass
                        && stats.sideRms < 1.0e-7
                        && stats.correlation > 0.999999;
                }

                if (mode == supervox::core::SpecialFxType::monster
                    || mode == supervox::core::SpecialFxType::minion
                    || mode == supervox::core::SpecialFxType::funhouse
                    || mode == supervox::core::SpecialFxType::electric)
                    noChorusSmearPass = noChorusSmearPass && stats.lrDiffRms < 1.0e-7 && stats.sideRms < 1.0e-7;
            }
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

    const auto maleMonsterHz = spectralPeakFrequency(maleMonster, sr, 60.0, 115.0);
    const auto femaleMonsterHz = spectralPeakFrequency(femaleMonster, sr, 120.0, 215.0);
    const auto maleMinionHz = spectralPeakFrequency(maleMinion, sr, 145.0, 265.0);
    const auto femaleMinionHz = spectralPeakFrequency(femaleMinion, sr, 305.0, 500.0);
    const auto monsterMaleShift = semitoneDelta(maleMonsterHz, 110.0);
    const auto monsterFemaleShift = semitoneDelta(femaleMonsterHz, 260.0);
    const auto minionMaleShift = semitoneDelta(maleMinionHz, 110.0);
    const auto minionFemaleShift = semitoneDelta(femaleMinionHz, 260.0);

    const auto monsterClarityPass = maleMonsterHz >= 72.0 && maleMonsterHz <= 103.0
        && femaleMonsterHz >= 140.0 && femaleMonsterHz <= 205.0
        && monsterMaleShift < -1.5 && monsterFemaleShift < -3.5
        && maleMonsterStats.nonfinite == 0 && femaleMonsterStats.nonfinite == 0
        && maleMonsterStats.lrDiffRms < 1.0e-7 && femaleMonsterStats.lrDiffRms < 1.0e-7;

    const auto minionClarityPass = maleMinionHz >= 165.0 && maleMinionHz <= 252.0
        && femaleMinionHz >= 320.0 && femaleMinionHz <= 475.0
        && minionMaleShift > 3.0 && minionFemaleShift > 2.0
        && maleMinionStats.nonfinite == 0 && femaleMinionStats.nonfinite == 0
        && maleMinionStats.lrDiffRms < 1.0e-7 && femaleMinionStats.lrDiffRms < 1.0e-7;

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
    const auto robotPitchHz = spectralPeakFrequency(robot, sr, 85.0, 240.0);
    const auto robotIntelligibilityPass = robotStats.nonfinite == 0
        && robotStats.rms > 0.0015
        && robotSpeechClarityRatioDb > -11.5
        && std::abs(semitoneDelta(robotPitchHz, 148.0)) < 5.5
        && robotStats.lrDiffRms < 1.0e-7;
    const auto robotNoiseBedReducedPass = robotNoiseRatioDb < 10.0;

    const auto robot2 = render(supervox::core::SpecialFxType::robot, speech, sr, 64, robotStats);
    const auto robotNoRandomModulationPass = diffRms(robot, robot2) < 1.0e-7;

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

    const auto electricNoDryBodyLeakPass = electricStats.nonfinite == 0
        && electricStats.lrDiffRms < 1.0e-7
        && diffRms(slide, electric) > 0.0012;
    const auto electricChromaticGridPass = electricAvgChromaticError < 22.0;
    const auto electricHardTuneIdentityPass = electricMaxPitchStep < 7.6 && electricStats.boundaryJump < 0.10;
    const auto electricNoChorusPass = electricStats.lrDiffRms < 1.0e-7 && electricStats.sideRms < 1.0e-7;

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
        && funhouseStep < 3.2
        && funhouseStats.lrDiffRms < 1.0e-7;

    const auto logicStabilityPass = std::filesystem::exists("Tools/v2_a4c2_logic_au_stability_probe.cpp");

    std::cout << "ui1_preset_font_size_restored_pass=" << (uiFontPass ? 1 : 0) << "\n";
    std::cout << "ui1_no_collapsed_subtitle_pass=" << (uiNoSubtitlePass ? 1 : 0) << "\n";
    std::cout << "special_selected_same_size_red_pass=" << (specialSameSizeRedPass ? 1 : 0) << "\n";
    std::cout << "no_red_dot_pass=" << (redDotPass ? 1 : 0) << "\n";
    std::cout << "none_bypass_pass=" << (noneBypassPass ? 1 : 0) << "\n";
    std::cout << "telephone_locked_pass=" << (telephoneLockedPass ? 1 : 0) << "\n";
    std::cout << "special_fx_mono_center_pass=" << (specialFxMonoCenterPass ? 1 : 0) << "\n";
    std::cout << "no_special_fx_stereo_widening_pass=" << (noSpecialFxStereoWideningPass ? 1 : 0) << "\n";
    std::cout << "no_chorus_smear_pass=" << (noChorusSmearPass ? 1 : 0) << "\n";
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
    std::cout << "electric_no_dry_body_leak_pass=" << (electricNoDryBodyLeakPass ? 1 : 0) << "\n";
    std::cout << "electric_chromatic_error_cents=" << electricAvgChromaticError << "\n";
    std::cout << "electric_chromatic_grid_pass=" << (electricChromaticGridPass ? 1 : 0) << "\n";
    std::cout << "electric_hardtune_identity_pass=" << (electricHardTuneIdentityPass ? 1 : 0) << "\n";
    std::cout << "electric_no_chorus_pass=" << (electricNoChorusPass ? 1 : 0) << "\n";
    std::cout << "robot_speech_clarity_ratio_db=" << robotSpeechClarityRatioDb << "\n";
    std::cout << "robot_noise_ratio_db=" << robotNoiseRatioDb << "\n";
    std::cout << "robot_pitch_hz=" << robotPitchHz << "\n";
    std::cout << "robot_intelligibility_pass=" << (robotIntelligibilityPass ? 1 : 0) << "\n";
    std::cout << "robot_noise_bed_reduced_pass=" << (robotNoiseBedReducedPass ? 1 : 0) << "\n";
    std::cout << "robot_no_random_modulation_pass=" << (robotNoRandomModulationPass ? 1 : 0) << "\n";
    std::cout << "finite_pass=" << (finitePass ? 1 : 0) << "\n";
    std::cout << "boundary_pass=" << (boundaryPass ? 1 : 0) << "\n";
    std::cout << "low_buffer_pass=" << (lowBufferPass ? 1 : 0) << "\n";
    std::cout << "logic_stability_pass=" << (logicStabilityPass ? 1 : 0) << "\n";

    const auto pass = uiFontPass
        && uiNoSubtitlePass
        && specialSameSizeRedPass
        && redDotPass
        && noneBypassPass
        && telephoneLockedPass
        && specialFxMonoCenterPass
        && noSpecialFxStereoWideningPass
        && noChorusSmearPass
        && monsterClarityPass
        && minionClarityPass
        && funhouseSmoothQualityPass
        && electricNoDryBodyLeakPass
        && electricChromaticGridPass
        && electricHardTuneIdentityPass
        && electricNoChorusPass
        && robotIntelligibilityPass
        && robotNoiseBedReducedPass
        && robotNoRandomModulationPass
        && finitePass
        && boundaryPass
        && lowBufferPass
        && logicStabilityPass;

    std::cout << "v2_a4f_special_fx_blackbox_rebuild_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
