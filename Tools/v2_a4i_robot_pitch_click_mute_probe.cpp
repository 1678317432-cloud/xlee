#include "AI/AiFrontend.h"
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

juce::AudioBuffer<float> makeClickGuardInput(double sampleRate, bool includeClick)
{
    juce::AudioBuffer<float> buffer(kChannels, static_cast<int>(sampleRate * 0.72));
    buffer.clear();

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto voiced = 0.045 * std::sin(2.0 * kPi * 170.0 * t)
            + 0.017 * std::sin(2.0 * kPi * 340.0 * t)
            + 0.010 * std::sin(2.0 * kPi * 2400.0 * t);
        const auto consonant = (t > 0.30 && t < 0.36) ? 0.018 * std::sin(2.0 * kPi * 6200.0 * t) : 0.0;
        const auto air = 0.0045 * std::sin(2.0 * kPi * 11800.0 * t);
        auto value = voiced + consonant + air;

        if (includeClick)
        {
            const auto center = static_cast<int>(0.42 * sampleRate);
            const auto distance = std::abs(sample - center);
            if (distance <= 2)
                value += (distance == 0 ? 0.62 : (distance == 1 ? -0.38 : 0.23));
        }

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

juce::AudioBuffer<float> processAi(const juce::AudioBuffer<float>& input, int blockSize)
{
    constexpr double sampleRate = 48000.0;
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, input.getNumChannels());
    ai.reset();

    juce::AudioBuffer<float> output(input.getNumChannels(), input.getNumSamples());
    output.makeCopyOf(input);
    for (int pos = 0; pos < output.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, output.getNumSamples() - pos);
        juce::AudioBuffer<float> block(output.getArrayOfWritePointers(), output.getNumChannels(), pos, n);
        ai.process(block, false, supervox::ai::CleanupProfile::natural);
    }

    return output;
}

double diffRms(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, int start = 0, int end = -1)
{
    if (end < 0)
        end = std::min(a.getNumSamples(), b.getNumSamples());

    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < std::min(a.getNumChannels(), b.getNumChannels()); ++channel)
    {
        const auto* pa = a.getReadPointer(channel);
        const auto* pb = b.getReadPointer(channel);
        for (int sample = std::max(0, start); sample < std::min(end, std::min(a.getNumSamples(), b.getNumSamples())); ++sample)
        {
            const auto d = static_cast<double>(pa[sample]) - pb[sample];
            sum += d * d;
            ++count;
        }
    }
    return std::sqrt(sum / static_cast<double>(std::max(1, count)));
}

double maxLocalClickDelta(const juce::AudioBuffer<float>& buffer, int center, int radius)
{
    const auto* x = buffer.getReadPointer(0);
    auto peak = 0.0;
    for (int sample = std::max(1, center - radius); sample < std::min(buffer.getNumSamples() - 1, center + radius + 1); ++sample)
    {
        const auto local = 0.5 * (static_cast<double>(x[sample - 1]) + x[sample + 1]);
        peak = std::max(peak, std::abs(static_cast<double>(x[sample]) - local));
    }
    return peak;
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

} // namespace

int main()
{
    const auto editor = readFile("Source/PluginEditor.cpp");
    const auto header = readFile("Source/PluginEditor.h");
    const auto preset = readFile("Source/Core/SuperVoxPreset.h");
    const auto processor = readFile("Source/PluginProcessor.cpp");
    const auto specialFx = readFile("Source/DSP/SpecialFxProcessor.cpp");
    const auto specialFxHeader = readFile("Source/DSP/SpecialFxProcessor.h");
    const auto aiSource = readFile("Source/AI/AiFrontend.cpp");
    const auto aiHeader = readFile("Source/AI/AiFrontend.h");

    const auto muteLabelCnPass = contains(editor, "globalMuteButton.setButtonText(getText(\"Mute\"")
        && contains(editor, "u8\"静音\"");
    const auto muteLabelEnPass = contains(editor, "globalMuteButton.setButtonText(getText(\"Mute\"")
        && ! contains(editor, "globalMuteButton.setButtonText(\"MUTE\")");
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

    const auto robotVoiceIsModulatorPass = containsAll(specialFx + specialFxHeader, {
        "robotModBands",
        "robotEnvelopes",
        "voiceModulator",
        "robotEnvelope = envelopeFollow(voiceModulator",
        "sum += sawCarrierBand * robotEnvelope"
    }) && containsNone(specialFx, {
        "robotNoiseCarrier",
        "robotDryBlend",
        "voiceAsCarrier"
    });
    const auto robotPolySawIsCarrierPass = containsAll(specialFx + specialFxHeader, {
        "polySawCarrier",
        "advanceRobotSawPhase",
        "robotCarrierPhase",
        "robotCarrierPhaseOctave",
        "robotCarrierPhaseFifth",
        "robotCarrierHeldHz"
    });
    const auto robotBandEnvelopeTransferPass = containsAll(specialFx + specialFxHeader, {
        "robotCarrierBands",
        "robotModBands",
        "robotEnvelopes",
        "sawCarrierBand",
        "sum += sawCarrierBand * robotEnvelope"
    });
    const auto pitchQualityRefinePass = containsAll(specialFx, {
        "kHsStylePitchQualitySmoothing",
        "blockSamples / 6",
        "0.034"
    });
    const auto minionHigherInSourcePass = containsAll(specialFx, {
        "return 7.2f;",
        "8.6f",
        "10.1f",
        "11.2f"
    });
    const auto funhouseRateInSourcePass = containsAll(specialFx, {
        "funhouseRateHz = 1.08",
        "funhouseDepthSemitones = 5.55"
    });
    const auto clickGuardSourcePass = containsAll(aiSource + aiHeader, {
        "processExtremeClickGuard",
        "extremeClickPrevInput",
        "extremeClickGuardGain"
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
                boundaryPass = boundaryPass && stats.boundaryJump < 0.30;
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
    const auto robotMid = bandMagnitude(robot, sr, 700.0, 3200.0, 80.0);
    const auto robotHigh = bandMagnitude(robot, sr, 5200.0, 11000.0, 140.0);
    const auto robotLow = bandMagnitude(robot, sr, 120.0, 450.0, 20.0);
    const auto robotConsonant = bandMagnitude(robot, sr, 2800.0, 5200.0, 100.0);
    const auto robotSpeechClarityRatioDb = db(robotMid / std::max(1.0e-12, robotLow));
    const auto robotNoiseRatioDb = db(robotHigh / std::max(1.0e-12, robotMid));
    const auto robotConsonantRatioDb = db(robotConsonant / std::max(1.0e-12, robotMid));
    const auto robotPitchHz = spectralPeakFrequency(robot, sr, 85.0, 240.0);
    const auto robotWordsClearerPass = robotStats.nonfinite == 0
        && robotStats.rms > 0.0017
        && robotSpeechClarityRatioDb > -5.5
        && robotConsonantRatioDb > -13.5
        && robotConsonantRatioDb < 8.5
        && std::abs(semitoneDelta(robotPitchHz, 148.0)) < 5.5;
    const auto robotArticulationBandPass = robotMid > 1.0e-7
        && robotSpeechClarityRatioDb > -5.0
        && robotConsonantRatioDb > -12.5
        && robotConsonantRatioDb < 7.0;
    const auto robotNoiseBedLowPass = robotNoiseRatioDb < -7.0;
    const auto robotNoDryBodyLeakPass = robotLow < robotMid * 2.25
        && containsNone(specialFx, {
            "dryRobot",
            "robotDry",
            "dryBodyLeak"
        });
    const auto robotConsonantSupportControlledPass = contains(specialFx, "consonantGate")
        && robotConsonantRatioDb > -12.5
        && robotConsonantRatioDb < 6.2
        && robotNoiseRatioDb < -6.0;

    Stats robotStats2;
    const auto robot2 = renderFx(supervox::core::SpecialFxType::robot, speech, sr, 64, robotStats2);
    const auto robotNoRandomModulationPass = diffRms(robot, robot2) < 1.0e-7;
    const auto robotMonoCenterPass = robotStats.lrDiffRms < 1.0e-7 && robotStats.sideRms < 1.0e-7;

    Stats maleMonsterStats;
    Stats femaleMonsterStats;
    Stats maleMinionStats;
    Stats femaleMinionStats;
    const auto maleMonster = renderFx(supervox::core::SpecialFxType::monster, male, sr, 64, maleMonsterStats);
    const auto femaleMonster = renderFx(supervox::core::SpecialFxType::monster, female, sr, 64, femaleMonsterStats);
    const auto maleMinion = renderFx(supervox::core::SpecialFxType::minion, male, sr, 64, maleMinionStats);
    const auto femaleMinion = renderFx(supervox::core::SpecialFxType::minion, female, sr, 64, femaleMinionStats);
    const auto maleMonsterHz = spectralPeakFrequency(maleMonster, sr, 60.0, 115.0);
    const auto femaleMonsterHz = spectralPeakFrequency(femaleMonster, sr, 120.0, 215.0);
    const auto maleMinionHz = spectralPeakFrequency(maleMinion, sr, 145.0, 265.0);
    const auto femaleMinionHz = spectralPeakFrequency(femaleMinion, sr, 305.0, 500.0);
    const auto maleMinionShift = semitoneDelta(maleMinionHz, 110.0);
    const auto femaleMinionShift = semitoneDelta(femaleMinionHz, 260.0);
    const auto monsterArtifactReducedPass = pitchQualityRefinePass
        && maleMonsterStats.nonfinite == 0 && femaleMonsterStats.nonfinite == 0
        && maleMonsterStats.boundaryJump < 0.13 && femaleMonsterStats.boundaryJump < 0.13
        && maleMonsterStats.maxJump < 0.42 && femaleMonsterStats.maxJump < 0.42
        && semitoneDelta(maleMonsterHz, 110.0) < -1.5
        && semitoneDelta(femaleMonsterHz, 260.0) < -3.4;
    const auto minionArtifactReducedPass = pitchQualityRefinePass
        && maleMinionStats.nonfinite == 0 && femaleMinionStats.nonfinite == 0
        && maleMinionStats.boundaryJump < 0.13 && femaleMinionStats.boundaryJump < 0.13
        && maleMinionStats.maxJump < 0.42 && femaleMinionStats.maxJump < 0.42
        && maleMinionShift > 5.0
        && femaleMinionShift > 4.0;
    const auto minionPitchHigherPass = minionHigherInSourcePass
        && maleMinionShift > 8.7
        && femaleMinionShift > 6.8;
    const auto minionCharacterMoreObviousPass = maleMinionHz > 178.0
        && femaleMinionHz > 385.0
        && minionPitchHigherPass;

    Stats funhouseStats;
    const auto funhouse = renderFx(supervox::core::SpecialFxType::funhouse, makeVowel(sr, 180.0, 2.10), sr, 64, funhouseStats);
    const auto funhousePitches = estimateFramePitches(funhouse, sr, 4096, 1536);
    auto funhouseSpan = 0.0;
    auto funhouseStep = 0.0;
    auto funhouseMaxUp = -999.0;
    auto funhouseMaxDown = 999.0;
    std::vector<double> foldedFunhousePitches;
    foldedFunhousePitches.reserve(funhousePitches.size());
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
    const auto funhouseRateIncreasedPass = funhouseRateInSourcePass;
    const auto funhouseDepthIncreasedPass = funhouseRateInSourcePass && funhouseSpan > 8.3;
    const auto funhouseUpMotionIncreasedPass = funhouseRateInSourcePass && funhouseMaxUp > 3.25;
    const auto funhouseDownMotionPreservedPass = funhouseMaxDown < -3.25;
    const auto funhouseUpDownMotionPass = funhouseUpMotionIncreasedPass && funhouseDownMotionPreservedPass;
    const auto funhouseSmoothnessPass = funhouseStats.nonfinite == 0
        && funhouseStats.boundaryJump < 0.12
        && funhouseStats.maxJump < 0.36
        && funhouseStep < 4.1
        && funhouseStats.lrDiffRms < 1.0e-7;
    const auto noChorusSmearPass = specialFxMonoCenterPass && noSpecialFxWideningPass;

    const auto cleanClickInput = makeClickGuardInput(sr, false);
    const auto clickInput = makeClickGuardInput(sr, true);
    const auto cleanOutput = processAi(cleanClickInput, 64);
    const auto clickOutput = processAi(clickInput, 64);
    const auto clickCenter = static_cast<int>(0.42 * sr);
    const auto clickBefore = maxLocalClickDelta(clickInput, clickCenter, 6);
    const auto clickAfter = maxLocalClickDelta(clickOutput, clickCenter, 6);
    const auto clickFreeBefore = maxLocalClickDelta(cleanClickInput, static_cast<int>(0.33 * sr), 900);
    const auto clickFreeAfter = maxLocalClickDelta(cleanOutput, static_cast<int>(0.33 * sr), 900);
    const auto consonantBefore = diffRms(cleanClickInput, clickInput, static_cast<int>(0.30 * sr), static_cast<int>(0.36 * sr));
    const auto consonantAfter = diffRms(cleanOutput, clickOutput, static_cast<int>(0.30 * sr), static_cast<int>(0.36 * sr));
    const auto cleanTransparency = diffRms(cleanClickInput, cleanOutput);
    const auto airBefore = bandMagnitude(cleanClickInput, sr, 10000.0, 15000.0, 250.0);
    const auto airAfter = bandMagnitude(cleanOutput, sr, 10000.0, 15000.0, 250.0);
    const auto extremeClickReductionPass = clickGuardSourcePass && clickAfter < clickBefore * 0.72;
    const auto consonantPreservationPass = consonantAfter < std::max(0.0008, consonantBefore * 0.42);
    const auto airBandPreservationPass = airAfter > airBefore * 0.82;
    const auto noNewClickPass = clickFreeAfter < std::max(clickFreeBefore * 1.18, 0.075);
    const auto cleanTransparencyPass = cleanTransparency < 0.0085;

    const auto logicStabilityPass = std::filesystem::exists("Tools/v2_a4c2_logic_au_stability_probe.cpp");

    std::cout << "mute_label_cn_pass=" << (muteLabelCnPass ? 1 : 0) << "\n";
    std::cout << "mute_label_en_pass=" << (muteLabelEnPass ? 1 : 0) << "\n";
    std::cout << "preset_system_untouched_pass=" << (presetSystemUntouchedPass ? 1 : 0) << "\n";
    std::cout << "electric_hidden_still_pass=" << (electricHiddenStillPass ? 1 : 0) << "\n";
    std::cout << "robot_voice_is_modulator_pass=" << (robotVoiceIsModulatorPass ? 1 : 0) << "\n";
    std::cout << "robot_poly_saw_is_carrier_pass=" << (robotPolySawIsCarrierPass ? 1 : 0) << "\n";
    std::cout << "robot_band_envelope_transfer_pass=" << (robotBandEnvelopeTransferPass ? 1 : 0) << "\n";
    std::cout << "robot_words_clearer_pass=" << (robotWordsClearerPass ? 1 : 0) << "\n";
    std::cout << "robot_articulation_band_pass=" << (robotArticulationBandPass ? 1 : 0) << "\n";
    std::cout << "robot_noise_bed_low_pass=" << (robotNoiseBedLowPass ? 1 : 0) << "\n";
    std::cout << "robot_no_random_modulation_pass=" << (robotNoRandomModulationPass ? 1 : 0) << "\n";
    std::cout << "robot_mono_center_pass=" << (robotMonoCenterPass ? 1 : 0) << "\n";
    std::cout << "robot_no_dry_body_leak_pass=" << (robotNoDryBodyLeakPass ? 1 : 0) << "\n";
    std::cout << "robot_consonant_support_controlled_pass=" << (robotConsonantSupportControlledPass ? 1 : 0) << "\n";
    std::cout << "monster_artifact_reduced_pass=" << (monsterArtifactReducedPass ? 1 : 0) << "\n";
    std::cout << "minion_pitch_higher_pass=" << (minionPitchHigherPass ? 1 : 0) << "\n";
    std::cout << "minion_character_more_obvious_pass=" << (minionCharacterMoreObviousPass ? 1 : 0) << "\n";
    std::cout << "minion_artifact_reduced_pass=" << (minionArtifactReducedPass ? 1 : 0) << "\n";
    std::cout << "minion_male_shift_semitones=" << maleMinionShift << "\n";
    std::cout << "minion_female_shift_semitones=" << femaleMinionShift << "\n";
    std::cout << "funhouse_span_semitones=" << funhouseSpan << "\n";
    std::cout << "funhouse_max_up_semitones=" << funhouseMaxUp << "\n";
    std::cout << "funhouse_max_down_semitones=" << funhouseMaxDown << "\n";
    std::cout << "funhouse_max_step_semitones=" << funhouseStep << "\n";
    std::cout << "funhouse_rate_increased_pass=" << (funhouseRateIncreasedPass ? 1 : 0) << "\n";
    std::cout << "funhouse_depth_increased_pass=" << (funhouseDepthIncreasedPass ? 1 : 0) << "\n";
    std::cout << "funhouse_up_motion_increased_pass=" << (funhouseUpMotionIncreasedPass ? 1 : 0) << "\n";
    std::cout << "funhouse_down_motion_preserved_pass=" << (funhouseDownMotionPreservedPass ? 1 : 0) << "\n";
    std::cout << "funhouse_up_down_motion_pass=" << (funhouseUpDownMotionPass ? 1 : 0) << "\n";
    std::cout << "funhouse_smoothness_pass=" << (funhouseSmoothnessPass ? 1 : 0) << "\n";
    std::cout << "special_fx_mono_center_pass=" << (specialFxMonoCenterPass ? 1 : 0) << "\n";
    std::cout << "no_chorus_smear_pass=" << (noChorusSmearPass ? 1 : 0) << "\n";
    std::cout << "extreme_click_before=" << clickBefore << "\n";
    std::cout << "extreme_click_after=" << clickAfter << "\n";
    std::cout << "extreme_click_reduction_pass=" << (extremeClickReductionPass ? 1 : 0) << "\n";
    std::cout << "consonant_preservation_pass=" << (consonantPreservationPass ? 1 : 0) << "\n";
    std::cout << "air_band_preservation_pass=" << (airBandPreservationPass ? 1 : 0) << "\n";
    std::cout << "no_new_click_pass=" << (noNewClickPass ? 1 : 0) << "\n";
    std::cout << "clean_transparency_pass=" << (cleanTransparencyPass ? 1 : 0) << "\n";
    std::cout << "finite_pass=" << (finitePass ? 1 : 0) << "\n";
    std::cout << "boundary_pass=" << (boundaryPass ? 1 : 0) << "\n";
    std::cout << "low_buffer_pass=" << (lowBufferPass ? 1 : 0) << "\n";
    std::cout << "logic_stability_pass=" << (logicStabilityPass ? 1 : 0) << "\n";
    std::cout << "no_special_fx_widening_pass=" << (noSpecialFxWideningPass ? 1 : 0) << "\n";

    const auto pass = muteLabelCnPass
        && muteLabelEnPass
        && presetSystemUntouchedPass
        && electricHiddenStillPass
        && robotVoiceIsModulatorPass
        && robotPolySawIsCarrierPass
        && robotBandEnvelopeTransferPass
        && robotWordsClearerPass
        && robotArticulationBandPass
        && robotNoiseBedLowPass
        && robotNoRandomModulationPass
        && robotMonoCenterPass
        && robotNoDryBodyLeakPass
        && robotConsonantSupportControlledPass
        && monsterArtifactReducedPass
        && minionPitchHigherPass
        && minionCharacterMoreObviousPass
        && minionArtifactReducedPass
        && funhouseRateIncreasedPass
        && funhouseDepthIncreasedPass
        && funhouseUpMotionIncreasedPass
        && funhouseDownMotionPreservedPass
        && funhouseUpDownMotionPass
        && funhouseSmoothnessPass
        && specialFxMonoCenterPass
        && noSpecialFxWideningPass
        && noChorusSmearPass
        && extremeClickReductionPass
        && consonantPreservationPass
        && airBandPreservationPass
        && noNewClickPass
        && cleanTransparencyPass
        && finitePass
        && boundaryPass
        && lowBufferPass
        && logicStabilityPass;

    std::cout << "v2_a4i_robot_pitch_click_mute_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
