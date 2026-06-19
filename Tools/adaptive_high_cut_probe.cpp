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
constexpr int blockSize = 64;
constexpr double pi = 3.1415926535897932384626433832795;

double dbToGain(double db)
{
    return std::pow(10.0, db / 20.0);
}

double gainToDb(double gain)
{
    return gain > 1.0e-12 ? 20.0 * std::log10(gain) : -240.0;
}

juce::AudioBuffer<float> makeNoiseProbe(double noiseDb, double durationSeconds)
{
    const int samples = static_cast<int>(sampleRate * durationSeconds);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        const auto noise = dbToGain(noiseDb)
            * (0.44 * std::sin(2.0 * pi * 3900.0 * t)
               + 0.36 * std::sin(2.0 * pi * 7600.0 * t)
               + 0.26 * std::sin(2.0 * pi * 13200.0 * t)
               + 0.18 * std::sin(2.0 * pi * 17600.0 * t));
        const auto value = static_cast<float>(noise);
        buffer.setSample(0, i, value);
        buffer.setSample(1, i, value);
    }

    return buffer;
}

juce::AudioBuffer<float> makeVocalWithNoise(double noiseDb, bool withTail)
{
    const int samples = static_cast<int>(sampleRate * 6.0);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        const auto noise = dbToGain(noiseDb)
            * (0.20 * std::sin(2.0 * pi * 5400.0 * t)
               + 0.18 * std::sin(2.0 * pi * 10300.0 * t)
               + 0.16 * std::sin(2.0 * pi * 17100.0 * t));

        double env = 0.0;
        if (t >= 0.45 && t < 2.10)
            env = 1.0;
        else if (t >= 2.10 && t < 3.10)
            env = std::exp(-(t - 2.10) / 0.58);

        const auto voice = env * dbToGain(-24.0)
            * (std::sin(2.0 * pi * 180.0 * t)
               + 0.35 * std::sin(2.0 * pi * 360.0 * t)
               + 0.11 * std::sin(2.0 * pi * 2600.0 * t)
               + 0.035 * std::sin(2.0 * pi * 11800.0 * t));

        const auto tail = withTail && t >= 3.20
            ? dbToGain(-37.0) * std::exp(-(t - 3.20) / 1.1) * std::sin(2.0 * pi * 9800.0 * t)
            : 0.0;

        const auto value = static_cast<float>(noise + voice + tail);
        buffer.setSample(0, i, value);
        buffer.setSample(1, i, value);
    }

    return buffer;
}

struct RenderResult
{
    juce::AudioBuffer<float> output;
    double cutoffAt1s = 0.0;
    double cutoffAt3s = 0.0;
    double cutoffAt6s = 0.0;
    double maxStepHz = 0.0;
};

RenderResult render(const juce::AudioBuffer<float>& input, supervox::ai::CleanupProfile profile)
{
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();

    RenderResult result { juce::AudioBuffer<float>(channels, input.getNumSamples()) };
    result.output.clear();

    juce::AudioBuffer<float> block(channels, blockSize);
    auto previousCutoff = ai.getAdaptiveHighCutDebugHz();

    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);

        ai.process(block, false, profile);
        const auto cutoff = static_cast<double>(ai.getAdaptiveHighCutDebugHz());
        result.maxStepHz = std::max(result.maxStepHz, std::abs(cutoff - previousCutoff));
        previousCutoff = cutoff;

        const auto seconds = static_cast<double>(pos + n) / sampleRate;
        if (seconds >= 1.0 && result.cutoffAt1s <= 0.0)
            result.cutoffAt1s = cutoff;
        if (seconds >= 3.0 && result.cutoffAt3s <= 0.0)
            result.cutoffAt3s = cutoff;
        if (seconds >= 5.8 && result.cutoffAt6s <= 0.0)
            result.cutoffAt6s = cutoff;

        for (int channel = 0; channel < channels; ++channel)
            result.output.copyFrom(channel, pos, block, channel, 0, n);
    }

    return result;
}

double bandRmsDb(const juce::AudioBuffer<float>& buffer, double startSeconds, double endSeconds)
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

double deltaDb(const juce::AudioBuffer<float>& input, const juce::AudioBuffer<float>& output, double start, double end)
{
    return bandRmsDb(output, start, end) - bandRmsDb(input, start, end);
}
} // namespace

int main()
{
    using supervox::ai::CleanupProfile;

    const auto clean = render(makeNoiseProbe(-66.0, 6.0), CleanupProfile::natural);
    const auto moderateMusic = render(makeNoiseProbe(-46.0, 6.0), CleanupProfile::natural);
    const auto heavyMusic = render(makeNoiseProbe(-38.0, 6.0), CleanupProfile::natural);
    const auto heavyStreamer = render(makeNoiseProbe(-38.0, 6.0), CleanupProfile::streamer);

    const auto cleanVocal = makeVocalWithNoise(-66.0, true);
    const auto noisyVocal = makeVocalWithNoise(-38.0, true);
    const auto cleanHiss = makeNoiseProbe(-66.0, 6.0);
    const auto noisyHiss = makeNoiseProbe(-38.0, 6.0);
    const auto cleanVocalOut = render(cleanVocal, CleanupProfile::natural);
    const auto noisyVocalOut = render(noisyVocal, CleanupProfile::natural);
    const auto streamerNoisyVocalOut = render(noisyVocal, CleanupProfile::streamer);
    const auto cleanHissOut = render(cleanHiss, CleanupProfile::natural);
    const auto noisyHissOut = render(noisyHiss, CleanupProfile::natural);
    const auto streamerHissOut = render(noisyHiss, CleanupProfile::streamer);

    const auto cleanAirDelta = deltaDb(cleanVocal, cleanVocalOut.output, 0.70, 1.80);
    const auto noisyMusicDelta = deltaDb(noisyHiss, noisyHissOut.output, 3.50, 5.80);
    const auto noisyStreamerDelta = deltaDb(noisyHiss, streamerHissOut.output, 3.50, 5.80);
    const auto tailDelta = deltaDb(noisyVocal, noisyVocalOut.output, 3.35, 4.80);

    const auto cleanOpen = clean.cutoffAt6s >= 19500.0;
    const auto moderateNear18k = moderateMusic.cutoffAt6s >= 17400.0 && moderateMusic.cutoffAt6s <= 18850.0;
    const auto heavyNear16k = heavyMusic.cutoffAt6s >= 15850.0 && heavyMusic.cutoffAt6s <= 16850.0;
    const auto streamerPractical = heavyStreamer.cutoffAt6s <= heavyMusic.cutoffAt6s + 450.0;
    const auto smooth = heavyMusic.maxStepHz < 20.0 && moderateMusic.cutoffAt1s > moderateMusic.cutoffAt3s;
    const auto musicCleanOpen = cleanAirDelta > -0.40;
    const auto musicNoisyCleaner = noisyMusicDelta < -0.35 && noisyMusicDelta > -6.00;
    const auto streamerNotMuffled = noisyStreamerDelta > -7.00;
    const auto tailNotDetectorControlled = tailDelta > -4.25;

    std::filesystem::create_directories("Docs/Phase4/AdaptiveHighCut");
    std::ofstream os("Docs/Phase4/AdaptiveHighCut/adaptive_high_cut_probe.json");
    os << std::fixed << std::setprecision(3)
       << "{\n"
       << "  \"clean_cutoff_hz\": " << clean.cutoffAt6s << ",\n"
       << "  \"moderate_music_cutoff_hz\": " << moderateMusic.cutoffAt6s << ",\n"
       << "  \"heavy_music_cutoff_hz\": " << heavyMusic.cutoffAt6s << ",\n"
       << "  \"heavy_streamer_cutoff_hz\": " << heavyStreamer.cutoffAt6s << ",\n"
       << "  \"heavy_music_max_step_hz_per_block\": " << heavyMusic.maxStepHz << ",\n"
       << "  \"music_clean_air_delta_db\": " << cleanAirDelta << ",\n"
       << "  \"music_noisy_delta_db\": " << noisyMusicDelta << ",\n"
       << "  \"streamer_noisy_delta_db\": " << noisyStreamerDelta << ",\n"
       << "  \"music_tail_delta_db\": " << tailDelta << "\n"
       << "}\n";

    std::cout << std::fixed << std::setprecision(3)
              << "clean_cutoff_hz=" << clean.cutoffAt6s << "\n"
              << "moderate_music_cutoff_hz=" << moderateMusic.cutoffAt6s << "\n"
              << "heavy_music_cutoff_hz=" << heavyMusic.cutoffAt6s << "\n"
              << "heavy_streamer_cutoff_hz=" << heavyStreamer.cutoffAt6s << "\n"
              << "heavy_music_max_step_hz_per_block=" << heavyMusic.maxStepHz << "\n"
              << "music_clean_air_delta_db=" << cleanAirDelta << "\n"
              << "music_noisy_delta_db=" << noisyMusicDelta << "\n"
              << "streamer_noisy_delta_db=" << noisyStreamerDelta << "\n"
              << "music_tail_delta_db=" << tailDelta << "\n";

    const auto pass = cleanOpen
        && moderateNear18k
        && heavyNear16k
        && streamerPractical
        && smooth
        && musicCleanOpen
        && musicNoisyCleaner
        && streamerNotMuffled
        && tailNotDetectorControlled;

    std::cout << "adaptive_high_cut_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
