#include "AI/AiFrontend.h"
#include "Core/SuperVoxPreset.h"
#include "DSP/RealtimeState.h"
#include "DSP/SmartMicLevel.h"
#include "DSP/SuperVoxAudioEngine.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace
{
constexpr double sampleRate = 48000.0;
constexpr int channels = 2;
constexpr int blockSize = 128;
constexpr double pi = 3.1415926535897932384626433832795;

double dbToGain(double db)
{
    return std::pow(10.0, db / 20.0);
}

double gainToDb(double gain)
{
    return gain > 1.0e-12 ? 20.0 * std::log10(gain) : -240.0;
}

double deterministicNoise(int sample)
{
    auto x = static_cast<unsigned int>(sample) * 1664525u + 1013904223u;
    x ^= x >> 13;
    x *= 2246822519u;
    x ^= x >> 16;
    return (static_cast<double>(x & 0xffffu) / 32768.0) - 1.0;
}

double realisticNoise(double t, int sample, double noiseDb)
{
    const auto broadband = deterministicNoise(sample);
    const auto electrical = deterministicNoise(sample * 7 + 19);
    const auto fan = std::sin(2.0 * pi * 92.0 * t)
        + 0.42 * std::sin(2.0 * pi * 184.0 * t)
        + 0.22 * std::sin(2.0 * pi * 276.0 * t);
    const auto room = 0.32 * std::sin(2.0 * pi * 640.0 * t)
        + 0.24 * std::sin(2.0 * pi * 1370.0 * t);
    const auto hf = 0.19 * std::sin(2.0 * pi * 4200.0 * t)
        + 0.16 * std::sin(2.0 * pi * 7300.0 * t)
        + 0.12 * std::sin(2.0 * pi * 11800.0 * t);

    return dbToGain(noiseDb) * (0.34 * fan + 0.30 * room + 0.26 * hf + 0.22 * broadband + 0.08 * electrical);
}

double phraseEnvelope(double t)
{
    if (t >= 2.20 && t < 2.34)
        return (t - 2.20) / 0.14;
    if (t >= 2.34 && t < 3.80)
        return 1.0;
    if (t >= 3.80 && t < 4.72)
        return std::exp(-(t - 3.80) / 0.58);
    if (t >= 6.85 && t < 7.02)
        return 0.38 * (t - 6.85) / 0.17;
    if (t >= 7.02 && t < 8.05)
        return 0.38;
    if (t >= 8.05 && t < 8.90)
        return 0.38 * std::exp(-(t - 8.05) / 0.70);
    return 0.0;
}

juce::AudioBuffer<float> makeInput(double noiseDb, bool includeVoice, bool includeWetTail)
{
    const int totalSamples = static_cast<int>(sampleRate * 12.0);
    juce::AudioBuffer<float> buffer(channels, totalSamples);
    buffer.clear();

    for (int i = 0; i < totalSamples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        auto value = realisticNoise(t, i, noiseDb);

        if (includeVoice)
        {
            const auto breath = (t >= 1.74 && t < 2.14)
                ? dbToGain(-46.0) * (0.65 * deterministicNoise(i + 1000) + 0.35 * std::sin(2.0 * pi * 2300.0 * t))
                    * (1.0 - (t - 1.74) / 0.40)
                : 0.0;
            const auto env = phraseEnvelope(t);
            const auto vibrato = 1.0 + 0.012 * std::sin(2.0 * pi * 5.4 * t);
            const auto f0 = 196.0 * vibrato;
            const auto vocal = env * dbToGain(-24.5)
                * (std::sin(2.0 * pi * f0 * t)
                   + 0.42 * std::sin(2.0 * pi * f0 * 2.0 * t)
                   + 0.20 * std::sin(2.0 * pi * f0 * 3.0 * t)
                   + 0.08 * std::sin(2.0 * pi * 2600.0 * t)
                   + 0.030 * std::sin(2.0 * pi * 9200.0 * t));
            const auto onset = (t >= 2.20 && t < 2.34)
                ? dbToGain(-31.0) * std::sin(2.0 * pi * 3300.0 * t) * (1.0 - (t - 2.20) / 0.14)
                : 0.0;
            const auto wetTail = includeWetTail && t >= 8.92
                ? dbToGain(-37.0) * std::exp(-(t - 8.92) / 1.25)
                    * (std::sin(2.0 * pi * 510.0 * t) + 0.32 * std::sin(2.0 * pi * 1120.0 * t))
                : 0.0;
            value += breath + vocal + onset + wetTail;
        }

        const auto sampleValue = static_cast<float>(value);
        buffer.setSample(0, i, sampleValue);
        buffer.setSample(1, i, sampleValue);
    }

    return buffer;
}

struct BreathDecisionDebug
{
    float maximumEssRatio = 0.0f;
    float maximumPresenceRatio = 0.0f;
    float maximumNovelty = 0.0f;
    float maximumProtection = 0.0f;
    bool stationaryNoiseDetected = false;
    bool speechGateOpened = false;
};

juce::AudioBuffer<float> renderAi(const juce::AudioBuffer<float>& input,
                                  supervox::ai::CleanupProfile profile,
                                  BreathDecisionDebug* breathDebug = nullptr)
{
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();

    juce::AudioBuffer<float> output(channels, input.getNumSamples());
    juce::AudioBuffer<float> block(channels, blockSize);
    output.clear();

    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);
        ai.process(block, false, profile);
        const auto blockTime = static_cast<double>(pos) / sampleRate;
        if (breathDebug != nullptr && blockTime >= 1.70 && blockTime < 2.16)
        {
            breathDebug->maximumEssRatio = std::max(
                breathDebug->maximumEssRatio,
                ai.getMusicBlockEssRatioDebug());
            breathDebug->maximumPresenceRatio = std::max(
                breathDebug->maximumPresenceRatio,
                ai.getMusicBlockPresenceRatioDebug());
            breathDebug->maximumNovelty = std::max(
                breathDebug->maximumNovelty,
                ai.getMusicSpectralNoveltyDebug());
            breathDebug->maximumProtection = std::max(
                breathDebug->maximumProtection,
                ai.getCleanupSpeechProtectionDebugAmount());
            breathDebug->stationaryNoiseDetected = breathDebug->stationaryNoiseDetected
                || ai.getMusicStationaryNoiseDebug();
            breathDebug->speechGateOpened = breathDebug->speechGateOpened
                || ai.getSpeechGateDebugOpen();
        }
        for (int channel = 0; channel < channels; ++channel)
            output.copyFrom(channel, pos, block, channel, 0, n);
    }

    return output;
}

supervox::dsp::RealtimeState toRealtimeState(const supervox::core::AdvancedParameterSnapshot& snapshot, int presetIndex)
{
    supervox::dsp::RealtimeState state;
    state.goAmount = snapshot.goAmount;
    state.beastMode = snapshot.beastMode;
    state.inputGainDb = snapshot.inputGainDb;
    state.outputGainDb = snapshot.outputGainDb;
    state.smartMicLevelProfile = static_cast<supervox::dsp::SmartMicLevel::Profile>(juce::jlimit(0, 4, snapshot.smartMicLevelProfile));
    state.mode = supervox::params::ModeSelect::vocalist;
    state.presetIndex = presetIndex;
    state.aiCleanupProfile = supervox::ai::CleanupProfile::natural;
    state.routingOrder = snapshot.routingOrder == 1
        ? supervox::params::RoutingOrder::compEqColor
        : supervox::params::RoutingOrder::eqCompColor;
    state.routeOrder = snapshot.routeOrder;
    state.eqEnable = snapshot.eqEnable;
    state.compEnable = snapshot.compEnable;
    state.compSmart = snapshot.compSmart;
    state.compThresholdDb = snapshot.compThresholdDb;
    state.compRatio = snapshot.compRatio;
    state.compAttackMs = snapshot.compAttackMs;
    state.compReleaseMs = snapshot.compReleaseMs;
    state.compGainDb = snapshot.compGainDb;
    state.eqSmart = snapshot.eqSmart;
    state.eqFrequencyHz = snapshot.eqFocusFrequencyHz;
    state.eqGainDb = snapshot.eqFocusGainDb;
    state.eqFreqHz = snapshot.eqFrequencyHz;
    state.eqGainDbBands = snapshot.eqGainDb;
    state.airExciterEnable = snapshot.airEnable;
    state.airFreqHz = snapshot.airFrequencyHz;
    state.airMix = snapshot.airMix;
    state.smartEqMix = snapshot.smartEqMix;
    state.crushAmount = snapshot.tubeAmount;
    state.colorDrive = snapshot.tapeAmount;
    state.parallelCompAmount = snapshot.parallelCompAmount;
    state.parallelCompAttackMs = snapshot.parallelCompAttackMs;
    state.parallelCompReleaseMs = snapshot.parallelCompReleaseMs;
    state.widenerAmount = snapshot.wideAmount;
    state.wideRate = snapshot.wideRateHz;
    state.spaceAmount = snapshot.spaceAmount;
    state.spaceRouting = snapshot.spaceRouting == 1
        ? supervox::params::SpaceRouting::reverbIntoDelay
        : supervox::params::SpaceRouting::delayIntoReverb;
    state.reverbMix = snapshot.reverbMix;
    state.reverbSmart = snapshot.reverbSmart;
    state.reverbLengthSec = snapshot.reverbLengthSec;
    state.reverbPredelayMs = snapshot.reverbPredelayMs;
    state.reverbHighCutHz = snapshot.reverbHighCutHz;
    state.reverbLowCutHz = snapshot.reverbLowCutHz;
    state.reverbDampHighHz = snapshot.reverbDampHighHz;
    state.reverbDampLowHz = snapshot.reverbDampLowHz;
    state.delayAmount = snapshot.delayMix;
    state.delaySmart = snapshot.delaySmart;
    state.delayBpmSync = snapshot.delayBpmSync;
    state.delayMode = static_cast<supervox::params::DelayMode>(juce::jlimit(0, 2, snapshot.delayMode));
    state.delayLeftMs = snapshot.delayLeftMs;
    state.delayRightMs = snapshot.delayRightMs;
    state.delayLeftDivision = static_cast<supervox::params::DelayDivision>(juce::jlimit(0, 6, snapshot.delayLeftDivision));
    state.delayRightDivision = static_cast<supervox::params::DelayDivision>(juce::jlimit(0, 6, snapshot.delayRightDivision));
    state.delayFeedback = snapshot.delayFeedback;
    state.tubeMod1 = ! snapshot.tubeCrushMode;
    state.tubeMod2 = snapshot.tubeCrushMode;
    return state;
}

juce::AudioBuffer<float> renderEngine(const juce::AudioBuffer<float>& input, supervox::dsp::RealtimeState state)
{
    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(512), 2 };
    supervox::dsp::SmartMicLevel smartMicLevel;
    supervox::dsp::SuperVoxAudioEngine engine;
    smartMicLevel.prepare(sampleRate, 512, 2);
    engine.prepare(spec);
    smartMicLevel.reset();
    engine.reset();

    juce::AudioBuffer<float> output(2, input.getNumSamples());
    juce::AudioBuffer<float> block(2, 512);
    output.clear();

    for (int pos = 0; pos < input.getNumSamples(); pos += 512)
    {
        const auto n = std::min(512, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < 2; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);
        smartMicLevel.process(block, 2, state.smartMicLevelProfile);
        engine.process(block, state);
        for (int channel = 0; channel < 2; ++channel)
            output.copyFrom(channel, pos, block, channel, 0, n);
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

double deltaDb(const juce::AudioBuffer<float>& input, const juce::AudioBuffer<float>& output, double start, double end)
{
    return rmsDb(output, start, end) - rmsDb(input, start, end);
}

double bandEnergyDb(const juce::AudioBuffer<float>& buffer, double startSeconds, double endSeconds)
{
    const int start = std::max(1, static_cast<int>(startSeconds * sampleRate));
    const int end = std::min(buffer.getNumSamples(), static_cast<int>(endSeconds * sampleRate));
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        for (int sample = start; sample < end; ++sample)
        {
            const auto x = static_cast<double>(buffer.getSample(channel, sample));
            const auto previous = static_cast<double>(buffer.getSample(channel, sample - 1));
            const auto hp = x - previous;
            sum += hp * hp;
            ++count;
        }
    }
    return gainToDb(std::sqrt(sum / static_cast<double>(std::max(1, count))));
}

double highBandDeltaDb(const juce::AudioBuffer<float>& input, const juce::AudioBuffer<float>& output, double start, double end)
{
    return bandEnergyDb(output, start, end) - bandEnergyDb(input, start, end);
}

bool writeWav(const std::filesystem::path& path, const juce::AudioBuffer<float>& audio, juce::AudioFormatManager& formatManager)
{
    juce::File file(path.string());
    file.deleteFile();
    std::unique_ptr<juce::FileOutputStream> stream(file.createOutputStream());
    if (stream == nullptr)
        return false;

    auto* wav = formatManager.findFormatForFileExtension("wav");
    if (wav == nullptr)
        return false;

    std::unique_ptr<juce::AudioFormatWriter> writer(wav->createWriterFor(stream.get(), sampleRate, 2, 24, {}, 0));
    if (writer == nullptr)
        return false;

    stream.release();
    return writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
}
} // namespace

int main()
{
    using supervox::ai::CleanupProfile;

    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();
    const auto renderDir = std::filesystem::path("Docs/Phase4/MusicDenoiseFix/Renders");
    std::filesystem::create_directories(renderDir);

    const auto clean = makeInput(-66.0, true, true);
    const auto noisy = makeInput(-36.0, true, true);
    const auto extreme = makeInput(-28.5, true, true);
    const auto noisyRoom = makeInput(-36.0, false, false);
    const auto extremeRoom = makeInput(-28.5, false, false);

    const auto cleanAfter = renderAi(clean, CleanupProfile::natural);
    const auto noisyAfter = renderAi(noisy, CleanupProfile::natural);
    const auto extremeAfter = renderAi(extreme, CleanupProfile::natural);
    const auto noisyRoomAfter = renderAi(noisyRoom, CleanupProfile::natural);
    const auto extremeRoomAfter = renderAi(extremeRoom, CleanupProfile::natural);
    const auto noisyStreamer = renderAi(noisyRoom, CleanupProfile::streamer);
    const auto cleanStreamer = renderAi(clean, CleanupProfile::streamer);
    BreathDecisionDebug streamerBreathDebug;
    const auto noisyVoiceStreamer = renderAi(noisy, CleanupProfile::streamer, &streamerBreathDebug);

    writeWav(renderDir / "clean_music_before.wav", clean, formatManager);
    writeWav(renderDir / "clean_music_after.wav", cleanAfter, formatManager);
    writeWav(renderDir / "noisy_music_before.wav", noisy, formatManager);
    writeWav(renderDir / "noisy_music_after.wav", noisyAfter, formatManager);
    writeWav(renderDir / "extreme_noisy_music_before.wav", extreme, formatManager);
    writeWav(renderDir / "extreme_noisy_music_after.wav", extremeAfter, formatManager);

    const auto& musicPresets = supervox::core::kMusicPresets;
    const std::vector<std::pair<int, std::string>> presetRenders {
        { 0, "hit_vocal" },
        { 2, "sweet_air" },
        { 3, "close_emotion" }
    };
    double closeEmotionNoiseGainDb = 0.0;
    double closeEmotionNoiseOutputDb = 0.0;
    double closeEmotionSnrProxyDb = 0.0;
    double bestPresetNoiseGainDb = 240.0;
    for (const auto& item : presetRenders)
    {
        const auto state = toRealtimeState(musicPresets[static_cast<std::size_t>(item.first)].parameters, item.first);
        const auto fullMix = renderEngine(noisy, state);
        const auto noiseOnly = renderEngine(noisyRoom, state);
        const auto noiseGainDb = rmsDb(noiseOnly, 5.05, 6.50) - rmsDb(noisyRoom, 5.05, 6.50);
        const auto snrProxyDb = rmsDb(fullMix, 2.45, 3.60) - rmsDb(noiseOnly, 2.45, 3.60);
        bestPresetNoiseGainDb = std::min(bestPresetNoiseGainDb, noiseGainDb);
        if (item.first == 3)
        {
            closeEmotionNoiseGainDb = noiseGainDb;
            closeEmotionNoiseOutputDb = rmsDb(noiseOnly, 5.05, 6.50);
            closeEmotionSnrProxyDb = snrProxyDb;
        }

        std::cout << item.second << "_full_chain_noise_gain_db=" << noiseGainDb << "\n"
                  << item.second << "_full_chain_snr_proxy_db=" << snrProxyDb << "\n";
        writeWav(renderDir / (item.second + "_full_mix.wav"), fullMix, formatManager);
        writeWav(renderDir / (item.second + "_noise_only.wav"), noiseOnly, formatManager);
    }

    const auto closeState = toRealtimeState(musicPresets[3].parameters, 3);
    const auto measureCloseNoiseGain = [&] (const char* name, supervox::dsp::RealtimeState state)
    {
        const auto noiseOnly = renderEngine(noisyRoom, state);
        const auto noiseGainDb = rmsDb(noiseOnly, 5.05, 6.50) - rmsDb(noisyRoom, 5.05, 6.50);
        std::cout << "close_emotion_ablation_" << name << "_noise_gain_db=" << noiseGainDb << "\n";
        return noiseGainDb;
    };

    auto noCompressor = closeState;
    noCompressor.compEnable = false;
    noCompressor.compGainDb = 0.0f;
    measureCloseNoiseGain("no_compressor", noCompressor);

    auto noMakeup = closeState;
    noMakeup.compGainDb = 0.0f;
    measureCloseNoiseGain("no_makeup", noMakeup);

    auto moderateCompressor = closeState;
    moderateCompressor.compThresholdDb = -20.0f;
    moderateCompressor.compRatio = 4.0f;
    moderateCompressor.compGainDb = 4.0f;
    measureCloseNoiseGain("moderate_compressor", moderateCompressor);

    auto noTube = closeState;
    noTube.crushAmount = 0.0f;
    measureCloseNoiseGain("no_tube", noTube);

    auto tubeMod1 = closeState;
    tubeMod1.tubeMod1 = true;
    tubeMod1.tubeMod2 = false;
    measureCloseNoiseGain("tube_mod1", tubeMod1);

    auto noParallel = closeState;
    noParallel.parallelCompAmount = 0.0f;
    measureCloseNoiseGain("no_parallel", noParallel);

    auto noWide = closeState;
    noWide.widenerAmount = 0.0f;
    measureCloseNoiseGain("no_wide", noWide);

    auto noTape = closeState;
    noTape.colorDrive = 0.0f;
    measureCloseNoiseGain("no_tape", noTape);

    auto noSpace = closeState;
    noSpace.spaceAmount = 0.0f;
    noSpace.delayAmount = 0.0f;
    measureCloseNoiseGain("no_space", noSpace);

    auto tubeGuardBypass = closeState;
    tubeGuardBypass.presetIndex = 2;
    const auto tubeGuardBypassNoiseGainDb = measureCloseNoiseGain("tube_guard_bypass", tubeGuardBypass);
    const auto closeGuardedVoice = renderEngine(noisy, closeState);
    const auto closeBypassVoice = renderEngine(noisy, tubeGuardBypass);
    const auto closeGuardActiveVoiceDeltaDb = rmsDb(closeGuardedVoice, 2.45, 3.60)
        - rmsDb(closeBypassVoice, 2.45, 3.60);
    const auto closeGuardFirstSyllableDeltaDb = rmsDb(closeGuardedVoice, 2.20, 2.80)
        - rmsDb(closeBypassVoice, 2.20, 2.80);
    const auto closeGuardNoiseImprovementDb = closeEmotionNoiseGainDb - tubeGuardBypassNoiseGainDb;

    const auto cleanPhraseDelta = deltaDb(clean, cleanAfter, 2.45, 3.60);
    const auto cleanAirDelta = highBandDeltaDb(clean, cleanAfter, 2.45, 3.60);
    const auto noisyGapDelta = deltaDb(noisyRoom, noisyRoomAfter, 5.05, 6.50);
    const auto extremeGapDelta = deltaDb(extremeRoom, extremeRoomAfter, 9.20, 11.20);
    const auto streamerGapDelta = deltaDb(noisyRoom, noisyStreamer, 5.05, 6.50);
    const auto streamerCleanPhraseDelta = deltaDb(clean, cleanStreamer, 2.45, 3.60);
    const auto streamerNoisyPhraseDelta = deltaDb(noisy, noisyVoiceStreamer, 2.45, 3.60);
    const auto streamerBreathDelta = deltaDb(noisy, noisyVoiceStreamer, 1.76, 2.10);
    const auto streamerFirstSyllableDelta = deltaDb(noisy, noisyVoiceStreamer, 2.20, 2.80);
    const auto betweenPhraseDelta = deltaDb(noisy, noisyAfter, 5.05, 6.50);
    const auto breathDelta = deltaDb(noisy, noisyAfter, 1.76, 2.10);
    const auto onsetDelta = deltaDb(noisy, noisyAfter, 2.20, 2.38);
    const auto firstSyllableDelta = deltaDb(noisy, noisyAfter, 2.20, 2.80);
    const auto quietPhraseDelta = deltaDb(noisy, noisyAfter, 7.15, 7.95);
    const auto phraseTailDelta = deltaDb(noisy, noisyAfter, 3.95, 4.65);
    const auto wetTailDelta = deltaDb(noisy, noisyAfter, 9.30, 10.40);
    const auto activeToneDelta = highBandDeltaDb(noisy, noisyAfter, 2.45, 3.60);

    std::ofstream os("Docs/Phase4/MusicDenoiseFix/music_denoise_effectiveness_probe.json");
    os << std::fixed << std::setprecision(4)
       << "{\n"
       << "  \"clean_phrase_delta_db\": " << cleanPhraseDelta << ",\n"
       << "  \"clean_air_delta_db\": " << cleanAirDelta << ",\n"
       << "  \"noisy_gap_delta_db\": " << noisyGapDelta << ",\n"
       << "  \"extreme_gap_delta_db\": " << extremeGapDelta << ",\n"
       << "  \"streamer_gap_delta_db\": " << streamerGapDelta << ",\n"
       << "  \"between_phrase_delta_db\": " << betweenPhraseDelta << ",\n"
       << "  \"breath_delta_db\": " << breathDelta << ",\n"
       << "  \"onset_delta_db\": " << onsetDelta << ",\n"
       << "  \"first_syllable_delta_db\": " << firstSyllableDelta << ",\n"
       << "  \"quiet_phrase_delta_db\": " << quietPhraseDelta << ",\n"
       << "  \"phrase_tail_delta_db\": " << phraseTailDelta << ",\n"
       << "  \"wet_tail_delta_db\": " << wetTailDelta << ",\n"
       << "  \"active_high_band_delta_db\": " << activeToneDelta << "\n"
       << "}\n";

    std::cout << std::fixed << std::setprecision(4)
              << "clean_phrase_delta_db=" << cleanPhraseDelta << "\n"
              << "clean_air_delta_db=" << cleanAirDelta << "\n"
              << "noisy_gap_delta_db=" << noisyGapDelta << "\n"
              << "extreme_gap_delta_db=" << extremeGapDelta << "\n"
              << "streamer_gap_delta_db=" << streamerGapDelta << "\n"
              << "streamer_clean_phrase_delta_db=" << streamerCleanPhraseDelta << "\n"
              << "streamer_noisy_phrase_delta_db=" << streamerNoisyPhraseDelta << "\n"
              << "streamer_breath_delta_db=" << streamerBreathDelta << "\n"
              << "streamer_breath_max_ess_ratio=" << streamerBreathDebug.maximumEssRatio << "\n"
              << "streamer_breath_max_presence_ratio=" << streamerBreathDebug.maximumPresenceRatio << "\n"
              << "streamer_breath_max_novelty=" << streamerBreathDebug.maximumNovelty << "\n"
              << "streamer_breath_max_protection=" << streamerBreathDebug.maximumProtection << "\n"
              << "streamer_breath_stationary_noise=" << streamerBreathDebug.stationaryNoiseDetected << "\n"
              << "streamer_breath_gate_opened=" << streamerBreathDebug.speechGateOpened << "\n"
              << "streamer_first_syllable_delta_db=" << streamerFirstSyllableDelta << "\n"
              << "between_phrase_delta_db=" << betweenPhraseDelta << "\n"
              << "breath_delta_db=" << breathDelta << "\n"
              << "onset_delta_db=" << onsetDelta << "\n"
              << "first_syllable_delta_db=" << firstSyllableDelta << "\n"
              << "quiet_phrase_delta_db=" << quietPhraseDelta << "\n"
              << "phrase_tail_delta_db=" << phraseTailDelta << "\n"
              << "wet_tail_delta_db=" << wetTailDelta << "\n"
              << "active_high_band_delta_db=" << activeToneDelta << "\n"
              << "close_emotion_noise_gain_db=" << closeEmotionNoiseGainDb << "\n"
              << "close_emotion_noise_output_dbfs=" << closeEmotionNoiseOutputDb << "\n"
              << "close_emotion_snr_proxy_db=" << closeEmotionSnrProxyDb << "\n"
              << "close_emotion_noise_penalty_vs_best_db=" << closeEmotionNoiseGainDb - bestPresetNoiseGainDb << "\n"
              << "close_emotion_tube_guard_noise_improvement_db=" << closeGuardNoiseImprovementDb << "\n"
              << "close_emotion_tube_guard_active_voice_delta_db=" << closeGuardActiveVoiceDeltaDb << "\n"
              << "close_emotion_tube_guard_first_syllable_delta_db=" << closeGuardFirstSyllableDeltaDb << "\n";

    const auto cleanPreserved = cleanPhraseDelta > -0.35 && cleanAirDelta > -0.55;
    const auto noisyUseful = noisyGapDelta < -24.0 && betweenPhraseDelta < -18.0;
    const auto extremeUseful = extremeGapDelta < -24.0;
    const auto notHardGate = onsetDelta > -1.20
        && firstSyllableDelta > -0.65
        && breathDelta > -3.50
        && breathDelta > noisyGapDelta + 1.40
        && quietPhraseDelta > -1.0
        && phraseTailDelta > -1.0;
    const auto streamerStillValid = std::isfinite(streamerGapDelta)
        && streamerGapDelta < -30.0
        && streamerCleanPhraseDelta > -0.70
        && streamerNoisyPhraseDelta > -1.50
        && streamerBreathDelta > -5.0
        && streamerFirstSyllableDelta > -1.0;
    const auto toneNotDestroyed = activeToneDelta > -3.20;
    const auto closeBelowPracticalSilence = closeEmotionNoiseOutputDb < -100.0;
    const auto closeEmotionControlled = closeEmotionSnrProxyDb > 5.0
        && closeEmotionNoiseGainDb < -24.0
        && closeEmotionNoiseOutputDb < -68.0
        && (closeBelowPracticalSilence || closeEmotionNoiseGainDb - bestPresetNoiseGainDb < 1.0)
        && closeGuardNoiseImprovementDb < 0.10
        && std::abs(closeGuardActiveVoiceDeltaDb) < 0.10
        && std::abs(closeGuardFirstSyllableDeltaDb) < 0.10;

    const auto pass = cleanPreserved
        && noisyUseful
        && extremeUseful
        && notHardGate
        && streamerStillValid
        && toneNotDestroyed
        && closeEmotionControlled;

    std::cout << "music_denoise_effectiveness_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
