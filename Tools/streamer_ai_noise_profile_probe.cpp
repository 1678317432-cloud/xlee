#include "AI/AiFrontend.h"

#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>

namespace
{
constexpr double sampleRate = 48000.0;
constexpr int channels = 2;
constexpr int blockSize = 128;
constexpr double pi = 3.1415926535897932384626433832795;

struct RenderDebug
{
    float autoDenoise = 0.0f;
    float dryVoiceConfidence = 0.0f;
    float backgroundNoiseConfidence = 0.0f;
    float cleanupGain = 1.0f;
    float cleanupMaximumRiseStep = 0.0f;
    float cleanupMaximumFallStep = 0.0f;
    float onsetMaximumSpeechProtection = 0.0f;
    float onsetMinimumCleanupGain = 1.0f;
    int tailSamples = 0;
    bool speechGateOpen = false;
    float voiceCandidate = 0.0f;
    float voiceConfirmed = 0.0f;
    float noiseConfidence = 0.0f;
    float blockPresence = 0.0f;
    float blockEss = 0.0f;
    float stationaryPresence = 0.0f;
    float stationaryEss = 0.0f;
    float periodicity = 0.0f;
    float cleanupProtection = 0.0f;
    double stationaryDetectedSeconds = -1.0;
    double cleanupBelowHalfSeconds = -1.0;
    double cleanupBelowTenthSeconds = -1.0;
};

double dbToGain(double db)
{
    return std::pow(10.0, db / 20.0);
}

double gainToDb(double gain)
{
    return gain > 1.0e-12 ? 20.0 * std::log10(gain) : -240.0;
}

std::string q(const std::string& text)
{
    return "\"" + text + "\"";
}

juce::AudioBuffer<float> makeProbe(double noiseDb)
{
    const int samples = static_cast<int>(sampleRate * 8.0);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        const auto room = dbToGain(noiseDb)
            * (0.72 * std::sin(2.0 * pi * 83.0 * t)
               + 0.24 * std::sin(2.0 * pi * 997.0 * t)
               + 0.18 * std::sin(2.0 * pi * 3310.0 * t));

        double env = 0.0;
        if (t >= 0.45 && t < 1.50)
            env = 1.0;
        else if (t >= 1.50 && t < 2.35)
            env = std::exp(-(t - 1.50) / 0.50);
        else if (t >= 3.05 && t < 4.30)
            env = 1.0;

        const auto voice = env * dbToGain(-18.0)
            * (std::sin(2.0 * pi * 170.0 * t)
               + 0.35 * std::sin(2.0 * pi * 340.0 * t)
               + 0.10 * std::sin(2.0 * pi * 2600.0 * t));

        const auto breath = (t >= 2.55 && t < 2.85)
            ? dbToGain(-46.0) * std::sin(2.0 * pi * 1600.0 * t) * (1.0 - (t - 2.55) / 0.30)
            : 0.0;

        const auto value = static_cast<float>(room + voice + breath);
        buffer.setSample(0, i, value);
        buffer.setSample(1, i, value);
    }

    return buffer;
}

juce::AudioBuffer<float> makeThresholdProbe()
{
    const int samples = static_cast<int>(sampleRate * 3.2);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();
    constexpr auto transitionSeconds = 0.004;
    const auto harmonicRms = std::sqrt((1.0 + 0.35 * 0.35 + 0.10 * 0.10) * 0.5);

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        auto highAmount = 0.0;
        if (t >= 1.0 && t < 2.1)
        {
            highAmount = std::min(1.0, (t - 1.0) / transitionSeconds);
            highAmount = std::min(highAmount, (2.1 - t) / transitionSeconds);
        }

        const auto lowGain = dbToGain(-35.0);
        const auto highGain = dbToGain(-18.0);
        const auto targetRms = lowGain + (highGain - lowGain) * highAmount;
        const auto voiceShape = std::sin(2.0 * pi * 180.0 * t)
            + 0.35 * std::sin(2.0 * pi * 360.0 * t)
            + 0.10 * std::sin(2.0 * pi * 2500.0 * t);
        const auto value = static_cast<float>(voiceShape * targetRms / harmonicRms);
        buffer.setSample(0, i, value);
        buffer.setSample(1, i, value);
    }

    return buffer;
}

juce::AudioBuffer<float> render(const juce::AudioBuffer<float>& input,
                                supervox::ai::CleanupProfile profile,
                                RenderDebug* debug = nullptr,
                                int renderBlockSize = blockSize)
{
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, renderBlockSize, channels);
    ai.reset();

    juce::AudioBuffer<float> output(channels, input.getNumSamples());
    output.clear();
    juce::AudioBuffer<float> block(channels, renderBlockSize);

    for (int pos = 0; pos < input.getNumSamples(); pos += renderBlockSize)
    {
        const auto n = std::min(renderBlockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);
        ai.process(block, false, profile);
        if (debug != nullptr)
        {
            const auto blockTime = static_cast<double>(pos) / sampleRate;
            if (blockTime >= 0.98 && blockTime < 1.05)
            {
                debug->onsetMaximumSpeechProtection = std::max(
                    debug->onsetMaximumSpeechProtection,
                    ai.getCleanupSpeechProtectionDebugAmount());
                debug->onsetMinimumCleanupGain = std::min(
                    debug->onsetMinimumCleanupGain,
                    ai.getCleanupGainDebug());
            }
        }
        if (debug != nullptr && profile == supervox::ai::CleanupProfile::streamer)
        {
            const auto blockTime = static_cast<double>(pos) / sampleRate;
            if (blockTime >= 4.30)
            {
                if (debug->stationaryDetectedSeconds < 0.0
                    && ai.getMusicStationaryNoiseDebug())
                    debug->stationaryDetectedSeconds = blockTime;
                if (debug->cleanupBelowHalfSeconds < 0.0
                    && ai.getCleanupGainDebug() < 0.50f)
                    debug->cleanupBelowHalfSeconds = blockTime;
                if (debug->cleanupBelowTenthSeconds < 0.0
                    && ai.getCleanupGainDebug() < 0.10f)
                    debug->cleanupBelowTenthSeconds = blockTime;
            }
        }
        for (int channel = 0; channel < channels; ++channel)
            output.copyFrom(channel, pos, block, channel, 0, n);
    }

    if (debug != nullptr)
    {
        debug->autoDenoise = ai.getAutoDenoiseDebugAmount();
        debug->dryVoiceConfidence = ai.getDryVoiceConfidenceDebugAmount();
        debug->backgroundNoiseConfidence = ai.getBackgroundNoiseConfidenceDebugAmount();
        debug->cleanupGain = ai.getCleanupGainDebug();
        debug->cleanupMaximumRiseStep = ai.getCleanupMaximumRiseStepDebug();
        debug->cleanupMaximumFallStep = ai.getCleanupMaximumFallStepDebug();
        debug->tailSamples = ai.getTailPreserveDebugSamples();
        debug->speechGateOpen = ai.getSpeechGateDebugOpen();
        debug->voiceCandidate = ai.getStreamerVoiceCandidateDebugAmount();
        debug->voiceConfirmed = ai.getStreamerVoiceConfirmedDebugAmount();
        debug->noiseConfidence = ai.getStreamerNoiseConfidenceDebugAmount();
        debug->blockPresence = ai.getMusicBlockPresenceRatioDebug();
        debug->blockEss = ai.getMusicBlockEssRatioDebug();
        debug->stationaryPresence = ai.getMusicStationaryPresenceReferenceDebug();
        debug->stationaryEss = ai.getMusicStationaryEssReferenceDebug();
        debug->periodicity = ai.getMusicPitchPeriodicityDebug();
        debug->cleanupProtection = ai.getCleanupSpeechProtectionDebugAmount();
    }

    return output;
}

double rmsDb(const juce::AudioBuffer<float>& buffer, double startSeconds, double endSeconds)
{
    const int start = std::max(0, static_cast<int>(startSeconds * sampleRate));
    const int end = std::min(buffer.getNumSamples(), static_cast<int>(endSeconds * sampleRate));
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        for (int sample = start; sample < end; ++sample)
        {
            const auto x = static_cast<double>(buffer.getSample(channel, sample));
            sum += x * x;
            ++count;
        }
    }

    return gainToDb(std::sqrt(sum / static_cast<double>(std::max(1, count))));
}

struct FineNoiseFlutterResult
{
    double pulseDeltaDb = 0.0;
    double first20msVoiceDeltaDb = 0.0;
    double activeVoiceDeltaDb = 0.0;
    float maximumNoiseProtection = 0.0f;
    float maximumNoiseCandidate = 0.0f;
    float onsetCandidate = 0.0f;
    float onsetNoiseConfidence = 0.0f;
    float noisePresence = 0.0f;
    float noiseEss = 0.0f;
    float onsetPresence = 0.0f;
    float onsetEss = 0.0f;
    float onsetNovelty = 0.0f;
    float onsetPeriodicity = 0.0f;
    float noisePresenceDeparture = 0.0f;
    float noiseEssDeparture = 0.0f;
    float onsetPresenceDeparture = 0.0f;
    float onsetEssDeparture = 0.0f;
    float minimumCandidateNoisePresence = 1000.0f;
    float minimumCandidateNoiseEss = 1000.0f;
    bool noiseOpenedGate = false;
};

FineNoiseFlutterResult renderFineNoiseFlutter(int renderBlockSize)
{
    constexpr auto durationSeconds = 6.8;
    constexpr auto voiceStartSeconds = 5.20;
    const auto totalSamples = static_cast<int>(sampleRate * durationSeconds);
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, renderBlockSize, channels);
    ai.reset();

    juce::AudioBuffer<float> block(channels, renderBlockSize);
    std::array<double, 512> inputValues {};
    double pulseInputSquares = 0.0;
    double pulseOutputSquares = 0.0;
    double onsetInputSquares = 0.0;
    double onsetOutputSquares = 0.0;
    double voiceInputSquares = 0.0;
    double voiceOutputSquares = 0.0;
    int pulseSamples = 0;
    int onsetSamples = 0;
    int voiceSamples = 0;
    FineNoiseFlutterResult result;

    for (int position = 0; position < totalSamples; position += renderBlockSize)
    {
        const auto count = std::min(renderBlockSize, totalSamples - position);
        block.clear();
        for (int sample = 0; sample < count; ++sample)
        {
            const auto absoluteSample = position + sample;
            const auto time = static_cast<double>(absoluteSample) / sampleRate;
            const auto flutterPhase = std::fmod(juce::jmax(0.0, time - 1.20), 0.42);
            const auto fineNoisePulse = time >= 1.20 && time < 4.80 && flutterPhase < 0.045;
            const auto noiseLevel = dbToGain(fineNoisePulse ? -34.0 : -50.0);
            auto value = noiseLevel
                * (0.70 * std::sin(2.0 * pi * 118.0 * time)
                   + 0.43 * std::sin(2.0 * pi * 236.0 * time + 0.17)
                   + 0.25 * std::sin(2.0 * pi * 354.0 * time + 0.41)
                   + 0.08 * std::sin(2.0 * pi * 944.0 * time + 0.23));

            if (time >= voiceStartSeconds && time < 6.40)
            {
                const auto envelope = std::min(1.0, (time - voiceStartSeconds) / 0.012)
                    * std::min(1.0, (6.40 - time) / 0.12);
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

        ai.process(block, false, supervox::ai::CleanupProfile::streamer);
        const auto blockTime = static_cast<double>(position) / sampleRate;
        if (blockTime >= 2.0 && blockTime < 4.80)
        {
            result.maximumNoiseProtection = std::max(
                result.maximumNoiseProtection,
                ai.getCleanupSpeechProtectionDebugAmount());
            result.maximumNoiseCandidate = std::max(
                result.maximumNoiseCandidate,
                ai.getStreamerVoiceCandidateDebugAmount());
            result.noisePresence = std::max(
                result.noisePresence,
                ai.getMusicBlockPresenceRatioDebug());
            result.noiseEss = std::max(
                result.noiseEss,
                ai.getMusicBlockEssRatioDebug());
            result.noisePresenceDeparture = std::max(
                result.noisePresenceDeparture,
                ai.getMusicBlockPresenceRatioDebug()
                    - ai.getMusicStationaryPresenceReferenceDebug());
            result.noiseEssDeparture = std::max(
                result.noiseEssDeparture,
                ai.getMusicBlockEssRatioDebug()
                    - ai.getMusicStationaryEssReferenceDebug());
            if (ai.getStreamerVoiceCandidateEvidenceDebug())
            {
                result.minimumCandidateNoisePresence = std::min(
                    result.minimumCandidateNoisePresence,
                    ai.getMusicBlockPresenceRatioDebug());
                result.minimumCandidateNoiseEss = std::min(
                    result.minimumCandidateNoiseEss,
                    ai.getMusicBlockEssRatioDebug());
            }
            result.noiseOpenedGate = result.noiseOpenedGate || ai.getSpeechGateDebugOpen();
        }
        if (blockTime >= voiceStartSeconds && blockTime < voiceStartSeconds + 0.040)
        {
            result.onsetCandidate = std::max(
                result.onsetCandidate,
                ai.getStreamerVoiceCandidateDebugAmount());
            result.onsetNoiseConfidence = std::max(
                result.onsetNoiseConfidence,
                ai.getStreamerNoiseConfidenceDebugAmount());
            result.onsetPresence = std::max(
                result.onsetPresence,
                ai.getMusicBlockPresenceRatioDebug());
            result.onsetEss = std::max(
                result.onsetEss,
                ai.getMusicBlockEssRatioDebug());
            result.onsetNovelty = std::max(
                result.onsetNovelty,
                ai.getMusicSpectralNoveltyDebug());
            result.onsetPeriodicity = std::max(
                result.onsetPeriodicity,
                ai.getMusicPitchPeriodicityDebug());
            result.onsetPresenceDeparture = std::max(
                result.onsetPresenceDeparture,
                ai.getMusicBlockPresenceRatioDebug()
                    - ai.getMusicStationaryPresenceReferenceDebug());
            result.onsetEssDeparture = std::max(
                result.onsetEssDeparture,
                ai.getMusicBlockEssRatioDebug()
                    - ai.getMusicStationaryEssReferenceDebug());
        }

        for (int sample = 0; sample < count; ++sample)
        {
            const auto time = static_cast<double>(position + sample) / sampleRate;
            const auto flutterPhase = std::fmod(juce::jmax(0.0, time - 1.20), 0.42);
            const auto fineNoisePulse = time >= 2.0 && time < 4.80 && flutterPhase < 0.045;
            const auto input = inputValues[static_cast<std::size_t>(sample)];
            const auto output = static_cast<double>(block.getSample(0, sample));
            if (fineNoisePulse)
            {
                pulseInputSquares += input * input;
                pulseOutputSquares += output * output;
                ++pulseSamples;
            }
            if (time >= voiceStartSeconds && time < voiceStartSeconds + 0.020)
            {
                onsetInputSquares += input * input;
                onsetOutputSquares += output * output;
                ++onsetSamples;
            }
            if (time >= voiceStartSeconds + 0.10 && time < 6.20)
            {
                voiceInputSquares += input * input;
                voiceOutputSquares += output * output;
                ++voiceSamples;
            }
        }
    }

    const auto deltaDb = [](double inputSquares, double outputSquares, int count)
    {
        const auto divisor = static_cast<double>(std::max(1, count));
        return gainToDb(std::sqrt(outputSquares / divisor))
            - gainToDb(std::sqrt(inputSquares / divisor));
    };
    result.pulseDeltaDb = deltaDb(pulseInputSquares, pulseOutputSquares, pulseSamples);
    result.first20msVoiceDeltaDb = deltaDb(onsetInputSquares, onsetOutputSquares, onsetSamples);
    result.activeVoiceDeltaDb = deltaDb(voiceInputSquares, voiceOutputSquares, voiceSamples);
    return result;
}

void writeRegion(std::ofstream& os,
                 const char* name,
                 const juce::AudioBuffer<float>& input,
                 const juce::AudioBuffer<float>& output,
                 double start,
                 double end,
                 bool comma)
{
    const auto inDb = rmsDb(input, start, end);
    const auto outDb = rmsDb(output, start, end);
    os << "        " << q(name) << ":{"
       << "\"input_db\":" << inDb
       << ",\"output_db\":" << outDb
       << ",\"delta_db\":" << (outDb - inDb)
       << "}" << (comma ? "," : "") << "\n";
}
} // namespace

int main()
{
    using supervox::ai::CleanupProfile;
    const std::array<std::pair<const char*, CleanupProfile>, 4> profiles {{
        { "music_natural", CleanupProfile::natural },
        { "live_ready_streamer", CleanupProfile::streamer },
        { "noise_safe", CleanupProfile::noiseSafe },
        { "zero_lag_game", CleanupProfile::lowLatency }
    }};

    const std::array<std::pair<const char*, double>, 3> rooms {{
        { "clean_room_-60db", -60.0 },
        { "medium_room_-48db", -48.0 },
        { "noisy_room_-40db", -40.0 }
    }};

    std::filesystem::create_directories("Docs/Phase4");
    std::ofstream os("Docs/Phase4/streamer_ai_noise_profile_probe.json");
    os << std::fixed << std::setprecision(4);
    os << "{\n  \"sample_rate\":" << sampleRate << ",\n  \"rooms\":{\n";

    for (std::size_t roomIndex = 0; roomIndex < rooms.size(); ++roomIndex)
    {
        const auto input = makeProbe(rooms[roomIndex].second);
        os << "    " << q(rooms[roomIndex].first) << ":{\n";
        for (std::size_t profileIndex = 0; profileIndex < profiles.size(); ++profileIndex)
        {
            const auto output = render(input, profiles[profileIndex].second);
            os << "      " << q(profiles[profileIndex].first) << ":{\n";
            writeRegion(os, "normal_speech", input, output, 0.65, 1.35, true);
            writeRegion(os, "phrase_tail", input, output, 1.55, 2.25, true);
            writeRegion(os, "breath", input, output, 2.55, 2.85, true);
            writeRegion(os, "short_pause_noise", input, output, 2.60, 3.00, true);
            writeRegion(os, "long_room_noise", input, output, 4.60, 7.80, false);
            os << "      }" << (profileIndex + 1 < profiles.size() ? "," : "") << "\n";
        }
        os << "    }" << (roomIndex + 1 < rooms.size() ? "," : "") << "\n";
    }

    os << "  }\n}\n";
    const auto mediumInput = makeProbe(-48.0);
    RenderDebug mediumDebug;
    const auto mediumOutput = render(mediumInput, CleanupProfile::streamer, &mediumDebug);
    const auto mediumMusicOutput = render(mediumInput, CleanupProfile::natural);
    const auto noisyInput = makeProbe(-40.0);
    RenderDebug noisyDebug;
    const auto noisyOutput = render(noisyInput, CleanupProfile::streamer, &noisyDebug);
    const auto noisyMusicOutput = render(noisyInput, CleanupProfile::natural);
    const auto mediumSpeechDelta = rmsDb(mediumOutput, 0.65, 1.35) - rmsDb(mediumInput, 0.65, 1.35);
    const auto noisySpeechDelta = rmsDb(noisyOutput, 0.65, 1.35) - rmsDb(noisyInput, 0.65, 1.35);
    const auto mediumTailDelta = rmsDb(mediumOutput, 1.55, 2.25) - rmsDb(mediumInput, 1.55, 2.25);
    const auto noisyTailDelta = rmsDb(noisyOutput, 1.55, 2.25) - rmsDb(noisyInput, 1.55, 2.25);
    const auto mediumAboveThresholdTailDelta = rmsDb(mediumOutput, 1.55, 1.95)
        - rmsDb(mediumInput, 1.55, 1.95);
    const auto noisyAboveThresholdTailDelta = rmsDb(noisyOutput, 1.55, 1.95)
        - rmsDb(noisyInput, 1.55, 1.95);
    const auto mediumBreathDelta = rmsDb(mediumOutput, 2.55, 2.85)
        - rmsDb(mediumInput, 2.55, 2.85);
    const auto noisyBreathDelta = rmsDb(noisyOutput, 2.55, 2.85)
        - rmsDb(noisyInput, 2.55, 2.85);
    const auto mediumSecondPhraseOnsetDelta = rmsDb(mediumOutput, 3.05, 3.10)
        - rmsDb(mediumInput, 3.05, 3.10);
    const auto noisySecondPhraseOnsetDelta = rmsDb(noisyOutput, 3.05, 3.10)
        - rmsDb(noisyInput, 3.05, 3.10);
    const auto mediumMusicBreathDelta = rmsDb(mediumMusicOutput, 2.55, 2.85)
        - rmsDb(mediumInput, 2.55, 2.85);
    const auto noisyMusicBreathDelta = rmsDb(noisyMusicOutput, 2.55, 2.85)
        - rmsDb(noisyInput, 2.55, 2.85);
    const auto mediumMusicSecondPhraseOnsetDelta = rmsDb(mediumMusicOutput, 3.05, 3.10)
        - rmsDb(mediumInput, 3.05, 3.10);
    const auto noisyMusicSecondPhraseOnsetDelta = rmsDb(noisyMusicOutput, 3.05, 3.10)
        - rmsDb(noisyInput, 3.05, 3.10);
    const auto mediumLongNoiseDelta = rmsDb(mediumOutput, 4.60, 5.65) - rmsDb(mediumInput, 4.60, 5.65);
    const auto noisyLongNoiseDelta = rmsDb(noisyOutput, 4.60, 5.65) - rmsDb(noisyInput, 4.60, 5.65);
    const auto mediumSettledNoiseDelta = rmsDb(mediumOutput, 7.00, 7.80)
        - rmsDb(mediumInput, 7.00, 7.80);
    const auto noisySettledNoiseDelta = rmsDb(noisyOutput, 7.00, 7.80)
        - rmsDb(noisyInput, 7.00, 7.80);
    const auto mediumMusicSettledNoiseDelta = rmsDb(mediumMusicOutput, 7.00, 7.80)
        - rmsDb(mediumInput, 7.00, 7.80);
    const auto noisyMusicSettledNoiseDelta = rmsDb(noisyMusicOutput, 7.00, 7.80)
        - rmsDb(noisyInput, 7.00, 7.80);
    const auto speechPass = mediumSpeechDelta > -0.50 && noisySpeechDelta > -0.50;
    const auto tailPass = mediumAboveThresholdTailDelta > -0.75
        && noisyAboveThresholdTailDelta > -0.75;
    const auto stationaryTonalNoisePass = mediumSettledNoiseDelta < -40.0
        && noisySettledNoiseDelta < -40.0
        && mediumSettledNoiseDelta < mediumMusicSettledNoiseDelta - 12.0
        && noisySettledNoiseDelta < noisyMusicSettledNoiseDelta - 12.0;
    const auto naturalHoldContinuityPass = mediumBreathDelta > -2.0
        && noisyBreathDelta > -2.0
        && mediumSecondPhraseOnsetDelta > -2.0
        && noisySecondPhraseOnsetDelta > -2.0
        && mediumMusicBreathDelta > -4.5
        && noisyMusicBreathDelta > -4.5
        && mediumMusicSecondPhraseOnsetDelta > -2.5
        && noisyMusicSecondPhraseOnsetDelta > -2.5;
    const auto cleanupStepSmoothPass = mediumDebug.cleanupMaximumRiseStep < 0.010f
        && noisyDebug.cleanupMaximumRiseStep < 0.010f
        && mediumDebug.cleanupMaximumFallStep < 0.001f
        && noisyDebug.cleanupMaximumFallStep < 0.001f;
    const auto thresholdInput = makeThresholdProbe();
    const std::array<int, 4> thresholdBlockSizes {{ 32, 64, 128, 512 }};
    auto thresholdPass = true;
    auto worstAboveThresholdDelta = 0.0;
    auto worstFirst20msDelta = 0.0;
    auto lowestReleaseHoldOutputDb = 0.0;
    auto lowestLowLevelOutputDb = 0.0;
    auto maximumAboveCurveMismatchDb = 0.0;
    auto maximumOnsetCurveMismatchDb = 0.0;
    auto fineNoiseFlutterPass = true;
    for (const auto currentBlockSize : thresholdBlockSizes)
    {
        RenderDebug thresholdDebug;
        const auto thresholdOutput = render(
            thresholdInput,
            CleanupProfile::streamer,
            &thresholdDebug,
            currentBlockSize);
        const auto musicThresholdOutput = render(
            thresholdInput,
            CleanupProfile::natural,
            nullptr,
            currentBlockSize);
        const auto belowBeforeDb = rmsDb(thresholdOutput, 0.40, 0.80);
        const auto aboveDelta = rmsDb(thresholdOutput, 1.20, 1.90)
            - rmsDb(thresholdInput, 1.20, 1.90);
        const auto first20msDelta = rmsDb(thresholdOutput, 1.00, 1.02)
            - rmsDb(thresholdInput, 1.00, 1.02);
        const auto musicAboveDelta = rmsDb(musicThresholdOutput, 1.20, 1.90)
            - rmsDb(thresholdInput, 1.20, 1.90);
        const auto musicFirst20msDelta = rmsDb(musicThresholdOutput, 1.00, 1.02)
            - rmsDb(thresholdInput, 1.00, 1.02);
        const auto releaseHoldOutputDb = rmsDb(thresholdOutput, 2.12, 2.20);
        const auto belowAfterDb = rmsDb(thresholdOutput, 2.85, 3.10);
        const auto aboveCurveMismatchDb = std::abs(aboveDelta - musicAboveDelta);
        const auto onsetCurveMismatchDb = std::abs(first20msDelta - musicFirst20msDelta);
        lowestLowLevelOutputDb = std::min(lowestLowLevelOutputDb, belowBeforeDb);
        worstAboveThresholdDelta = std::min(worstAboveThresholdDelta, aboveDelta);
        worstFirst20msDelta = std::min(worstFirst20msDelta, first20msDelta);
        lowestReleaseHoldOutputDb = std::min(lowestReleaseHoldOutputDb, releaseHoldOutputDb);
        maximumAboveCurveMismatchDb = std::max(maximumAboveCurveMismatchDb,
                                               aboveCurveMismatchDb);
        maximumOnsetCurveMismatchDb = std::max(maximumOnsetCurveMismatchDb,
                                               onsetCurveMismatchDb);
        const auto currentPass = belowBeforeDb > -90.0
            && aboveDelta > -0.75
            && first20msDelta > -4.0
            && releaseHoldOutputDb > -42.0
            && aboveDelta >= musicAboveDelta - 0.25
            && first20msDelta >= musicFirst20msDelta - 0.25;
        thresholdPass = thresholdPass && currentPass;
        std::cout << "streamer_music_gate_curve_block=" << currentBlockSize
                  << " low_level_output_db=" << belowBeforeDb
                  << " above_delta_db=" << aboveDelta
                  << " music_above_delta_db=" << musicAboveDelta
                  << " first20ms_delta_db=" << first20msDelta
                  << " music_first20ms_delta_db=" << musicFirst20msDelta
                  << " above_curve_mismatch_db=" << aboveCurveMismatchDb
                  << " onset_curve_mismatch_db=" << onsetCurveMismatchDb
                  << " onset_protection=" << thresholdDebug.onsetMaximumSpeechProtection
                  << " onset_cleanup_min=" << thresholdDebug.onsetMinimumCleanupGain
                  << " release_hold_output_db=" << releaseHoldOutputDb
                  << " settled_low_level_output_db=" << belowAfterDb
                  << " pass=" << (currentPass ? 1 : 0) << "\n";

        const auto fineNoise = renderFineNoiseFlutter(currentBlockSize);
        const auto fineNoisePass = fineNoise.pulseDeltaDb < -12.0
            && fineNoise.first20msVoiceDeltaDb > -4.0
            && fineNoise.activeVoiceDeltaDb > -0.75
            && fineNoise.maximumNoiseProtection < 0.50f
            && ! fineNoise.noiseOpenedGate;
        fineNoiseFlutterPass = fineNoiseFlutterPass && fineNoisePass;
        std::cout << "streamer_fine_noise_flutter_block=" << currentBlockSize
                  << " pulse_delta_db=" << fineNoise.pulseDeltaDb
                  << " first20ms_voice_delta_db=" << fineNoise.first20msVoiceDeltaDb
                  << " active_voice_delta_db=" << fineNoise.activeVoiceDeltaDb
                  << " maximum_noise_protection=" << fineNoise.maximumNoiseProtection
                  << " maximum_noise_candidate=" << fineNoise.maximumNoiseCandidate
                  << " onset_candidate=" << fineNoise.onsetCandidate
                  << " onset_noise_confidence=" << fineNoise.onsetNoiseConfidence
                  << " noise_presence=" << fineNoise.noisePresence
                  << " noise_ess=" << fineNoise.noiseEss
                  << " onset_presence=" << fineNoise.onsetPresence
                  << " onset_ess=" << fineNoise.onsetEss
                  << " onset_novelty=" << fineNoise.onsetNovelty
                  << " onset_periodicity=" << fineNoise.onsetPeriodicity
                  << " noise_presence_departure=" << fineNoise.noisePresenceDeparture
                  << " noise_ess_departure=" << fineNoise.noiseEssDeparture
                  << " onset_presence_departure=" << fineNoise.onsetPresenceDeparture
                  << " onset_ess_departure=" << fineNoise.onsetEssDeparture
                  << " candidate_noise_presence_min=" << fineNoise.minimumCandidateNoisePresence
                  << " candidate_noise_ess_min=" << fineNoise.minimumCandidateNoiseEss
                  << " noise_opened_gate=" << (fineNoise.noiseOpenedGate ? 1 : 0)
                  << " pass=" << (fineNoisePass ? 1 : 0) << "\n";
    }

    auto streamerFamilyGatePass = true;
    for (const auto profile : { CleanupProfile::streamer,
                                CleanupProfile::noiseSafe,
                                CleanupProfile::lowLatency })
    {
        const auto output = render(thresholdInput, profile);
        streamerFamilyGatePass = streamerFamilyGatePass
            && rmsDb(output, 0.40, 0.80) > -90.0
            && rmsDb(output, 1.20, 1.90) - rmsDb(thresholdInput, 1.20, 1.90) > -0.75;
    }
    const auto musicThresholdUnaffectedOutput = render(thresholdInput, CleanupProfile::natural);
    const auto musicThresholdUnaffectedPass = rmsDb(musicThresholdUnaffectedOutput, 0.40, 0.80) > -60.0;
    const auto pass = speechPass
        && tailPass
        && stationaryTonalNoisePass
        && naturalHoldContinuityPass
        && cleanupStepSmoothPass
        && thresholdPass
        && fineNoiseFlutterPass
        && streamerFamilyGatePass
        && musicThresholdUnaffectedPass;

    std::cout << "streamer_medium_speech_delta_db=" << mediumSpeechDelta << "\n"
              << "streamer_noisy_speech_delta_db=" << noisySpeechDelta << "\n"
              << "streamer_medium_tail_delta_db=" << mediumTailDelta << "\n"
              << "streamer_noisy_tail_delta_db=" << noisyTailDelta << "\n"
              << "streamer_medium_above_threshold_tail_delta_db="
              << mediumAboveThresholdTailDelta << "\n"
              << "streamer_noisy_above_threshold_tail_delta_db="
              << noisyAboveThresholdTailDelta << "\n"
              << "streamer_medium_breath_delta_db=" << mediumBreathDelta << "\n"
              << "streamer_noisy_breath_delta_db=" << noisyBreathDelta << "\n"
              << "streamer_medium_second_phrase_onset_delta_db="
              << mediumSecondPhraseOnsetDelta << "\n"
              << "streamer_noisy_second_phrase_onset_delta_db="
              << noisySecondPhraseOnsetDelta << "\n"
              << "music_medium_breath_delta_db=" << mediumMusicBreathDelta << "\n"
              << "music_noisy_breath_delta_db=" << noisyMusicBreathDelta << "\n"
              << "music_medium_second_phrase_onset_delta_db="
              << mediumMusicSecondPhraseOnsetDelta << "\n"
              << "music_noisy_second_phrase_onset_delta_db="
              << noisyMusicSecondPhraseOnsetDelta << "\n"
              << "streamer_medium_stationary_tonal_noise_delta_db=" << mediumLongNoiseDelta << "\n"
              << "streamer_noisy_stationary_tonal_noise_delta_db=" << noisyLongNoiseDelta << "\n"
              << "streamer_medium_settled_tonal_noise_delta_db="
              << mediumSettledNoiseDelta << "\n"
              << "streamer_noisy_settled_tonal_noise_delta_db="
              << noisySettledNoiseDelta << "\n"
              << "music_medium_settled_tonal_noise_delta_db="
              << mediumMusicSettledNoiseDelta << "\n"
              << "music_noisy_settled_tonal_noise_delta_db="
              << noisyMusicSettledNoiseDelta << "\n"
              << "streamer_medium_final_auto_denoise=" << mediumDebug.autoDenoise << "\n"
              << "streamer_medium_final_cleanup_gain=" << mediumDebug.cleanupGain << "\n"
              << "streamer_medium_final_voice_candidate=" << mediumDebug.voiceCandidate << "\n"
              << "streamer_medium_final_voice_confirmed=" << mediumDebug.voiceConfirmed << "\n"
              << "streamer_medium_final_noise_confidence=" << mediumDebug.noiseConfidence << "\n"
              << "streamer_medium_final_cleanup_protection=" << mediumDebug.cleanupProtection << "\n"
              << "streamer_medium_final_stationary_presence=" << mediumDebug.stationaryPresence << "\n"
              << "streamer_medium_final_stationary_ess=" << mediumDebug.stationaryEss << "\n"
              << "streamer_medium_stationary_detected_seconds="
              << mediumDebug.stationaryDetectedSeconds << "\n"
              << "streamer_noisy_final_auto_denoise=" << noisyDebug.autoDenoise << "\n"
              << "streamer_noisy_final_voice_confidence=" << noisyDebug.dryVoiceConfidence << "\n"
              << "streamer_noisy_final_noise_confidence=" << noisyDebug.backgroundNoiseConfidence << "\n"
              << "streamer_noisy_final_cleanup_gain=" << noisyDebug.cleanupGain << "\n"
              << "streamer_medium_maximum_cleanup_rise_step="
              << mediumDebug.cleanupMaximumRiseStep << "\n"
              << "streamer_medium_maximum_cleanup_fall_step="
              << mediumDebug.cleanupMaximumFallStep << "\n"
              << "streamer_noisy_maximum_cleanup_rise_step="
              << noisyDebug.cleanupMaximumRiseStep << "\n"
              << "streamer_noisy_maximum_cleanup_fall_step="
              << noisyDebug.cleanupMaximumFallStep << "\n"
              << "streamer_noisy_final_tail_samples=" << noisyDebug.tailSamples << "\n"
              << "streamer_noisy_final_speech_gate=" << (noisyDebug.speechGateOpen ? 1 : 0) << "\n"
              << "streamer_noisy_final_voice_candidate=" << noisyDebug.voiceCandidate << "\n"
              << "streamer_noisy_final_voice_confirmed=" << noisyDebug.voiceConfirmed << "\n"
              << "streamer_noisy_final_streamer_noise_confidence=" << noisyDebug.noiseConfidence << "\n"
              << "streamer_noisy_final_block_presence=" << noisyDebug.blockPresence << "\n"
              << "streamer_noisy_final_block_ess=" << noisyDebug.blockEss << "\n"
              << "streamer_noisy_final_stationary_presence=" << noisyDebug.stationaryPresence << "\n"
              << "streamer_noisy_final_stationary_ess=" << noisyDebug.stationaryEss << "\n"
              << "streamer_noisy_final_periodicity=" << noisyDebug.periodicity << "\n"
              << "streamer_noisy_final_cleanup_protection=" << noisyDebug.cleanupProtection << "\n"
              << "streamer_noisy_stationary_detected_seconds="
              << noisyDebug.stationaryDetectedSeconds << "\n"
              << "streamer_noisy_cleanup_below_half_seconds="
              << noisyDebug.cleanupBelowHalfSeconds << "\n"
              << "streamer_noisy_cleanup_below_tenth_seconds="
              << noisyDebug.cleanupBelowTenthSeconds << "\n"
              << "streamer_natural_hold_continuity_pass="
              << (naturalHoldContinuityPass ? 1 : 0) << "\n"
              << "cleanup_step_smooth_pass="
              << (cleanupStepSmoothPass ? 1 : 0) << "\n"
              << "streamer_stationary_tonal_noise_pass=" << (stationaryTonalNoisePass ? 1 : 0) << "\n"
              << "streamer_gate_curve=music_adaptive\n"
              << "streamer_gate_lowest_low_level_output_db="
              << lowestLowLevelOutputDb << "\n"
              << "streamer_gate_worst_speech_delta_db="
              << worstAboveThresholdDelta << "\n"
              << "streamer_gate_worst_first20ms_delta_db="
              << worstFirst20msDelta << "\n"
              << "streamer_gate_lowest_release_hold_output_db="
              << lowestReleaseHoldOutputDb << "\n"
              << "streamer_gate_maximum_speech_profile_delta_db="
              << maximumAboveCurveMismatchDb << "\n"
              << "streamer_gate_maximum_onset_profile_delta_db="
              << maximumOnsetCurveMismatchDb << "\n"
              << "streamer_music_gate_curve_pass=" << (thresholdPass ? 1 : 0) << "\n"
              << "streamer_fine_noise_flutter_pass=" << (fineNoiseFlutterPass ? 1 : 0) << "\n"
              << "streamer_family_gate_pass=" << (streamerFamilyGatePass ? 1 : 0) << "\n"
              << "music_threshold_unaffected_pass=" << (musicThresholdUnaffectedPass ? 1 : 0) << "\n"
              << "streamer_ai_noise_profile_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
