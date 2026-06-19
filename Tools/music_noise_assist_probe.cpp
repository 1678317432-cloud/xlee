#include "AI/AiFrontend.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>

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

double deterministicNoise(int sample, double seed)
{
    const auto x = std::sin((static_cast<double>(sample) + 1.0) * (12.9898 + seed) + seed * 78.233) * 43758.5453;
    return 2.0 * (x - std::floor(x)) - 1.0;
}

juce::AudioBuffer<float> makeMusicProbe(double noiseDb, bool includeSpaceTail)
{
    const int samples = static_cast<int>(sampleRate * 8.0);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        const auto room = dbToGain(noiseDb)
            * (0.50 * std::sin(2.0 * pi * 71.0 * t)
               + 0.32 * std::sin(2.0 * pi * 1060.0 * t)
               + 0.22 * std::sin(2.0 * pi * 5300.0 * t));

        double env = 0.0;
        if (t >= 0.50 && t < 2.00)
            env = 1.0;
        else if (t >= 2.00 && t < 2.95)
            env = std::exp(-(t - 2.00) / 0.62);
        else if (t >= 4.40 && t < 5.65)
            env = 0.58;
        else if (t >= 5.65 && t < 6.55)
            env = 0.58 * std::exp(-(t - 5.65) / 0.70);

        const auto singing = env * dbToGain(-25.0)
            * (std::sin(2.0 * pi * 186.0 * t)
               + 0.34 * std::sin(2.0 * pi * 372.0 * t)
               + 0.12 * std::sin(2.0 * pi * 2790.0 * t));

        const auto breath = (t >= 3.20 && t < 3.60)
            ? dbToGain(-43.5)
                * (0.46 * deterministicNoise(i, 3.0)
                   + 0.26 * std::sin(2.0 * pi * 5200.0 * t)
                   + 0.18 * std::sin(2.0 * pi * 8400.0 * t))
                * (1.0 - (t - 3.20) / 0.40)
            : 0.0;

        const auto tail = includeSpaceTail && t >= 6.55
            ? dbToGain(-35.0) * std::exp(-(t - 6.55) / 1.20)
                * (0.58 * std::sin(2.0 * pi * 480.0 * t)
                   + 0.26 * std::sin(2.0 * pi * 960.0 * t + 0.4)
                   + 0.16 * std::sin(2.0 * pi * 3200.0 * t + 1.1))
            : 0.0;

        const auto value = static_cast<float>(room + singing + breath + tail);
        buffer.setSample(0, i, value);
        buffer.setSample(1, i, value);
    }

    return buffer;
}

juce::AudioBuffer<float> makeNoiseOnlyProbe(double noiseDb)
{
    const int samples = static_cast<int>(sampleRate * 8.0);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        const auto room = dbToGain(noiseDb)
            * (0.50 * std::sin(2.0 * pi * 71.0 * t)
               + 0.32 * std::sin(2.0 * pi * 1060.0 * t)
               + 0.22 * std::sin(2.0 * pi * 5300.0 * t));

        const auto value = static_cast<float>(room);
        buffer.setSample(0, i, value);
        buffer.setSample(1, i, value);
    }

    return buffer;
}

juce::AudioBuffer<float> render(const juce::AudioBuffer<float>& input, supervox::ai::CleanupProfile profile)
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
        for (int channel = 0; channel < channels; ++channel)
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
} // namespace

int main()
{
    using supervox::ai::CleanupProfile;

    const auto cleanInput = makeMusicProbe(-62.0, true);
    const auto noisyInput = makeMusicProbe(-40.0, true);
    const auto cleanNoiseOnlyInput = makeNoiseOnlyProbe(-62.0);
    const auto noisyNoiseOnlyInput = makeNoiseOnlyProbe(-40.0);

    const auto cleanMusic = render(cleanInput, CleanupProfile::natural);
    const auto noisyMusic = render(noisyInput, CleanupProfile::natural);
    const auto noisyStreamer = render(noisyInput, CleanupProfile::streamer);
    const auto cleanNoiseOnlyMusic = render(cleanNoiseOnlyInput, CleanupProfile::natural);
    const auto noisyNoiseOnlyMusic = render(noisyNoiseOnlyInput, CleanupProfile::natural);
    const auto noisyNoiseOnlyStreamer = render(noisyNoiseOnlyInput, CleanupProfile::streamer);

    const auto cleanRoomDelta = deltaDb(cleanNoiseOnlyInput, cleanNoiseOnlyMusic, 5.25, 7.25);
    const auto noisyRoomDelta = deltaDb(noisyNoiseOnlyInput, noisyNoiseOnlyMusic, 5.25, 7.25);
    const auto streamerRoomDelta = deltaDb(noisyNoiseOnlyInput, noisyNoiseOnlyStreamer, 5.25, 7.25);
    const auto firstOnsetDelta = deltaDb(noisyInput, noisyMusic, 0.50, 0.65);
    const auto firstSyllableDelta = deltaDb(noisyInput, noisyMusic, 0.50, 0.95);
    const auto quietSingingDelta = deltaDb(noisyInput, noisyMusic, 4.70, 5.45);
    const auto breathDelta = deltaDb(noisyInput, noisyMusic, 3.20, 3.60);
    const auto phraseTailDelta = deltaDb(noisyInput, noisyMusic, 2.10, 2.90);
    const auto spaceTailDelta = deltaDb(noisyInput, noisyMusic, 6.75, 7.70);

    const auto noiseAssistMoreCleanup = noisyRoomDelta < cleanRoomDelta - 0.35;
    const auto musicGentlerThanStreamer = noisyRoomDelta > streamerRoomDelta - 1.25;
    const auto onsetPreserved = firstOnsetDelta > -0.45;
    const auto firstSyllablePreserved = firstSyllableDelta > -0.45;
    const auto quietSingingPreserved = quietSingingDelta > -1.25;
    const auto breathPreserved = breathDelta > noisyRoomDelta + 1.20;
    const auto breathNotRoomNoise = breathDelta > noisyRoomDelta + 1.20;
    const auto phraseTailPreserved = phraseTailDelta > noisyRoomDelta + 1.60;
    const auto spaceTailNotPulled = spaceTailDelta > noisyRoomDelta - 0.75;

    std::filesystem::create_directories("Docs/Phase4/FinalPresetStatePass");
    std::ofstream os("Docs/Phase4/FinalPresetStatePass/music_noise_assist_probe.json");
    os << std::fixed << std::setprecision(4)
       << "{\n"
       << "  \"clean_music_room_delta_db\": " << cleanRoomDelta << ",\n"
       << "  \"noisy_music_room_delta_db\": " << noisyRoomDelta << ",\n"
       << "  \"noisy_streamer_room_delta_db\": " << streamerRoomDelta << ",\n"
       << "  \"noisy_music_first_onset_delta_db\": " << firstOnsetDelta << ",\n"
       << "  \"noisy_music_first_syllable_delta_db\": " << firstSyllableDelta << ",\n"
       << "  \"noisy_music_quiet_singing_delta_db\": " << quietSingingDelta << ",\n"
       << "  \"noisy_music_breath_delta_db\": " << breathDelta << ",\n"
       << "  \"noisy_music_phrase_tail_delta_db\": " << phraseTailDelta << ",\n"
       << "  \"noisy_music_space_tail_delta_db\": " << spaceTailDelta << "\n"
       << "}\n";

    std::cout << std::fixed << std::setprecision(4)
              << "clean_music_room_delta_db=" << cleanRoomDelta << "\n"
              << "noisy_music_room_delta_db=" << noisyRoomDelta << "\n"
              << "noisy_streamer_room_delta_db=" << streamerRoomDelta << "\n"
              << "noisy_music_first_onset_delta_db=" << firstOnsetDelta << "\n"
              << "noisy_music_first_syllable_delta_db=" << firstSyllableDelta << "\n"
              << "noisy_music_quiet_singing_delta_db=" << quietSingingDelta << "\n"
              << "noisy_music_breath_delta_db=" << breathDelta << "\n"
              << "noisy_music_phrase_tail_delta_db=" << phraseTailDelta << "\n"
              << "noisy_music_space_tail_delta_db=" << spaceTailDelta << "\n";

    const auto pass = noiseAssistMoreCleanup
        && musicGentlerThanStreamer
        && onsetPreserved
        && firstSyllablePreserved
        && quietSingingPreserved
        && breathPreserved
        && breathNotRoomNoise
        && phraseTailPreserved
        && spaceTailNotPulled;

    std::cout << "music_noise_assist_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
