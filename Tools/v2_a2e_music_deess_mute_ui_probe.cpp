#include "AI/AiFrontend.h"
#include "Parameters/SuperVoxParameters.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"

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
    x ^= x >> 10;
    return (static_cast<double>(x & 0xffffu) / 32768.0) - 1.0;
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

double musicEnvelope(double t)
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
    return 0.0;
}

double streamerEnvelope(double t)
{
    if (t >= 0.40 && t < 0.52)
        return (t - 0.40) / 0.12;
    if (t >= 0.52 && t < 1.42)
        return 1.0;
    if (t >= 1.42 && t < 2.16)
        return std::exp(-(t - 1.42) / 0.55);
    if (t >= 3.05 && t < 3.17)
        return 0.76 * (t - 3.05) / 0.12;
    if (t >= 3.17 && t < 4.10)
        return 0.76;
    if (t >= 4.10 && t < 4.86)
        return 0.76 * std::exp(-(t - 4.10) / 0.58);
    return 0.0;
}

double roomNoise(double noiseDb, int sample)
{
    const auto t = static_cast<double>(sample) / sampleRate;
    return dbToGain(noiseDb)
        * (0.32 * std::sin(2.0 * pi * 76.0 * t)
           + 0.20 * std::sin(2.0 * pi * 1060.0 * t)
           + 0.18 * std::sin(2.0 * pi * 3900.0 * t)
           + 0.16 * std::sin(2.0 * pi * 8400.0 * t)
           + 0.20 * deterministicNoise(sample));
}

juce::AudioBuffer<float> makeMusicProbe(double noiseDb, double hissDb, bool includeSibilance)
{
    const int sampleCount = static_cast<int>(6.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto env = musicEnvelope(t);
        const auto voice = env * dbToGain(-25.0)
            * (std::sin(2.0 * pi * 182.0 * t)
               + 0.34 * std::sin(2.0 * pi * 364.0 * t)
               + 0.20 * std::sin(2.0 * pi * 2480.0 * t)
               + 0.12 * std::sin(2.0 * pi * 4300.0 * t)
               + 0.030 * std::sin(2.0 * pi * 12200.0 * t));
        const auto sibilance = includeSibilance && ((t >= 0.96 && t < 1.10) || (t >= 3.58 && t < 3.70))
            ? dbToGain(-33.0)
                * (0.70 * std::sin(2.0 * pi * 6400.0 * t)
                   + 0.42 * std::sin(2.0 * pi * 7800.0 * t))
                * std::sin(pi * std::min(1.0, std::max(0.0, (t - (t < 2.0 ? 0.96 : 3.58)) / 0.14)))
            : 0.0;
        const auto air = env * dbToGain(-58.0) * std::sin(2.0 * pi * 11800.0 * t);
        const auto hiss = dbToGain(hissDb)
            * (0.55 * std::sin(2.0 * pi * 10300.0 * t)
               + 0.35 * deterministicNoise(sample + 911));
        const auto value = static_cast<float>(voice + sibilance + air + roomNoise(noiseDb, sample) + hiss);
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }

    return buffer;
}

juce::AudioBuffer<float> makeStreamerProbe(double noiseDb, bool noisy)
{
    const int sampleCount = static_cast<int>(6.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto env = streamerEnvelope(t);
        const auto voice = env * dbToGain(-25.0)
            * (std::sin(2.0 * pi * 155.0 * t)
               + 0.42 * std::sin(2.0 * pi * 310.0 * t)
               + 0.24 * std::sin(2.0 * pi * 930.0 * t)
               + 0.13 * std::sin(2.0 * pi * 2450.0 * t)
               + 0.050 * std::sin(2.0 * pi * 10800.0 * t));
        const auto consonant = ((t >= 0.73 && t < 0.82) || (t >= 3.56 && t < 3.66))
            ? dbToGain(-39.0) * std::sin(2.0 * pi * 6400.0 * t)
            : 0.0;
        const auto noise = noisy ? roomNoise(noiseDb, sample) : roomNoise(-74.0, sample);
        const auto value = static_cast<float>(voice + consonant + noise);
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

juce::Button* findButtonByName(juce::Component& root, const juce::String& name)
{
    if (root.getName() == name)
        return dynamic_cast<juce::Button*>(&root);

    for (int i = 0; i < root.getNumChildComponents(); ++i)
        if (auto* found = findButtonByName(*root.getChildComponent(i), name))
            return found;

    return nullptr;
}
} // namespace

int main()
{
    using supervox::ai::CleanupProfile;
    juce::ScopedJuceInitialiser_GUI gui;

    const auto noisyMusic = makeMusicProbe(-34.0, -42.0, true);
    const auto cleanMusic = makeMusicProbe(-72.0, -78.0, true);
    const auto cleanStreamer = makeStreamerProbe(-74.0, false);
    const auto noisyStreamer = makeStreamerProbe(-40.0, true);

    const auto noisyMusicOut = renderAi(noisyMusic, CleanupProfile::natural, 64);
    const auto cleanMusicOut = renderAi(cleanMusic, CleanupProfile::natural, 64);
    const auto lowLatencyOut = renderAi(noisyMusic, CleanupProfile::lowLatency, 32);
    const auto cleanStreamerOut = renderAi(cleanStreamer, CleanupProfile::streamer, 64);
    const auto noisyStreamerOut = renderAi(noisyStreamer, CleanupProfile::streamer, 64);

    const auto musicSibilanceBandDelta = bandRmsDb(noisyMusicOut, 5600.0, 9000.0, 0.965, 1.095) - bandRmsDb(noisyMusic, 5600.0, 9000.0, 0.965, 1.095);
    const auto musicSibilanceFullDelta = rmsDb(noisyMusicOut, 0.965, 1.095) - rmsDb(noisyMusic, 0.965, 1.095);
    const auto musicAirOutsideDelta = bandRmsDb(noisyMusicOut, 10000.0, 20000.0, 1.18, 1.44) - bandRmsDb(noisyMusic, 10000.0, 20000.0, 1.18, 1.44);
    const auto cleanMusicAirDelta = bandRmsDb(cleanMusicOut, 10000.0, 20000.0, 1.18, 1.44) - bandRmsDb(cleanMusic, 10000.0, 20000.0, 1.18, 1.44);
    const auto cleanMusicVoiceDelta = rmsDb(cleanMusicOut, 1.18, 1.44) - rmsDb(cleanMusic, 1.18, 1.44);

    const auto lowLatencySibilanceBandDelta = bandRmsDb(lowLatencyOut, 5600.0, 9000.0, 0.965, 1.095) - bandRmsDb(noisyMusic, 5600.0, 9000.0, 0.965, 1.095);
    const auto lowLatencyFullDelta = rmsDb(lowLatencyOut, 0.965, 1.095) - rmsDb(noisyMusic, 0.965, 1.095);
    const auto lowLatencyAirOutsideDelta = bandRmsDb(lowLatencyOut, 10000.0, 20000.0, 1.18, 1.44) - bandRmsDb(noisyMusic, 10000.0, 20000.0, 1.18, 1.44);

    const auto cleanStreamerVoiceDelta = rmsDb(cleanStreamerOut, 0.62, 1.25) - rmsDb(cleanStreamer, 0.62, 1.25);
    const auto cleanStreamerBodyDelta = bandRmsDb(cleanStreamerOut, 120.0, 650.0, 0.62, 1.25) - bandRmsDb(cleanStreamer, 120.0, 650.0, 0.62, 1.25);
    const auto cleanStreamerMidDelta = bandRmsDb(cleanStreamerOut, 800.0, 3600.0, 0.62, 1.25) - bandRmsDb(cleanStreamer, 800.0, 3600.0, 0.62, 1.25);
    const auto cleanStreamerAirDelta = bandRmsDb(cleanStreamerOut, 10000.0, 20000.0, 0.62, 1.25) - bandRmsDb(cleanStreamer, 10000.0, 20000.0, 0.62, 1.25);
    const auto noisyStreamerNoiseDelta = rmsDb(noisyStreamerOut, 5.30, 5.90) - rmsDb(noisyStreamer, 5.30, 5.90);
    const auto noisyStreamerBodyDelta = bandRmsDb(noisyStreamerOut, 120.0, 650.0, 0.62, 1.25) - bandRmsDb(noisyStreamer, 120.0, 650.0, 0.62, 1.25);
    const auto streamerJump = maxReductionJumpDb(noisyStreamer, noisyStreamerOut, 0.62, 2.10, 0.050);

    auto lowBufferSafe = true;
    for (const auto blockSize : std::array<int, 3> { 32, 64, 128 })
    {
        lowBufferSafe = lowBufferSafe && finiteBuffer(renderAi(noisyMusic, CleanupProfile::natural, blockSize));
        lowBufferSafe = lowBufferSafe && finiteBuffer(renderAi(noisyMusic, CleanupProfile::lowLatency, blockSize));
        lowBufferSafe = lowBufferSafe && finiteBuffer(renderAi(noisyStreamer, CleanupProfile::streamer, blockSize));
    }

    SuperVoxAudioProcessor processor;
    processor.prepareToPlay(sampleRate, 512);
    SuperVoxAudioProcessorEditor editor(processor);
    editor.setSize(1220, 700);
    editor.resized();
    auto* muteButton = findButtonByName(editor, "GLOBAL_MUTE_BUTTON");
    const auto muteButtonExists = muteButton != nullptr;
    const auto muteButtonTextOk = muteButtonExists
        && (muteButton->getButtonText().containsIgnoreCase("mute")
            || muteButton->getButtonText().containsChar(juce::juce_wchar { 0x9759 }));
    setParameter(processor.getApvts(), supervox::params::GLOBAL_INPUT_MUTE, 0.0f);
    if (muteButton != nullptr)
        muteButton->setToggleState(true, juce::sendNotificationSync);
    const auto buttonMutedValue = getParameter(processor.getApvts(), supervox::params::GLOBAL_INPUT_MUTE);
    if (muteButton != nullptr)
        muteButton->setToggleState(false, juce::sendNotificationSync);
    const auto buttonUnmutedValue = getParameter(processor.getApvts(), supervox::params::GLOBAL_INPUT_MUTE);

    setParameter(processor.getApvts(), supervox::params::GLOBAL_INPUT_MUTE, 0.0f);
    const auto unmuted = renderProcessorBlock(processor);
    const auto unmutedOut = rms(unmuted);
    const auto unmutedInMeter = processor.getInputMeterDb();
    setParameter(processor.getApvts(), supervox::params::GLOBAL_INPUT_MUTE, 1.0f);
    auto muted = renderProcessorBlock(processor);
    for (int i = 0; i < 28; ++i)
        muted = renderProcessorBlock(processor);
    const auto mutedOut = rms(muted);
    const auto mutedInMeter = processor.getInputMeterDb();
    const auto mutedOutMeter = processor.getOutputMeterDb();
    setParameter(processor.getApvts(), supervox::params::GLOBAL_INPUT_MUTE, 0.0f);
    auto restored = renderProcessorBlock(processor);
    for (int i = 0; i < 28; ++i)
        restored = renderProcessorBlock(processor);
    const auto restoredOut = rms(restored);

    const auto musicDeEssPass = musicSibilanceBandDelta < -0.590
        && musicSibilanceFullDelta > -0.48
        && musicAirOutsideDelta > -0.19
        && cleanMusicAirDelta > -0.10
        && cleanMusicVoiceDelta > -0.18;
    const auto lowLatencyDeEssPass = lowLatencySibilanceBandDelta < -0.32
        && lowLatencyFullDelta > -0.70
        && lowLatencyAirOutsideDelta > -0.36;
    const auto streamerCleanPass = cleanStreamerVoiceDelta > -0.24
        && cleanStreamerBodyDelta > -0.18
        && cleanStreamerMidDelta > -0.16
        && cleanStreamerAirDelta > -0.42;
    const auto streamerNoisyPass = noisyStreamerNoiseDelta < -4.20
        && noisyStreamerBodyDelta > -0.70
        && streamerJump < 1.20;
    const auto muteUiPass = muteButtonExists
        && muteButtonTextOk
        && buttonMutedValue > 0.5f
        && buttonUnmutedValue < 0.5f;
    const auto muteAudioPass = unmutedOut > 1.0e-5
        && unmutedInMeter > -35.0f
        && mutedOut < 1.0e-6
        && mutedInMeter > -35.0f
        && mutedOutMeter < -80.0f
        && restoredOut > 1.0e-5;

    std::cout << std::fixed << std::setprecision(4)
              << "music_sibilance_band_delta_db=" << musicSibilanceBandDelta << "\n"
              << "music_sibilance_full_delta_db=" << musicSibilanceFullDelta << "\n"
              << "music_air_outside_sibilance_delta_db=" << musicAirOutsideDelta << "\n"
              << "clean_music_air_delta_db=" << cleanMusicAirDelta << "\n"
              << "clean_music_voice_delta_db=" << cleanMusicVoiceDelta << "\n"
              << "low_latency_sibilance_band_delta_db=" << lowLatencySibilanceBandDelta << "\n"
              << "low_latency_full_delta_db=" << lowLatencyFullDelta << "\n"
              << "low_latency_air_outside_delta_db=" << lowLatencyAirOutsideDelta << "\n"
              << "clean_streamer_voice_delta_db=" << cleanStreamerVoiceDelta << "\n"
              << "clean_streamer_body_delta_db=" << cleanStreamerBodyDelta << "\n"
              << "clean_streamer_mid_delta_db=" << cleanStreamerMidDelta << "\n"
              << "clean_streamer_air_delta_db=" << cleanStreamerAirDelta << "\n"
              << "noisy_streamer_noise_delta_db=" << noisyStreamerNoiseDelta << "\n"
              << "noisy_streamer_body_delta_db=" << noisyStreamerBodyDelta << "\n"
              << "streamer_reduction_jump_db=" << streamerJump << "\n"
              << "mute_button_exists=" << muteButtonExists << "\n"
              << "mute_button_text_ok=" << muteButtonTextOk << "\n"
              << "button_muted_value=" << buttonMutedValue << "\n"
              << "button_unmuted_value=" << buttonUnmutedValue << "\n"
              << "unmuted_out_rms=" << unmutedOut << "\n"
              << "unmuted_in_meter_db=" << unmutedInMeter << "\n"
              << "muted_out_rms=" << mutedOut << "\n"
              << "muted_in_meter_db=" << mutedInMeter << "\n"
              << "muted_out_meter_db=" << mutedOutMeter << "\n"
              << "restored_out_rms=" << restoredOut << "\n"
              << "low_buffer_safe=" << lowBufferSafe << "\n"
              << "music_deess_pass=" << musicDeEssPass << "\n"
              << "low_latency_deess_pass=" << lowLatencyDeEssPass << "\n"
              << "streamer_clean_pass=" << streamerCleanPass << "\n"
              << "streamer_noisy_pass=" << streamerNoisyPass << "\n"
              << "mute_ui_pass=" << muteUiPass << "\n"
              << "mute_audio_pass=" << muteAudioPass << "\n";

    const auto pass = musicDeEssPass
        && lowLatencyDeEssPass
        && streamerCleanPass
        && streamerNoisyPass
        && muteUiPass
        && muteAudioPass
        && lowBufferSafe;
    std::cout << "v2_a2e_music_deess_mute_ui_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
