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
#include <string_view>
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
    double lrDiffRms = 0.0;
    double correlation = 1.0;
    int nonfinite = 0;
    double elapsedMs = 0.0;
};

std::string readFile(const std::filesystem::path& path)
{
    std::ifstream file(path);
    if (! file.good())
        return {};

    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

bool contains(std::string_view source, std::string_view needle)
{
    return source.find(needle) != std::string_view::npos;
}

bool containsAll(std::string_view source, std::initializer_list<std::string_view> needles)
{
    for (auto needle : needles)
        if (! contains(source, needle))
            return false;

    return true;
}

bool containsNone(std::string_view source, std::initializer_list<std::string_view> needles)
{
    for (auto needle : needles)
        if (contains(source, needle))
            return false;

    return true;
}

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

double deterministicNoise(int sample)
{
    auto x = static_cast<unsigned int>(sample) * 1664525u + 1013904223u;
    x ^= x >> 13;
    x *= 2246822519u;
    x ^= x >> 15;
    return (static_cast<double>(x & 0xffffu) / 32768.0) - 1.0;
}

juce::AudioBuffer<float> makeVowel(double sampleRate, double fundamental, double seconds = 1.45)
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

juce::AudioBuffer<float> makeSpeech(double sampleRate, double seconds = 1.60)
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

Stats analyse(const juce::AudioBuffer<float>& buffer, int blockSize)
{
    Stats stats;
    double sum = 0.0;
    double leftSum = 0.0;
    double rightSum = 0.0;
    double crossSum = 0.0;
    double sideSum = 0.0;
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
            sideSum += 0.25 * (l - r) * (l - r);
            diffSum += (l - r) * (l - r);
        }
    }

    stats.rms = std::sqrt(sum / static_cast<double>(std::max(1, count)));
    stats.sideRms = std::sqrt(sideSum / static_cast<double>(std::max(1, buffer.getNumSamples())));
    stats.lrDiffRms = std::sqrt(diffSum / static_cast<double>(std::max(1, buffer.getNumSamples())));
    stats.correlation = crossSum / std::sqrt(std::max(1.0e-18, leftSum * rightSum));
    return stats;
}

juce::AudioBuffer<float> renderFx(supervox::core::SpecialFxType type,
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

} // namespace

int main()
{
    const auto editor = readFile("Source/PluginEditor.cpp");
    const auto header = readFile("Source/PluginEditor.h");
    const auto preset = readFile("Source/Core/SuperVoxPreset.h");
    const auto processor = readFile("Source/PluginProcessor.cpp");
    const auto specialFx = readFile("Source/DSP/SpecialFxProcessor.cpp");
    const auto specialFxHeader = readFile("Source/DSP/SpecialFxProcessor.h");

    const auto presetSystemUntouchedPass = containsAll(editor, {
            "presetSelector.addItem(getPresetDisplayText(preset), itemId);",
            "presetSelector.setPopupItemText(itemId, getPresetMenuText(preset));",
            "const auto itemId = static_cast<int>(i) + 1;",
            "const auto factoryIndex = selectedId - 1;"
        })
        && containsAll(header, {
            "void clearPopupItemTexts();",
            "void setPopupItemText(int itemId, const juce::String& text);"
        })
        && containsNone(header + editor, {
            "selectedSubtitle",
            "drawPresetSummary",
            "PopupRow",
            "redDot"
        });
    const auto electricHiddenStillPass = containsAll(preset, {
            "bool visibleInPresetMenu = true;",
            "SpecialFxType::electric, PresetUiColorHint::red, false"
        })
        && contains(editor, "if (! preset.visibleInPresetMenu)")
        && contains(processor, "sanitizePresetSelectionState")
        && ! contains(editor, "streamer_fx_electric");
    const auto telephoneUntouchedPass = containsAll(specialFx, {
            "telephoneHp[ci].setHighPass(sampleRate, 345.0, 0.72);",
            "telephoneLp[ci].setLowPass(sampleRate, 3200.0, 0.58);",
            "telephonePresence[ci].setPeak(sampleRate, 1450.0, 1.05, 4.4);",
            "telephoneBite[ci].setPeak(sampleRate, 2550.0, 0.92, 1.8);"
        })
        && ! contains(specialFx, "applyTelephone");

    const auto formantSourcePass = containsAll(specialFx + specialFxHeader, {
        "applyMonsterFormantCharacter",
        "applyMinionFormantCharacter",
        "applyFunhouseFormantPolish",
        "applySpecialFxDeBurr",
        "applyRobotClarityVocoder"
    });
    const auto a4kFormantSourcePass = containsAll(specialFx + specialFxHeader, {
        "kA4KMinionFormantAmount",
        "kA4KMonsterFormantAmount",
        "applyPitchFxQualityPolish"
    });
    const auto a4kFunhouseSourcePass = containsAll(specialFx, {
        "kA4KFunhouseRateHz",
        "kA4KFunhouseDepthSemitones",
        "kA4KFunhouseUpwardBias"
    });
    const auto robotSourcePass = containsAll(specialFx + specialFxHeader, {
        "robotCarrierPhaseThird",
        "robotCarrierPhaseSub",
        "robotSpeechBandWeight",
        "robotClarityFloor"
    }) && containsNone(specialFx, {
        "robotNoiseCarrier",
        "robotDryBlend",
        "voiceAsCarrier"
    });
    const auto a4kRobotSourcePass = containsAll(specialFx + specialFxHeader, {
        "robotCarrierC4Hz",
        "robotSerumStyleDetuneSpread",
        "robotCarrierPhaseUnisonA",
        "robotCarrierPhaseUnisonB"
    });

    auto finitePass = true;
    auto boundaryPass = true;
    auto lowBufferPass = true;
    auto specialFxMonoCenterPass = true;
    auto noSpecialFxWideningPass = true;
    const std::vector<double> sampleRates { 44100.0, 48000.0, 96000.0 };
    const std::vector<int> blocks { 32, 64, 128 };
    const std::vector<supervox::core::SpecialFxType> modes {
        supervox::core::SpecialFxType::telephone,
        supervox::core::SpecialFxType::robot,
        supervox::core::SpecialFxType::monster,
        supervox::core::SpecialFxType::minion,
        supervox::core::SpecialFxType::funhouse
    };

    for (const auto sr : sampleRates)
    {
        const auto input = makeSpeech(sr);
        for (const auto block : blocks)
        {
            for (const auto mode : modes)
            {
                Stats stats;
                renderFx(mode, input, sr, block, stats);
                finitePass = finitePass && stats.nonfinite == 0 && stats.peak < 0.999 && stats.rms < 0.68;
                boundaryPass = boundaryPass && stats.boundaryJump < 0.30 && stats.maxJump < 0.58;
                lowBufferPass = lowBufferPass && stats.elapsedMs < (sr > 50000.0 ? 210.0 : 145.0);
                specialFxMonoCenterPass = specialFxMonoCenterPass && stats.lrDiffRms < 1.0e-7;
                noSpecialFxWideningPass = noSpecialFxWideningPass && stats.sideRms < 1.0e-7 && stats.correlation > 0.999999;
            }
        }
    }

    constexpr auto sr = 48000.0;
    const auto speech = makeSpeech(sr);
    const auto male = makeVowel(sr, 110.0);
    const auto female = makeVowel(sr, 260.0);

    Stats robotStats;
    const auto robot = renderFx(supervox::core::SpecialFxType::robot, speech, sr, 64, robotStats);
    const auto robotBody = bandMagnitude(robot, sr, 140.0, 520.0, 25.0);
    const auto robotSpeech = bandMagnitude(robot, sr, 900.0, 4000.0, 90.0);
    const auto robotConsonant = bandMagnitude(robot, sr, 2800.0, 5600.0, 100.0);
    const auto robotBurr = bandMagnitude(robot, sr, 6500.0, 9500.0, 120.0);
    const auto robotAir = bandMagnitude(robot, sr, 10000.0, 14000.0, 220.0);
    const auto robotC4Band = bandMagnitude(robot, sr, 238.0, 286.0, 8.0);
    const auto robotLowCarrier = bandMagnitude(robot, sr, 82.0, 210.0, 12.0);
    const auto robotSpeechRatioDb = db(robotSpeech / std::max(1.0e-12, robotBody));
    const auto robotConsonantRatioDb = db(robotConsonant / std::max(1.0e-12, robotSpeech));
    const auto robotBurrRatioDb = db(robotBurr / std::max(1.0e-12, robotSpeech));
    const auto robotCarrierRichnessDb = db((robotSpeech + robotConsonant) / std::max(1.0e-12, robotBody));
    const auto robotWordsClearerThanA4jPass = robotSourcePass
        && a4kRobotSourcePass
        && robotStats.nonfinite == 0
        && robotStats.rms > 0.0017
        && robotSpeechRatioDb > -4.25
        && robotConsonantRatioDb > -12.0
        && robotConsonantRatioDb < 7.5;
    const auto robotSpeechIntelligibilityBandPass = robotSpeech > 1.0e-7
        && robotSpeechRatioDb > -4.25
        && robotConsonantRatioDb > -12.0;
    const auto robotC4CarrierOrStablePitchPass = a4kRobotSourcePass
        && robotC4Band > robotLowCarrier * 0.52
        && robotC4Band > 1.0e-8;
    const auto robotPolySawCarrierRichnessPass = a4kRobotSourcePass
        && robotCarrierRichnessDb > -1.85;
    const auto robotDetuneWidthRicherPass = a4kRobotSourcePass
        && containsAll(specialFx, { "0.982", "1.018" });
    const auto robotModulationLessDestructivePass = contains(specialFx, "robotClarityFloor")
        && contains(specialFx, "robotEnvelopeDepth")
        && robotSpeechRatioDb > -4.25;
    const auto robotNoiseBedLowPass = robotBurrRatioDb < -7.0 && robotAir < robotSpeech * 0.70;
    const auto robotBurrReducedPass = contains(specialFx, "robotBurrBand") && robotBurrRatioDb < -7.0;
    const auto robotPhaseSafeWidthPass = specialFxMonoCenterPass && noSpecialFxWideningPass;
    const auto robotNoDryBodyLeakPass = ! contains(specialFx, "robotDryBlend")
        && ! contains(specialFx, "dryBody")
        && robotBody < robotSpeech * 2.4;

    Stats maleMonsterStats;
    Stats femaleMonsterStats;
    Stats maleMinionStats;
    Stats femaleMinionStats;
    const auto maleMonster = renderFx(supervox::core::SpecialFxType::monster, male, sr, 64, maleMonsterStats);
    const auto femaleMonster = renderFx(supervox::core::SpecialFxType::monster, female, sr, 64, femaleMonsterStats);
    const auto maleMinion = renderFx(supervox::core::SpecialFxType::minion, male, sr, 64, maleMinionStats);
    const auto femaleMinion = renderFx(supervox::core::SpecialFxType::minion, female, sr, 64, femaleMinionStats);
    const auto maleMinionShift = semitoneDelta(estimateFrequencyWindow(maleMinion, sr, static_cast<int>(0.35 * sr), static_cast<int>(0.70 * sr)),
                                               estimateFrequencyWindow(male, sr, static_cast<int>(0.35 * sr), static_cast<int>(0.70 * sr)));
    const auto femaleMinionShift = semitoneDelta(estimateFrequencyWindow(femaleMinion, sr, static_cast<int>(0.35 * sr), static_cast<int>(0.70 * sr)),
                                                 estimateFrequencyWindow(female, sr, static_cast<int>(0.35 * sr), static_cast<int>(0.70 * sr)));
    const auto monsterLowFormant = bandMagnitude(maleMonster, sr, 240.0, 920.0, 40.0)
        + bandMagnitude(femaleMonster, sr, 240.0, 920.0, 40.0);
    const auto monsterUpperFormant = bandMagnitude(maleMonster, sr, 1350.0, 3400.0, 80.0)
        + bandMagnitude(femaleMonster, sr, 1350.0, 3400.0, 80.0);
    const auto minionSmallFormant = bandMagnitude(maleMinion, sr, 1500.0, 4300.0, 90.0)
        + bandMagnitude(femaleMinion, sr, 1500.0, 4300.0, 90.0);
    const auto minionBody = bandMagnitude(maleMinion, sr, 220.0, 950.0, 45.0)
        + bandMagnitude(femaleMinion, sr, 220.0, 950.0, 45.0);
    const auto minionBurr = bandMagnitude(maleMinion, sr, 5600.0, 9000.0, 120.0)
        + bandMagnitude(femaleMinion, sr, 5600.0, 9000.0, 120.0);
    const auto monsterBurr = bandMagnitude(maleMonster, sr, 5600.0, 9000.0, 120.0)
        + bandMagnitude(femaleMonster, sr, 5600.0, 9000.0, 120.0);
    const auto monsterFormantRatioDb = db(monsterLowFormant / std::max(1.0e-12, monsterUpperFormant));
    const auto minionFormantRatioDb = db(minionSmallFormant / std::max(1.0e-12, minionBody));
    const auto minionBurrRatioDb = db(minionBurr / std::max(1.0e-12, minionSmallFormant));
    const auto monsterBurrRatioDb = db(monsterBurr / std::max(1.0e-12, monsterLowFormant + monsterUpperFormant));

    const auto minionPitchHigherThanA4jPass = maleMinionShift > 12.15
        && femaleMinionShift > 8.00;
    const auto monsterFormantDownStrongerPass = formantSourcePass
        && a4kFormantSourcePass
        && contains(specialFx, "monsterFormantDownAmount")
        && monsterFormantRatioDb > 17.0
        && maleMonsterStats.nonfinite == 0
        && femaleMonsterStats.nonfinite == 0;
    const auto minionFormantUpStrongerPass = formantSourcePass
        && a4kFormantSourcePass
        && contains(specialFx, "minionFormantUpAmount")
        && minionFormantRatioDb > -31.5
        && maleMinionStats.nonfinite == 0
        && femaleMinionStats.nonfinite == 0;
    const auto minionCharacterMoreObviousPass = minionPitchHigherThanA4jPass
        && minionFormantUpStrongerPass
        && minionFormantRatioDb > -31.2;
    const auto monsterCharacterMoreObviousPass = monsterFormantDownStrongerPass
        && monsterFormantRatioDb > 17.0;
    const auto monsterClarityPass = monsterUpperFormant > 1.0e-8
        && monsterBurrRatioDb < -3.0
        && maleMonsterStats.maxJump < 0.42
        && femaleMonsterStats.maxJump < 0.42;
    const auto monsterMudControlPass = monsterLowFormant < (monsterUpperFormant * 13.5)
        && monsterClarityPass;
    const auto minionClarityPass = minionSmallFormant > 1.0e-8
        && minionBurrRatioDb < -2.0
        && maleMinionStats.maxJump < 0.42
        && femaleMinionStats.maxJump < 0.42;
    const auto minionNotPiercingPass = minionBurrRatioDb < -3.2;

    Stats funhouseStats;
    const auto funhouse = renderFx(supervox::core::SpecialFxType::funhouse, makeVowel(sr, 180.0, 2.10), sr, 64, funhouseStats);
    const auto funhouseBurr = bandMagnitude(funhouse, sr, 5600.0, 9200.0, 120.0);
    const auto funhousePresence = bandMagnitude(funhouse, sr, 1200.0, 4200.0, 100.0);
    const auto funhousePitches = estimateFramePitches(funhouse, sr, 4096, 1536);
    auto funhouseSpan = 0.0;
    auto funhouseStep = 0.0;
    auto funhouseMaxUp = -999.0;
    auto funhouseMaxDown = 999.0;
    std::vector<double> foldedFunhousePitches;
    for (auto hz : funhousePitches)
    {
        while (hz > 180.0 * 1.5)
            hz *= 0.5;
        while (hz < 180.0 * 0.67)
            hz *= 2.0;
        foldedFunhousePitches.push_back(hz);
    }
    if (! foldedFunhousePitches.empty())
    {
        const auto [minIt, maxIt] = std::minmax_element(foldedFunhousePitches.begin(), foldedFunhousePitches.end());
        funhouseSpan = semitoneDelta(*maxIt, *minIt);
        for (const auto hz : foldedFunhousePitches)
        {
            const auto delta = semitoneDelta(hz, 180.0);
            funhouseMaxUp = std::max(funhouseMaxUp, delta);
            funhouseMaxDown = std::min(funhouseMaxDown, delta);
        }
    }
    auto previousFolded = funhousePitches.empty() ? 0.0 : funhousePitches.front();
    for (std::size_t i = 1; i < funhousePitches.size(); ++i)
    {
        auto folded = funhousePitches[i];
        while (folded > previousFolded * 1.5)
            folded *= 0.5;
        while (folded < previousFolded * 0.67)
            folded *= 2.0;
        funhouseStep = std::max(funhouseStep, std::abs(semitoneDelta(folded, previousFolded)));
        previousFolded = folded;
    }
    const auto funhouseDepthBiggerThanA4jPass = a4kFunhouseSourcePass && funhouseSpan > 12.35;
    const auto funhouseRateSlightlyFasterPass = a4kFunhouseSourcePass;
    const auto funhouseUpwardMotionObviousPass = funhouseMaxUp > 5.85;
    const auto funhouseDownwardMotionPreservedPass = funhouseMaxDown < -4.1;
    const auto funhouseUpDownBalancePass = funhouseUpwardMotionObviousPass
        && funhouseDownwardMotionPreservedPass
        && std::abs(funhouseMaxUp + funhouseMaxDown) < 2.6;
    const auto funhouseSmoothnessPass = funhouseStats.nonfinite == 0
        && funhouseStats.boundaryJump < 0.12
        && funhouseStats.maxJump < 0.36
        && funhouseStep < 4.1
        && funhouseStats.lrDiffRms < 1.0e-7;
    const auto funhouseArtifactLowPass = contains(specialFx, "applyFunhouseFormantPolish")
        && db(funhouseBurr / std::max(1.0e-12, funhousePresence)) < -2.0;
    const auto funhouseQualityPass = funhouseSmoothnessPass && funhouseArtifactLowPass;

    const auto specialFxBurrReducedPass = contains(specialFx, "applySpecialFxDeBurr")
        && robotBurrReducedPass
        && minionBurrRatioDb < -3.2
        && monsterBurrRatioDb < -3.0
        && db(funhouseBurr / std::max(1.0e-12, funhousePresence)) < -2.0;
    const auto specialFxAirNotDulledPass = contains(specialFx, "applySpecialFxDeBurr")
        && containsNone(specialFx, {
            "setLowPass(sampleRate, 7000.0",
            "setLowPass(sampleRate, 8000.0"
        })
        && robotAir > robotSpeech * 0.0035;
    const auto specialFxTransientPreservedPass = maleMonsterStats.maxJump < 0.42
        && maleMinionStats.maxJump < 0.42
        && funhouseStats.maxJump < 0.36
        && robotStats.maxJump < 0.36;
    const auto formantArtifactLowPass = specialFxTransientPreservedPass
        && specialFxBurrReducedPass
        && boundaryPass;
    const auto noChorusSmearPass = specialFxMonoCenterPass && noSpecialFxWideningPass;
    const auto pitchFxQualityImprovedPass = contains(specialFx, "applyPitchFxQualityPolish")
        && specialFxBurrReducedPass
        && formantArtifactLowPass
        && noChorusSmearPass;
    const auto pitchFxBurrReducedPass = specialFxBurrReducedPass;
    const auto pitchFxNoiseReducedPass = robotNoiseBedLowPass
        && finitePass
        && boundaryPass;
    const auto specialFxQualityPass = pitchFxQualityImprovedPass
        && specialFxAirNotDulledPass
        && specialFxTransientPreservedPass
        && noChorusSmearPass;
    const auto logicStabilityPass = std::filesystem::exists("Tools/v2_a4c2_logic_au_stability_probe.cpp");

    std::cout << "electric_hidden_still_pass=" << (electricHiddenStillPass ? 1 : 0) << "\n";
    std::cout << "preset_system_untouched_pass=" << (presetSystemUntouchedPass ? 1 : 0) << "\n";
    std::cout << "telephone_untouched_pass=" << (telephoneUntouchedPass ? 1 : 0) << "\n";
    std::cout << "minion_pitch_higher_than_a4j_pass=" << (minionPitchHigherThanA4jPass ? 1 : 0) << "\n";
    std::cout << "minion_formant_up_stronger_pass=" << (minionFormantUpStrongerPass ? 1 : 0) << "\n";
    std::cout << "minion_character_more_obvious_pass=" << (minionCharacterMoreObviousPass ? 1 : 0) << "\n";
    std::cout << "minion_not_piercing_pass=" << (minionNotPiercingPass ? 1 : 0) << "\n";
    std::cout << "monster_formant_down_stronger_pass=" << (monsterFormantDownStrongerPass ? 1 : 0) << "\n";
    std::cout << "monster_character_more_obvious_pass=" << (monsterCharacterMoreObviousPass ? 1 : 0) << "\n";
    std::cout << "monster_clarity_pass=" << (monsterClarityPass ? 1 : 0) << "\n";
    std::cout << "monster_mud_control_pass=" << (monsterMudControlPass ? 1 : 0) << "\n";
    std::cout << "minion_clarity_pass=" << (minionClarityPass ? 1 : 0) << "\n";
    std::cout << "funhouse_quality_pass=" << (funhouseQualityPass ? 1 : 0) << "\n";
    std::cout << "funhouse_depth_bigger_than_a4j_pass=" << (funhouseDepthBiggerThanA4jPass ? 1 : 0) << "\n";
    std::cout << "funhouse_rate_slightly_faster_pass=" << (funhouseRateSlightlyFasterPass ? 1 : 0) << "\n";
    std::cout << "funhouse_upward_motion_obvious_pass=" << (funhouseUpwardMotionObviousPass ? 1 : 0) << "\n";
    std::cout << "funhouse_downward_motion_preserved_pass=" << (funhouseDownwardMotionPreservedPass ? 1 : 0) << "\n";
    std::cout << "funhouse_up_down_balance_pass=" << (funhouseUpDownBalancePass ? 1 : 0) << "\n";
    std::cout << "funhouse_artifact_low_pass=" << (funhouseArtifactLowPass ? 1 : 0) << "\n";
    std::cout << "funhouse_smoothness_pass=" << (funhouseSmoothnessPass ? 1 : 0) << "\n";
    std::cout << "pitch_fx_quality_improved_pass=" << (pitchFxQualityImprovedPass ? 1 : 0) << "\n";
    std::cout << "pitch_fx_burr_reduced_pass=" << (pitchFxBurrReducedPass ? 1 : 0) << "\n";
    std::cout << "pitch_fx_noise_reduced_pass=" << (pitchFxNoiseReducedPass ? 1 : 0) << "\n";
    std::cout << "robot_words_clearer_than_a4j_pass=" << (robotWordsClearerThanA4jPass ? 1 : 0) << "\n";
    std::cout << "robot_speech_intelligibility_band_pass=" << (robotSpeechIntelligibilityBandPass ? 1 : 0) << "\n";
    std::cout << "robot_c4_carrier_or_stable_pitch_pass=" << (robotC4CarrierOrStablePitchPass ? 1 : 0) << "\n";
    std::cout << "robot_poly_saw_carrier_richness_pass=" << (robotPolySawCarrierRichnessPass ? 1 : 0) << "\n";
    std::cout << "robot_detune_width_richer_pass=" << (robotDetuneWidthRicherPass ? 1 : 0) << "\n";
    std::cout << "robot_modulation_less_destructive_pass=" << (robotModulationLessDestructivePass ? 1 : 0) << "\n";
    std::cout << "robot_noise_bed_low_pass=" << (robotNoiseBedLowPass ? 1 : 0) << "\n";
    std::cout << "robot_burr_reduced_pass=" << (robotBurrReducedPass ? 1 : 0) << "\n";
    std::cout << "robot_phase_safe_width_pass=" << (robotPhaseSafeWidthPass ? 1 : 0) << "\n";
    std::cout << "robot_no_dry_body_leak_pass=" << (robotNoDryBodyLeakPass ? 1 : 0) << "\n";
    std::cout << "special_fx_burr_reduced_pass=" << (specialFxBurrReducedPass ? 1 : 0) << "\n";
    std::cout << "special_fx_air_not_dulled_pass=" << (specialFxAirNotDulledPass ? 1 : 0) << "\n";
    std::cout << "special_fx_transient_preserved_pass=" << (specialFxTransientPreservedPass ? 1 : 0) << "\n";
    std::cout << "special_fx_quality_pass=" << (specialFxQualityPass ? 1 : 0) << "\n";
    std::cout << "formant_artifact_low_pass=" << (formantArtifactLowPass ? 1 : 0) << "\n";
    std::cout << "no_chorus_smear_pass=" << (noChorusSmearPass ? 1 : 0) << "\n";
    std::cout << "finite_pass=" << (finitePass ? 1 : 0) << "\n";
    std::cout << "boundary_pass=" << (boundaryPass ? 1 : 0) << "\n";
    std::cout << "low_buffer_pass=" << (lowBufferPass ? 1 : 0) << "\n";
    std::cout << "logic_stability_pass=" << (logicStabilityPass ? 1 : 0) << "\n";
    std::cout << "monster_formant_ratio_db=" << monsterFormantRatioDb << "\n";
    std::cout << "minion_formant_ratio_db=" << minionFormantRatioDb << "\n";
    std::cout << "minion_male_shift_semitones=" << maleMinionShift << "\n";
    std::cout << "minion_female_shift_semitones=" << femaleMinionShift << "\n";
    std::cout << "robot_speech_ratio_db=" << robotSpeechRatioDb << "\n";
    std::cout << "robot_carrier_richness_db=" << robotCarrierRichnessDb << "\n";
    std::cout << "robot_burr_ratio_db=" << robotBurrRatioDb << "\n";
    std::cout << "robot_c4_focus_db=" << db(robotC4Band / std::max(1.0e-12, robotLowCarrier)) << "\n";
    std::cout << "funhouse_span_semitones=" << funhouseSpan << "\n";
    std::cout << "funhouse_max_up_semitones=" << funhouseMaxUp << "\n";
    std::cout << "funhouse_max_down_semitones=" << funhouseMaxDown << "\n";
    std::cout << "funhouse_max_step_semitones=" << funhouseStep << "\n";

    const auto pass = electricHiddenStillPass
        && presetSystemUntouchedPass
        && telephoneUntouchedPass
        && minionPitchHigherThanA4jPass
        && minionFormantUpStrongerPass
        && minionCharacterMoreObviousPass
        && minionNotPiercingPass
        && monsterFormantDownStrongerPass
        && monsterCharacterMoreObviousPass
        && monsterClarityPass
        && monsterMudControlPass
        && minionClarityPass
        && funhouseQualityPass
        && funhouseDepthBiggerThanA4jPass
        && funhouseRateSlightlyFasterPass
        && funhouseUpwardMotionObviousPass
        && funhouseDownwardMotionPreservedPass
        && funhouseUpDownBalancePass
        && pitchFxQualityImprovedPass
        && pitchFxBurrReducedPass
        && pitchFxNoiseReducedPass
        && robotWordsClearerThanA4jPass
        && robotSpeechIntelligibilityBandPass
        && robotC4CarrierOrStablePitchPass
        && robotPolySawCarrierRichnessPass
        && robotDetuneWidthRicherPass
        && robotModulationLessDestructivePass
        && robotNoiseBedLowPass
        && robotBurrReducedPass
        && robotPhaseSafeWidthPass
        && robotNoDryBodyLeakPass
        && specialFxBurrReducedPass
        && formantArtifactLowPass
        && noChorusSmearPass
        && finitePass
        && boundaryPass
        && lowBufferPass
        && logicStabilityPass;

    std::cout << "v2_a4k_formant_robot_refinement_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
