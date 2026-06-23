#include "AI/AiFrontend.h"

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

double deterministicNoise(int sample)
{
    auto x = static_cast<unsigned int>(sample) * 1664525u + 1013904223u;
    x ^= x >> 13;
    return (static_cast<double>(x & 0xffffu) / 32768.0) - 1.0;
}

double roomNoiseSample(double noiseDb, int sample)
{
    const auto t = static_cast<double>(sample) / sampleRate;
    return dbToGain(noiseDb)
        * (0.38 * std::sin(2.0 * pi * 90.0 * t)
           + 0.24 * std::sin(2.0 * pi * 1180.0 * t)
           + 0.20 * std::sin(2.0 * pi * 4300.0 * t)
           + 0.16 * std::sin(2.0 * pi * 9200.0 * t)
           + 0.12 * deterministicNoise(sample));
}

juce::AudioBuffer<float> makeNoiseOnly(double noiseDb, double seconds)
{
    const int samples = static_cast<int>(seconds * sampleRate);
    juce::AudioBuffer<float> buffer(channels, samples);
    for (int sample = 0; sample < samples; ++sample)
    {
        const auto value = roomNoiseSample(noiseDb, sample);
        buffer.setSample(0, sample, static_cast<float>(value));
        buffer.setSample(1, sample, static_cast<float>(value));
    }
    return buffer;
}

juce::AudioBuffer<float> makeVoiceNoise(double noiseDb, double voiceDb, double seconds)
{
    const int samples = static_cast<int>(seconds * sampleRate);
    juce::AudioBuffer<float> buffer(channels, samples);
    for (int sample = 0; sample < samples; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        double env = 0.0;
        if (t >= 0.55 && t < 1.55)
            env = 1.0;
        else if (t >= 1.55 && t < 2.35)
            env = std::exp(-(t - 1.55) / 0.62);
        else if (t >= 3.15 && t < 4.15)
            env = 0.62;
        else if (t >= 4.15 && t < 5.00)
            env = 0.62 * std::exp(-(t - 4.15) / 0.70);

        const auto noise = roomNoiseSample(noiseDb, sample);
        const auto consonant = (t >= 0.55 && t < 0.68)
            ? dbToGain(voiceDb - 7.0) * std::sin(2.0 * pi * 5400.0 * t) * (1.0 - (t - 0.55) / 0.13)
            : 0.0;
        const auto breath = (t >= 2.55 && t < 2.90)
            ? dbToGain(-46.0) * std::sin(2.0 * pi * 3100.0 * t) * (1.0 - (t - 2.55) / 0.35)
            : 0.0;
        const auto voice = env * dbToGain(voiceDb)
            * (std::sin(2.0 * pi * 180.0 * t)
               + 0.36 * std::sin(2.0 * pi * 360.0 * t)
               + 0.14 * std::sin(2.0 * pi * 2350.0 * t)
               + 0.045 * std::sin(2.0 * pi * 7600.0 * t));
        const auto value = static_cast<float>(noise + consonant + breath + voice);
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }
    return buffer;
}

juce::AudioBuffer<float> render(const juce::AudioBuffer<float>& input,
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

double highBandDb(const juce::AudioBuffer<float>& buffer, double startSeconds, double endSeconds)
{
    const auto start = std::max(0, static_cast<int>(startSeconds * sampleRate));
    const auto end = std::min(buffer.getNumSamples(), static_cast<int>(endSeconds * sampleRate));
    const auto coeff = 1.0 - std::exp(-2.0 * pi * 4200.0 / sampleRate);
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        double z = 0.0;
        for (int sample = 0; sample < end; ++sample)
        {
            const auto x = static_cast<double>(buffer.getSample(channel, sample));
            z += coeff * (x - z);
            if (sample >= start)
            {
                const auto high = x - z;
                sum += high * high;
                ++count;
            }
        }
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
    {
        for (int sample = start; sample < end; ++sample)
        {
            const auto x = std::abs(static_cast<double>(buffer.getSample(channel, sample)));
            peak = std::max(peak, x);
            sum += x * x;
            ++count;
        }
    }
    const auto rms = std::sqrt(sum / static_cast<double>(std::max(1, count)));
    return gainToDb(peak / std::max(1.0e-12, rms));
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
    bool hasPrevious = false;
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
} // namespace

int main()
{
    using supervox::ai::CleanupProfile;

    const auto streamerNoise = makeNoiseOnly(-41.0, 7.0);
    const auto streamerVoice = makeVoiceNoise(-43.0, -25.0, 6.0);
    const auto musicExtremeVoice = makeVoiceNoise(-34.0, -25.0, 7.0);
    const auto cleanMusicVoice = makeVoiceNoise(-68.0, -25.0, 6.0);

    const auto streamerNoiseOut = render(streamerNoise, CleanupProfile::streamer, 64);
    const auto streamerVoiceOut = render(streamerVoice, CleanupProfile::streamer, 64);
    const auto musicExtremeOut = render(musicExtremeVoice, CleanupProfile::natural, 64);
    const auto cleanMusicOut = render(cleanMusicVoice, CleanupProfile::natural, 64);

    const auto streamerNoiseDelta = rmsDb(streamerNoiseOut, 4.0, 6.6) - rmsDb(streamerNoise, 4.0, 6.6);
    const auto streamerVoiceDelta = rmsDb(streamerVoiceOut, 0.75, 1.40) - rmsDb(streamerVoice, 0.75, 1.40);
    const auto streamerHighDelta = highBandDb(streamerVoiceOut, 0.75, 1.40) - highBandDb(streamerVoice, 0.75, 1.40);
    const auto streamerJump = std::max({ maxReductionJumpDb(streamerVoice, streamerVoiceOut, 0.75, 1.40, 0.050),
                                         maxReductionJumpDb(streamerVoice, streamerVoiceOut, 1.70, 2.25, 0.050),
                                         maxReductionJumpDb(streamerVoice, streamerVoiceOut, 5.35, 5.85, 0.050) });

    const auto musicNoiseDelta = rmsDb(musicExtremeOut, 5.35, 6.55) - rmsDb(musicExtremeVoice, 5.35, 6.55);
    const auto musicVoiceDelta = rmsDb(musicExtremeOut, 0.75, 1.40) - rmsDb(musicExtremeVoice, 0.75, 1.40);
    const auto musicHighDelta = highBandDb(musicExtremeOut, 0.75, 1.40) - highBandDb(musicExtremeVoice, 0.75, 1.40);
    const auto musicCrestDelta = crestDb(musicExtremeOut, 0.75, 1.40) - crestDb(musicExtremeVoice, 0.75, 1.40);
    const auto musicJump = std::max({ maxReductionJumpDb(musicExtremeVoice, musicExtremeOut, 0.75, 1.40, 0.050),
                                      maxReductionJumpDb(musicExtremeVoice, musicExtremeOut, 1.70, 2.25, 0.050),
                                      maxReductionJumpDb(musicExtremeVoice, musicExtremeOut, 5.35, 6.55, 0.050) });
    const auto cleanMusicDelta = rmsDb(cleanMusicOut, 0.75, 1.40) - rmsDb(cleanMusicVoice, 0.75, 1.40);
    const auto cleanHighDelta = highBandDb(cleanMusicOut, 0.75, 1.40) - highBandDb(cleanMusicVoice, 0.75, 1.40);

    bool lowBufferSafe = true;
    for (const auto blockSize : std::array<int, 3> { 32, 64, 128 })
    {
        const auto out = render(musicExtremeVoice, CleanupProfile::natural, blockSize);
        lowBufferSafe = lowBufferSafe && finiteBuffer(out);
    }

    const auto streamerNoiseReduced = streamerNoiseDelta < -2.60;
    const auto streamerVoicePreserved = streamerVoiceDelta > -0.50;
    const auto streamerNoBrightening = streamerHighDelta <= 0.05;
    const auto streamerSmooth = streamerJump < 0.95;

    const auto musicNoiseReduced = musicNoiseDelta < -1.00;
    const auto musicVoicePreserved = musicVoiceDelta > -0.75;
    const auto musicNoBrightening = musicHighDelta <= -0.02;
    const auto musicNoCompressionFeel = musicCrestDelta > -0.35;
    const auto musicSmooth = musicJump < 0.72;
    const auto cleanClose = std::abs(cleanMusicDelta) < 0.22 && cleanHighDelta <= 0.03;

    std::cout << std::fixed << std::setprecision(4)
              << "streamer_noise_delta_db=" << streamerNoiseDelta << "\n"
              << "streamer_voice_delta_db=" << streamerVoiceDelta << "\n"
              << "streamer_high_delta_db=" << streamerHighDelta << "\n"
              << "streamer_reduction_jump_db=" << streamerJump << "\n"
              << "music_noise_delta_db=" << musicNoiseDelta << "\n"
              << "music_voice_delta_db=" << musicVoiceDelta << "\n"
              << "music_high_delta_db=" << musicHighDelta << "\n"
              << "music_crest_delta_db=" << musicCrestDelta << "\n"
              << "music_reduction_jump_db=" << musicJump << "\n"
              << "clean_music_delta_db=" << cleanMusicDelta << "\n"
              << "clean_high_delta_db=" << cleanHighDelta << "\n"
              << "low_buffer_safe=" << lowBufferSafe << "\n";

    const auto pass = streamerNoiseReduced
        && streamerVoicePreserved
        && streamerNoBrightening
        && streamerSmooth
        && musicNoiseReduced
        && musicVoicePreserved
        && musicNoBrightening
        && musicNoCompressionFeel
        && musicSmooth
        && cleanClose
        && lowBufferSafe;

    std::cout << "v2_a2_ai_denoise_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
