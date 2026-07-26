#include "AI/AiFrontend.h"

#include <array>
#include <cmath>
#include <iostream>

namespace
{
constexpr double pi = 3.14159265358979323846;

double gainToDb(double gain)
{
    return gain > 1.0e-12 ? 20.0 * std::log10(gain) : -240.0;
}

double dbToGain(double db)
{
    return std::pow(10.0, db / 20.0);
}

struct Energy
{
    double input = 0.0;
    double output = 0.0;
    int samples = 0;

    double deltaDb() const
    {
        const auto count = static_cast<double>(std::max(1, samples));
        return gainToDb(std::sqrt(output / count))
            - gainToDb(std::sqrt(input / count));
    }
};

struct Result
{
    double fanDeltaDb = 0.0;
    double breathDeltaDb = 0.0;
    double first20msDeltaDb = 0.0;
    double quietVoiceDeltaDb = 0.0;
    float maximumCleanupStep = 0.0f;
    bool fanConfirmedAsVoice = false;
    bool finite = true;
    float fanPresence = 0.0f;
    float fanEss = 0.0f;
    float fanReferencePresence = 0.0f;
    float fanReferenceEss = 0.0f;
    float fanCandidate = 0.0f;
    float fanNoiseConfidence = 0.0f;
    float fanProtection = 0.0f;
    float fanCleanupGain = 0.0f;
    float fanRmsReference = 0.0f;
    float onsetPresence = 0.0f;
    float onsetEss = 0.0f;
    float onsetCandidate = 0.0f;
    float onsetNoiseConfidence = 0.0f;
    float onsetProtection = 0.0f;
    float voiceCandidateMaximum = 0.0f;
    float voiceConfirmedMaximum = 0.0f;
    float voiceProtectionMinimum = 1.0f;
};

Result run(double sampleRate, int blockSize)
{
    constexpr auto breathStartSeconds = 120.05;
    constexpr auto voiceStartSeconds = 120.14;
    constexpr auto endSeconds = 122.5;
    const auto totalSamples = static_cast<int>(sampleRate * endSeconds);

    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, 2);
    ai.reset();

    juce::AudioBuffer<float> block(2, blockSize);
    std::array<double, 512> input {};
    Energy fan;
    Energy breath;
    Energy onset;
    Energy voice;
    Result result;

    for (int position = 0; position < totalSamples; position += blockSize)
    {
        const auto count = std::min(blockSize, totalSamples - position);
        block.clear();
        for (int sample = 0; sample < count; ++sample)
        {
            const auto time = static_cast<double>(position + sample) / sampleRate;
            const auto fanMod = 0.94 + 0.06 * std::sin(2.0 * pi * 0.37 * time);
            auto value = dbToGain(-42.0) * fanMod
                * (0.62 * std::sin(2.0 * pi * 91.0 * time)
                    + 0.31 * std::sin(2.0 * pi * 182.0 * time + 0.21)
                    + 0.17 * std::sin(2.0 * pi * 910.0 * time + 0.47)
                    + 0.10 * std::sin(2.0 * pi * 3270.0 * time + 0.11));

            if (time >= breathStartSeconds && time < voiceStartSeconds)
            {
                const auto breathEnvelope = std::sin(
                    pi * (time - breathStartSeconds)
                    / (voiceStartSeconds - breathStartSeconds));
                value += dbToGain(-48.0) * breathEnvelope
                    * (0.60 * std::sin(2.0 * pi * 1750.0 * time)
                        + 0.35 * std::sin(2.0 * pi * 2850.0 * time));
            }

            if (time >= voiceStartSeconds && time < 122.15)
            {
                const auto attack = std::min(1.0, (time - voiceStartSeconds) / 0.010);
                const auto release = std::min(1.0, (122.15 - time) / 0.140);
                const auto envelope = std::max(0.0, std::min(attack, release));
                value += dbToGain(-34.0) * envelope
                    * (std::sin(2.0 * pi * 176.0 * time)
                        + 0.46 * std::sin(2.0 * pi * 352.0 * time)
                        + 0.20 * std::sin(2.0 * pi * 528.0 * time)
                        + 0.13 * std::sin(2.0 * pi * 1740.0 * time)
                        + 0.09 * std::sin(2.0 * pi * 2640.0 * time));
            }

            input[static_cast<std::size_t>(sample)] = value;
            block.setSample(0, sample, static_cast<float>(value));
            block.setSample(1, sample, static_cast<float>(value));
        }

        ai.process(block, false, supervox::ai::CleanupProfile::streamer);
        const auto blockTime = static_cast<double>(position) / sampleRate;
        if (blockTime > 30.0 && blockTime < 119.0)
            result.fanConfirmedAsVoice = result.fanConfirmedAsVoice
                || ai.getStreamerVoiceConfirmedDebugAmount() > 0.20f;
        if (blockTime > 118.5 && blockTime < 119.0)
        {
            result.fanPresence = ai.getMusicSustainedPresenceRatioDebug();
            result.fanEss = ai.getMusicSustainedEssRatioDebug();
            result.fanReferencePresence = ai.getMusicStationaryPresenceReferenceDebug();
            result.fanReferenceEss = ai.getMusicStationaryEssReferenceDebug();
            result.fanCandidate = ai.getStreamerVoiceCandidateDebugAmount();
            result.fanNoiseConfidence = ai.getStreamerNoiseConfidenceDebugAmount();
            result.fanProtection = ai.getCleanupSpeechProtectionDebugAmount();
            result.fanCleanupGain = ai.getCleanupGainDebug();
            result.fanRmsReference = ai.getStreamerStationaryRmsReferenceDebug();
        }
        if (blockTime >= voiceStartSeconds
            && blockTime < voiceStartSeconds + 0.020)
        {
            result.onsetPresence = std::max(
                result.onsetPresence,
                ai.getMusicSustainedPresenceRatioDebug());
            result.onsetEss = std::max(
                result.onsetEss,
                ai.getMusicSustainedEssRatioDebug());
            result.onsetCandidate = std::max(
                result.onsetCandidate,
                ai.getStreamerVoiceCandidateDebugAmount());
            result.onsetNoiseConfidence = std::max(
                result.onsetNoiseConfidence,
                ai.getStreamerNoiseConfidenceDebugAmount());
            result.onsetProtection = std::max(
                result.onsetProtection,
                ai.getCleanupSpeechProtectionDebugAmount());
        }
        if (blockTime >= voiceStartSeconds && blockTime < 122.15)
        {
            result.voiceCandidateMaximum = std::max(
                result.voiceCandidateMaximum,
                ai.getStreamerVoiceCandidateDebugAmount());
            result.voiceConfirmedMaximum = std::max(
                result.voiceConfirmedMaximum,
                ai.getStreamerVoiceConfirmedDebugAmount());
            result.voiceProtectionMinimum = std::min(
                result.voiceProtectionMinimum,
                ai.getCleanupSpeechProtectionDebugAmount());
        }

        for (int sample = 0; sample < count; ++sample)
        {
            const auto time = static_cast<double>(position + sample) / sampleRate;
            const auto in = input[static_cast<std::size_t>(sample)];
            const auto out = static_cast<double>(block.getSample(0, sample));
            result.finite = result.finite && std::isfinite(out);
            auto add = [in, out](Energy& energy)
            {
                energy.input += in * in;
                energy.output += out * out;
                ++energy.samples;
            };

            if (time >= 110.0 && time < 119.0)
                add(fan);
            if (time >= breathStartSeconds && time < voiceStartSeconds)
                add(breath);
            if (time >= voiceStartSeconds && time < voiceStartSeconds + 0.020)
                add(onset);
            if (time >= voiceStartSeconds + 0.120 && time < 121.90)
                add(voice);
        }
    }

    result.fanDeltaDb = fan.deltaDb();
    result.breathDeltaDb = breath.deltaDb();
    result.first20msDeltaDb = onset.deltaDb();
    result.quietVoiceDeltaDb = voice.deltaDb();
    result.maximumCleanupStep = std::max(
        ai.getCleanupMaximumRiseStepDebug(),
        ai.getCleanupMaximumFallStepDebug());
    return result;
}
}

int main()
{
    const std::array<double, 3> sampleRates { 44100.0, 48000.0, 96000.0 };
    const std::array<int, 5> blockSizes { 32, 64, 128, 256, 512 };
    auto pass = true;

    for (const auto sampleRate : sampleRates)
    {
        for (const auto blockSize : blockSizes)
        {
            const auto result = run(sampleRate, blockSize);
            const auto currentPass = result.finite
                && result.fanDeltaDb < -18.0
                && result.breathDeltaDb > -4.0
                && result.first20msDeltaDb > -1.25
                && result.quietVoiceDeltaDb > -0.75
                && result.maximumCleanupStep < 0.025f
                && ! result.fanConfirmedAsVoice;
            pass = pass && currentPass;
            std::cout << "sample_rate=" << sampleRate
                      << " block=" << blockSize
                      << " fan_db=" << result.fanDeltaDb
                      << " breath_db=" << result.breathDeltaDb
                      << " first20ms_db=" << result.first20msDeltaDb
                      << " quiet_voice_db=" << result.quietVoiceDeltaDb
                      << " cleanup_step=" << result.maximumCleanupStep
                      << " fan_voice_confirmed=" << result.fanConfirmedAsVoice
                      << " fan_presence=" << result.fanPresence
                      << " fan_ess=" << result.fanEss
                      << " fan_ref_presence=" << result.fanReferencePresence
                      << " fan_ref_ess=" << result.fanReferenceEss
                      << " fan_candidate=" << result.fanCandidate
                      << " fan_noise_confidence=" << result.fanNoiseConfidence
                      << " fan_protection=" << result.fanProtection
                      << " fan_cleanup=" << result.fanCleanupGain
                      << " fan_rms_reference=" << result.fanRmsReference
                      << " onset_presence=" << result.onsetPresence
                      << " onset_ess=" << result.onsetEss
                      << " onset_candidate=" << result.onsetCandidate
                      << " onset_noise_confidence=" << result.onsetNoiseConfidence
                      << " onset_protection=" << result.onsetProtection
                      << " voice_candidate_max=" << result.voiceCandidateMaximum
                      << " voice_confirmed_max=" << result.voiceConfirmedMaximum
                      << " voice_protection_min=" << result.voiceProtectionMinimum
                      << " finite=" << result.finite
                      << " pass=" << currentPass << '\n';
        }
    }

    std::cout << "v2_002_ai_frontend_recovery_probe="
              << (pass ? "PASS" : "FAIL") << '\n';
    return pass ? 0 : 1;
}
