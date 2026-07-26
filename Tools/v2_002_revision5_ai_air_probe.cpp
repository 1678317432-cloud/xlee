#include "AI/AiFrontend.h"
#include "DSP/SuperDSPBase.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <string>

namespace
{
constexpr auto sampleRate = 48000.0;
constexpr auto channels = 2;
constexpr auto pi = juce::MathConstants<double>::pi;

double gainToDb(double gain) noexcept
{
    return gain > 1.0e-14 ? 20.0 * std::log10(gain) : -280.0;
}

double dbToGain(double decibels) noexcept
{
    return std::pow(10.0, decibels / 20.0);
}

int traceRealInput(const std::string& inputPath,
                   const std::string& csvPath,
                   int blockSize)
{
    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(
        formatManager.createReaderFor(juce::File(inputPath)));
    if (reader == nullptr)
    {
        std::cerr << "trace_input_read_failed=" << inputPath << '\n';
        return 2;
    }

    if (std::abs(reader->sampleRate - sampleRate) > 1.0)
    {
        std::cerr << "trace_input_sample_rate=" << reader->sampleRate
                  << " expected=" << sampleRate << '\n';
        return 3;
    }

    blockSize = juce::jlimit(16, 4096, blockSize);
    std::ofstream csv(csvPath, std::ios::trunc);
    if (! csv)
    {
        std::cerr << "trace_csv_open_failed=" << csvPath << '\n';
        return 4;
    }

    csv << "time_s,input_rms_db,input_peak_db,output_rms_db,delta_db,"
           "cleanup_gain,music_decision,auto_denoise,spectral_cleanup,"
           "music_speech_protection,dry_voice_confidence,"
           "background_noise_confidence,noise_safety_gain,"
           "sustained_ess_ratio,sustained_presence_ratio,spectral_novelty,"
           "pitch_periodicity,"
           "block_ess_ratio,block_presence_ratio,stationary_ess_reference,"
           "stationary_presence_reference,stationary_noise,tail_samples,speech_gate_open\n";

    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();

    juce::AudioBuffer<float> block(channels, blockSize);
    const auto totalSamples = reader->lengthInSamples;
    auto previousCleanup = ai.getCleanupGainDebug();
    auto previousDecision = ai.getMusicDecisionDebugAmount();
    auto previousGate = ai.getSpeechGateDebugOpen();
    auto maximumCleanupStep = 0.0f;
    auto maximumDecisionStep = 0.0f;
    auto minimumCleanupGain = 1.0f;
    int gateTransitions = 0;
    int fanBaselineGateOpenBlocks = 0;
    int fanBaselineBlocks = 0;

    for (juce::int64 position = 0; position < totalSamples; position += blockSize)
    {
        const auto count = static_cast<int>(
            juce::jmin<juce::int64>(blockSize, totalSamples - position));
        block.clear();
        if (! reader->read(&block, 0, count, position, true, false))
        {
            std::cerr << "trace_input_read_block_failed_at=" << position << '\n';
            return 5;
        }
        block.copyFrom(1, 0, block, 0, 0, count);

        double inputSquares = 0.0;
        auto inputPeak = 0.0f;
        for (int sample = 0; sample < count; ++sample)
        {
            const auto value = block.getSample(0, sample);
            inputSquares += static_cast<double>(value) * value;
            inputPeak = juce::jmax(inputPeak, std::abs(value));
        }

        ai.process(block, false, supervox::ai::CleanupProfile::natural);

        double outputSquares = 0.0;
        for (int sample = 0; sample < count; ++sample)
        {
            const auto value = block.getSample(0, sample);
            outputSquares += static_cast<double>(value) * value;
        }

        const auto inputRms = std::sqrt(inputSquares / static_cast<double>(juce::jmax(1, count)));
        const auto outputRms = std::sqrt(outputSquares / static_cast<double>(juce::jmax(1, count)));
        const auto inputRmsDb = gainToDb(inputRms);
        const auto outputRmsDb = gainToDb(outputRms);
        const auto cleanup = ai.getCleanupGainDebug();
        const auto decision = ai.getMusicDecisionDebugAmount();
        const auto gate = ai.getSpeechGateDebugOpen();
        maximumCleanupStep = juce::jmax(maximumCleanupStep, std::abs(cleanup - previousCleanup));
        maximumDecisionStep = juce::jmax(maximumDecisionStep, std::abs(decision - previousDecision));
        minimumCleanupGain = juce::jmin(minimumCleanupGain, cleanup);
        if (gate != previousGate)
            ++gateTransitions;

        const auto timeSeconds = static_cast<double>(position) / sampleRate;
        if (timeSeconds < 8.0)
        {
            ++fanBaselineBlocks;
            if (gate)
                ++fanBaselineGateOpenBlocks;
        }

        csv << timeSeconds << ','
            << inputRmsDb << ','
            << gainToDb(inputPeak) << ','
            << outputRmsDb << ','
            << outputRmsDb - inputRmsDb << ','
            << cleanup << ','
            << decision << ','
            << ai.getAutoDenoiseDebugAmount() << ','
            << ai.getMusicSpectralCleanupDebugAmount() << ','
            << ai.getMusicSpeechProtectionDebugAmount() << ','
            << ai.getDryVoiceConfidenceDebugAmount() << ','
            << ai.getBackgroundNoiseConfidenceDebugAmount() << ','
            << ai.getNoiseSafetyDebugGain() << ','
            << ai.getMusicSustainedEssRatioDebug() << ','
            << ai.getMusicSustainedPresenceRatioDebug() << ','
            << ai.getMusicSpectralNoveltyDebug() << ','
            << ai.getMusicPitchPeriodicityDebug() << ','
            << ai.getMusicBlockEssRatioDebug() << ','
            << ai.getMusicBlockPresenceRatioDebug() << ','
            << ai.getMusicStationaryEssReferenceDebug() << ','
            << ai.getMusicStationaryPresenceReferenceDebug() << ','
            << (ai.getMusicStationaryNoiseDebug() ? 1 : 0) << ','
            << ai.getTailPreserveDebugSamples() << ','
            << (gate ? 1 : 0) << '\n';

        previousCleanup = cleanup;
        previousDecision = decision;
        previousGate = gate;
    }

    std::cout << "trace_input=" << inputPath << '\n'
              << "trace_csv=" << csvPath << '\n'
              << "trace_samples=" << totalSamples << '\n'
              << "trace_block_size=" << blockSize << '\n'
              << "trace_maximum_cleanup_step=" << maximumCleanupStep << '\n'
              << "trace_maximum_decision_step=" << maximumDecisionStep << '\n'
              << "trace_minimum_cleanup_gain=" << minimumCleanupGain << '\n'
              << "trace_gate_transitions=" << gateTransitions << '\n'
              << "trace_fan_baseline_gate_open_ratio="
              << static_cast<double>(fanBaselineGateOpenBlocks)
                    / static_cast<double>(juce::jmax(1, fanBaselineBlocks))
              << '\n';
    return 0;
}

enum class NoiseKind
{
    white,
    hiss,
    room,
    tonal
};

class NoiseSource
{
public:
    float next(NoiseKind kind, double time) noexcept
    {
        seed = seed * 1664525u + 1013904223u;
        const auto white = static_cast<float>((static_cast<double>(seed) / 4294967295.0) * 2.0 - 1.0);
        slow += 0.012f * (white - slow);
        fast += 0.38f * (white - fast);
        const auto high = white - fast;

        switch (kind)
        {
            case NoiseKind::white:
                return white * 1.72f;
            case NoiseKind::hiss:
                return high * 2.15f;
            case NoiseKind::room:
                return (slow * 2.8f + white * 0.42f
                        + static_cast<float>(std::sin(2.0 * pi * 120.0 * time)) * 0.28f) * 1.05f;
            case NoiseKind::tonal:
                return static_cast<float>(0.56 * std::sin(2.0 * pi * 4200.0 * time)
                                          + 0.48 * std::sin(2.0 * pi * 6800.0 * time + 0.37)
                                          + 0.40 * std::sin(2.0 * pi * 8200.0 * time + 0.71)
                                          + 0.30 * std::sin(2.0 * pi * 12800.0 * time + 0.19));
        }

        return 0.0f;
    }

private:
    std::uint32_t seed = 0x5a17c9e3u;
    float slow = 0.0f;
    float fast = 0.0f;
};

struct NoiseResult
{
    double inputRmsDb = -280.0;
    double outputRmsDb = -280.0;
    double deltaDb = 0.0;
    float minimumSafetyGain = 1.0f;
    float maximumSafetyStep = 0.0f;
};

NoiseResult renderStationaryNoise(NoiseKind kind, double levelDb, int blockSize)
{
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();

    NoiseSource source;
    juce::AudioBuffer<float> block(channels, blockSize);
    constexpr auto durationSeconds = 10.0;
    constexpr auto measurementStartSeconds = 7.0;
    const auto totalSamples = static_cast<int>(durationSeconds * sampleRate);
    const auto measurementStart = static_cast<int>(measurementStartSeconds * sampleRate);
    const auto level = static_cast<float>(dbToGain(levelDb));
    double inputSquares = 0.0;
    double outputSquares = 0.0;
    int measured = 0;
    auto previousSafetyGain = 1.0f;
    auto minimumSafetyGain = 1.0f;
    auto maximumSafetyStep = 0.0f;

    for (int position = 0; position < totalSamples; position += blockSize)
    {
        const auto count = std::min(blockSize, totalSamples - position);
        block.clear();
        for (int sample = 0; sample < count; ++sample)
        {
            const auto absoluteSample = position + sample;
            const auto value = source.next(kind, static_cast<double>(absoluteSample) / sampleRate) * level;
            block.setSample(0, sample, value);
            block.setSample(1, sample, value);
        }

        if (position >= measurementStart)
            for (int sample = 0; sample < count; ++sample)
            {
                const auto x = static_cast<double>(block.getSample(0, sample));
                inputSquares += x * x;
            }

        ai.process(block, false, supervox::ai::CleanupProfile::natural);
        const auto safetyGain = ai.getNoiseSafetyDebugGain();
        if (position >= measurementStart)
        {
            minimumSafetyGain = std::min(minimumSafetyGain, safetyGain);
            maximumSafetyStep = std::max(maximumSafetyStep,
                                         std::abs(safetyGain - previousSafetyGain));
        }
        previousSafetyGain = safetyGain;

        if (position >= measurementStart)
            for (int sample = 0; sample < count; ++sample)
            {
                const auto y = static_cast<double>(block.getSample(0, sample));
                outputSquares += y * y;
                ++measured;
            }
    }

    const auto inputRms = std::sqrt(inputSquares / static_cast<double>(std::max(1, measured)));
    const auto outputRms = std::sqrt(outputSquares / static_cast<double>(std::max(1, measured)));
    return { gainToDb(inputRms),
             gainToDb(outputRms),
             gainToDb(outputRms) - gainToDb(inputRms),
             minimumSafetyGain,
             maximumSafetyStep };
}

struct DropResult
{
    double deltaDb = -std::numeric_limits<double>::infinity();
    float decisionAmount = 0.0f;
    float autoDenoiseAmount = 0.0f;
    float spectralCleanupAmount = 0.0f;
    float noiseSafetyGain = 1.0f;
};

DropResult renderNoiseDropWorstDeltaDb(NoiseKind kind, int blockSize)
{
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();

    NoiseSource source;
    juce::AudioBuffer<float> block(channels, blockSize);
    constexpr auto cycleSeconds = 1.60;
    constexpr auto highSeconds = 1.25;
    constexpr auto durationSeconds = 12.8;
    const auto totalSamples = static_cast<int>(durationSeconds * sampleRate);
    double lowInputSquares = 0.0;
    double lowOutputSquares = 0.0;
    int lowSamples = 0;
    DropResult result;

    for (int position = 0; position < totalSamples; position += blockSize)
    {
        const auto count = std::min(blockSize, totalSamples - position);
        const auto time = static_cast<double>(position) / sampleRate;
        const auto phase = std::fmod(time, cycleSeconds);
        const auto lowSegment = phase >= highSeconds;
        const auto level = static_cast<float>(dbToGain(lowSegment ? -72.0 : -38.0));
        block.clear();

        double blockInputSquares = 0.0;
        for (int sample = 0; sample < count; ++sample)
        {
            const auto absoluteSample = position + sample;
            const auto value = source.next(kind, static_cast<double>(absoluteSample) / sampleRate) * level;
            block.setSample(0, sample, value);
            block.setSample(1, sample, value);
            blockInputSquares += static_cast<double>(value) * value;
        }

        ai.process(block, false, supervox::ai::CleanupProfile::natural);

        if (lowSegment && time > 3.0)
        {
            double blockOutputSquares = 0.0;
            for (int sample = 0; sample < count; ++sample)
            {
                const auto y = static_cast<double>(block.getSample(0, sample));
                blockOutputSquares += y * y;
            }

            lowInputSquares += blockInputSquares;
            lowOutputSquares += blockOutputSquares;
            lowSamples += count;
            const auto blockInputRms = std::sqrt(blockInputSquares / static_cast<double>(count));
            const auto blockOutputRms = std::sqrt(blockOutputSquares / static_cast<double>(count));
            const auto delta = gainToDb(blockOutputRms) - gainToDb(blockInputRms);
            if (delta > result.deltaDb)
            {
                result.deltaDb = delta;
                result.decisionAmount = ai.getMusicDecisionDebugAmount();
                result.autoDenoiseAmount = ai.getAutoDenoiseDebugAmount();
                result.spectralCleanupAmount = ai.getMusicSpectralCleanupDebugAmount();
                result.noiseSafetyGain = ai.getNoiseSafetyDebugGain();
            }
        }
        else if (lowSamples > 0)
        {
            const auto segmentInputRms = std::sqrt(lowInputSquares / static_cast<double>(lowSamples));
            const auto segmentOutputRms = std::sqrt(lowOutputSquares / static_cast<double>(lowSamples));
            result.deltaDb = std::max(result.deltaDb,
                                      gainToDb(segmentOutputRms) - gainToDb(segmentInputRms));
            lowInputSquares = 0.0;
            lowOutputSquares = 0.0;
            lowSamples = 0;
        }
    }

    return result;
}

struct DecisionResult
{
    float maximumDecisionStep = 0.0f;
    float maximumSpectralStep = 0.0f;
    int thresholdCrossings = 0;
    float finalDecisionAmount = 0.0f;
};

struct StrongNoiseOnsetResult
{
    std::array<double, 4> reductionDb {};
    std::array<float, 4> noiseAssist {};
    std::array<float, 4> extremeAssist {};
    std::array<float, 4> decision {};
    std::array<float, 4> autoDenoise {};
    std::array<float, 4> spectralCleanup {};
    std::array<float, 4> cleanupGain {};
    std::array<float, 4> dryVoiceConfidence {};
    std::array<float, 4> backgroundNoiseConfidence {};
    std::array<float, 4> voicedTonalEvidence {};
    std::array<int, 4> tailSamples {};
    std::array<bool, 4> speechGateOpen {};
};

StrongNoiseOnsetResult renderStrongNoiseOnset()
{
    constexpr auto blockSize = 64;
    constexpr auto onsetSeconds = 2.0;
    constexpr auto durationSeconds = 5.0;
    constexpr std::array<double, 4> windowStarts {{ 0.20, 0.45, 0.95, 1.45 }};
    constexpr auto windowLengthSeconds = 0.12;

    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();

    NoiseSource source;
    juce::AudioBuffer<float> block(channels, blockSize);
    std::array<double, windowStarts.size()> inputSquares {};
    std::array<double, windowStarts.size()> outputSquares {};
    std::array<int, windowStarts.size()> counts {};
    StrongNoiseOnsetResult result;
    const auto totalSamples = static_cast<int>(durationSeconds * sampleRate);

    for (int position = 0; position < totalSamples; position += blockSize)
    {
        const auto blockTime = static_cast<double>(position) / sampleRate;
        const auto strongNoise = blockTime >= onsetSeconds;
        const auto level = static_cast<float>(dbToGain(strongNoise ? -30.0 : -68.0));
        block.clear();

        std::array<double, blockSize> inputValues {};
        double fullSquares = 0.0;
        double deltaSquares = 0.0;
        auto previousInput = 0.0;
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto absoluteSample = position + sample;
            const auto time = static_cast<double>(absoluteSample) / sampleRate;
            const auto value = source.next(NoiseKind::room, time) * level;
            inputValues[static_cast<std::size_t>(sample)] = value;
            fullSquares += static_cast<double>(value) * value;
            const auto delta = static_cast<double>(value) - previousInput;
            deltaSquares += delta * delta;
            previousInput = value;
            block.setSample(0, sample, value);
            block.setSample(1, sample, value);
        }

        ai.process(block, false, supervox::ai::CleanupProfile::natural);

        for (std::size_t checkpoint = 0; checkpoint < windowStarts.size(); ++checkpoint)
        {
            const auto relativeStart = windowStarts[checkpoint];
            const auto relativeEnd = relativeStart + windowLengthSeconds;
            for (int sample = 0; sample < blockSize; ++sample)
            {
                const auto time = static_cast<double>(position + sample) / sampleRate - onsetSeconds;
                if (time < relativeStart || time >= relativeEnd)
                    continue;

                const auto input = inputValues[static_cast<std::size_t>(sample)];
                const auto output = static_cast<double>(block.getSample(0, sample));
                inputSquares[checkpoint] += input * input;
                outputSquares[checkpoint] += output * output;
                ++counts[checkpoint];
            }

            if (blockTime - onsetSeconds >= windowStarts[checkpoint] + windowLengthSeconds)
                continue;

            result.noiseAssist[checkpoint] = ai.getMusicNoiseAssistDebugAmount();
            result.extremeAssist[checkpoint] = ai.getMusicExtremeNoiseAssistDebugAmount();
            result.decision[checkpoint] = ai.getMusicDecisionDebugAmount();
            result.autoDenoise[checkpoint] = ai.getAutoDenoiseDebugAmount();
            result.spectralCleanup[checkpoint] = ai.getMusicSpectralCleanupDebugAmount();
            result.cleanupGain[checkpoint] = ai.getCleanupGainDebug();
            result.dryVoiceConfidence[checkpoint] = ai.getDryVoiceConfidenceDebugAmount();
            result.backgroundNoiseConfidence[checkpoint] = ai.getBackgroundNoiseConfidenceDebugAmount();
            const auto essRatio = std::sqrt(deltaSquares / std::max(1.0e-12, fullSquares));
            result.voicedTonalEvidence[checkpoint] = juce::jlimit(
                0.0f,
                1.0f,
                static_cast<float>((0.18 - essRatio) / 0.11));
            result.tailSamples[checkpoint] = ai.getTailPreserveDebugSamples();
            result.speechGateOpen[checkpoint] = ai.getSpeechGateDebugOpen();
        }
    }

    for (std::size_t checkpoint = 0; checkpoint < windowStarts.size(); ++checkpoint)
    {
        const auto count = static_cast<double>(std::max(1, counts[checkpoint]));
        result.reductionDb[checkpoint] = gainToDb(std::sqrt(outputSquares[checkpoint] / count))
            - gainToDb(std::sqrt(inputSquares[checkpoint] / count));
    }

    return result;
}

struct VoiceBreathFanResult
{
    double voiceDeltaDb = 0.0;
    double lateBreathDeltaDb = 0.0;
    double repeatedBreathDeltaDb = 0.0;
    double fan500msDeltaDb = 0.0;
    double steadyFanDeltaDb = 0.0;
    double postFanFirstSyllableDeltaDb = 0.0;
    double postFanVoiceDeltaDb = 0.0;
    float minimumFanEssRatio = 1.0f;
    float maximumFanEssRatio = 0.0f;
    float minimumFanPresenceRatio = 1.0f;
    float maximumFanPresenceRatio = 0.0f;
    float maximumFanNovelty = 0.0f;
    float maximumFanPeriodicity = 0.0f;
    float maximumFanProtection = 0.0f;
    bool fanGateOpened = false;
};

VoiceBreathFanResult renderVoiceBreathFanSequence(int blockSize)
{
    constexpr auto durationSeconds = 9.5;
    constexpr std::array<std::array<double, 2>, 7> windows {{
        {{ 2.30, 3.00 }},
        {{ 3.72, 3.96 }},
        {{ 4.30, 4.56 }},
        {{ 5.48, 5.64 }},
        {{ 6.50, 7.50 }},
        {{ 8.08, 8.24 }},
        {{ 8.40, 9.00 }}
    }};

    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();

    NoiseSource roomSource;
    NoiseSource breathSource;
    juce::AudioBuffer<float> block(channels, blockSize);
    std::array<double, windows.size()> inputSquares {};
    std::array<double, windows.size()> outputSquares {};
    std::array<int, windows.size()> counts {};
    VoiceBreathFanResult result;
    const auto totalSamples = static_cast<int>(durationSeconds * sampleRate);

    for (int position = 0; position < totalSamples; position += blockSize)
    {
        const auto count = std::min(blockSize, totalSamples - position);
        block.clear();
        std::array<double, 512> inputValues {};

        for (int sample = 0; sample < count; ++sample)
        {
            const auto absoluteSample = position + sample;
            const auto time = static_cast<double>(absoluteSample) / sampleRate;
            auto value = static_cast<double>(roomSource.next(NoiseKind::room, time))
                * dbToGain(-58.0);

            if (time >= 2.0 && time < 3.25)
            {
                const auto attack = std::min(1.0, (time - 2.0) / 0.08);
                const auto release = time < 3.0 ? 1.0 : std::max(0.0, (3.25 - time) / 0.25);
                const auto envelope = attack * release;
                value += envelope * dbToGain(-24.0)
                    * (std::sin(2.0 * pi * 184.0 * time)
                       + 0.48 * std::sin(2.0 * pi * 368.0 * time)
                       + 0.22 * std::sin(2.0 * pi * 552.0 * time)
                       + 0.14 * std::sin(2.0 * pi * 1680.0 * time)
                       + 0.10 * std::sin(2.0 * pi * 2580.0 * time));
            }

            const auto firstBreath = time >= 3.35 && time < 4.05;
            const auto secondBreath = time >= 4.18 && time < 4.68;
            if (firstBreath || secondBreath)
            {
                const auto start = firstBreath ? 3.35 : 4.18;
                const auto end = firstBreath ? 4.05 : 4.68;
                const auto edge = std::min({ 1.0, (time - start) / 0.035, (end - time) / 0.090 });
                value += edge * dbToGain(-41.0)
                    * static_cast<double>(breathSource.next(NoiseKind::hiss, time));
            }

            if (time >= 5.0 && time < 8.0)
            {
                value += dbToGain(-31.0)
                    * (0.70 * std::sin(2.0 * pi * 118.0 * time)
                       + 0.43 * std::sin(2.0 * pi * 236.0 * time + 0.17)
                       + 0.25 * std::sin(2.0 * pi * 354.0 * time + 0.41)
                       + 0.08 * std::sin(2.0 * pi * 944.0 * time + 0.23));
            }

            if (time >= 8.0 && time < 9.20)
            {
                const auto envelope = std::min(1.0, (time - 8.0) / 0.08)
                    * std::min(1.0, (9.20 - time) / 0.18);
                value += envelope * dbToGain(-24.0)
                    * (std::sin(2.0 * pi * 184.0 * time)
                       + 0.48 * std::sin(2.0 * pi * 368.0 * time)
                       + 0.22 * std::sin(2.0 * pi * 552.0 * time)
                       + 0.14 * std::sin(2.0 * pi * 1680.0 * time)
                       + 0.10 * std::sin(2.0 * pi * 2580.0 * time));
            }

            inputValues[static_cast<std::size_t>(sample)] = value;
            block.setSample(0, sample, static_cast<float>(value));
            block.setSample(1, sample, static_cast<float>(value));
        }

        ai.process(block, false, supervox::ai::CleanupProfile::natural);

        const auto blockTime = static_cast<double>(position) / sampleRate;
        if (blockTime >= 6.50 && blockTime < 7.50)
        {
            const auto essRatio = ai.getMusicSustainedEssRatioDebug();
            const auto presenceRatio = ai.getMusicSustainedPresenceRatioDebug();
            result.minimumFanEssRatio = std::min(result.minimumFanEssRatio, essRatio);
            result.maximumFanEssRatio = std::max(result.maximumFanEssRatio, essRatio);
            result.minimumFanPresenceRatio = std::min(result.minimumFanPresenceRatio,
                                                      presenceRatio);
            result.maximumFanPresenceRatio = std::max(result.maximumFanPresenceRatio,
                                                      presenceRatio);
            result.maximumFanNovelty = std::max(result.maximumFanNovelty,
                                                ai.getMusicSpectralNoveltyDebug());
            result.maximumFanPeriodicity = std::max(result.maximumFanPeriodicity,
                                                    ai.getMusicPitchPeriodicityDebug());
            result.maximumFanProtection = std::max(
                result.maximumFanProtection,
                ai.getMusicSpeechProtectionDebugAmount());
            result.fanGateOpened = result.fanGateOpened || ai.getSpeechGateDebugOpen();
        }

        for (std::size_t window = 0; window < windows.size(); ++window)
            for (int sample = 0; sample < count; ++sample)
            {
                const auto time = static_cast<double>(position + sample) / sampleRate;
                if (time < windows[window][0] || time >= windows[window][1])
                    continue;

                const auto input = inputValues[static_cast<std::size_t>(sample)];
                const auto output = static_cast<double>(block.getSample(0, sample));
                inputSquares[window] += input * input;
                outputSquares[window] += output * output;
                ++counts[window];
            }
    }

    std::array<double, windows.size()> deltaDb {};
    for (std::size_t window = 0; window < windows.size(); ++window)
    {
        const auto count = static_cast<double>(std::max(1, counts[window]));
        deltaDb[window] = gainToDb(std::sqrt(outputSquares[window] / count))
            - gainToDb(std::sqrt(inputSquares[window] / count));
    }

    result.voiceDeltaDb = deltaDb[0];
    result.lateBreathDeltaDb = deltaDb[1];
    result.repeatedBreathDeltaDb = deltaDb[2];
    result.fan500msDeltaDb = deltaDb[3];
    result.steadyFanDeltaDb = deltaDb[4];
    result.postFanFirstSyllableDeltaDb = deltaDb[5];
    result.postFanVoiceDeltaDb = deltaDb[6];
    return result;
}

DecisionResult renderDecisionFlutter()
{
    constexpr auto blockSize = 64;
    constexpr auto durationSeconds = 16.0;
    constexpr auto measurementStartSeconds = 6.0;
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();

    NoiseSource source;
    juce::AudioBuffer<float> block(channels, blockSize);
    const auto totalSamples = static_cast<int>(durationSeconds * sampleRate);
    auto previousDecision = 0.0f;
    auto previousSpectral = 0.0f;
    auto previousAboveThreshold = false;
    DecisionResult result;

    for (int position = 0; position < totalSamples; position += blockSize)
    {
        const auto time = static_cast<double>(position) / sampleRate;
        const auto alternatingLevel = (static_cast<int>(time / 0.11) & 1) == 0 ? -43.5 : -39.5;
        const auto level = static_cast<float>(dbToGain(alternatingLevel));
        block.clear();
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto absoluteSample = position + sample;
            const auto value = source.next(NoiseKind::room,
                                           static_cast<double>(absoluteSample) / sampleRate) * level;
            block.setSample(0, sample, value);
            block.setSample(1, sample, value);
        }

        ai.process(block, false, supervox::ai::CleanupProfile::natural);
        const auto decision = ai.getMusicDecisionDebugAmount();
        const auto spectral = ai.getMusicSpectralCleanupDebugAmount();
        if (time >= measurementStartSeconds)
        {
            result.maximumDecisionStep = std::max(result.maximumDecisionStep,
                                                  std::abs(decision - previousDecision));
            result.maximumSpectralStep = std::max(result.maximumSpectralStep,
                                                  std::abs(spectral - previousSpectral));
            const auto aboveThreshold = decision >= 0.12f;
            if (aboveThreshold != previousAboveThreshold)
                ++result.thresholdCrossings;
            previousAboveThreshold = aboveThreshold;
        }
        else
        {
            previousAboveThreshold = decision >= 0.12f;
        }
        previousDecision = decision;
        previousSpectral = spectral;
        result.finalDecisionAmount = decision;
    }

    return result;
}

struct MusicBedContinuityResult
{
    double noiseOnlyDeltaDb = 0.0;
    float minimumLearnedDecision = 1.0f;
    float minimumDecisionUnderVoice = 1.0f;
    float minimumAutoDenoiseUnderVoice = 1.0f;
    float maximumAutoDenoise = 0.0f;
    float minimumDryVoiceConfidenceUnderVoice = 1.0f;
    float maximumDryVoiceConfidenceUnderVoice = 0.0f;
    float maximumBackgroundNoiseConfidenceUnderVoice = 0.0f;
    float minimumVoicedTonalEvidenceUnderVoice = 1.0f;
    float maximumVoicedTonalEvidenceUnderVoice = 0.0f;
    float finalMusicNoiseAssist = 0.0f;
    float finalMusicExtremeAssist = 0.0f;
    float finalSpectralCleanup = 0.0f;
    float finalNoiseReferenceRms = 0.0f;
    float minimumNoiseOnlyCleanupGain = 1.0f;
    float maximumNoiseOnlyCleanupGain = 0.0f;
    float maximumNoiseOnlyProtection = 0.0f;
    float maximumNoiseOnlyPeriodicity = 0.0f;
    float maximumNoiseOnlyNovelty = 0.0f;
    float maximumNoiseOnlyEssRatio = 0.0f;
    float maximumNoiseOnlyPresenceRatio = 0.0f;
    float finalCleanupGain = 1.0f;
    bool noiseOnlyGateOpened = false;
    bool noiseOnlyStationaryDetected = false;
    float maximumDecisionStep = 0.0f;
    float maximumAutoDenoiseStep = 0.0f;
};

MusicBedContinuityResult renderMusicBedContinuity(int blockSize)
{
    constexpr auto durationSeconds = 14.0;
    constexpr auto measurementStartSeconds = 3.0;
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();

    NoiseSource source;
    juce::AudioBuffer<float> block(channels, blockSize);
    const auto totalSamples = static_cast<int>(durationSeconds * sampleRate);
    const auto noiseLevel = static_cast<float>(dbToGain(-31.0));
    const auto voiceLevel = static_cast<float>(dbToGain(-20.0));
    auto previousDecision = 0.0f;
    auto previousAutoDenoise = 0.0f;
    double noiseInputSquares = 0.0;
    double noiseOutputSquares = 0.0;
    int noiseSamples = 0;
    MusicBedContinuityResult result;

    for (int position = 0; position < totalSamples; position += blockSize)
    {
        const auto count = std::min(blockSize, totalSamples - position);
        const auto blockTime = static_cast<double>(position) / sampleRate;
        const auto voiceWindow = blockTime >= 4.0 && blockTime < 10.0;
        const auto phrasePhase = std::fmod(blockTime - 4.0, 1.20);
        const auto voiceActive = voiceWindow && phrasePhase < 0.72;
        block.clear();

        double blockNoiseSquares = 0.0;
        double fullSquares = 0.0;
        double deltaSquares = 0.0;
        auto previousInput = 0.0;
        for (int sample = 0; sample < count; ++sample)
        {
            const auto absoluteSample = position + sample;
            const auto time = static_cast<double>(absoluteSample) / sampleRate;
            const auto noise = source.next(NoiseKind::room, time) * noiseLevel;
            const auto phraseEnvelope = voiceActive
                ? static_cast<float>(0.72 + 0.28 * std::sin(2.0 * pi * 2.3 * time))
                : 0.0f;
            const auto voice = phraseEnvelope * voiceLevel
                * static_cast<float>(0.74 * std::sin(2.0 * pi * 176.0 * time)
                                     + 0.22 * std::sin(2.0 * pi * 352.0 * time + 0.18)
                                     + 0.12 * std::sin(2.0 * pi * 704.0 * time + 0.41));
            const auto value = noise + voice;
            block.setSample(0, sample, value);
            block.setSample(1, sample, value);
            blockNoiseSquares += static_cast<double>(noise) * noise;
            fullSquares += static_cast<double>(value) * value;
            const auto delta = static_cast<double>(value) - previousInput;
            deltaSquares += delta * delta;
            previousInput = value;
        }

        ai.process(block, false, supervox::ai::CleanupProfile::natural);
        const auto decision = ai.getMusicDecisionDebugAmount();
        const auto autoDenoise = ai.getAutoDenoiseDebugAmount();
        result.maximumAutoDenoise = std::max(result.maximumAutoDenoise, autoDenoise);
        result.finalMusicNoiseAssist = ai.getMusicNoiseAssistDebugAmount();
        result.finalMusicExtremeAssist = ai.getMusicExtremeNoiseAssistDebugAmount();
        result.finalSpectralCleanup = ai.getMusicSpectralCleanupDebugAmount();
        result.finalNoiseReferenceRms = ai.getMusicNoiseReferenceDebugRms();
        result.finalCleanupGain = ai.getCleanupGainDebug();

        if (blockTime >= measurementStartSeconds)
        {
            result.maximumDecisionStep = std::max(result.maximumDecisionStep,
                                                  std::abs(decision - previousDecision));
            result.maximumAutoDenoiseStep = std::max(result.maximumAutoDenoiseStep,
                                                     std::abs(autoDenoise - previousAutoDenoise));
            result.minimumLearnedDecision = std::min(result.minimumLearnedDecision, decision);

            if (voiceActive)
            {
                result.minimumDecisionUnderVoice = std::min(result.minimumDecisionUnderVoice, decision);
                result.minimumAutoDenoiseUnderVoice = std::min(result.minimumAutoDenoiseUnderVoice,
                                                               autoDenoise);
                result.minimumDryVoiceConfidenceUnderVoice = std::min(
                    result.minimumDryVoiceConfidenceUnderVoice,
                    ai.getDryVoiceConfidenceDebugAmount());
                result.maximumDryVoiceConfidenceUnderVoice = std::max(
                    result.maximumDryVoiceConfidenceUnderVoice,
                    ai.getDryVoiceConfidenceDebugAmount());
                result.maximumBackgroundNoiseConfidenceUnderVoice = std::max(
                    result.maximumBackgroundNoiseConfidenceUnderVoice,
                    ai.getBackgroundNoiseConfidenceDebugAmount());
                const auto essRatio = std::sqrt(deltaSquares / std::max(1.0e-12, fullSquares));
                const auto tonalEvidence = juce::jlimit(
                    0.0f,
                    1.0f,
                    static_cast<float>((0.18 - essRatio) / 0.11));
                result.minimumVoicedTonalEvidenceUnderVoice = std::min(
                    result.minimumVoicedTonalEvidenceUnderVoice,
                    tonalEvidence);
                result.maximumVoicedTonalEvidenceUnderVoice = std::max(
                    result.maximumVoicedTonalEvidenceUnderVoice,
                    tonalEvidence);
            }
            else if (blockTime >= 10.5)
            {
                result.minimumNoiseOnlyCleanupGain = std::min(
                    result.minimumNoiseOnlyCleanupGain,
                    ai.getCleanupGainDebug());
                result.maximumNoiseOnlyCleanupGain = std::max(
                    result.maximumNoiseOnlyCleanupGain,
                    ai.getCleanupGainDebug());
                result.maximumNoiseOnlyProtection = std::max(
                    result.maximumNoiseOnlyProtection,
                    ai.getMusicSpeechProtectionDebugAmount());
                result.maximumNoiseOnlyPeriodicity = std::max(
                    result.maximumNoiseOnlyPeriodicity,
                    ai.getMusicPitchPeriodicityDebug());
                result.maximumNoiseOnlyNovelty = std::max(
                    result.maximumNoiseOnlyNovelty,
                    ai.getMusicSpectralNoveltyDebug());
                result.maximumNoiseOnlyEssRatio = std::max(
                    result.maximumNoiseOnlyEssRatio,
                    ai.getMusicBlockEssRatioDebug());
                result.maximumNoiseOnlyPresenceRatio = std::max(
                    result.maximumNoiseOnlyPresenceRatio,
                    ai.getMusicBlockPresenceRatioDebug());
                result.noiseOnlyGateOpened = result.noiseOnlyGateOpened
                    || ai.getSpeechGateDebugOpen();
                result.noiseOnlyStationaryDetected = result.noiseOnlyStationaryDetected
                    || ai.getMusicStationaryNoiseDebug();
                for (int sample = 0; sample < count; ++sample)
                {
                    const auto output = static_cast<double>(block.getSample(0, sample));
                    noiseOutputSquares += output * output;
                }
                noiseInputSquares += blockNoiseSquares;
                noiseSamples += count;
            }
        }

        previousDecision = decision;
        previousAutoDenoise = autoDenoise;
    }

    const auto inputRms = std::sqrt(noiseInputSquares / static_cast<double>(std::max(1, noiseSamples)));
    const auto outputRms = std::sqrt(noiseOutputSquares / static_cast<double>(std::max(1, noiseSamples)));
    result.noiseOnlyDeltaDb = gainToDb(outputRms) - gainToDb(inputRms);
    return result;
}

bool profileReentryStateClears()
{
    constexpr auto blockSize = 64;
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();
    NoiseSource source;
    juce::AudioBuffer<float> block(channels, blockSize);

    const auto processSeconds = [&] (double durationSeconds,
                                     double levelDb,
                                     supervox::ai::CleanupProfile profile)
    {
        const auto totalSamples = static_cast<int>(durationSeconds * sampleRate);
        const auto level = static_cast<float>(dbToGain(levelDb));
        for (int position = 0; position < totalSamples; position += blockSize)
        {
            block.clear();
            for (int sample = 0; sample < blockSize; ++sample)
            {
                const auto absoluteSample = position + sample;
                const auto value = source.next(NoiseKind::hiss,
                                               static_cast<double>(absoluteSample) / sampleRate) * level;
                block.setSample(0, sample, value);
                block.setSample(1, sample, value);
            }
            ai.process(block, false, profile);
        }
    };

    processSeconds(7.0, -40.0, supervox::ai::CleanupProfile::natural);
    const auto trained = ai.getMusicSpectralCleanupDebugAmount() > 0.20f;
    processSeconds(0.4, -58.0, supervox::ai::CleanupProfile::streamer);
    processSeconds(static_cast<double>(blockSize) / sampleRate,
                   -70.0,
                   supervox::ai::CleanupProfile::natural);
    return trained
        && ai.getMusicDecisionDebugAmount() < 0.01f
        && ai.getMusicSpectralCleanupDebugAmount() < 0.01f
        && ai.getNoiseSafetyDebugGain() > 0.99f;
}

supervox::dsp::RealtimeState airState(float airMix) noexcept
{
    supervox::dsp::RealtimeState state;
    state.goAmount = 1.0f;
    state.eqEnable = false;
    state.compEnable = false;
    state.airExciterEnable = true;
    state.airFreqHz = 11000.0f;
    state.airMix = airMix;
    state.smartEqMix = 0.0f;
    state.crushAmount = 0.0f;
    state.colorDrive = 0.0f;
    state.parallelCompAmount = 0.0f;
    state.widenerAmount = 0.0f;
    state.spaceAmount = 0.0f;
    state.delayAmount = 0.0f;
    state.tubeMod1 = false;
    state.tubeMod2 = false;
    return state;
}

juce::AudioBuffer<float> renderAirTone(float airMix)
{
    constexpr auto blockSize = 64;
    constexpr auto durationSeconds = 3.0;
    constexpr auto frequencyHz = 5200.0;
    const auto totalSamples = static_cast<int>(durationSeconds * sampleRate);
    juce::AudioBuffer<float> output(channels, totalSamples);
    juce::AudioBuffer<float> block(channels, blockSize);
    supervox::dsp::SuperDSPBase dsp;
    dsp.prepare({ sampleRate, static_cast<juce::uint32>(blockSize), channels });
    dsp.reset();
    const auto state = airState(airMix);

    for (int position = 0; position < totalSamples; position += blockSize)
    {
        const auto count = std::min(blockSize, totalSamples - position);
        block.clear();
        for (int sample = 0; sample < count; ++sample)
        {
            const auto absoluteSample = position + sample;
            const auto value = static_cast<float>(dbToGain(-30.0)
                                                  * std::sin(2.0 * pi * frequencyHz
                                                             * static_cast<double>(absoluteSample) / sampleRate));
            block.setSample(0, sample, value);
            block.setSample(1, sample, value);
        }

        dsp.process(block, state);
        for (int channel = 0; channel < channels; ++channel)
            output.copyFrom(channel, position, block, channel, 0, count);
    }

    return output;
}

double projectionDb(const juce::AudioBuffer<float>& buffer, double frequencyHz)
{
    const auto start = static_cast<int>(1.6 * sampleRate);
    const auto end = static_cast<int>(2.8 * sampleRate);
    double sine = 0.0;
    double cosine = 0.0;
    for (int sample = start; sample < end; ++sample)
    {
        const auto phase = 2.0 * pi * frequencyHz * static_cast<double>(sample) / sampleRate;
        const auto value = static_cast<double>(buffer.getSample(0, sample));
        sine += value * std::sin(phase);
        cosine += value * std::cos(phase);
    }

    return gainToDb(2.0 * std::hypot(sine, cosine) / static_cast<double>(end - start));
}
} // namespace

int main(int argc, char** argv)
{
    if (argc >= 4 && std::string(argv[1]) == "--trace-real-input")
    {
        const auto requestedBlockSize = argc >= 5 ? std::atoi(argv[4]) : 64;
        return traceRealInput(argv[2], argv[3], requestedBlockSize);
    }

    constexpr std::array<NoiseKind, 4> noiseKinds {
        NoiseKind::white, NoiseKind::hiss, NoiseKind::room, NoiseKind::tonal
    };
    constexpr std::array<double, 5> noiseLevelsDb { -64.0, -54.0, -46.0, -40.0, -34.0 };
    constexpr std::array<int, 4> blockSizes { 32, 64, 128, 512 };

    double worstStationaryDeltaDb = -std::numeric_limits<double>::infinity();
    NoiseResult worstStationary;
    auto minimumStationarySafetyGain = 1.0f;
    auto maximumStationarySafetyStep = 0.0f;
    int stationaryCase = 0;
    int caseIndex = 0;
    for (const auto kind : noiseKinds)
        for (const auto level : noiseLevelsDb)
            for (const auto blockSize : blockSizes)
            {
                const auto result = renderStationaryNoise(kind, level, blockSize);
                if (result.deltaDb > worstStationaryDeltaDb)
                {
                    worstStationaryDeltaDb = result.deltaDb;
                    worstStationary = result;
                    stationaryCase = caseIndex;
                }
                minimumStationarySafetyGain = std::min(minimumStationarySafetyGain,
                                                       result.minimumSafetyGain);
                maximumStationarySafetyStep = std::max(maximumStationarySafetyStep,
                                                       result.maximumSafetyStep);
                ++caseIndex;
            }

    DropResult worstDrop;
    int worstDropCase = 0;
    caseIndex = 0;
    for (const auto kind : noiseKinds)
        for (const auto blockSize : blockSizes)
        {
            const auto result = renderNoiseDropWorstDeltaDb(kind, blockSize);
            if (result.deltaDb > worstDrop.deltaDb)
            {
                worstDrop = result;
                worstDropCase = caseIndex;
            }
            ++caseIndex;
        }

    const auto air0 = renderAirTone(0.0f);
    const auto air100 = renderAirTone(1.0f);
    const auto airH2DeltaDb = projectionDb(air100, 10400.0) - projectionDb(air0, 10400.0);
    const auto airH3DeltaDb = projectionDb(air100, 15600.0) - projectionDb(air0, 15600.0);
    const auto airH2AbsoluteDb = projectionDb(air100, 10400.0);
    const auto airH3AbsoluteDb = projectionDb(air100, 15600.0);
    const auto evenOverOddDb = airH2AbsoluteDb - airH3AbsoluteDb;
    const auto decision = renderDecisionFlutter();
    const auto strongNoiseOnset = renderStrongNoiseOnset();
    std::array<VoiceBreathFanResult, blockSizes.size()> voiceBreathFanResults {};
    for (std::size_t index = 0; index < blockSizes.size(); ++index)
        voiceBreathFanResults[index] = renderVoiceBreathFanSequence(blockSizes[index]);
    const auto& voiceBreathFan = voiceBreathFanResults[1];
    const auto musicBed64 = renderMusicBedContinuity(64);
    const auto musicBed512 = renderMusicBedContinuity(512);
    const auto profileReentryClearPass = profileReentryStateClears();

    const auto stationaryNoiseSafetyPass = worstStationaryDeltaDb <= 0.05;
    const auto stationaryNoPumpingPass = minimumStationarySafetyGain > 0.90f
        && maximumStationarySafetyStep < 0.08f;
    const auto transitionNoiseSafetyPass = worstDrop.deltaDb <= 0.20;
    const auto decisionStabilityPass = decision.maximumDecisionStep < 0.010f
        && decision.maximumSpectralStep < 0.010f
        && decision.thresholdCrossings <= 2
        && decision.finalDecisionAmount > 0.12f;
    const auto strongNoiseResponsePass = strongNoiseOnset.decision[1] > 0.12f
        && strongNoiseOnset.autoDenoise[2] > 0.18f
        && strongNoiseOnset.spectralCleanup[2] > 0.18f
        && strongNoiseOnset.dryVoiceConfidence[0] < 0.60f
        && strongNoiseOnset.tailSamples[0] < static_cast<int>(sampleRate * 0.65)
        && strongNoiseOnset.reductionDb[0] <= -1.5
        && strongNoiseOnset.reductionDb[1] <= -2.0
        && strongNoiseOnset.reductionDb[2] <= -3.0
        && strongNoiseOnset.reductionDb[3] <= -3.6
        && strongNoiseOnset.reductionDb[1] < strongNoiseOnset.reductionDb[0]
        && strongNoiseOnset.reductionDb[2] < strongNoiseOnset.reductionDb[1]
        && strongNoiseOnset.reductionDb[3] < strongNoiseOnset.reductionDb[2];
    auto voiceBreathFanPass = true;
    for (const auto& result : voiceBreathFanResults)
    {
        voiceBreathFanPass = voiceBreathFanPass
            && result.voiceDeltaDb > -0.90
            && result.lateBreathDeltaDb > -4.0
            && result.repeatedBreathDeltaDb > -4.0
            && result.fan500msDeltaDb <= -0.45
            && result.steadyFanDeltaDb <= -7.5
            && result.fan500msDeltaDb > result.steadyFanDeltaDb + 4.0
            && result.maximumFanProtection < 0.20f
            && result.postFanFirstSyllableDeltaDb > -1.20
            && result.postFanVoiceDeltaDb > -0.60;
    }
    const auto minimumSteadyFanDelta = std::min({
        voiceBreathFanResults[0].steadyFanDeltaDb,
        voiceBreathFanResults[1].steadyFanDeltaDb,
        voiceBreathFanResults[2].steadyFanDeltaDb,
        voiceBreathFanResults[3].steadyFanDeltaDb
    });
    const auto maximumSteadyFanDelta = std::max({
        voiceBreathFanResults[0].steadyFanDeltaDb,
        voiceBreathFanResults[1].steadyFanDeltaDb,
        voiceBreathFanResults[2].steadyFanDeltaDb,
        voiceBreathFanResults[3].steadyFanDeltaDb
    });
    voiceBreathFanPass = voiceBreathFanPass
        && maximumSteadyFanDelta - minimumSteadyFanDelta < 1.75;
    const auto musicBedContinuityPass = musicBed64.noiseOnlyDeltaDb <= -2.0
        && musicBed512.noiseOnlyDeltaDb <= -2.0
        && std::abs(musicBed64.noiseOnlyDeltaDb - musicBed512.noiseOnlyDeltaDb) < 1.0
        && std::abs(musicBed64.finalCleanupGain - musicBed512.finalCleanupGain) < 0.03f
        && musicBed64.minimumLearnedDecision > 0.50f
        && musicBed512.minimumLearnedDecision > 0.50f
        && musicBed64.minimumDecisionUnderVoice > 0.50f
        && musicBed512.minimumDecisionUnderVoice > 0.50f
        && musicBed64.minimumAutoDenoiseUnderVoice > 0.18f
        && musicBed512.minimumAutoDenoiseUnderVoice > 0.18f
        && musicBed64.maximumDecisionStep < 0.015f
        && musicBed512.maximumDecisionStep < 0.015f
        && musicBed64.maximumAutoDenoiseStep < 0.015f
        && musicBed512.maximumAutoDenoiseStep < 0.015f;
    const auto premiumAirHarmonicPass = airH2DeltaDb > 4.0
        && evenOverOddDb > -4.0
        && airH3AbsoluteDb < -48.0;

    for (std::size_t index = 0; index < blockSizes.size(); ++index)
    {
        const auto& result = voiceBreathFanResults[index];
        std::cout << "voice_breath_fan_block=" << blockSizes[index]
                  << " voice_db=" << result.voiceDeltaDb
                  << " late_breath_db=" << result.lateBreathDeltaDb
                  << " repeated_breath_db=" << result.repeatedBreathDeltaDb
                  << " fan_500ms_db=" << result.fan500msDeltaDb
                  << " fan_steady_db=" << result.steadyFanDeltaDb
                  << " return_first_db=" << result.postFanFirstSyllableDeltaDb
                  << " return_voice_db=" << result.postFanVoiceDeltaDb
                  << " fan_ess_min=" << result.minimumFanEssRatio
                  << " fan_ess_max=" << result.maximumFanEssRatio
                  << " fan_presence_min=" << result.minimumFanPresenceRatio
                  << " fan_presence_max=" << result.maximumFanPresenceRatio
                  << " fan_novelty_max=" << result.maximumFanNovelty
                  << " fan_periodicity_max=" << result.maximumFanPeriodicity
                  << " fan_protection_max=" << result.maximumFanProtection
                  << " fan_gate_opened=" << result.fanGateOpened << '\n';
    }

    std::cout << "worst_stationary_noise_case=" << stationaryCase << '\n'
              << "worst_stationary_input_rms_db=" << worstStationary.inputRmsDb << '\n'
              << "worst_stationary_output_rms_db=" << worstStationary.outputRmsDb << '\n'
              << "worst_stationary_noise_delta_db=" << worstStationaryDeltaDb << '\n'
              << "minimum_stationary_safety_gain=" << minimumStationarySafetyGain << '\n'
              << "maximum_stationary_safety_step=" << maximumStationarySafetyStep << '\n'
              << "worst_noise_drop_case=" << worstDropCase << '\n'
              << "worst_noise_drop_delta_db=" << worstDrop.deltaDb << '\n'
              << "worst_noise_drop_decision_amount=" << worstDrop.decisionAmount << '\n'
              << "worst_noise_drop_auto_denoise_amount=" << worstDrop.autoDenoiseAmount << '\n'
              << "worst_noise_drop_spectral_amount=" << worstDrop.spectralCleanupAmount << '\n'
              << "worst_noise_drop_safety_gain=" << worstDrop.noiseSafetyGain << '\n'
              << "decision_maximum_step=" << decision.maximumDecisionStep << '\n'
              << "spectral_maximum_step=" << decision.maximumSpectralStep << '\n'
              << "decision_threshold_crossings=" << decision.thresholdCrossings << '\n'
              << "decision_final_amount=" << decision.finalDecisionAmount << '\n'
              << "strong_noise_250ms_reduction_db=" << strongNoiseOnset.reductionDb[0] << '\n'
              << "strong_noise_250ms_decision=" << strongNoiseOnset.decision[0] << '\n'
              << "strong_noise_250ms_auto=" << strongNoiseOnset.autoDenoise[0] << '\n'
              << "strong_noise_250ms_spectral=" << strongNoiseOnset.spectralCleanup[0] << '\n'
              << "strong_noise_250ms_cleanup_gain=" << strongNoiseOnset.cleanupGain[0] << '\n'
              << "strong_noise_250ms_voice_confidence=" << strongNoiseOnset.dryVoiceConfidence[0] << '\n'
              << "strong_noise_250ms_noise_confidence=" << strongNoiseOnset.backgroundNoiseConfidence[0] << '\n'
              << "strong_noise_250ms_tonal_evidence=" << strongNoiseOnset.voicedTonalEvidence[0] << '\n'
              << "strong_noise_250ms_tail_samples=" << strongNoiseOnset.tailSamples[0] << '\n'
              << "strong_noise_250ms_speech_gate=" << strongNoiseOnset.speechGateOpen[0] << '\n'
              << "strong_noise_500ms_reduction_db=" << strongNoiseOnset.reductionDb[1] << '\n'
              << "strong_noise_500ms_decision=" << strongNoiseOnset.decision[1] << '\n'
              << "strong_noise_500ms_auto=" << strongNoiseOnset.autoDenoise[1] << '\n'
              << "strong_noise_500ms_spectral=" << strongNoiseOnset.spectralCleanup[1] << '\n'
              << "strong_noise_500ms_cleanup_gain=" << strongNoiseOnset.cleanupGain[1] << '\n'
              << "strong_noise_500ms_voice_confidence=" << strongNoiseOnset.dryVoiceConfidence[1] << '\n'
              << "strong_noise_500ms_noise_confidence=" << strongNoiseOnset.backgroundNoiseConfidence[1] << '\n'
              << "strong_noise_500ms_tonal_evidence=" << strongNoiseOnset.voicedTonalEvidence[1] << '\n'
              << "strong_noise_500ms_tail_samples=" << strongNoiseOnset.tailSamples[1] << '\n'
              << "strong_noise_500ms_speech_gate=" << strongNoiseOnset.speechGateOpen[1] << '\n'
              << "strong_noise_1s_reduction_db=" << strongNoiseOnset.reductionDb[2] << '\n'
              << "strong_noise_1s_decision=" << strongNoiseOnset.decision[2] << '\n'
              << "strong_noise_1s_auto=" << strongNoiseOnset.autoDenoise[2] << '\n'
              << "strong_noise_1s_spectral=" << strongNoiseOnset.spectralCleanup[2] << '\n'
              << "strong_noise_1s_cleanup_gain=" << strongNoiseOnset.cleanupGain[2] << '\n'
              << "strong_noise_1s_voice_confidence=" << strongNoiseOnset.dryVoiceConfidence[2] << '\n'
              << "strong_noise_1s_noise_confidence=" << strongNoiseOnset.backgroundNoiseConfidence[2] << '\n'
              << "strong_noise_1s_tonal_evidence=" << strongNoiseOnset.voicedTonalEvidence[2] << '\n'
              << "strong_noise_1s_tail_samples=" << strongNoiseOnset.tailSamples[2] << '\n'
              << "strong_noise_1s_speech_gate=" << strongNoiseOnset.speechGateOpen[2] << '\n'
              << "strong_noise_1p5s_reduction_db=" << strongNoiseOnset.reductionDb[3] << '\n'
              << "strong_noise_1p5s_decision=" << strongNoiseOnset.decision[3] << '\n'
              << "strong_noise_1p5s_auto=" << strongNoiseOnset.autoDenoise[3] << '\n'
              << "strong_noise_1p5s_spectral=" << strongNoiseOnset.spectralCleanup[3] << '\n'
              << "strong_noise_1p5s_cleanup_gain=" << strongNoiseOnset.cleanupGain[3] << '\n'
              << "strong_noise_1p5s_voice_confidence=" << strongNoiseOnset.dryVoiceConfidence[3] << '\n'
              << "strong_noise_1p5s_noise_confidence=" << strongNoiseOnset.backgroundNoiseConfidence[3] << '\n'
              << "strong_noise_1p5s_tonal_evidence=" << strongNoiseOnset.voicedTonalEvidence[3] << '\n'
              << "strong_noise_1p5s_tail_samples=" << strongNoiseOnset.tailSamples[3] << '\n'
              << "strong_noise_1p5s_speech_gate=" << strongNoiseOnset.speechGateOpen[3] << '\n'
              << "voice_breath_fan_voice_delta_db=" << voiceBreathFan.voiceDeltaDb << '\n'
              << "voice_breath_fan_late_breath_delta_db=" << voiceBreathFan.lateBreathDeltaDb << '\n'
              << "voice_breath_fan_repeated_breath_delta_db=" << voiceBreathFan.repeatedBreathDeltaDb << '\n'
              << "voice_breath_fan_500ms_delta_db=" << voiceBreathFan.fan500msDeltaDb << '\n'
              << "voice_breath_fan_steady_delta_db=" << voiceBreathFan.steadyFanDeltaDb << '\n'
              << "voice_breath_fan_post_fan_first_syllable_delta_db="
              << voiceBreathFan.postFanFirstSyllableDeltaDb << '\n'
              << "voice_breath_fan_post_fan_voice_delta_db="
              << voiceBreathFan.postFanVoiceDeltaDb << '\n'
              << "voice_breath_fan_block32_steady_delta_db="
              << voiceBreathFanResults[0].steadyFanDeltaDb << '\n'
              << "voice_breath_fan_block128_steady_delta_db="
              << voiceBreathFanResults[2].steadyFanDeltaDb << '\n'
              << "voice_breath_fan_block512_steady_delta_db="
              << voiceBreathFanResults[3].steadyFanDeltaDb << '\n'
              << "music_bed_64_noise_delta_db=" << musicBed64.noiseOnlyDeltaDb << '\n'
              << "music_bed_64_minimum_decision=" << musicBed64.minimumLearnedDecision << '\n'
              << "music_bed_64_minimum_decision_under_voice=" << musicBed64.minimumDecisionUnderVoice << '\n'
              << "music_bed_64_minimum_auto_under_voice=" << musicBed64.minimumAutoDenoiseUnderVoice << '\n'
              << "music_bed_64_maximum_auto=" << musicBed64.maximumAutoDenoise << '\n'
              << "music_bed_64_minimum_voice_confidence_under_voice="
              << musicBed64.minimumDryVoiceConfidenceUnderVoice << '\n'
              << "music_bed_64_maximum_voice_confidence_under_voice="
              << musicBed64.maximumDryVoiceConfidenceUnderVoice << '\n'
              << "music_bed_64_maximum_noise_confidence_under_voice="
              << musicBed64.maximumBackgroundNoiseConfidenceUnderVoice << '\n'
              << "music_bed_64_minimum_tonal_evidence_under_voice="
              << musicBed64.minimumVoicedTonalEvidenceUnderVoice << '\n'
              << "music_bed_64_maximum_tonal_evidence_under_voice="
              << musicBed64.maximumVoicedTonalEvidenceUnderVoice << '\n'
              << "music_bed_64_final_noise_assist=" << musicBed64.finalMusicNoiseAssist << '\n'
              << "music_bed_64_final_extreme_assist=" << musicBed64.finalMusicExtremeAssist << '\n'
              << "music_bed_64_final_spectral=" << musicBed64.finalSpectralCleanup << '\n'
              << "music_bed_64_final_noise_reference_rms=" << musicBed64.finalNoiseReferenceRms << '\n'
              << "music_bed_64_minimum_noise_cleanup="
              << musicBed64.minimumNoiseOnlyCleanupGain << '\n'
              << "music_bed_64_maximum_noise_cleanup="
              << musicBed64.maximumNoiseOnlyCleanupGain << '\n'
              << "music_bed_64_maximum_noise_protection="
              << musicBed64.maximumNoiseOnlyProtection << '\n'
              << "music_bed_64_maximum_noise_periodicity="
              << musicBed64.maximumNoiseOnlyPeriodicity << '\n'
              << "music_bed_64_maximum_noise_novelty="
              << musicBed64.maximumNoiseOnlyNovelty << '\n'
              << "music_bed_64_maximum_noise_ess_ratio="
              << musicBed64.maximumNoiseOnlyEssRatio << '\n'
              << "music_bed_64_maximum_noise_presence_ratio="
              << musicBed64.maximumNoiseOnlyPresenceRatio << '\n'
              << "music_bed_64_final_cleanup=" << musicBed64.finalCleanupGain << '\n'
              << "music_bed_64_noise_gate_opened=" << musicBed64.noiseOnlyGateOpened << '\n'
              << "music_bed_64_noise_stationary="
              << musicBed64.noiseOnlyStationaryDetected << '\n'
              << "music_bed_64_maximum_decision_step=" << musicBed64.maximumDecisionStep << '\n'
              << "music_bed_64_maximum_auto_step=" << musicBed64.maximumAutoDenoiseStep << '\n'
              << "music_bed_512_noise_delta_db=" << musicBed512.noiseOnlyDeltaDb << '\n'
              << "music_bed_512_minimum_decision=" << musicBed512.minimumLearnedDecision << '\n'
              << "music_bed_512_minimum_decision_under_voice=" << musicBed512.minimumDecisionUnderVoice << '\n'
              << "music_bed_512_minimum_auto_under_voice=" << musicBed512.minimumAutoDenoiseUnderVoice << '\n'
              << "music_bed_512_maximum_auto=" << musicBed512.maximumAutoDenoise << '\n'
              << "music_bed_512_minimum_voice_confidence_under_voice="
              << musicBed512.minimumDryVoiceConfidenceUnderVoice << '\n'
              << "music_bed_512_maximum_voice_confidence_under_voice="
              << musicBed512.maximumDryVoiceConfidenceUnderVoice << '\n'
              << "music_bed_512_maximum_noise_confidence_under_voice="
              << musicBed512.maximumBackgroundNoiseConfidenceUnderVoice << '\n'
              << "music_bed_512_minimum_tonal_evidence_under_voice="
              << musicBed512.minimumVoicedTonalEvidenceUnderVoice << '\n'
              << "music_bed_512_maximum_tonal_evidence_under_voice="
              << musicBed512.maximumVoicedTonalEvidenceUnderVoice << '\n'
              << "music_bed_512_final_noise_assist=" << musicBed512.finalMusicNoiseAssist << '\n'
              << "music_bed_512_final_extreme_assist=" << musicBed512.finalMusicExtremeAssist << '\n'
              << "music_bed_512_final_spectral=" << musicBed512.finalSpectralCleanup << '\n'
              << "music_bed_512_final_noise_reference_rms=" << musicBed512.finalNoiseReferenceRms << '\n'
              << "music_bed_512_minimum_noise_cleanup="
              << musicBed512.minimumNoiseOnlyCleanupGain << '\n'
              << "music_bed_512_maximum_noise_cleanup="
              << musicBed512.maximumNoiseOnlyCleanupGain << '\n'
              << "music_bed_512_maximum_noise_protection="
              << musicBed512.maximumNoiseOnlyProtection << '\n'
              << "music_bed_512_maximum_noise_periodicity="
              << musicBed512.maximumNoiseOnlyPeriodicity << '\n'
              << "music_bed_512_maximum_noise_novelty="
              << musicBed512.maximumNoiseOnlyNovelty << '\n'
              << "music_bed_512_maximum_noise_ess_ratio="
              << musicBed512.maximumNoiseOnlyEssRatio << '\n'
              << "music_bed_512_maximum_noise_presence_ratio="
              << musicBed512.maximumNoiseOnlyPresenceRatio << '\n'
              << "music_bed_512_final_cleanup=" << musicBed512.finalCleanupGain << '\n'
              << "music_bed_512_noise_gate_opened=" << musicBed512.noiseOnlyGateOpened << '\n'
              << "music_bed_512_noise_stationary="
              << musicBed512.noiseOnlyStationaryDetected << '\n'
              << "music_bed_512_maximum_decision_step=" << musicBed512.maximumDecisionStep << '\n'
              << "music_bed_512_maximum_auto_step=" << musicBed512.maximumAutoDenoiseStep << '\n'
              << "profile_reentry_state_clear_pass=" << profileReentryClearPass << '\n'
              << "air_h2_delta_db=" << airH2DeltaDb << '\n'
              << "air_h3_delta_db=" << airH3DeltaDb << '\n'
              << "air_h2_absolute_db=" << airH2AbsoluteDb << '\n'
              << "air_h3_absolute_db=" << airH3AbsoluteDb << '\n'
              << "air_even_over_odd_db=" << evenOverOddDb << '\n'
              << "stationary_noise_safety_pass=" << stationaryNoiseSafetyPass << '\n'
              << "stationary_no_pumping_pass=" << stationaryNoPumpingPass << '\n'
              << "transition_noise_safety_pass=" << transitionNoiseSafetyPass << '\n'
              << "decision_stability_pass=" << decisionStabilityPass << '\n'
              << "strong_noise_response_pass=" << strongNoiseResponsePass << '\n'
              << "voice_breath_fan_pass=" << voiceBreathFanPass << '\n'
              << "music_bed_continuity_pass=" << musicBedContinuityPass << '\n'
              << "premium_air_harmonic_pass=" << premiumAirHarmonicPass << '\n';

    const auto pass = stationaryNoiseSafetyPass
        && stationaryNoPumpingPass
        && transitionNoiseSafetyPass
        && decisionStabilityPass
        && strongNoiseResponsePass
        && voiceBreathFanPass
        && musicBedContinuityPass
        && profileReentryClearPass
        && premiumAirHarmonicPass;
    std::cout << "revision5_ai_air_probe=" << (pass ? "PASS" : "FAIL") << '\n';
    return pass ? 0 : 1;
}
