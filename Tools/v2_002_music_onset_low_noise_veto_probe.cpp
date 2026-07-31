#include "AI/AiFrontend.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cmath>
#include <iostream>
#include <string_view>
#include <vector>

namespace
{
constexpr double pi = 3.14159265358979323846;

double dbToGain(double db)
{
    return std::pow(10.0, db / 20.0);
}

double gainToDb(double gain)
{
    return gain > 1.0e-12 ? 20.0 * std::log10(gain) : -240.0;
}

struct Energy
{
    double input = 0.0;
    double output = 0.0;
    int samples = 0;

    void add(double in, double out)
    {
        input += in * in;
        output += out * out;
        ++samples;
    }

    double deltaDb() const
    {
        const auto count = static_cast<double>(std::max(1, samples));
        return gainToDb(std::sqrt(output / count))
            - gainToDb(std::sqrt(input / count));
    }
};

struct OnsetResult
{
    double first5msDb = -240.0;
    double first20msDb = -240.0;
    double fiveTo40msDb = -240.0;
    double eightyTo120msDb = -240.0;
    double secondStageRiseDb = 240.0;
    double maximumBlockGainRiseDb = 0.0;
    float maximumFastEss = 0.0f;
    float maximumFastPresence = 0.0f;
    float maximumNovelty = 0.0f;
    float maximumPeriodicity = 0.0f;
    float finalReferenceEss = 0.0f;
    float finalReferencePresence = 0.0f;
    bool candidateBeforeConfirmed = false;
    bool finite = true;
};

double fanSample(double time, double levelDb)
{
    return dbToGain(levelDb)
        * (0.68 * std::sin(2.0 * pi * 91.0 * time)
            + 0.28 * std::sin(2.0 * pi * 182.0 * time + 0.21)
            + 0.15 * std::sin(2.0 * pi * 910.0 * time + 0.47)
            + 0.08 * std::sin(2.0 * pi * 3270.0 * time + 0.11));
}

double voiceSample(double time, double levelDb)
{
    return dbToGain(levelDb)
        * (std::sin(2.0 * pi * 176.0 * time)
            + 0.46 * std::sin(2.0 * pi * 352.0 * time)
            + 0.20 * std::sin(2.0 * pi * 528.0 * time)
            + 0.13 * std::sin(2.0 * pi * 1740.0 * time)
            + 0.09 * std::sin(2.0 * pi * 2640.0 * time));
}

OnsetResult runMusicOnset(double sampleRate, int blockSize)
{
    constexpr auto onsetSeconds = 4.0;
    constexpr auto endSeconds = 4.35;
    const auto totalSamples = static_cast<int>(sampleRate * endSeconds);
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, 2);

    juce::AudioBuffer<float> block(2, blockSize);
    std::vector<double> input(static_cast<std::size_t>(blockSize), 0.0);
    Energy first5;
    Energy first20;
    Energy fiveTo40;
    Energy eightyTo120;
    OnsetResult result;
    auto previousGainDb = -240.0;

    for (int position = 0; position < totalSamples; position += blockSize)
    {
        const auto count = std::min(blockSize, totalSamples - position);
        block.clear();
        for (int sample = 0; sample < count; ++sample)
        {
            const auto time = static_cast<double>(position + sample) / sampleRate;
            auto value = fanSample(time, -42.0);
            if (time >= onsetSeconds - 0.030 && time < onsetSeconds)
            {
                const auto breathPhase = (time - (onsetSeconds - 0.030)) / 0.030;
                const auto breathEnvelope = std::sin(pi * breathPhase);
                value += dbToGain(-44.0) * breathEnvelope
                    * (0.58 * std::sin(2.0 * pi * 1650.0 * time)
                        + 0.36 * std::sin(2.0 * pi * 2780.0 * time + 0.23)
                        + 0.22 * std::sin(2.0 * pi * 3910.0 * time + 0.51));
            }
            if (time >= onsetSeconds)
            {
                const auto attack = std::min(1.0, (time - onsetSeconds) / 0.003);
                const auto consonant = std::max(
                    0.0,
                    1.0 - (time - onsetSeconds) / 0.012);
                value += voiceSample(time, -39.0) * attack
                    + dbToGain(-45.0) * consonant
                        * (0.55 * std::sin(2.0 * pi * 1850.0 * time)
                            + 0.30 * std::sin(2.0 * pi * 3150.0 * time));
            }
            input[static_cast<std::size_t>(sample)] = value;
            block.setSample(0, sample, static_cast<float>(value));
            block.setSample(1, sample, static_cast<float>(value));
        }

        ai.process(block, false, supervox::ai::CleanupProfile::natural);
        const auto blockStart = static_cast<double>(position) / sampleRate;
        const auto elapsedMs = (blockStart - onsetSeconds) * 1000.0;
        if (elapsedMs >= 0.0 && elapsedMs <= 40.0)
        {
            result.maximumFastEss = std::max(
                result.maximumFastEss,
                ai.getMusicOnsetEssRatioDebug());
            result.maximumFastPresence = std::max(
                result.maximumFastPresence,
                ai.getMusicOnsetPresenceRatioDebug());
            result.maximumNovelty = std::max(
                result.maximumNovelty,
                ai.getMusicSpectralNoveltyDebug());
            result.maximumPeriodicity = std::max(
                result.maximumPeriodicity,
                ai.getMusicPitchPeriodicityDebug());
            result.finalReferenceEss = ai.getMusicStationaryEssReferenceDebug();
            result.finalReferencePresence
                = ai.getMusicStationaryPresenceReferenceDebug();
        }
        if (elapsedMs >= 0.0 && elapsedMs <= 200.0)
        {
            result.candidateBeforeConfirmed = result.candidateBeforeConfirmed
                || (ai.getMusicVoiceCandidateDebug() && ! ai.getMusicVoiceConfirmedDebug());
            const auto gainDb = gainToDb(ai.getCleanupGainDebug());
            if (previousGainDb > -200.0)
                result.maximumBlockGainRiseDb = std::max(
                    result.maximumBlockGainRiseDb,
                    std::max(0.0, gainDb - previousGainDb));
            previousGainDb = gainDb;
        }

        for (int sample = 0; sample < count; ++sample)
        {
            const auto time = static_cast<double>(position + sample) / sampleRate;
            const auto elapsed = time - onsetSeconds;
            if (elapsed < 0.0)
                continue;
            const auto in = input[static_cast<std::size_t>(sample)];
            const auto out = static_cast<double>(block.getSample(0, sample));
            result.finite = result.finite && std::isfinite(out);
            if (elapsed < 0.005)
                first5.add(in, out);
            if (elapsed < 0.020)
                first20.add(in, out);
            if (elapsed >= 0.005 && elapsed < 0.040)
                fiveTo40.add(in, out);
            if (elapsed >= 0.080 && elapsed < 0.120)
                eightyTo120.add(in, out);
        }
    }

    result.first5msDb = first5.deltaDb();
    result.first20msDb = first20.deltaDb();
    result.fiveTo40msDb = fiveTo40.deltaDb();
    result.eightyTo120msDb = eightyTo120.deltaDb();
    result.secondStageRiseDb = result.eightyTo120msDb - result.fiveTo40msDb;
    return result;
}

OnsetResult runAbruptUnvoicedMusicOnset(double sampleRate, int blockSize)
{
    constexpr auto onsetSeconds = 4.0;
    constexpr auto unvoicedSeconds = 0.024;
    constexpr auto endSeconds = 4.35;
    const auto totalSamples = static_cast<int>(sampleRate * endSeconds);
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, 2);

    juce::AudioBuffer<float> block(2, blockSize);
    std::vector<double> input(static_cast<std::size_t>(blockSize), 0.0);
    Energy first5;
    Energy first20;
    Energy fiveTo40;
    Energy eightyTo120;
    OnsetResult result;
    auto previousGainDb = -240.0;

    for (int position = 0; position < totalSamples; position += blockSize)
    {
        const auto count = std::min(blockSize, totalSamples - position);
        block.clear();
        for (int sample = 0; sample < count; ++sample)
        {
            const auto time = static_cast<double>(position + sample) / sampleRate;
            auto value = fanSample(time, -47.0);
            const auto elapsed = time - onsetSeconds;
            if (elapsed >= 0.0 && elapsed < unvoicedSeconds)
            {
                const auto envelope = std::sin(
                    pi * std::min(1.0, elapsed / 0.006));
                value += dbToGain(-40.0) * envelope
                    * (0.36 * std::sin(2.0 * pi * 1681.0 * time + 0.11)
                        + 0.31 * std::sin(2.0 * pi * 2317.0 * time + 0.27)
                        + 0.27 * std::sin(2.0 * pi * 3071.0 * time + 0.43)
                        + 0.23 * std::sin(2.0 * pi * 3899.0 * time + 0.61)
                        + 0.20 * std::sin(2.0 * pi * 4721.0 * time + 0.79)
                        + 0.17 * std::sin(2.0 * pi * 5633.0 * time + 0.97)
                        + 0.14 * std::sin(2.0 * pi * 6911.0 * time + 1.13)
                        + 0.11 * std::sin(2.0 * pi * 7829.0 * time + 1.31));
            }
            if (elapsed >= unvoicedSeconds)
            {
                const auto attack = std::min(
                    1.0,
                    (elapsed - unvoicedSeconds) / 0.005);
                value += voiceSample(time, -40.0) * attack;
            }
            input[static_cast<std::size_t>(sample)] = value;
            block.setSample(0, sample, static_cast<float>(value));
            block.setSample(1, sample, static_cast<float>(value));
        }

        ai.process(block, false, supervox::ai::CleanupProfile::natural);
        const auto blockStart = static_cast<double>(position) / sampleRate;
        const auto elapsedMs = (blockStart - onsetSeconds) * 1000.0;
        if (elapsedMs >= 0.0 && elapsedMs <= 40.0)
        {
            result.maximumFastEss = std::max(
                result.maximumFastEss,
                ai.getMusicOnsetEssRatioDebug());
            result.maximumFastPresence = std::max(
                result.maximumFastPresence,
                ai.getMusicOnsetPresenceRatioDebug());
            result.maximumNovelty = std::max(
                result.maximumNovelty,
                ai.getMusicSpectralNoveltyDebug());
            result.maximumPeriodicity = std::max(
                result.maximumPeriodicity,
                ai.getMusicPitchPeriodicityDebug());
            result.finalReferenceEss = ai.getMusicStationaryEssReferenceDebug();
            result.finalReferencePresence
                = ai.getMusicStationaryPresenceReferenceDebug();
        }
        if (elapsedMs >= 0.0 && elapsedMs <= 200.0)
        {
            result.candidateBeforeConfirmed = result.candidateBeforeConfirmed
                || (ai.getMusicVoiceCandidateDebug() && ! ai.getMusicVoiceConfirmedDebug());
            const auto gainDb = gainToDb(ai.getCleanupGainDebug());
            if (previousGainDb > -200.0)
                result.maximumBlockGainRiseDb = std::max(
                    result.maximumBlockGainRiseDb,
                    std::max(0.0, gainDb - previousGainDb));
            previousGainDb = gainDb;
        }

        for (int sample = 0; sample < count; ++sample)
        {
            const auto time = static_cast<double>(position + sample) / sampleRate;
            const auto elapsed = time - onsetSeconds;
            if (elapsed < 0.0)
                continue;
            const auto in = input[static_cast<std::size_t>(sample)];
            const auto out = static_cast<double>(block.getSample(0, sample));
            result.finite = result.finite && std::isfinite(out);
            if (elapsed < 0.005)
                first5.add(in, out);
            if (elapsed < 0.020)
                first20.add(in, out);
            if (elapsed >= 0.005 && elapsed < 0.040)
                fiveTo40.add(in, out);
            if (elapsed >= 0.080 && elapsed < 0.120)
                eightyTo120.add(in, out);
        }
    }

    result.first5msDb = first5.deltaDb();
    result.first20msDb = first20.deltaDb();
    result.fiveTo40msDb = fiveTo40.deltaDb();
    result.eightyTo120msDb = eightyTo120.deltaDb();
    result.secondStageRiseDb = result.eightyTo120msDb - result.fiveTo40msDb;
    return result;
}

struct LowLevelResult
{
    int candidateBlocks = 0;
    int confirmedBlocks = 0;
    int longHoldBlocks = 0;
    double outputDeltaDb = 0.0;
    float ess = 0.0f;
    float presence = 0.0f;
    float periodicity = 0.0f;
    float novelty = 0.0f;
    bool finite = true;
};

enum class NoiseKind
{
    fan,
    broadband,
    collision,
    vibration,
    fanVariation,
    electrical
};

const char* noiseName(NoiseKind kind)
{
    switch (kind)
    {
        case NoiseKind::fan: return "fan";
        case NoiseKind::broadband: return "broadband";
        case NoiseKind::collision: return "collision";
        case NoiseKind::vibration: return "vibration";
        case NoiseKind::fanVariation: return "fan_variation";
        case NoiseKind::electrical: return "electrical";
    }
    return "unknown";
}

double noiseSample(NoiseKind kind,
                   double time,
                   std::uint64_t sampleIndex,
                   double levelDb)
{
    const auto gain = dbToGain(levelDb);
    switch (kind)
    {
        case NoiseKind::fan:
            return fanSample(time, levelDb)
                * (0.93 + 0.07 * std::sin(2.0 * pi * 0.43 * time));
        case NoiseKind::broadband:
        {
            auto hash = static_cast<std::uint32_t>(sampleIndex) * 747796405u
                + 2891336453u;
            hash = ((hash >> ((hash >> 28u) + 4u)) ^ hash) * 277803737u;
            hash = (hash >> 22u) ^ hash;
            const auto white = static_cast<double>(hash) / 4294967295.0 * 2.0 - 1.0;
            return gain * white * 0.72;
        }
        case NoiseKind::collision:
        {
            const auto collisionPhase = std::fmod(time, 7.0);
            if (collisionPhase >= 0.010)
                return fanSample(time, levelDb - 8.0);
            const auto envelope = std::sin(pi * collisionPhase / 0.010);
            return gain * envelope
                * (0.70 * std::sin(2.0 * pi * 290.0 * time)
                    + 0.30 * std::sin(2.0 * pi * 1860.0 * time));
        }
        case NoiseKind::vibration:
            return gain
                * (0.82 * std::sin(2.0 * pi * 37.0 * time)
                    + 0.24 * std::sin(2.0 * pi * 74.0 * time + 0.18));
        case NoiseKind::fanVariation:
            return fanSample(time, levelDb)
                * (0.78 + 0.22 * std::sin(2.0 * pi * 0.11 * time));
        case NoiseKind::electrical:
            return gain
                * (0.72 * std::sin(2.0 * pi * 50.0 * time)
                    + 0.24 * std::sin(2.0 * pi * 100.0 * time)
                    + 0.12 * std::sin(2.0 * pi * 150.0 * time));
    }
    return 0.0;
}

LowLevelResult runLowLevelNoise(double sampleRate,
                               int blockSize,
                               double levelDb,
                               double durationSeconds,
                               NoiseKind kind)
{
    const auto totalSamples = static_cast<int>(sampleRate * durationSeconds);
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, 2);
    juce::AudioBuffer<float> block(2, blockSize);
    Energy energy;
    LowLevelResult result;

    for (int position = 0; position < totalSamples; position += blockSize)
    {
        const auto count = std::min(blockSize, totalSamples - position);
        for (int sample = 0; sample < count; ++sample)
        {
            const auto time = static_cast<double>(position + sample) / sampleRate;
            const auto value = noiseSample(
                kind,
                time,
                static_cast<std::uint64_t>(position + sample),
                levelDb);
            block.setSample(0, sample, static_cast<float>(value));
            block.setSample(1, sample, static_cast<float>(value));
        }
        ai.process(block, false, supervox::ai::CleanupProfile::natural);
        result.ess = ai.getMusicSustainedEssRatioDebug();
        result.presence = ai.getMusicSustainedPresenceRatioDebug();
        result.periodicity = ai.getMusicPitchPeriodicityDebug();
        result.novelty = ai.getMusicSpectralNoveltyDebug();
        if (position > static_cast<int>(sampleRate * 3.0))
        {
            result.candidateBlocks += ai.getMusicVoiceCandidateDebug() ? 1 : 0;
            result.confirmedBlocks += ai.getMusicVoiceConfirmedDebug() ? 1 : 0;
            result.longHoldBlocks += ai.getTailPreserveDebugSamples()
                    > static_cast<int>(sampleRate * 0.40)
                ? 1
                : 0;
        }
        for (int sample = 0; sample < count; ++sample)
        {
            const auto time = static_cast<double>(position + sample) / sampleRate;
            const auto in = noiseSample(
                kind,
                time,
                static_cast<std::uint64_t>(position + sample),
                levelDb);
            const auto out = static_cast<double>(block.getSample(0, sample));
            result.finite = result.finite && std::isfinite(out);
            if (position > static_cast<int>(sampleRate * 3.0))
                energy.add(in, out);
        }
    }
    result.outputDeltaDb = energy.deltaDb();
    return result;
}

struct SpeechOverrideResult
{
    double breathDeltaDb = -240.0;
    double first20msDeltaDb = -240.0;
    double steadyDeltaDb = -240.0;
    double tailDeltaDb = -240.0;
    bool candidate = false;
    bool finite = true;
};

SpeechOverrideResult runLowLevelSpeech(double sampleRate,
                                       int blockSize,
                                       double voiceLevelDb)
{
    constexpr auto breathStartSeconds = 4.0;
    constexpr auto voiceStartSeconds = 4.04;
    constexpr auto voiceEndSeconds = 5.10;
    constexpr auto tailEndSeconds = 5.90;
    const auto totalSamples = static_cast<int>(sampleRate * 6.0);
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, 2);
    juce::AudioBuffer<float> block(2, blockSize);
    std::vector<double> input(static_cast<std::size_t>(blockSize), 0.0);
    Energy breath;
    Energy first20;
    Energy steady;
    Energy tail;
    SpeechOverrideResult result;

    for (int position = 0; position < totalSamples; position += blockSize)
    {
        const auto count = std::min(blockSize, totalSamples - position);
        for (int sample = 0; sample < count; ++sample)
        {
            const auto time = static_cast<double>(position + sample) / sampleRate;
            auto value = fanSample(time, -48.0);
            if (time >= breathStartSeconds && time < voiceStartSeconds)
            {
                const auto phase = (time - breathStartSeconds)
                    / (voiceStartSeconds - breathStartSeconds);
                value += dbToGain(voiceLevelDb - 5.0) * std::sin(pi * phase)
                    * (0.58 * std::sin(2.0 * pi * 1680.0 * time)
                        + 0.34 * std::sin(2.0 * pi * 2810.0 * time + 0.17));
            }
            if (time >= voiceStartSeconds && time < tailEndSeconds)
            {
                const auto attack = std::min(
                    1.0,
                    (time - voiceStartSeconds) / 0.004);
                const auto tailEnvelope = time < voiceEndSeconds
                    ? 1.0
                    : dbToGain(-18.0
                        * (time - voiceEndSeconds)
                        / (tailEndSeconds - voiceEndSeconds));
                value += voiceSample(time, voiceLevelDb)
                    * attack * tailEnvelope;
            }
            input[static_cast<std::size_t>(sample)] = value;
            block.setSample(0, sample, static_cast<float>(value));
            block.setSample(1, sample, static_cast<float>(value));
        }

        ai.process(block, false, supervox::ai::CleanupProfile::natural);
        result.candidate = result.candidate || ai.getMusicVoiceCandidateDebug();
        for (int sample = 0; sample < count; ++sample)
        {
            const auto time = static_cast<double>(position + sample) / sampleRate;
            const auto in = input[static_cast<std::size_t>(sample)];
            const auto out = static_cast<double>(block.getSample(0, sample));
            result.finite = result.finite && std::isfinite(out);
            if (time >= breathStartSeconds && time < voiceStartSeconds)
                breath.add(in, out);
            if (time >= voiceStartSeconds && time < voiceStartSeconds + 0.020)
                first20.add(in, out);
            if (time >= voiceStartSeconds + 0.300 && time < voiceEndSeconds - 0.100)
                steady.add(in, out);
            if (time >= voiceEndSeconds + 0.200 && time < tailEndSeconds)
                tail.add(in, out);
        }
    }

    result.breathDeltaDb = breath.deltaDb();
    result.first20msDeltaDb = first20.deltaDb();
    result.steadyDeltaDb = steady.deltaDb();
    result.tailDeltaDb = tail.deltaDb();
    return result;
}
}

int main(int argc, char** argv)
{
    const auto longRun = argc > 1
        && std::string_view(argv[1]) == "--long";
    const auto noiseDurationSeconds = longRun ? 600.0 : 20.0;
    const std::array<double, 4> sampleRates {
        44100.0, 48000.0, 88200.0, 96000.0
    };
    const std::array<int, 6> blockSizes { 16, 32, 64, 128, 256, 512 };
    auto pass = true;

    for (const auto sampleRate : sampleRates)
    {
        for (const auto blockSize : blockSizes)
        {
            const auto onset = runMusicOnset(sampleRate, blockSize);
            const auto onsetPass = onset.finite
                && onset.first20msDb > -1.65
                && onset.secondStageRiseDb < 0.5
                && onset.maximumBlockGainRiseDb < 0.35;
            pass = pass && onsetPass;
            std::cout << "onset sample_rate=" << sampleRate
                      << " block=" << blockSize
                      << " first5_db=" << onset.first5msDb
                      << " first20_db=" << onset.first20msDb
                      << " five_to_40_db=" << onset.fiveTo40msDb
                      << " eighty_to_120_db=" << onset.eightyTo120msDb
                      << " second_stage_rise_db=" << onset.secondStageRiseDb
                      << " max_block_rise_db=" << onset.maximumBlockGainRiseDb
                      << " candidate_before_confirmed=" << onset.candidateBeforeConfirmed
                      << " pass=" << onsetPass << '\n';
        }
    }

    const auto abruptOnset = runAbruptUnvoicedMusicOnset(48000.0, 128);
    const auto abruptOnsetPass = abruptOnset.finite
        && abruptOnset.first5msDb > -4.0
        && abruptOnset.first20msDb > -3.0
        && abruptOnset.secondStageRiseDb < 1.0
        && abruptOnset.maximumBlockGainRiseDb < 0.45;
    pass = pass && abruptOnsetPass;
    std::cout << "abrupt_unvoiced_onset"
              << " first5_db=" << abruptOnset.first5msDb
              << " first20_db=" << abruptOnset.first20msDb
              << " five_to_40_db=" << abruptOnset.fiveTo40msDb
              << " eighty_to_120_db=" << abruptOnset.eightyTo120msDb
              << " second_stage_rise_db=" << abruptOnset.secondStageRiseDb
              << " max_block_rise_db=" << abruptOnset.maximumBlockGainRiseDb
              << " max_fast_ess=" << abruptOnset.maximumFastEss
              << " max_fast_presence=" << abruptOnset.maximumFastPresence
              << " max_novelty=" << abruptOnset.maximumNovelty
              << " max_periodicity=" << abruptOnset.maximumPeriodicity
              << " ref_ess=" << abruptOnset.finalReferenceEss
              << " ref_presence=" << abruptOnset.finalReferencePresence
              << " candidate_before_confirmed="
              << abruptOnset.candidateBeforeConfirmed
              << " pass=" << abruptOnsetPass << '\n';

    for (const auto levelDb : { -42.0, -40.0, -38.0, -36.0 })
    {
        const auto noise = runLowLevelNoise(
            48000.0,
            128,
            levelDb,
            noiseDurationSeconds,
            NoiseKind::fan);
        const auto noisePass = noise.finite
            && noise.confirmedBlocks == 0
            && noise.longHoldBlocks == 0
            && noise.outputDeltaDb < -6.0
            && noise.outputDeltaDb <= 0.2;
        pass = pass && noisePass;
        std::cout << "low_noise kind=fan level_db=" << levelDb
                  << " candidate_blocks=" << noise.candidateBlocks
                  << " confirmed_blocks=" << noise.confirmedBlocks
                  << " long_hold_blocks=" << noise.longHoldBlocks
                  << " output_delta_db=" << noise.outputDeltaDb
                      << " pass=" << noisePass << '\n';
    }

    for (const auto kind : { NoiseKind::broadband,
                             NoiseKind::collision,
                             NoiseKind::vibration,
                             NoiseKind::fanVariation,
                             NoiseKind::electrical })
    {
        const auto noise = runLowLevelNoise(
            48000.0,
            128,
            -40.0,
            noiseDurationSeconds,
            kind);
        const auto noisePass = noise.finite
            && noise.confirmedBlocks == 0
            && noise.longHoldBlocks == 0
            && noise.outputDeltaDb <= 0.2;
        pass = pass && noisePass;
        std::cout << "low_noise kind=" << noiseName(kind)
                  << " level_db=-40"
                  << " candidate_blocks=" << noise.candidateBlocks
                  << " confirmed_blocks=" << noise.confirmedBlocks
                  << " long_hold_blocks=" << noise.longHoldBlocks
                  << " output_delta_db=" << noise.outputDeltaDb
                  << " ess=" << noise.ess
                  << " presence=" << noise.presence
                  << " periodicity=" << noise.periodicity
                  << " novelty=" << noise.novelty
                  << " pass=" << noisePass << '\n';
    }

    const auto sixtySecondFan = runLowLevelNoise(
        48000.0,
        128,
        -40.0,
        60.0,
        NoiseKind::fan);
    const auto sixtySecondFanPass = sixtySecondFan.finite
        && sixtySecondFan.confirmedBlocks == 0
        && sixtySecondFan.longHoldBlocks == 0
        && sixtySecondFan.outputDeltaDb < -6.0
        && sixtySecondFan.outputDeltaDb <= 0.2;
    pass = pass && sixtySecondFanPass;
    std::cout << "long_fan duration_seconds=60"
              << " candidate_blocks=" << sixtySecondFan.candidateBlocks
              << " confirmed_blocks=" << sixtySecondFan.confirmedBlocks
              << " long_hold_blocks=" << sixtySecondFan.longHoldBlocks
              << " output_delta_db=" << sixtySecondFan.outputDeltaDb
              << " pass=" << sixtySecondFanPass << '\n';

    for (const auto voiceLevelDb : { -42.0, -40.0, -38.0, -36.0 })
    {
        const auto speech = runLowLevelSpeech(48000.0, 128, voiceLevelDb);
        const auto speechPass = speech.finite
            && speech.candidate
            && speech.breathDeltaDb > -4.0
            && speech.first20msDeltaDb > -1.5
            && speech.steadyDeltaDb > -0.4
            && speech.tailDeltaDb > -1.5;
        pass = pass && speechPass;
        std::cout << "low_speech level_db=" << voiceLevelDb
                  << " breath_db=" << speech.breathDeltaDb
                  << " first20_db=" << speech.first20msDeltaDb
                  << " steady_db=" << speech.steadyDeltaDb
                  << " tail_db=" << speech.tailDeltaDb
                  << " candidate=" << speech.candidate
                  << " pass=" << speechPass << '\n';
    }

    std::cout << "v2_002_music_onset_low_noise_veto_probe="
              << (pass ? "PASS" : "FAIL") << '\n';
    return pass ? 0 : 1;
}
