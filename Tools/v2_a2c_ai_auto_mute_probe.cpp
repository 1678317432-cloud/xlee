#include "AI/AiFrontend.h"
#include "PluginProcessor.h"
#include "Parameters/SuperVoxParameters.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>

namespace
{
constexpr double sampleRate = 48000.0;
constexpr int channels = 2;
constexpr double pi = 3.1415926535897932384626433832795;

double dbToGain(double db)
{
    return std::pow(10.0, db / 20.0);
}

double gainToDb(double gain)
{
    return gain > 1.0e-12 ? 20.0 * std::log10(gain) : -240.0;
}

void setParameter(juce::AudioProcessorValueTreeState& apvts, const char* id, float value)
{
    if (auto* parameter = apvts.getParameter(id))
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

float getParameter(juce::AudioProcessorValueTreeState& apvts, const char* id)
{
    if (auto* value = apvts.getRawParameterValue(id))
        return value->load(std::memory_order_relaxed);
    return -999.0f;
}

double deterministicNoise(int sample)
{
    auto x = static_cast<unsigned int>(sample) * 1103515245u + 12345u;
    x ^= x >> 11;
    return (static_cast<double>(x & 0xffffu) / 32768.0) - 1.0;
}

double roomNoiseSample(double noiseDb, int sample)
{
    const auto t = static_cast<double>(sample) / sampleRate;
    return dbToGain(noiseDb)
        * (0.36 * std::sin(2.0 * pi * 80.0 * t)
           + 0.22 * std::sin(2.0 * pi * 1060.0 * t)
           + 0.18 * std::sin(2.0 * pi * 3600.0 * t)
           + 0.14 * std::sin(2.0 * pi * 7900.0 * t)
           + 0.16 * deterministicNoise(sample));
}

double voiceBody(double t, double voiceDb, double env)
{
    return env * dbToGain(voiceDb)
        * (std::sin(2.0 * pi * 185.0 * t)
           + 0.34 * std::sin(2.0 * pi * 370.0 * t)
           + 0.12 * std::sin(2.0 * pi * 2260.0 * t)
           + 0.040 * std::sin(2.0 * pi * 7200.0 * t));
}

juce::AudioBuffer<float> makeVoiceNoiseProbe(double noiseDb, double voiceDb, double seconds, bool includeNoise)
{
    const int samples = static_cast<int>(seconds * sampleRate);
    juce::AudioBuffer<float> buffer(channels, samples);
    for (int sample = 0; sample < samples; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        double env = 0.0;
        if (t >= 0.45 && t < 0.56)
            env = (t - 0.45) / 0.11;
        else if (t >= 0.56 && t < 1.36)
            env = 1.0;
        else if (t >= 1.36 && t < 2.16)
            env = std::exp(-(t - 1.36) / 0.60);
        else if (t >= 3.05 && t < 3.17)
            env = 0.72 * (t - 3.05) / 0.12;
        else if (t >= 3.17 && t < 4.05)
            env = 0.72;
        else if (t >= 4.05 && t < 4.95)
            env = 0.72 * std::exp(-(t - 4.05) / 0.66);

        const auto noise = includeNoise ? roomNoiseSample(noiseDb, sample) : roomNoiseSample(-74.0, sample);
        const auto onset = ((t >= 0.45 && t < 0.61) || (t >= 3.05 && t < 3.20))
            ? dbToGain(voiceDb - 5.5) * std::sin(2.0 * pi * 5200.0 * t)
                * std::exp(-std::fmod(std::max(0.0, t - 0.45), 2.60) / 0.060)
            : 0.0;
        const auto breath = (t >= 2.46 && t < 2.84)
            ? dbToGain(-45.0) * std::sin(2.0 * pi * 3300.0 * t) * (1.0 - (t - 2.46) / 0.38)
            : 0.0;
        const auto value = static_cast<float>(noise + voiceBody(t, voiceDb, env) + onset + breath);
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }
    return buffer;
}

juce::AudioBuffer<float> renderAi(const juce::AudioBuffer<float>& input,
                                  supervox::ai::CleanupProfile profile,
                                  int blockSize)
{
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();

    juce::AudioBuffer<float> output(channels, input.getNumSamples());
    juce::AudioBuffer<float> block(channels, blockSize);
    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);
        ai.process(block, false, profile);
        for (int channel = 0; channel < channels; ++channel)
            output.copyFrom(channel, pos, block, channel, 0, n);
    }
    return output;
}

double rmsDb(const juce::AudioBuffer<float>& buffer, double startSeconds, double endSeconds)
{
    const auto start = std::max(0, static_cast<int>(startSeconds * sampleRate));
    const auto end = std::min(buffer.getNumSamples(), static_cast<int>(endSeconds * sampleRate));
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = start; sample < end; ++sample)
        {
            const auto x = static_cast<double>(buffer.getSample(channel, sample));
            sum += x * x;
            ++count;
        }
    return gainToDb(std::sqrt(sum / static_cast<double>(std::max(1, count))));
}

double crestDb(const juce::AudioBuffer<float>& buffer, double startSeconds, double endSeconds)
{
    const auto start = std::max(0, static_cast<int>(startSeconds * sampleRate));
    const auto end = std::min(buffer.getNumSamples(), static_cast<int>(endSeconds * sampleRate));
    double peak = 0.0;
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = start; sample < end; ++sample)
        {
            const auto x = std::abs(static_cast<double>(buffer.getSample(channel, sample)));
            peak = std::max(peak, x);
            sum += x * x;
            ++count;
        }

    const auto rms = std::sqrt(sum / static_cast<double>(std::max(1, count)));
    return gainToDb(peak / std::max(1.0e-12, rms));
}

double projectionDb(const juce::AudioBuffer<float>& buffer,
                    double frequencyHz,
                    double startSeconds,
                    double endSeconds)
{
    const auto start = std::max(0, static_cast<int>(startSeconds * sampleRate));
    const auto end = std::min(buffer.getNumSamples(), static_cast<int>(endSeconds * sampleRate));
    double sine = 0.0;
    double cosine = 0.0;
    int count = 0;

    for (int sample = start; sample < end; ++sample)
    {
        const auto phase = 2.0 * pi * frequencyHz * static_cast<double>(sample) / sampleRate;
        const auto value = static_cast<double>(buffer.getSample(0, sample));
        sine += value * std::sin(phase);
        cosine += value * std::cos(phase);
        ++count;
    }

    return gainToDb(2.0 * std::hypot(sine, cosine) / static_cast<double>(std::max(1, count)));
}

double maxReductionJumpDb(const juce::AudioBuffer<float>& input,
                          const juce::AudioBuffer<float>& output,
                          double startSeconds,
                          double endSeconds,
                          double windowSeconds)
{
    const auto start = std::max(0, static_cast<int>(startSeconds * sampleRate));
    const auto end = std::min(input.getNumSamples(), static_cast<int>(endSeconds * sampleRate));
    const auto window = std::max(1, static_cast<int>(windowSeconds * sampleRate));
    auto previous = 0.0;
    auto maxJump = 0.0;
    auto hasPrevious = false;
    for (int pos = start; pos + window <= end; pos += window)
    {
        const auto inDb = rmsDb(input, static_cast<double>(pos) / sampleRate, static_cast<double>(pos + window) / sampleRate);
        const auto outDb = rmsDb(output, static_cast<double>(pos) / sampleRate, static_cast<double>(pos + window) / sampleRate);
        const auto delta = outDb - inDb;
        if (hasPrevious)
            maxJump = std::max(maxJump, std::abs(delta - previous));
        previous = delta;
        hasPrevious = true;
    }
    return maxJump;
}

bool finiteBuffer(const juce::AudioBuffer<float>& buffer)
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            if (! std::isfinite(buffer.getSample(channel, sample)))
                return false;
    return true;
}

void fillSine(juce::AudioBuffer<float>& buffer, double hz, float gain)
{
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto value = gain * static_cast<float>(std::sin(2.0 * pi * hz * static_cast<double>(sample) / sampleRate));
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, value);
    }
}

double rms(const juce::AudioBuffer<float>& buffer)
{
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const auto x = static_cast<double>(buffer.getSample(channel, sample));
            sum += x * x;
            ++count;
        }
    return std::sqrt(sum / static_cast<double>(std::max(1, count)));
}

juce::AudioBuffer<float> renderProcessorBlock(SuperVoxAudioProcessor& processor)
{
    juce::AudioBuffer<float> buffer(2, 512);
    juce::MidiBuffer midi;
    fillSine(buffer, 220.0, 0.12f);
    processor.processBlock(buffer, midi);
    return buffer;
}
} // namespace

int main()
{
    using supervox::ai::CleanupProfile;

    const auto cleanStreamer = makeVoiceNoiseProbe(-70.0, -25.0, 6.0, false);
    const auto noisyStreamer = makeVoiceNoiseProbe(-40.0, -25.0, 6.0, true);
    const auto cleanMusic = makeVoiceNoiseProbe(-70.0, -25.0, 7.0, false);
    const auto extremeMusic = makeVoiceNoiseProbe(-32.0, -25.0, 7.0, true);

    const auto cleanStreamerOut = renderAi(cleanStreamer, CleanupProfile::streamer, 64);
    const auto noisyStreamerOut = renderAi(noisyStreamer, CleanupProfile::streamer, 64);
    const auto cleanMusicOut = renderAi(cleanMusic, CleanupProfile::natural, 64);
    const auto extremeMusicOut = renderAi(extremeMusic, CleanupProfile::natural, 64);

    const auto cleanStreamerNoiseDelta = rmsDb(cleanStreamerOut, 5.45, 5.95) - rmsDb(cleanStreamer, 5.45, 5.95);
    const auto noisyStreamerNoiseDelta = rmsDb(noisyStreamerOut, 5.45, 5.95) - rmsDb(noisyStreamer, 5.45, 5.95);
    const auto cleanStreamerVoiceDelta = rmsDb(cleanStreamerOut, 0.62, 1.25) - rmsDb(cleanStreamer, 0.62, 1.25);
    const auto noisyStreamerVoiceDelta = rmsDb(noisyStreamerOut, 0.62, 1.25) - rmsDb(noisyStreamer, 0.62, 1.25);
    const auto streamerOnsetDelta = rmsDb(noisyStreamerOut, 0.45, 0.61) - rmsDb(noisyStreamer, 0.45, 0.61);
    const auto streamerTailDelta = rmsDb(noisyStreamerOut, 1.50, 2.10) - rmsDb(noisyStreamer, 1.50, 2.10);
    const auto streamerJump = std::max({ maxReductionJumpDb(noisyStreamer, noisyStreamerOut, 0.70, 1.25, 0.050),
                                         maxReductionJumpDb(noisyStreamer, noisyStreamerOut, 1.50, 2.10, 0.050),
                                         maxReductionJumpDb(noisyStreamer, noisyStreamerOut, 5.45, 5.95, 0.050) });

    const auto cleanMusicDelta = rmsDb(cleanMusicOut, 0.62, 1.25) - rmsDb(cleanMusic, 0.62, 1.25);
    const auto extremeMusicNoiseDelta = rmsDb(extremeMusicOut, 5.15, 6.65) - rmsDb(extremeMusic, 5.15, 6.65);
    const auto extremeMusicOnsetDelta = rmsDb(extremeMusicOut, 0.45, 0.61) - rmsDb(extremeMusic, 0.45, 0.61);
    const auto extremeMusicTailDelta = rmsDb(extremeMusicOut, 1.50, 2.10) - rmsDb(extremeMusic, 1.50, 2.10);
    const auto extremeMusicTailFundamentalDelta = projectionDb(extremeMusicOut, 185.0, 1.50, 2.10)
        - projectionDb(extremeMusic, 185.0, 1.50, 2.10);
    const auto extremeMusicCrestDelta = crestDb(extremeMusicOut, 0.62, 1.25) - crestDb(extremeMusic, 0.62, 1.25);
    const auto musicJump = std::max({ maxReductionJumpDb(extremeMusic, extremeMusicOut, 0.70, 1.25, 0.050),
                                      maxReductionJumpDb(extremeMusic, extremeMusicOut, 1.50, 2.10, 0.050),
                                      maxReductionJumpDb(extremeMusic, extremeMusicOut, 5.15, 6.65, 0.050) });

    auto lowBufferSafe = true;
    for (const auto blockSize : std::array<int, 3> { 32, 64, 128 })
        lowBufferSafe = lowBufferSafe && finiteBuffer(renderAi(extremeMusic, CleanupProfile::natural, blockSize));

    SuperVoxAudioProcessor processor;
    processor.prepareToPlay(sampleRate, 512);
    setParameter(processor.getApvts(), supervox::params::INPUT_GAIN_DB, 4.0f);
    setParameter(processor.getApvts(), supervox::params::OUTPUT_GAIN_DB, -3.0f);
    setParameter(processor.getApvts(), supervox::params::GLOBAL_INPUT_MUTE, 0.0f);
    const auto unmuted = renderProcessorBlock(processor);
    const auto unmutedOut = rms(unmuted);
    const auto unmutedInMeter = processor.getInputMeterDb();
    const auto inputGainBeforeMute = getParameter(processor.getApvts(), supervox::params::INPUT_GAIN_DB);
    const auto outputGainBeforeMute = getParameter(processor.getApvts(), supervox::params::OUTPUT_GAIN_DB);

    setParameter(processor.getApvts(), supervox::params::GLOBAL_INPUT_MUTE, 1.0f);
    auto muted = renderProcessorBlock(processor);
    for (int i = 0; i < 28; ++i)
        muted = renderProcessorBlock(processor);
    const auto mutedOut = rms(muted);
    const auto mutedInMeter = processor.getInputMeterDb();
    const auto mutedOutMeter = processor.getOutputMeterDb();
    const auto inputGainDuringMute = getParameter(processor.getApvts(), supervox::params::INPUT_GAIN_DB);
    const auto outputGainDuringMute = getParameter(processor.getApvts(), supervox::params::OUTPUT_GAIN_DB);

    setParameter(processor.getApvts(), supervox::params::GLOBAL_INPUT_MUTE, 0.0f);
    auto restored = renderProcessorBlock(processor);
    for (int i = 0; i < 28; ++i)
        restored = renderProcessorBlock(processor);
    const auto restoredOut = rms(restored);

    const auto autoDenoisePass = cleanStreamerNoiseDelta < -8.0
        && noisyStreamerNoiseDelta < -18.0
        && cleanStreamerVoiceDelta > -0.30
        && noisyStreamerVoiceDelta > -0.65
        && cleanMusicDelta > -0.18
        && extremeMusicNoiseDelta < -24.0;

    const auto transientPass = streamerOnsetDelta > -1.20
        && streamerTailDelta > -0.62
        && extremeMusicOnsetDelta > -1.40
        && extremeMusicTailFundamentalDelta > -1.00
        && extremeMusicCrestDelta > -0.20;

    const auto muteMeterPass = unmutedOut > 1.0e-5
        && unmutedInMeter > -35.0f
        && mutedOut < 1.0e-6
        && mutedInMeter > -35.0f
        && mutedOutMeter < -80.0f
        && restoredOut > 1.0e-5
        && std::abs(inputGainBeforeMute - inputGainDuringMute) < 0.001f
        && std::abs(outputGainBeforeMute - outputGainDuringMute) < 0.001f;

    std::cout << std::fixed << std::setprecision(4)
              << "clean_streamer_noise_delta_db=" << cleanStreamerNoiseDelta << "\n"
              << "noisy_streamer_noise_delta_db=" << noisyStreamerNoiseDelta << "\n"
              << "clean_streamer_voice_delta_db=" << cleanStreamerVoiceDelta << "\n"
              << "noisy_streamer_voice_delta_db=" << noisyStreamerVoiceDelta << "\n"
              << "streamer_onset_delta_db=" << streamerOnsetDelta << "\n"
              << "streamer_tail_delta_db=" << streamerTailDelta << "\n"
              << "streamer_reduction_jump_db=" << streamerJump << "\n"
              << "clean_music_delta_db=" << cleanMusicDelta << "\n"
              << "extreme_music_noise_delta_db=" << extremeMusicNoiseDelta << "\n"
              << "extreme_music_onset_delta_db=" << extremeMusicOnsetDelta << "\n"
              << "extreme_music_tail_delta_db=" << extremeMusicTailDelta << "\n"
              << "extreme_music_tail_fundamental_delta_db=" << extremeMusicTailFundamentalDelta << "\n"
              << "extreme_music_crest_delta_db=" << extremeMusicCrestDelta << "\n"
              << "music_reduction_jump_db=" << musicJump << "\n"
              << "low_buffer_safe=" << lowBufferSafe << "\n"
              << "unmuted_out_rms=" << unmutedOut << "\n"
              << "unmuted_in_meter_db=" << unmutedInMeter << "\n"
              << "muted_out_rms=" << mutedOut << "\n"
              << "muted_in_meter_db=" << mutedInMeter << "\n"
              << "muted_out_meter_db=" << mutedOutMeter << "\n"
              << "restored_out_rms=" << restoredOut << "\n"
              << "input_gain_before_mute_db=" << inputGainBeforeMute << "\n"
              << "input_gain_during_mute_db=" << inputGainDuringMute << "\n"
              << "output_gain_before_mute_db=" << outputGainBeforeMute << "\n"
              << "output_gain_during_mute_db=" << outputGainDuringMute << "\n"
              << "auto_denoise_pass=" << autoDenoisePass << "\n"
              << "transient_pass=" << transientPass << "\n"
              << "mute_meter_pass=" << muteMeterPass << "\n";

    const auto pass = autoDenoisePass && transientPass && muteMeterPass && lowBufferSafe;
    std::cout << "v2_a2c_ai_auto_mute_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
