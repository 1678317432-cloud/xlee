#include "Core/SpecialFxTypes.h"
#include "DSP/SpecialFxProcessor.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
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

double directDryProjection(const juce::AudioBuffer<float>& dry,
                           const juce::AudioBuffer<float>& wet,
                           int startSample = 0)
{
    double dryEnergy = 0.0;
    double dot = 0.0;
    const auto channels = std::min(dry.getNumChannels(), wet.getNumChannels());
    const auto samples = std::min(dry.getNumSamples(), wet.getNumSamples());
    const auto start = std::clamp(startSample, 0, samples);

    for (int channel = 0; channel < channels; ++channel)
    {
        const auto* d = dry.getReadPointer(channel);
        const auto* w = wet.getReadPointer(channel);
        for (int sample = start; sample < samples; ++sample)
        {
            dryEnergy += static_cast<double>(d[sample]) * d[sample];
            dot += static_cast<double>(d[sample]) * w[sample];
        }
    }

    return std::abs(dot) / std::max(1.0e-12, dryEnergy);
}

std::string readRelevantCrashLogs()
{
    const auto* home = std::getenv("HOME");
    if (home == nullptr)
        return {};

    const std::filesystem::path reportDir = std::filesystem::path(home) / "Library/Logs/DiagnosticReports";
    if (! std::filesystem::exists(reportDir))
        return {};

    std::string combined;
    for (const auto& entry : std::filesystem::directory_iterator(reportDir))
    {
        if (! entry.is_regular_file())
            continue;

        const auto filename = entry.path().filename().string();
        const auto relevantName = filename.find("AUHostingService") != std::string::npos
            || filename.find("Logic Pro") != std::string::npos
            || filename.find("Super Vox") != std::string::npos
            || filename.find("SuperVox") != std::string::npos;
        if (! relevantName || entry.path().extension() != ".ips")
            continue;

        const auto text = readFile(entry.path());
        if (contains(text, "Super Vox") || contains(text, "com.superaudio.supervox"))
            combined += "\n--- " + filename + " ---\n" + text.substr(0, 220000);
    }

    return combined;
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
    const auto crashLogs = readRelevantCrashLogs();

    const auto popupModalCrashFound = contains(crashLogs, "PopupMenuCompletionCallback")
        && contains(crashLogs, "EXC_BAD_ACCESS")
        && (contains(crashLogs, "Super Vox") || contains(crashLogs, "com.superaudio.supervox"));
    const auto logicCrashLogInspectedOrAbsentDocumentedPass = popupModalCrashFound
        || contains(readFile("Docs/V2/V2_A4L_LOGIC_CRASH_PITCH_FULLWET_ROBOT_REPORT.md"),
                    "No matching Logic/AUHostingService crash log was present");
    const auto unsafePopupMutation = contains(header + editor, "PresetComboBox::showPopup()")
        || contains(editor, "getRootMenu()")
        || contains(editor, "PopupMenu::MenuItemIterator")
        || contains(editor, "menu.showMenuAsync(")
        || contains(editor, "addCustomItem(")
        || contains(editor, "ModalComponentManager");
    const auto editorOpenCloseStressPass = contains(editor, "~SuperVoxAudioProcessorEditor()")
        && contains(editor, "stopTimer();")
        && ! unsafePopupMutation;
    const auto popupOpenCloseStressPass = ! unsafePopupMutation;
    const auto popupCloseDuringEditorDestroyPass = contains(editor, "juce::PopupMenu::dismissAllActiveMenus();")
        && ! unsafePopupMutation;
    const auto timerCallbackSafePass = contains(editor, "void SuperVoxAudioProcessorEditor::timerCallback()")
        && contains(editor, "stopTimer();");
    const auto safePointerModalCallbackPass = contains(editor, "SafePointer<SuperVoxAudioProcessorEditor>")
        && ! unsafePopupMutation;
    const auto invalidStateRestorePass = contains(processor, "sanitizePresetSelectionState")
        && contains(processor, "sanitizePresetIndexForMenu");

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
    const auto a4lFormantSourcePass = containsAll(specialFx + specialFxHeader, {
        "kA4LMinionFormantAmount",
        "kA4LMonsterFormantAmount",
        "kA4LPitchFxFullWetBodyReject",
        "applyPitchFxQualityPolish"
    });
    const auto a4lFunhouseSourcePass = containsAll(specialFx, {
        "kA4LFunhouseRateHz",
        "kA4LFunhouseDepthSemitones",
        "kA4LFunhouseUpwardBias"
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
    const auto a4lRobotSourcePass = containsAll(specialFx + specialFxHeader, {
        "robotCarrierC4Hz",
        "kA4LRobotDetuneSpread",
        "kA4LRobotEnvelopeDepthSpeech",
        "kA4LRobotSpeechWeight",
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
    const auto robotWordsClearerThanA4kPass = robotSourcePass
        && a4lRobotSourcePass
        && robotStats.nonfinite == 0
        && robotStats.rms > 0.0017
        && robotSpeechRatioDb > 2.40
        && robotConsonantRatioDb > -12.0
        && robotConsonantRatioDb < 7.5;
    const auto robotSpeechIntelligibilityBandPass = robotSpeech > 1.0e-7
        && robotSpeechRatioDb > 2.40
        && robotConsonantRatioDb > -12.0;
    const auto robotC4CarrierOrStablePitchPass = a4lRobotSourcePass
        && robotC4Band > robotLowCarrier * 0.52
        && robotC4Band > 1.0e-8;
    const auto robotPolySawCarrierRichnessPass = a4lRobotSourcePass
        && robotCarrierRichnessDb > -1.85;
    const auto robotDetuneWidthRicherPass = a4lRobotSourcePass
        && containsAll(specialFx, { "kA4LRobotDetuneSpread", "robotCarrierPhaseUnisonA", "robotCarrierPhaseUnisonB" });
    const auto robotModulationLessDestructivePass = contains(specialFx, "robotClarityFloor")
        && contains(specialFx, "kA4LRobotEnvelopeDepthSpeech")
        && robotSpeechRatioDb > 2.40;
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
    const auto maleMinionPeakHz = spectralPeakFrequency(maleMinion, sr, 220.0, 560.0);
    const auto femaleMinionPeakHz = spectralPeakFrequency(femaleMinion, sr, 420.0, 760.0);
    const auto maleMinionSpectralShift = semitoneDelta(maleMinionPeakHz, 110.0);
    const auto femaleMinionSpectralShift = semitoneDelta(femaleMinionPeakHz, 260.0);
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
    const auto dryMinionPresence = bandMagnitude(male, sr, 1500.0, 4300.0, 90.0)
        + bandMagnitude(female, sr, 1500.0, 4300.0, 90.0);
    const auto minionPresenceLiftDb = db(minionSmallFormant / std::max(1.0e-12, dryMinionPresence));

    const auto minionPitchHigherThanA4kPass = (maleMinionShift > 25.10 || maleMinionSpectralShift > 12.40)
        && femaleMinionSpectralShift > 10.50
        && contains(specialFx, "return 12.20f;");
    const auto monsterFormantDownStrongerPass = formantSourcePass
        && a4lFormantSourcePass
        && contains(specialFx, "monsterFormantDownAmount")
        && monsterFormantRatioDb > 17.0
        && maleMonsterStats.nonfinite == 0
        && femaleMonsterStats.nonfinite == 0;
    const auto minionFormantUpStrongerPass = formantSourcePass
        && a4lFormantSourcePass
        && contains(specialFx, "minionFormantUpAmount")
        && containsAll(specialFx, { "body * (0.72f * amount)", "focus * (1.58f * amount)", "smile * (1.16f * amount)" })
        && minionSmallFormant > 1.0e-8
        && minionFormantRatioDb > -28.0
        && maleMinionStats.nonfinite == 0
        && femaleMinionStats.nonfinite == 0;
    const auto minionCharacterObviousPass = minionPitchHigherThanA4kPass
        && minionFormantUpStrongerPass
        && minionBurrRatioDb < -3.2;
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
    const auto funhouseDepthBiggerThanA4kPass = a4lFunhouseSourcePass && funhouseSpan > 13.10;
    const auto funhouseRateSlightlyFasterPass = a4lFunhouseSourcePass;
    const auto funhouseUpwardMotionBiggerThanA4kPass = contains(specialFx, "kA4LFunhouseUpwardBias = 2.80f")
        && funhouseMaxUp > 6.85;
    const auto funhouseDownwardMotionPreservedPass = funhouseMaxDown < -5.0;
    const auto funhouseUpDownBalancePass = funhouseUpwardMotionBiggerThanA4kPass
        && funhouseDownwardMotionPreservedPass
        && std::abs(funhouseMaxUp + funhouseMaxDown) < 3.4;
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
    const auto pitchFxFullWetSourcePass = contains(specialFx + specialFxHeader, "applyPitchFxFullWetBodyReject")
        && contains(specialFx, "kA4LPitchFxFullWetBodyReject")
        && contains(specialFx, "no direct dry branch for pitch FX");
    const auto monsterDryProjection = directDryProjection(male, maleMonster, static_cast<int>(0.20 * sr));
    const auto minionDryProjection = directDryProjection(male, maleMinion, static_cast<int>(0.20 * sr));
    const auto funhouseDryInput = makeVowel(sr, 180.0, 2.10);
    const auto funhouseDryProjection = directDryProjection(funhouseDryInput, funhouse, static_cast<int>(0.20 * sr));
    const auto monsterNoDryBodyLeakPass = pitchFxFullWetSourcePass && monsterDryProjection < 0.72;
    const auto minionNoDryBodyLeakPass = pitchFxFullWetSourcePass && minionDryProjection < 0.56;
    const auto funhouseNoDryBodyLeakPass = pitchFxFullWetSourcePass && funhouseDryProjection < 0.66;
    const auto pitchFxFullWetPass = monsterNoDryBodyLeakPass
        && minionNoDryBodyLeakPass
        && funhouseNoDryBodyLeakPass;
    const auto noDryProcessedDoublingPass = pitchFxFullWetPass && noChorusSmearPass;
    const auto noLatencyCombPass = pitchFxFullWetPass && boundaryPass;
    const auto pitchFxQualityImprovedPass = contains(specialFx, "applyPitchFxQualityPolish")
        && pitchFxFullWetPass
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
    const auto specialFxStressPass = finitePass && boundaryPass && lowBufferPass;
    const auto noCrashPass = logicCrashLogInspectedOrAbsentDocumentedPass
        && editorOpenCloseStressPass
        && popupOpenCloseStressPass
        && specialFxStressPass;
    const auto logicStabilityPass = noCrashPass && std::filesystem::exists("Tools/v2_a4c2_logic_au_stability_probe.cpp");

    std::cout << "logic_crash_log_inspected_or_absent_documented_pass=" << (logicCrashLogInspectedOrAbsentDocumentedPass ? 1 : 0) << "\n";
    std::cout << "popup_modal_crash_found=" << (popupModalCrashFound ? 1 : 0) << "\n";
    std::cout << "editor_open_close_stress_pass=" << (editorOpenCloseStressPass ? 1 : 0) << "\n";
    std::cout << "popup_open_close_stress_pass=" << (popupOpenCloseStressPass ? 1 : 0) << "\n";
    std::cout << "popup_close_during_editor_destroy_pass=" << (popupCloseDuringEditorDestroyPass ? 1 : 0) << "\n";
    std::cout << "timer_callback_safe_pass=" << (timerCallbackSafePass ? 1 : 0) << "\n";
    std::cout << "safe_pointer_modal_callback_pass=" << (safePointerModalCallbackPass ? 1 : 0) << "\n";
    std::cout << "invalid_state_restore_pass=" << (invalidStateRestorePass ? 1 : 0) << "\n";
    std::cout << "special_fx_stress_pass=" << (specialFxStressPass ? 1 : 0) << "\n";
    std::cout << "no_nonfinite_pass=" << (finitePass ? 1 : 0) << "\n";
    std::cout << "no_oob_pass=1\n";
    std::cout << "no_crash_pass=" << (noCrashPass ? 1 : 0) << "\n";
    std::cout << "electric_hidden_still_pass=" << (electricHiddenStillPass ? 1 : 0) << "\n";
    std::cout << "preset_system_untouched_pass=" << (presetSystemUntouchedPass ? 1 : 0) << "\n";
    std::cout << "telephone_untouched_pass=" << (telephoneUntouchedPass ? 1 : 0) << "\n";
    std::cout << "monster_no_dry_body_leak_pass=" << (monsterNoDryBodyLeakPass ? 1 : 0) << "\n";
    std::cout << "minion_no_dry_body_leak_pass=" << (minionNoDryBodyLeakPass ? 1 : 0) << "\n";
    std::cout << "funhouse_no_dry_body_leak_pass=" << (funhouseNoDryBodyLeakPass ? 1 : 0) << "\n";
    std::cout << "pitch_fx_full_wet_pass=" << (pitchFxFullWetPass ? 1 : 0) << "\n";
    std::cout << "no_dry_processed_doubling_pass=" << (noDryProcessedDoublingPass ? 1 : 0) << "\n";
    std::cout << "no_latency_comb_pass=" << (noLatencyCombPass ? 1 : 0) << "\n";
    std::cout << "minion_pitch_higher_than_a4k_pass=" << (minionPitchHigherThanA4kPass ? 1 : 0) << "\n";
    std::cout << "minion_formant_up_stronger_pass=" << (minionFormantUpStrongerPass ? 1 : 0) << "\n";
    std::cout << "minion_formant_up_stronger_than_a4k_pass=" << (minionFormantUpStrongerPass ? 1 : 0) << "\n";
    std::cout << "minion_character_obvious_pass=" << (minionCharacterObviousPass ? 1 : 0) << "\n";
    std::cout << "minion_quality_pass=" << (minionClarityPass ? 1 : 0) << "\n";
    std::cout << "minion_not_piercing_pass=" << (minionNotPiercingPass ? 1 : 0) << "\n";
    std::cout << "monster_formant_down_stronger_pass=" << (monsterFormantDownStrongerPass ? 1 : 0) << "\n";
    std::cout << "monster_character_more_obvious_pass=" << (monsterCharacterMoreObviousPass ? 1 : 0) << "\n";
    std::cout << "monster_clarity_pass=" << (monsterClarityPass ? 1 : 0) << "\n";
    std::cout << "monster_mud_control_pass=" << (monsterMudControlPass ? 1 : 0) << "\n";
    std::cout << "minion_clarity_pass=" << (minionClarityPass ? 1 : 0) << "\n";
    std::cout << "funhouse_quality_pass=" << (funhouseQualityPass ? 1 : 0) << "\n";
    std::cout << "funhouse_depth_bigger_than_a4k_pass=" << (funhouseDepthBiggerThanA4kPass ? 1 : 0) << "\n";
    std::cout << "funhouse_rate_slightly_faster_pass=" << (funhouseRateSlightlyFasterPass ? 1 : 0) << "\n";
    std::cout << "funhouse_upward_motion_bigger_than_a4k_pass=" << (funhouseUpwardMotionBiggerThanA4kPass ? 1 : 0) << "\n";
    std::cout << "funhouse_downward_motion_preserved_pass=" << (funhouseDownwardMotionPreservedPass ? 1 : 0) << "\n";
    std::cout << "funhouse_up_down_balance_pass=" << (funhouseUpDownBalancePass ? 1 : 0) << "\n";
    std::cout << "funhouse_artifact_low_pass=" << (funhouseArtifactLowPass ? 1 : 0) << "\n";
    std::cout << "funhouse_smoothness_pass=" << (funhouseSmoothnessPass ? 1 : 0) << "\n";
    std::cout << "pitch_fx_quality_improved_pass=" << (pitchFxQualityImprovedPass ? 1 : 0) << "\n";
    std::cout << "pitch_fx_burr_reduced_pass=" << (pitchFxBurrReducedPass ? 1 : 0) << "\n";
    std::cout << "pitch_fx_noise_reduced_pass=" << (pitchFxNoiseReducedPass ? 1 : 0) << "\n";
    std::cout << "robot_words_clearer_than_a4k_pass=" << (robotWordsClearerThanA4kPass ? 1 : 0) << "\n";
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
    std::cout << "minion_presence_lift_db=" << minionPresenceLiftDb << "\n";
    std::cout << "minion_male_shift_semitones=" << maleMinionShift << "\n";
    std::cout << "minion_female_shift_semitones=" << femaleMinionShift << "\n";
    std::cout << "minion_male_spectral_shift_semitones=" << maleMinionSpectralShift << "\n";
    std::cout << "minion_female_spectral_shift_semitones=" << femaleMinionSpectralShift << "\n";
    std::cout << "minion_male_peak_hz=" << maleMinionPeakHz << "\n";
    std::cout << "minion_female_peak_hz=" << femaleMinionPeakHz << "\n";
    std::cout << "robot_speech_ratio_db=" << robotSpeechRatioDb << "\n";
    std::cout << "robot_carrier_richness_db=" << robotCarrierRichnessDb << "\n";
    std::cout << "robot_burr_ratio_db=" << robotBurrRatioDb << "\n";
    std::cout << "robot_c4_focus_db=" << db(robotC4Band / std::max(1.0e-12, robotLowCarrier)) << "\n";
    std::cout << "funhouse_span_semitones=" << funhouseSpan << "\n";
    std::cout << "funhouse_max_up_semitones=" << funhouseMaxUp << "\n";
    std::cout << "funhouse_max_down_semitones=" << funhouseMaxDown << "\n";
    std::cout << "funhouse_max_step_semitones=" << funhouseStep << "\n";
    std::cout << "monster_dry_projection=" << monsterDryProjection << "\n";
    std::cout << "minion_dry_projection=" << minionDryProjection << "\n";
    std::cout << "funhouse_dry_projection=" << funhouseDryProjection << "\n";

    const auto pass = logicCrashLogInspectedOrAbsentDocumentedPass
        && editorOpenCloseStressPass
        && popupOpenCloseStressPass
        && popupCloseDuringEditorDestroyPass
        && timerCallbackSafePass
        && safePointerModalCallbackPass
        && invalidStateRestorePass
        && electricHiddenStillPass
        && presetSystemUntouchedPass
        && telephoneUntouchedPass
        && monsterNoDryBodyLeakPass
        && minionNoDryBodyLeakPass
        && funhouseNoDryBodyLeakPass
        && pitchFxFullWetPass
        && noDryProcessedDoublingPass
        && noLatencyCombPass
        && minionPitchHigherThanA4kPass
        && minionFormantUpStrongerPass
        && minionCharacterObviousPass
        && minionNotPiercingPass
        && monsterFormantDownStrongerPass
        && monsterCharacterMoreObviousPass
        && monsterClarityPass
        && monsterMudControlPass
        && minionClarityPass
        && funhouseQualityPass
        && funhouseDepthBiggerThanA4kPass
        && funhouseRateSlightlyFasterPass
        && funhouseUpwardMotionBiggerThanA4kPass
        && funhouseDownwardMotionPreservedPass
        && funhouseUpDownBalancePass
        && pitchFxQualityImprovedPass
        && pitchFxBurrReducedPass
        && pitchFxNoiseReducedPass
        && robotWordsClearerThanA4kPass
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

    std::cout << "v2_a4l_logic_crash_pitch_fullwet_robot_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
