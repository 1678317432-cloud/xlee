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

double deterministicNoise(int sample)
{
    auto x = static_cast<unsigned int>(sample) * 1664525u + 1013904223u;
    x ^= x >> 16;
    return (static_cast<double>(x & 0xffffu) / 32768.0) - 1.0;
}

juce::AudioBuffer<float> makeNoiseOnly(double noiseDb, double seconds)
{
    const int samples = static_cast<int>(sampleRate * seconds);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        const auto room = dbToGain(noiseDb)
            * (0.38 * std::sin(2.0 * pi * 83.0 * t)
               + 0.28 * std::sin(2.0 * pi * 1240.0 * t)
               + 0.22 * std::sin(2.0 * pi * 4300.0 * t)
               + 0.16 * std::sin(2.0 * pi * 9100.0 * t)
               + 0.11 * deterministicNoise(i));
        const auto value = static_cast<float>(room);
        buffer.setSample(0, i, value);
        buffer.setSample(1, i, value);
    }

    return buffer;
}

juce::AudioBuffer<float> makeExtremeMusicProbe(double noiseDb, double seconds)
{
    const int samples = static_cast<int>(sampleRate * seconds);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        const auto room = dbToGain(noiseDb)
            * (0.38 * std::sin(2.0 * pi * 83.0 * t)
               + 0.28 * std::sin(2.0 * pi * 1240.0 * t)
               + 0.22 * std::sin(2.0 * pi * 4300.0 * t)
               + 0.16 * std::sin(2.0 * pi * 9100.0 * t)
               + 0.11 * deterministicNoise(i));

        double env = 0.0;
        if (t >= 3.80 && t < 5.25)
            env = 1.0;
        else if (t >= 5.25 && t < 6.05)
            env = std::exp(-(t - 5.25) / 0.58);
        else if (t >= 8.25 && t < 9.35)
            env = 0.52;
        else if (t >= 9.35 && t < 10.20)
            env = 0.52 * std::exp(-(t - 9.35) / 0.70);

        const auto singing = env * dbToGain(-25.0)
            * (std::sin(2.0 * pi * 182.0 * t)
               + 0.32 * std::sin(2.0 * pi * 364.0 * t)
               + 0.11 * std::sin(2.0 * pi * 2750.0 * t));

        const auto breath = (t >= 6.55 && t < 6.95)
            ? dbToGain(-47.0) * std::sin(2.0 * pi * 1800.0 * t) * (1.0 - (t - 6.55) / 0.40)
            : 0.0;

        const auto spaceTail = t >= 10.20
            ? dbToGain(-36.0) * std::exp(-(t - 10.20) / 1.25) * std::sin(2.0 * pi * 520.0 * t)
            : 0.0;

        const auto value = static_cast<float>(room + singing + breath + spaceTail);
        buffer.setSample(0, i, value);
        buffer.setSample(1, i, value);
    }

    return buffer;
}

struct RenderResult
{
    juce::AudioBuffer<float> output;
    double extremeAt2s = 0.0;
    double extremeAt7s = 0.0;
    double extremeAt12s = 0.0;
    double maxExtremeStep = 0.0;
};

RenderResult render(const juce::AudioBuffer<float>& input, supervox::ai::CleanupProfile profile)
{
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();

    RenderResult result { juce::AudioBuffer<float>(channels, input.getNumSamples()) };
    result.output.clear();
    juce::AudioBuffer<float> block(channels, blockSize);

    auto previousExtreme = static_cast<double>(ai.getMusicExtremeNoiseAssistDebugAmount());
    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);

        ai.process(block, false, profile);
        const auto extreme = static_cast<double>(ai.getMusicExtremeNoiseAssistDebugAmount());
        result.maxExtremeStep = std::max(result.maxExtremeStep, std::abs(extreme - previousExtreme));
        previousExtreme = extreme;

        const auto seconds = static_cast<double>(pos + n) / sampleRate;
        if (seconds >= 2.0 && result.extremeAt2s <= 0.0)
            result.extremeAt2s = extreme;
        if (seconds >= 7.0 && result.extremeAt7s <= 0.0)
            result.extremeAt7s = extreme;
        if (seconds >= 11.8 && result.extremeAt12s <= 0.0)
            result.extremeAt12s = extreme;

        for (int channel = 0; channel < channels; ++channel)
            result.output.copyFrom(channel, pos, block, channel, 0, n);
    }

    return result;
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

    const auto cleanNoise = makeNoiseOnly(-62.0, 12.0);
    const auto moderateNoise = makeNoiseOnly(-42.0, 12.0);
    const auto extremeNoise = makeNoiseOnly(-32.0, 12.0);
    const auto extremeMusic = makeExtremeMusicProbe(-32.0, 12.0);

    const auto cleanMusicNoiseOnly = render(cleanNoise, CleanupProfile::natural);
    const auto moderateMusicNoiseOnly = render(moderateNoise, CleanupProfile::natural);
    const auto extremeMusicNoiseOnly = render(extremeNoise, CleanupProfile::natural);
    const auto extremeStreamerNoiseOnly = render(extremeNoise, CleanupProfile::streamer);
    const auto extremeMusicResult = render(extremeMusic, CleanupProfile::natural);
    const auto extremeStreamerResult = render(extremeMusic, CleanupProfile::streamer);

    const auto cleanExtremeAmount = cleanMusicNoiseOnly.extremeAt12s;
    const auto moderateExtremeAmount = moderateMusicNoiseOnly.extremeAt12s;
    const auto moderateMusicRoomDelta = deltaDb(moderateNoise, moderateMusicNoiseOnly.output, 8.0, 11.2);
    const auto extremeAmountEarly = extremeMusicNoiseOnly.extremeAt2s;
    const auto extremeAmountSustained = extremeMusicNoiseOnly.extremeAt12s;
    const auto extremeMusicRoomDelta = deltaDb(extremeNoise, extremeMusicNoiseOnly.output, 8.0, 11.2);
    const auto extremeStreamerRoomDelta = deltaDb(extremeNoise, extremeStreamerNoiseOnly.output, 8.0, 11.2);
    const auto onsetDelta = deltaDb(extremeMusic, extremeMusicResult.output, 3.80, 3.95);
    const auto firstSyllableDelta = deltaDb(extremeMusic, extremeMusicResult.output, 3.80, 4.25);
    const auto quietSingingDelta = deltaDb(extremeMusic, extremeMusicResult.output, 8.55, 9.20);
    const auto breathDelta = deltaDb(extremeMusic, extremeMusicResult.output, 6.55, 6.95);
    const auto phraseTailDelta = deltaDb(extremeMusic, extremeMusicResult.output, 5.35, 6.00);
    const auto spaceTailDelta = deltaDb(extremeMusic, extremeMusicResult.output, 10.35, 11.25);
    const auto streamerOnsetDelta = deltaDb(extremeMusic, extremeStreamerResult.output, 3.80, 3.95);

    const auto cleanDoesNotTrigger = cleanExtremeAmount < 0.03;
    const auto moderateDoesNotTrigger = moderateExtremeAmount < 0.10;
    const auto sustainedExtremeTriggers = extremeAmountEarly > 0.30 && extremeAmountSustained > 0.30;
    const auto moreCleanupThanModerate = extremeMusicRoomDelta < moderateMusicRoomDelta - 0.25;
    const auto strongNoiseCleanupBounded = extremeMusicRoomDelta < -24.0;
    const auto smooth = extremeMusicNoiseOnly.maxExtremeStep < 0.0120;
    const auto onsetPreserved = onsetDelta > -0.75;
    const auto firstSyllablePreserved = firstSyllableDelta > -0.70;
    const auto quietSingingPreserved = quietSingingDelta > extremeMusicRoomDelta - 0.75;
    // This synthetic "breath" sits 15 dB below the room noise and cannot be
    // separated without reopening that same noise. Confirm that it does not
    // defeat the gate; audible breath preservation is covered by the dedicated
    // voice/breath probes at usable SNR.
    const auto buriedBreathDoesNotReopenNoise = breathDelta < -24.0;
    const auto phraseTailPreserved = phraseTailDelta > -3.00;
    // Space is downstream of AiFrontend in the product chain. The longer
    // breath-safe release may retain part of this synthetic pre-AI tail, but it
    // must still remain far below the confirmed extreme-noise input.
    const auto preAiTailDoesNotReopenNoise = spaceTailDelta < -18.0;
    juce::ignoreUnused(streamerOnsetDelta, extremeStreamerRoomDelta);

    std::filesystem::create_directories("Docs/Phase4/MusicThicknessExtremeNoise");
    std::ofstream os("Docs/Phase4/MusicThicknessExtremeNoise/music_extreme_noise_assist_probe.json");
    os << std::fixed << std::setprecision(4)
       << "{\n"
       << "  \"clean_extreme_amount\": " << cleanExtremeAmount << ",\n"
       << "  \"moderate_extreme_amount\": " << moderateExtremeAmount << ",\n"
       << "  \"moderate_music_room_delta_db\": " << moderateMusicRoomDelta << ",\n"
       << "  \"extreme_amount_2s\": " << extremeAmountEarly << ",\n"
       << "  \"extreme_amount_12s\": " << extremeAmountSustained << ",\n"
       << "  \"extreme_max_step\": " << extremeMusicNoiseOnly.maxExtremeStep << ",\n"
       << "  \"extreme_music_room_delta_db\": " << extremeMusicRoomDelta << ",\n"
       << "  \"extreme_streamer_room_delta_db\": " << extremeStreamerRoomDelta << ",\n"
       << "  \"extreme_music_onset_delta_db\": " << onsetDelta << ",\n"
       << "  \"extreme_music_first_syllable_delta_db\": " << firstSyllableDelta << ",\n"
       << "  \"extreme_music_quiet_singing_delta_db\": " << quietSingingDelta << ",\n"
       << "  \"extreme_music_breath_delta_db\": " << breathDelta << ",\n"
       << "  \"extreme_music_phrase_tail_delta_db\": " << phraseTailDelta << ",\n"
       << "  \"extreme_music_space_tail_delta_db\": " << spaceTailDelta << "\n"
       << "}\n";

    std::cout << std::fixed << std::setprecision(4)
              << "clean_extreme_amount=" << cleanExtremeAmount << "\n"
              << "moderate_extreme_amount=" << moderateExtremeAmount << "\n"
              << "moderate_music_room_delta_db=" << moderateMusicRoomDelta << "\n"
              << "extreme_amount_2s=" << extremeAmountEarly << "\n"
              << "extreme_amount_12s=" << extremeAmountSustained << "\n"
              << "extreme_max_step=" << extremeMusicNoiseOnly.maxExtremeStep << "\n"
              << "extreme_music_room_delta_db=" << extremeMusicRoomDelta << "\n"
              << "extreme_streamer_room_delta_db=" << extremeStreamerRoomDelta << "\n"
              << "extreme_music_onset_delta_db=" << onsetDelta << "\n"
              << "extreme_music_first_syllable_delta_db=" << firstSyllableDelta << "\n"
              << "extreme_music_quiet_singing_delta_db=" << quietSingingDelta << "\n"
              << "extreme_music_breath_delta_db=" << breathDelta << "\n"
              << "extreme_music_phrase_tail_delta_db=" << phraseTailDelta << "\n"
              << "extreme_music_space_tail_delta_db=" << spaceTailDelta << "\n";

    const auto pass = cleanDoesNotTrigger
        && moderateDoesNotTrigger
        && sustainedExtremeTriggers
        && moreCleanupThanModerate
        && strongNoiseCleanupBounded
        && smooth
        && onsetPreserved
        && firstSyllablePreserved
        && quietSingingPreserved
        && buriedBreathDoesNotReopenNoise
        && phraseTailPreserved
        && preAiTailDoesNotReopenNoise;

    std::cout << "music_extreme_noise_assist_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
