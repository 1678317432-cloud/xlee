#include "AI/AiFrontend.h"
#include "DSP/SuperDSPBase.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iostream>

namespace
{
constexpr auto sampleRate = 48000.0;
constexpr auto channels = 2;
constexpr auto blockSize = 64;
constexpr auto pi = juce::MathConstants<double>::pi;

struct VoiceProfile
{
    const char* name;
    double fundamentalHz;
    float bodyLevel;
    float sibilanceLevel;
    bool singing;
};

double toDb(double value) noexcept
{
    return value > 1.0e-14 ? 20.0 * std::log10(value) : -280.0;
}

double dbToGain(double value) noexcept
{
    return std::pow(10.0, value / 20.0);
}

double phraseEnvelope(double time, bool singing) noexcept
{
    if (time < 0.18 || time >= 2.82)
        return 0.0;

    const auto attack = std::min(1.0, (time - 0.18) / (singing ? 0.16 : 0.08));
    const auto release = std::min(1.0, (2.82 - time) / (singing ? 0.28 : 0.14));
    return attack * release;
}

double sibilanceEnvelope(double time) noexcept
{
    constexpr std::array<double, 4> starts {{ 0.62, 1.12, 1.72, 2.30 }};
    for (const auto start : starts)
    {
        constexpr auto length = 0.105;
        if (time >= start && time < start + length)
            return std::sin(pi * (time - start) / length);
    }

    return 0.0;
}

juce::AudioBuffer<float> makeVoice(const VoiceProfile& profile)
{
    const auto sampleCount = static_cast<int>(3.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto time = static_cast<double>(sample) / sampleRate;
        const auto voiceEnv = phraseEnvelope(time, profile.singing);
        const auto vibrato = profile.singing ? 1.0 + 0.012 * std::sin(2.0 * pi * 5.2 * time) : 1.0;
        const auto f0 = profile.fundamentalHz * vibrato;
        const auto body = voiceEnv * profile.bodyLevel
            * (std::sin(2.0 * pi * f0 * time)
               + 0.42 * std::sin(2.0 * pi * f0 * 2.0 * time + 0.17)
               + 0.23 * std::sin(2.0 * pi * 900.0 * time + 0.31)
               + 0.12 * std::sin(2.0 * pi * 2450.0 * time + 0.48));
        const auto essEnv = sibilanceEnvelope(time);
        const auto sibilance = essEnv * profile.sibilanceLevel
            * (0.74 * std::sin(2.0 * pi * 4100.0 * time)
               + 0.92 * std::sin(2.0 * pi * 6100.0 * time + 0.24)
               + 0.70 * std::sin(2.0 * pi * 7900.0 * time + 0.63));
        const auto air = voiceEnv * 0.0022 * std::sin(2.0 * pi * 12500.0 * time + 0.2);
        const auto value = static_cast<float>(body + sibilance + air);
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }

    return buffer;
}

juce::AudioBuffer<float> makeRealisticFemaleVoice()
{
    const auto sampleCount = static_cast<int>(4.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto time = static_cast<double>(sample) / sampleRate;
        auto env = 0.0;
        if (time >= 0.25 && time < 0.42)
            env = (time - 0.25) / 0.17;
        else if (time >= 0.42 && time < 2.62)
            env = 1.0;
        else if (time >= 2.62 && time < 3.35)
            env = std::exp(-(time - 2.62) / 0.54);

        const auto vibrato = 1.0 + 0.018 * std::sin(2.0 * pi * 5.1 * time);
        const auto f0 = 228.0 * vibrato;
        const auto body = env * dbToGain(-24.0)
            * (std::sin(2.0 * pi * f0 * time)
               + 0.44 * std::sin(2.0 * pi * f0 * 2.0 * time + 0.2)
               + 0.24 * std::sin(2.0 * pi * 1180.0 * time + 0.4)
               + 0.13 * std::sin(2.0 * pi * 2850.0 * time + 0.7)
               + 0.030 * std::sin(2.0 * pi * 12500.0 * time));
        const auto sEvent = ((time >= 0.82 && time < 0.96)
                             || (time >= 1.52 && time < 1.66)
                             || (time >= 2.18 && time < 2.32))
            ? std::sin(pi * (std::fmod(time, 0.70) / 0.70))
            : 0.0;
        const auto sibilance = sEvent * dbToGain(-33.0)
            * (0.62 * std::sin(2.0 * pi * 5750.0 * time)
               + 0.76 * std::sin(2.0 * pi * 7200.0 * time + 0.3)
               + 0.46 * std::sin(2.0 * pi * 9200.0 * time + 1.1));
        const auto value = static_cast<float>(body + sibilance);
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }

    return buffer;
}

juce::AudioBuffer<float> makeFrequencyProbe()
{
    constexpr std::array<double, 5> frequencies {{ 3300.0, 5000.0, 8000.0, 10000.0, 12500.0 }};
    const auto sampleCount = static_cast<int>(3.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto time = static_cast<double>(sample) / sampleRate;
        const auto env = phraseEnvelope(time, false);
        auto value = env * 0.065 * std::sin(2.0 * pi * 223.0 * time);
        value += env * 0.028 * std::sin(2.0 * pi * 900.0 * time + 0.21);
        for (std::size_t index = 0; index < frequencies.size(); ++index)
            value += env * 0.015 * std::sin(2.0 * pi * frequencies[index] * time + 0.23 * static_cast<double>(index));

        for (int channel = 0; channel < channels; ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }

    return buffer;
}

supervox::dsp::RealtimeState musicState() noexcept
{
    supervox::dsp::RealtimeState state;
    state.mode = supervox::params::ModeSelect::vocalist;
    state.goAmount = 0.85f;
    state.beastMode = true;
    state.eqEnable = false;
    state.compEnable = false;
    state.airExciterEnable = false;
    state.smartEqMix = 0.0f;
    state.colorDrive = 0.0f;
    state.crushAmount = 0.0f;
    state.tubeMod1 = false;
    state.tubeMod2 = false;
    state.parallelCompAmount = 0.0f;
    state.widenerAmount = 0.0f;
    state.spaceAmount = 0.0f;
    state.reverbMix = 0.0f;
    state.delayAmount = 0.0f;
    state.delayFeedback = 0.0f;
    return state;
}

struct DspRenderResult
{
    juce::AudioBuffer<float> audio;
    float maximumDeEssReductionDb = 0.0f;
};

DspRenderResult renderDsp(const juce::AudioBuffer<float>& input,
                          supervox::dsp::RealtimeState state = musicState())
{
    supervox::dsp::SuperDSPBase dsp;
    dsp.prepare({ sampleRate, static_cast<juce::uint32>(blockSize), channels });
    dsp.reset();

    DspRenderResult result { juce::AudioBuffer<float>(channels, input.getNumSamples()), 0.0f };
    result.audio.clear();
    juce::AudioBuffer<float> block(channels, blockSize);
    for (int position = 0; position < input.getNumSamples(); position += blockSize)
    {
        const auto samples = std::min(blockSize, input.getNumSamples() - position);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, position, samples);

        dsp.process(block, state);
        result.maximumDeEssReductionDb = juce::jmax(result.maximumDeEssReductionDb,
                                                    dsp.getLastMainDeEssReductionDb());
        for (int channel = 0; channel < channels; ++channel)
            result.audio.copyFrom(channel, position, block, channel, 0, samples);
    }

    return result;
}

double projectionMagnitude(const juce::AudioBuffer<float>& buffer,
                           double frequencyHz,
                           double startSeconds,
                           double endSeconds)
{
    const auto start = std::max(0, static_cast<int>(startSeconds * sampleRate));
    const auto end = std::min(buffer.getNumSamples(), static_cast<int>(endSeconds * sampleRate));
    double sinProjection = 0.0;
    double cosProjection = 0.0;
    for (int sample = start; sample < end; ++sample)
    {
        const auto phase = 2.0 * pi * frequencyHz * static_cast<double>(sample) / sampleRate;
        const auto value = static_cast<double>(buffer.getSample(0, sample));
        sinProjection += value * std::sin(phase);
        cosProjection += value * std::cos(phase);
    }

    return std::hypot(sinProjection, cosProjection) / static_cast<double>(std::max(1, end - start));
}

double projectionDeltaDb(const juce::AudioBuffer<float>& input,
                         const juce::AudioBuffer<float>& output,
                         double frequencyHz,
                         double startSeconds,
                         double endSeconds)
{
    return toDb(projectionMagnitude(output, frequencyHz, startSeconds, endSeconds))
        - toDb(projectionMagnitude(input, frequencyHz, startSeconds, endSeconds));
}

juce::AudioBuffer<float> makeHighCutNoise(double levelDb)
{
    constexpr std::array<double, 6> frequencies {{ 3900.0, 7600.0, 13200.0, 16000.0, 18000.0, 20000.0 }};
    constexpr std::array<double, 6> weights {{ 0.44, 0.36, 0.26, 0.22, 0.20, 0.18 }};
    const auto sampleCount = static_cast<int>(6.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();
    const auto level = dbToGain(levelDb);

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto time = static_cast<double>(sample) / sampleRate;
        auto value = 0.0;
        for (std::size_t index = 0; index < frequencies.size(); ++index)
            value += level * weights[index] * std::sin(2.0 * pi * frequencies[index] * time
                                                       + 0.19 * static_cast<double>(index));

        for (int channel = 0; channel < channels; ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }

    return buffer;
}

struct AiRenderResult
{
    juce::AudioBuffer<float> audio;
    float cutoffHz = 20000.0f;
    float maximumCutoffStepHz = 0.0f;
    float musicNoiseAssist = 0.0f;
    float musicExtremeNoiseAssist = 0.0f;
};

AiRenderResult renderAi(const juce::AudioBuffer<float>& input,
                        supervox::ai::CleanupProfile profile)
{
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();

    AiRenderResult result { juce::AudioBuffer<float>(channels, input.getNumSamples()) };
    result.audio.clear();
    juce::AudioBuffer<float> block(channels, blockSize);
    auto previousCutoffHz = ai.getAdaptiveHighCutDebugHz();

    for (int position = 0; position < input.getNumSamples(); position += blockSize)
    {
        const auto samples = std::min(blockSize, input.getNumSamples() - position);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, position, samples);

        ai.process(block, false, profile);
        const auto cutoffHz = ai.getAdaptiveHighCutDebugHz();
        result.maximumCutoffStepHz = juce::jmax(result.maximumCutoffStepHz,
                                               std::abs(cutoffHz - previousCutoffHz));
        previousCutoffHz = cutoffHz;
        for (int channel = 0; channel < channels; ++channel)
            result.audio.copyFrom(channel, position, block, channel, 0, samples);
    }

    result.cutoffHz = ai.getAdaptiveHighCutDebugHz();
    result.musicNoiseAssist = ai.getMusicNoiseAssistDebugAmount();
    result.musicExtremeNoiseAssist = ai.getMusicExtremeNoiseAssistDebugAmount();
    return result;
}

bool finite(const juce::AudioBuffer<float>& buffer) noexcept
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            if (! std::isfinite(buffer.getSample(channel, sample)))
                return false;
    return true;
}
} // namespace

int main(int argc, char** argv)
{
    const auto baselineMode = argc > 1 && std::strcmp(argv[1], "--baseline") == 0;
    constexpr std::array<VoiceProfile, 3> profiles {{
        { "male", 138.0, 0.090f, 0.050f, false },
        { "female", 224.0, 0.080f, 0.057f, false },
        { "singing", 294.0, 0.085f, 0.053f, true }
    }};
    auto pass = true;

    for (const auto& profile : profiles)
    {
        const auto input = makeVoice(profile);
        const auto output = renderDsp(input);
        const auto targetDelta = (projectionDeltaDb(input, output.audio, 4100.0, 0.30, 2.75)
                                  + projectionDeltaDb(input, output.audio, 6100.0, 0.30, 2.75)
                                  + projectionDeltaDb(input, output.audio, 7900.0, 0.30, 2.75))
            / 3.0;
        const auto airDelta = projectionDeltaDb(input, output.audio, 12500.0, 0.30, 2.75);
        std::cout << profile.name << "_sibilance_delta_db=" << targetDelta << '\n'
                  << profile.name << "_air_12k5_delta_db=" << airDelta << '\n'
                  << profile.name << "_maximum_deess_reduction_db=" << output.maximumDeEssReductionDb << '\n';
        pass = pass && finite(output.audio)
            && airDelta > -0.35
            && output.maximumDeEssReductionDb <= 5.90f;
    }

    const auto realisticInput = makeRealisticFemaleVoice();
    const auto realisticOutput = renderDsp(realisticInput);
    std::cout << "music_realistic_maximum_deess_reduction_db="
              << realisticOutput.maximumDeEssReductionDb << '\n';
    if (! baselineMode)
        pass = pass && realisticOutput.maximumDeEssReductionDb >= 5.40f
            && realisticOutput.maximumDeEssReductionDb <= 5.90f;

    const auto frequencyInput = makeFrequencyProbe();
    const auto frequencyOutput = renderDsp(frequencyInput);
    constexpr std::array<double, 5> reportFrequencies {{ 3300.0, 5000.0, 8000.0, 10000.0, 12500.0 }};
    std::array<double, reportFrequencies.size()> frequencyDeltas {};
    for (std::size_t index = 0; index < reportFrequencies.size(); ++index)
    {
        frequencyDeltas[index] = projectionDeltaDb(frequencyInput,
                                                   frequencyOutput.audio,
                                                   reportFrequencies[index],
                                                   0.50,
                                                   2.70);
        std::cout << "music_" << static_cast<int>(reportFrequencies[index])
                  << "hz_delta_db=" << frequencyDeltas[index] << '\n';
    }
    if (! baselineMode)
        pass = pass
            && frequencyDeltas[1] < -2.0
            && frequencyDeltas[2] < -0.70
            && frequencyDeltas[3] > -0.55
            && frequencyDeltas[4] > -0.35;

    auto streamerState = musicState();
    streamerState.mode = supervox::params::ModeSelect::streamer;
    const auto streamerOutput = renderDsp(realisticInput, streamerState);
    const auto streamerStressOutput = renderDsp(makeVoice(profiles[1]), streamerState);
    std::cout << "streamer_realistic_maximum_deess_reduction_db="
              << streamerOutput.maximumDeEssReductionDb << '\n'
              << "streamer_stress_maximum_deess_reduction_db="
              << streamerStressOutput.maximumDeEssReductionDb << '\n';
    if (! baselineMode)
        pass = pass && streamerOutput.maximumDeEssReductionDb >= 2.50f
            && streamerOutput.maximumDeEssReductionDb <= 2.75f
            && streamerStressOutput.maximumDeEssReductionDb <= 2.75f;

    const auto cleanNoise = makeHighCutNoise(-66.0);
    const auto moderateNoise = makeHighCutNoise(-46.0);
    const auto heavyNoise = makeHighCutNoise(-38.0);
    const auto extremeNoise = makeHighCutNoise(-28.0);
    const auto cleanMusic = renderAi(cleanNoise, supervox::ai::CleanupProfile::natural);
    const auto moderateMusic = renderAi(moderateNoise, supervox::ai::CleanupProfile::natural);
    const auto heavyMusic = renderAi(heavyNoise, supervox::ai::CleanupProfile::natural);
    const auto heavyStreamer = renderAi(heavyNoise, supervox::ai::CleanupProfile::streamer);
    const auto heavyNoiseSafe = renderAi(heavyNoise, supervox::ai::CleanupProfile::noiseSafe);
    const auto extremeMusic = renderAi(extremeNoise, supervox::ai::CleanupProfile::natural);
    const auto extremeStreamer = renderAi(extremeNoise, supervox::ai::CleanupProfile::streamer);
    const auto cleanMusic18kDelta = projectionDeltaDb(cleanNoise, cleanMusic.audio, 18000.0, 4.2, 5.8);
    const auto moderateMusic18kDelta = projectionDeltaDb(moderateNoise, moderateMusic.audio, 18000.0, 4.2, 5.8);
    const auto heavyMusic18kDelta = projectionDeltaDb(heavyNoise, heavyMusic.audio, 18000.0, 4.2, 5.8);
    const auto heavyStreamer18kDelta = projectionDeltaDb(heavyNoise, heavyStreamer.audio, 18000.0, 4.2, 5.8);
    const auto heavyNoiseSafe18kDelta = projectionDeltaDb(heavyNoise, heavyNoiseSafe.audio, 18000.0, 4.2, 5.8);

    std::cout << "clean_music_high_cut_hz=" << cleanMusic.cutoffHz << '\n'
              << "moderate_music_high_cut_hz=" << moderateMusic.cutoffHz << '\n'
              << "heavy_music_high_cut_hz=" << heavyMusic.cutoffHz << '\n'
              << "heavy_streamer_high_cut_hz=" << heavyStreamer.cutoffHz << '\n'
              << "heavy_noise_safe_high_cut_hz=" << heavyNoiseSafe.cutoffHz << '\n'
              << "extreme_music_high_cut_hz=" << extremeMusic.cutoffHz << '\n'
              << "extreme_streamer_high_cut_hz=" << extremeStreamer.cutoffHz << '\n'
              << "heavy_music_max_cutoff_step_hz=" << heavyMusic.maximumCutoffStepHz << '\n'
              << "heavy_streamer_max_cutoff_step_hz=" << heavyStreamer.maximumCutoffStepHz << '\n'
              << "heavy_noise_safe_max_cutoff_step_hz=" << heavyNoiseSafe.maximumCutoffStepHz << '\n'
              << "heavy_music_noise_assist=" << heavyMusic.musicNoiseAssist << '\n'
              << "heavy_music_extreme_noise_assist=" << heavyMusic.musicExtremeNoiseAssist << '\n'
              << "moderate_music_noise_assist=" << moderateMusic.musicNoiseAssist << '\n'
              << "clean_music_18khz_delta_db=" << cleanMusic18kDelta << '\n'
              << "moderate_music_18khz_delta_db=" << moderateMusic18kDelta << '\n'
              << "heavy_music_18khz_delta_db=" << heavyMusic18kDelta << '\n'
              << "heavy_streamer_18khz_delta_db=" << heavyStreamer18kDelta << '\n'
              << "heavy_noise_safe_18khz_delta_db=" << heavyNoiseSafe18kDelta << '\n';

    pass = pass && finite(cleanMusic.audio) && finite(moderateMusic.audio) && finite(heavyMusic.audio)
        && finite(heavyStreamer.audio) && finite(heavyNoiseSafe.audio)
        && finite(extremeMusic.audio) && finite(extremeStreamer.audio);
    if (! baselineMode)
        pass = pass
            && cleanMusic.cutoffHz >= 16420.0f
            && cleanMusic.cutoffHz <= 16580.0f
            && moderateMusic.cutoffHz >= 15800.0f
            && moderateMusic.cutoffHz <= 16420.0f
            && moderateMusic18kDelta < cleanMusic18kDelta - 0.10
            && heavyMusic.cutoffHz >= 14900.0f
            && heavyMusic.cutoffHz <= 15700.0f
            && heavyStreamer.cutoffHz >= 15920.0f
            && heavyStreamer.cutoffHz <= 16080.0f
            && heavyNoiseSafe.cutoffHz >= 14850.0f
            && heavyNoiseSafe.cutoffHz <= 15550.0f
            && extremeMusic.cutoffHz >= 14500.0f
            && extremeMusic.cutoffHz <= 14800.0f
            && extremeStreamer.cutoffHz >= 15920.0f
            && extremeStreamer.cutoffHz <= 16080.0f
            && extremeMusic.cutoffHz < heavyMusic.cutoffHz - 400.0f
            && std::abs(extremeStreamer.cutoffHz - heavyStreamer.cutoffHz) < 20.0f
            && heavyMusic18kDelta < -5.00
            && (heavyStreamer18kDelta < heavyMusic18kDelta - 0.10
                || (heavyStreamer18kDelta < -120.0 && heavyMusic18kDelta < -120.0))
            && (heavyNoiseSafe18kDelta <= heavyStreamer18kDelta + 0.20
                || (heavyNoiseSafe18kDelta < -120.0 && heavyStreamer18kDelta < -120.0))
            && heavyMusic.maximumCutoffStepHz < 20.0f
            && heavyStreamer.maximumCutoffStepHz < 20.0f
            && heavyNoiseSafe.maximumCutoffStepHz < 20.0f;

    std::cout << "revision4_listening_optimization_probe=" << (pass ? "PASS" : "FAIL") << '\n';
    return pass ? 0 : 1;
}
