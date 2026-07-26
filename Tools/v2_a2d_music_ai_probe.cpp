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
    auto x = static_cast<unsigned int>(sample) * 22695477u + 1u;
    x ^= x >> 9;
    return (static_cast<double>(x & 0xffffu) / 32768.0) - 1.0;
}

double roomNoise(double noiseDb, int sample)
{
    const auto t = static_cast<double>(sample) / sampleRate;
    return dbToGain(noiseDb)
        * (0.30 * std::sin(2.0 * pi * 76.0 * t)
           + 0.20 * std::sin(2.0 * pi * 1180.0 * t)
           + 0.16 * std::sin(2.0 * pi * 4100.0 * t)
           + 0.24 * deterministicNoise(sample));
}

double vocalEnvelope(double t)
{
    if (t >= 0.42 && t < 0.56)
        return (t - 0.42) / 0.14;
    if (t >= 0.56 && t < 1.48)
        return 1.0;
    if (t >= 1.48 && t < 2.32)
        return std::exp(-(t - 1.48) / 0.62);
    if (t >= 3.18 && t < 3.34)
        return 0.82 * (t - 3.18) / 0.16;
    if (t >= 3.34 && t < 4.50)
        return 0.82;
    if (t >= 4.50 && t < 5.52)
        return 0.82 * std::exp(-(t - 4.50) / 0.70);
    if (t >= 6.16 && t < 6.34)
        return 0.76 * (t - 6.16) / 0.18;
    if (t >= 6.34 && t < 7.56)
        return 0.76;
    if (t >= 7.56 && t < 8.36)
        return 0.76 * std::exp(-(t - 7.56) / 0.68);
    return 0.0;
}

juce::AudioBuffer<float> makeMusicProbe(double noiseDb, double hissDb, bool includeSibilance)
{
    const int sampleCount = static_cast<int>(9.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto env = vocalEnvelope(t);
        const auto voice = env * dbToGain(-25.0)
            * (std::sin(2.0 * pi * 182.0 * t)
               + 0.34 * std::sin(2.0 * pi * 364.0 * t)
               + 0.20 * std::sin(2.0 * pi * 2480.0 * t)
               + 0.12 * std::sin(2.0 * pi * 4300.0 * t)
               + 0.030 * std::sin(2.0 * pi * 12200.0 * t));

        const auto onset = ((t >= 0.42 && t < 0.62) || (t >= 3.18 && t < 3.42) || (t >= 6.16 && t < 6.42))
            ? dbToGain(-35.0) * std::sin(2.0 * pi * 5200.0 * t) * std::exp(-std::fmod(std::max(0.0, t - 0.42), 2.76) / 0.055)
            : 0.0;
        const auto breathAir = (t >= 2.50 && t < 2.86)
            ? dbToGain(-47.0) * std::sin(2.0 * pi * 11200.0 * t) * (1.0 - (t - 2.50) / 0.36)
            : 0.0;
        const auto sibilance = includeSibilance && ((t >= 0.96 && t < 1.10) || (t >= 3.58 && t < 3.70))
            ? dbToGain(-33.0)
                * (0.70 * std::sin(2.0 * pi * 6400.0 * t)
                   + 0.42 * std::sin(2.0 * pi * 7800.0 * t))
                * std::sin(pi * std::min(1.0, std::max(0.0, (t - (t < 2.0 ? 0.96 : 3.58)) / 0.14)))
            : 0.0;
        const auto hiss = dbToGain(hissDb)
            * (0.55 * std::sin(2.0 * pi * 10300.0 * t)
               + 0.35 * deterministicNoise(sample + 911));
        const auto value = static_cast<float>(voice + onset + breathAir + sibilance + roomNoise(noiseDb, sample) + hiss);

        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }

    return buffer;
}

struct RenderResult
{
    juce::AudioBuffer<float> audio;
    float highCutHz = 16500.0f;
};

RenderResult renderAi(const juce::AudioBuffer<float>& input,
                      supervox::ai::CleanupProfile profile,
                      int blockSize)
{
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();

    RenderResult result { juce::AudioBuffer<float>(channels, input.getNumSamples()), 16500.0f };
    juce::AudioBuffer<float> block(channels, blockSize);
    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);
        ai.process(block, false, profile);
        for (int channel = 0; channel < channels; ++channel)
            result.audio.copyFrom(channel, pos, block, channel, 0, n);
    }

    result.highCutHz = ai.getAdaptiveHighCutDebugHz();
    return result;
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

double bandRmsDb(const juce::AudioBuffer<float>& buffer, double lowHz, double highHz, double startSeconds, double endSeconds)
{
    const auto start = std::max(0, static_cast<int>(startSeconds * sampleRate));
    const auto end = std::min(buffer.getNumSamples(), static_cast<int>(endSeconds * sampleRate));
    const auto lowCoeff = 1.0 - std::exp(-2.0 * pi * lowHz / sampleRate);
    const auto highCoeff = highHz >= sampleRate * 0.49 ? 0.0 : 1.0 - std::exp(-2.0 * pi * highHz / sampleRate);
    double sum = 0.0;
    int count = 0;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        double lowZ = 0.0;
        double highZ = 0.0;
        for (int sample = 0; sample < end; ++sample)
        {
            const auto x = static_cast<double>(buffer.getSample(channel, sample));
            lowZ += lowCoeff * (x - lowZ);
            if (highHz < sampleRate * 0.49)
                highZ += highCoeff * (x - highZ);

            if (sample >= start)
            {
                const auto band = highHz >= sampleRate * 0.49 ? x - lowZ : highZ - lowZ;
                sum += band * band;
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

    const auto cleanMusic = makeMusicProbe(-72.0, -78.0, true);
    const auto noisyMusic = makeMusicProbe(-34.0, -42.0, true);
    const auto streamerNoise = makeMusicProbe(-41.0, -58.0, false);

    const auto cleanOut = renderAi(cleanMusic, CleanupProfile::natural, 64);
    const auto noisyOut = renderAi(noisyMusic, CleanupProfile::natural, 64);
    const auto streamerOut = renderAi(streamerNoise, CleanupProfile::streamer, 64);

    const auto cleanVoiceDelta = rmsDb(cleanOut.audio, 1.18, 1.44) - rmsDb(cleanMusic, 1.18, 1.44);
    const auto cleanAirDelta = bandRmsDb(cleanOut.audio, 10000.0, 20000.0, 1.18, 1.44) - bandRmsDb(cleanMusic, 10000.0, 20000.0, 1.18, 1.44);
    const auto cleanUpperMidDelta = bandRmsDb(cleanOut.audio, 2200.0, 5200.0, 1.18, 1.44) - bandRmsDb(cleanMusic, 2200.0, 5200.0, 1.18, 1.44);

    const auto noisyVoiceDelta = rmsDb(noisyOut.audio, 0.70, 1.38) - rmsDb(noisyMusic, 0.70, 1.38);
    const auto noisyAirDelta = bandRmsDb(noisyOut.audio, 10000.0, 20000.0, 6.44, 7.34) - bandRmsDb(noisyMusic, 10000.0, 20000.0, 6.44, 7.34);
    const auto noisyUpperMidDelta = bandRmsDb(noisyOut.audio, 2200.0, 5200.0, 6.44, 7.34) - bandRmsDb(noisyMusic, 2200.0, 5200.0, 6.44, 7.34);
    const auto noisyTailDelta = rmsDb(noisyOut.audio, 1.62, 2.24) - rmsDb(noisyMusic, 1.62, 2.24);
    const auto noisyCrestDelta = crestDb(noisyOut.audio, 0.70, 1.38) - crestDb(noisyMusic, 0.70, 1.38);
    const auto noisyGapDelta = rmsDb(noisyOut.audio, 2.46, 3.02) - rmsDb(noisyMusic, 2.46, 3.02);
    const auto noisyFundamentalDelta = projectionDb(noisyOut.audio, 182.0, 0.70, 1.38)
        - projectionDb(noisyMusic, 182.0, 0.70, 1.38);
    const auto noisyClarityDelta = projectionDb(noisyOut.audio, 2480.0, 0.70, 1.38)
        - projectionDb(noisyMusic, 2480.0, 0.70, 1.38);
    const auto noisyPresenceDelta = projectionDb(noisyOut.audio, 4300.0, 0.70, 1.38)
        - projectionDb(noisyMusic, 4300.0, 0.70, 1.38);
    const auto noisyAirHarmonicDelta = projectionDb(noisyOut.audio, 12200.0, 1.18, 1.44)
        - projectionDb(noisyMusic, 12200.0, 1.18, 1.44);
    const auto noisyTailFundamentalDelta = projectionDb(noisyOut.audio, 182.0, 1.62, 2.24)
        - projectionDb(noisyMusic, 182.0, 1.62, 2.24);

    const auto sibilanceBandDelta = bandRmsDb(noisyOut.audio, 5600.0, 9000.0, 0.965, 1.095) - bandRmsDb(noisyMusic, 5600.0, 9000.0, 0.965, 1.095);
    const auto sibilanceFullDelta = rmsDb(noisyOut.audio, 0.965, 1.095) - rmsDb(noisyMusic, 0.965, 1.095);
    const auto airOutsideSibilanceDelta = bandRmsDb(noisyOut.audio, 10000.0, 20000.0, 1.18, 1.44) - bandRmsDb(noisyMusic, 10000.0, 20000.0, 1.18, 1.44);

    const auto streamerNoiseDelta = rmsDb(streamerOut.audio, 2.46, 3.02) - rmsDb(streamerNoise, 2.46, 3.02);
    const auto streamerVoiceDelta = rmsDb(streamerOut.audio, 0.70, 1.38) - rmsDb(streamerNoise, 0.70, 1.38);

    auto lowBufferSafe = true;
    for (const auto blockSize : std::array<int, 3> { 32, 64, 128 })
        lowBufferSafe = lowBufferSafe && finiteBuffer(renderAi(noisyMusic, CleanupProfile::natural, blockSize).audio);

    const auto musicHighCutPass = noisyOut.highCutHz >= 14500.0f
        && noisyOut.highCutHz <= 16550.0f;
    const auto cleanMusicPass = cleanVoiceDelta > -0.25
        && cleanAirDelta > -0.70
        && cleanUpperMidDelta > -0.45;
    const auto noisyMusicPass = noisyVoiceDelta > -0.35
        && noisyFundamentalDelta > -0.45
        && noisyClarityDelta > -0.80
        && noisyPresenceDelta > -1.00
        && noisyAirHarmonicDelta > -3.10
        && noisyTailFundamentalDelta > -3.10
        && noisyCrestDelta > -0.40
        && noisyGapDelta < -24.0;
    const auto sibilancePass = sibilanceBandDelta < -0.55
        && sibilanceFullDelta > -0.45
        && noisyAirHarmonicDelta > -3.10;
    const auto streamerPass = streamerNoiseDelta < -2.80
        && streamerVoiceDelta > -0.70;

    std::cout << std::fixed << std::setprecision(4)
              << "music_high_cut_hz=" << noisyOut.highCutHz << "\n"
              << "clean_music_voice_delta_db=" << cleanVoiceDelta << "\n"
              << "clean_music_air_delta_db=" << cleanAirDelta << "\n"
              << "clean_music_upper_mid_delta_db=" << cleanUpperMidDelta << "\n"
              << "noisy_music_voice_delta_db=" << noisyVoiceDelta << "\n"
              << "noisy_music_air_delta_db=" << noisyAirDelta << "\n"
              << "noisy_music_upper_mid_delta_db=" << noisyUpperMidDelta << "\n"
              << "noisy_music_tail_delta_db=" << noisyTailDelta << "\n"
              << "noisy_music_crest_delta_db=" << noisyCrestDelta << "\n"
              << "noisy_music_gap_delta_db=" << noisyGapDelta << "\n"
              << "noisy_music_fundamental_delta_db=" << noisyFundamentalDelta << "\n"
              << "noisy_music_clarity_harmonic_delta_db=" << noisyClarityDelta << "\n"
              << "noisy_music_presence_harmonic_delta_db=" << noisyPresenceDelta << "\n"
              << "noisy_music_air_harmonic_delta_db=" << noisyAirHarmonicDelta << "\n"
              << "noisy_music_tail_fundamental_delta_db=" << noisyTailFundamentalDelta << "\n"
              << "sibilance_band_delta_db=" << sibilanceBandDelta << "\n"
              << "sibilance_full_delta_db=" << sibilanceFullDelta << "\n"
              << "air_outside_sibilance_delta_db=" << airOutsideSibilanceDelta << "\n"
              << "streamer_noise_delta_db=" << streamerNoiseDelta << "\n"
              << "streamer_voice_delta_db=" << streamerVoiceDelta << "\n"
              << "low_buffer_safe=" << lowBufferSafe << "\n"
              << "music_high_cut_pass=" << musicHighCutPass << "\n"
              << "clean_music_pass=" << cleanMusicPass << "\n"
              << "noisy_music_pass=" << noisyMusicPass << "\n"
              << "sibilance_pass=" << sibilancePass << "\n"
              << "streamer_pass=" << streamerPass << "\n";

    const auto pass = musicHighCutPass
        && cleanMusicPass
        && noisyMusicPass
        && sibilancePass
        && streamerPass
        && lowBufferSafe;
    std::cout << "v2_a2d_music_ai_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
