#include "AI/AiFrontend.h"
#include "DSP/SuperDSPBase.h"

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
    x ^= x >> 10;
    return (static_cast<double>(x & 0xffffu) / 32768.0) - 1.0;
}

double envelope(double t)
{
    if (t >= 0.35 && t < 0.50)
        return (t - 0.35) / 0.15;
    if (t >= 0.50 && t < 1.65)
        return 1.0;
    if (t >= 1.65 && t < 2.40)
        return std::exp(-(t - 1.65) / 0.52);
    if (t >= 3.10 && t < 3.26)
        return 0.86 * (t - 3.10) / 0.16;
    if (t >= 3.26 && t < 4.42)
        return 0.86;
    if (t >= 4.42 && t < 5.40)
        return 0.86 * std::exp(-(t - 4.42) / 0.64);
    return 0.0;
}

juce::AudioBuffer<float> makeAirProbe()
{
    const int sampleCount = static_cast<int>(6.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto env = envelope(t);
        const auto voice = env * dbToGain(-25.0)
            * (std::sin(2.0 * pi * 155.0 * t)
               + 0.42 * std::sin(2.0 * pi * 310.0 * t)
               + 0.25 * std::sin(2.0 * pi * 930.0 * t)
               + 0.14 * std::sin(2.0 * pi * 2450.0 * t)
               + 0.045 * std::sin(2.0 * pi * 11800.0 * t)
               + 0.030 * std::sin(2.0 * pi * 15200.0 * t));
        const auto sibilance = ((t >= 0.82 && t < 0.93) || (t >= 3.58 && t < 3.70))
            ? dbToGain(-35.0)
                * (0.72 * std::sin(2.0 * pi * 6450.0 * t)
                   + 0.52 * std::sin(2.0 * pi * 7900.0 * t))
            : 0.0;
        const auto breathAir = (t >= 1.18 && t < 1.52)
            ? dbToGain(-52.0) * (0.70 * std::sin(2.0 * pi * 12400.0 * t)
                                 + 0.48 * std::sin(2.0 * pi * 15800.0 * t))
            : 0.0;
        const auto hiss = dbToGain(-68.0) * deterministicNoise(sample + 719);
        const auto value = static_cast<float>(voice + sibilance + breathAir + hiss);
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }

    return buffer;
}

juce::AudioBuffer<float> makeMusicAiProbe(double noiseDb)
{
    const int sampleCount = static_cast<int>(6.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto env = envelope(t);
        const auto voice = env * dbToGain(-25.0)
            * (std::sin(2.0 * pi * 182.0 * t)
               + 0.34 * std::sin(2.0 * pi * 364.0 * t)
               + 0.20 * std::sin(2.0 * pi * 2480.0 * t)
               + 0.10 * std::sin(2.0 * pi * 4300.0 * t)
               + 0.045 * std::sin(2.0 * pi * 12200.0 * t));
        const auto sibilance = ((t >= 0.96 && t < 1.10) || (t >= 3.58 && t < 3.70))
            ? dbToGain(-34.0)
                * (0.70 * std::sin(2.0 * pi * 6400.0 * t)
                   + 0.42 * std::sin(2.0 * pi * 7800.0 * t))
            : 0.0;
        const auto noise = dbToGain(noiseDb)
            * (0.28 * std::sin(2.0 * pi * 86.0 * t)
               + 0.19 * std::sin(2.0 * pi * 1140.0 * t)
               + 0.15 * std::sin(2.0 * pi * 4100.0 * t)
               + 0.13 * std::sin(2.0 * pi * 8700.0 * t)
               + 0.18 * deterministicNoise(sample + 431));
        const auto value = static_cast<float>(voice + sibilance + noise);
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }

    return buffer;
}

juce::AudioBuffer<float> makeTransientProbe()
{
    const int sampleCount = static_cast<int>(3.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        auto env = 0.0;
        if (t >= 0.82 && t < 0.90)
            env = std::exp(-(t - 0.82) / 0.014);
        else if (t >= 1.62 && t < 1.76)
            env = 0.68 * std::exp(-(t - 1.62) / 0.026);

        const auto transient = env * dbToGain(-22.0)
            * (std::sin(2.0 * pi * 1800.0 * t)
               + 0.46 * std::sin(2.0 * pi * 3200.0 * t)
               + 0.22 * std::sin(2.0 * pi * 4700.0 * t)
               + 0.060 * std::sin(2.0 * pi * 11800.0 * t));
        const auto value = static_cast<float>(transient);
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }

    return buffer;
}

supervox::dsp::RealtimeState airState(float airMix)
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

juce::AudioBuffer<float> renderDsp(const juce::AudioBuffer<float>& input,
                                   const supervox::dsp::RealtimeState& state,
                                   int blockSize)
{
    supervox::dsp::SuperDSPBase dsp;
    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(blockSize), channels };
    dsp.prepare(spec);
    dsp.reset();

    juce::AudioBuffer<float> output(channels, input.getNumSamples());
    juce::AudioBuffer<float> block(channels, blockSize);
    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);
        dsp.process(block, state);
        for (int channel = 0; channel < channels; ++channel)
            output.copyFrom(channel, pos, block, channel, 0, n);
    }
    return output;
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
    const auto airInput = makeAirProbe();
    const auto air0 = renderDsp(airInput, airState(0.0f), 64);
    const auto air25 = renderDsp(airInput, airState(0.25f), 64);
    const auto air50 = renderDsp(airInput, airState(0.50f), 64);
    const auto air75 = renderDsp(airInput, airState(0.75f), 64);
    const auto air100 = renderDsp(airInput, airState(1.0f), 64);

    const auto air25High = bandRmsDb(air25, 10000.0, 18000.0, 1.18, 1.52) - bandRmsDb(air0, 10000.0, 18000.0, 1.18, 1.52);
    const auto air50High = bandRmsDb(air50, 10000.0, 18000.0, 1.18, 1.52) - bandRmsDb(air0, 10000.0, 18000.0, 1.18, 1.52);
    const auto air75High = bandRmsDb(air75, 10000.0, 18000.0, 1.18, 1.52) - bandRmsDb(air0, 10000.0, 18000.0, 1.18, 1.52);
    const auto air100High = bandRmsDb(air100, 10000.0, 18000.0, 1.18, 1.52) - bandRmsDb(air0, 10000.0, 18000.0, 1.18, 1.52);
    const auto air100Ultra = bandRmsDb(air100, 12000.0, 19000.0, 1.18, 1.52) - bandRmsDb(air0, 12000.0, 19000.0, 1.18, 1.52);
    const auto air50MidAir = bandRmsDb(air50, 3600.0, 6200.0, 0.62, 1.40) - bandRmsDb(air0, 3600.0, 6200.0, 0.62, 1.40);
    const auto air100MidAir = bandRmsDb(air100, 3600.0, 6200.0, 0.62, 1.40) - bandRmsDb(air0, 3600.0, 6200.0, 0.62, 1.40);
    const auto air100Body = bandRmsDb(air100, 140.0, 700.0, 0.62, 1.40) - bandRmsDb(air0, 140.0, 700.0, 0.62, 1.40);
    const auto air100Mid = bandRmsDb(air100, 800.0, 3600.0, 0.62, 1.40) - bandRmsDb(air0, 800.0, 3600.0, 0.62, 1.40);
    const auto air100Sibilance = bandRmsDb(air100, 5500.0, 9500.0, 0.82, 0.93) - bandRmsDb(air0, 5500.0, 9500.0, 0.82, 0.93);
    const auto air0Neutral = rmsDb(air0, 0.62, 1.40) - rmsDb(airInput, 0.62, 1.40);
    const auto transientInput = makeTransientProbe();
    const auto transient0 = renderDsp(transientInput, airState(0.0f), 64);
    const auto transient100 = renderDsp(transientInput, airState(1.0f), 64);
    const auto transientFullDelta = rmsDb(transient100, 0.82, 0.90) - rmsDb(transient0, 0.82, 0.90);
    const auto transientPresenceDelta = bandRmsDb(transient100, 1800.0, 5000.0, 0.82, 0.90) - bandRmsDb(transient0, 1800.0, 5000.0, 0.82, 0.90);
    const auto postTransientClampDelta = rmsDb(transient100, 0.94, 1.08) - rmsDb(transient0, 0.94, 1.08);

    const auto cleanMusic = makeMusicAiProbe(-74.0);
    const auto noisyMusic = makeMusicAiProbe(-36.0);
    const auto cleanMusicOut = renderAi(cleanMusic, supervox::ai::CleanupProfile::natural, 64);
    const auto noisyMusicOut = renderAi(noisyMusic, supervox::ai::CleanupProfile::natural, 64);
    const auto cleanMusicAirDelta = bandRmsDb(cleanMusicOut, 10000.0, 20000.0, 1.18, 1.52) - bandRmsDb(cleanMusic, 10000.0, 20000.0, 1.18, 1.52);
    const auto cleanMusicVoiceDelta = rmsDb(cleanMusicOut, 1.18, 1.52) - rmsDb(cleanMusic, 1.18, 1.52);
    const auto noisyMusicNoiseDelta = rmsDb(noisyMusicOut, 5.50, 5.90) - rmsDb(noisyMusic, 5.50, 5.90);
    const auto noisyMusicAirDelta = bandRmsDb(noisyMusicOut, 10000.0, 20000.0, 1.18, 1.52) - bandRmsDb(noisyMusic, 10000.0, 20000.0, 1.18, 1.52);

    bool lowBufferSafe = true;
    for (const auto blockSize : std::array<int, 3> { 32, 64, 128 })
    {
        lowBufferSafe = lowBufferSafe && finiteBuffer(renderDsp(airInput, airState(1.0f), blockSize));
        lowBufferSafe = lowBufferSafe && finiteBuffer(renderAi(cleanMusic, supervox::ai::CleanupProfile::natural, blockSize));
    }

    const auto airResponsePass = air0Neutral > -0.35
        && air25High > 0.35
        && air50High > 2.00
        && air75High > 4.20
        && air100High > 6.40
        && air100Ultra > 6.20
        && air50MidAir > 0.20
        && air100MidAir > 0.55
        && air100MidAir < 3.80
        && air100Body > -0.18
        && air100Mid > -0.22;
    const auto hiddenDeEssPass = air100Sibilance < 3.30
        && (air100High - air100Sibilance) > 3.00
        && transientFullDelta > -0.18
        && transientPresenceDelta > -0.25
        && postTransientClampDelta > -0.20;
    const auto musicAiPass = cleanMusicAirDelta > -0.060
        && cleanMusicVoiceDelta > -0.12
        && noisyMusicNoiseDelta < -0.85
        && noisyMusicAirDelta > -0.21;

    std::cout << std::fixed << std::setprecision(4)
              << "air0_neutral_delta_db=" << air0Neutral << "\n"
              << "air25_high_delta_db=" << air25High << "\n"
              << "air50_high_delta_db=" << air50High << "\n"
              << "air75_high_delta_db=" << air75High << "\n"
              << "air100_high_delta_db=" << air100High << "\n"
              << "air100_ultra_delta_db=" << air100Ultra << "\n"
              << "air50_mid_air_delta_db=" << air50MidAir << "\n"
              << "air100_mid_air_delta_db=" << air100MidAir << "\n"
              << "air100_body_delta_db=" << air100Body << "\n"
              << "air100_mid_delta_db=" << air100Mid << "\n"
              << "air100_sibilance_delta_db=" << air100Sibilance << "\n"
              << "air100_air_over_sibilance_db=" << (air100High - air100Sibilance) << "\n"
              << "transient_full_delta_db=" << transientFullDelta << "\n"
              << "transient_presence_delta_db=" << transientPresenceDelta << "\n"
              << "post_transient_clamp_delta_db=" << postTransientClampDelta << "\n"
              << "clean_music_air_delta_db=" << cleanMusicAirDelta << "\n"
              << "clean_music_voice_delta_db=" << cleanMusicVoiceDelta << "\n"
              << "noisy_music_noise_delta_db=" << noisyMusicNoiseDelta << "\n"
              << "noisy_music_air_delta_db=" << noisyMusicAirDelta << "\n"
              << "low_buffer_safe=" << lowBufferSafe << "\n"
              << "air_response_pass=" << airResponsePass << "\n"
              << "hidden_deess_pass=" << hiddenDeEssPass << "\n"
              << "music_ai_pass=" << musicAiPass << "\n";

    const auto pass = airResponsePass && hiddenDeEssPass && musicAiPass && lowBufferSafe;
    std::cout << "v2_a2f_air_blackbox_deess_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
