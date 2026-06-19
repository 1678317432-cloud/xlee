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
    auto x = static_cast<unsigned int>(sample) * 1103515245u + 12345u;
    x ^= x >> 15;
    return (static_cast<double>(x & 0xffffu) / 32768.0) - 1.0;
}

double roomNoise(double t, int sample, double noiseDb)
{
    return dbToGain(noiseDb)
        * (0.30 * std::sin(2.0 * pi * 96.0 * t)
           + 0.22 * std::sin(2.0 * pi * 720.0 * t)
           + 0.18 * std::sin(2.0 * pi * 2800.0 * t)
           + 0.14 * std::sin(2.0 * pi * 6400.0 * t)
           + 0.12 * std::sin(2.0 * pi * 11800.0 * t)
           + 0.10 * deterministicNoise(sample));
}

juce::AudioBuffer<float> makeRealisticMusicProbe(double noiseDb, bool includeVoice, bool includeTail)
{
    const int samples = static_cast<int>(sampleRate * 12.0);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        auto value = roomNoise(t, i, noiseDb);

        if (includeVoice)
        {
            const auto breathIn = (t >= 1.85 && t < 2.20)
                ? dbToGain(-46.5) * std::sin(2.0 * pi * 1750.0 * t) * (1.0 - (t - 1.85) / 0.35)
                : 0.0;

            double env = 0.0;
            if (t >= 2.25 && t < 3.80)
                env = 1.0;
            else if (t >= 3.80 && t < 4.70)
                env = std::exp(-(t - 3.80) / 0.62);
            else if (t >= 7.00 && t < 8.15)
                env = 0.42;
            else if (t >= 8.15 && t < 9.00)
                env = 0.42 * std::exp(-(t - 8.15) / 0.72);

            const auto onsetClick = (t >= 2.25 && t < 2.36)
                ? dbToGain(-32.0) * std::sin(2.0 * pi * 3200.0 * t) * (1.0 - (t - 2.25) / 0.11)
                : 0.0;

            const auto singing = env * dbToGain(-25.5)
                * (std::sin(2.0 * pi * 185.0 * t)
                   + 0.34 * std::sin(2.0 * pi * 370.0 * t)
                   + 0.12 * std::sin(2.0 * pi * 2500.0 * t)
                   + 0.035 * std::sin(2.0 * pi * 8800.0 * t));

            const auto tail = includeTail && t >= 9.00
                ? dbToGain(-37.0) * std::exp(-(t - 9.00) / 1.20) * std::sin(2.0 * pi * 740.0 * t)
                : 0.0;

            value += breathIn + onsetClick + singing + tail;
        }

        const auto sampleValue = static_cast<float>(value);
        buffer.setSample(0, i, sampleValue);
        buffer.setSample(1, i, sampleValue);
    }

    return buffer;
}

struct RenderResult
{
    juce::AudioBuffer<float> output;
    double noiseAssistAt12s = 0.0;
    double extremeAt12s = 0.0;
};

RenderResult render(const juce::AudioBuffer<float>& input, supervox::ai::CleanupProfile profile)
{
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();

    RenderResult result { juce::AudioBuffer<float>(channels, input.getNumSamples()) };
    result.output.clear();
    juce::AudioBuffer<float> block(channels, blockSize);

    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);

        ai.process(block, false, profile);
        const auto seconds = static_cast<double>(pos + n) / sampleRate;
        if (seconds >= 11.8 && result.noiseAssistAt12s <= 0.0)
            result.noiseAssistAt12s = ai.getMusicNoiseAssistDebugAmount();
        if (seconds >= 11.8 && result.extremeAt12s <= 0.0)
            result.extremeAt12s = ai.getMusicExtremeNoiseAssistDebugAmount();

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

    const auto cleanVoice = makeRealisticMusicProbe(-64.0, true, true);
    const auto noisyVoice = makeRealisticMusicProbe(-38.0, true, true);
    const auto noisyRoom = makeRealisticMusicProbe(-38.0, false, false);
    const auto extremeRoom = makeRealisticMusicProbe(-31.0, false, false);

    const auto cleanMusic = render(cleanVoice, CleanupProfile::natural);
    const auto noisyMusic = render(noisyVoice, CleanupProfile::natural);
    const auto noisyRoomMusic = render(noisyRoom, CleanupProfile::natural);
    const auto noisyRoomStreamer = render(noisyRoom, CleanupProfile::streamer);
    const auto extremeRoomMusic = render(extremeRoom, CleanupProfile::natural);

    const auto cleanPhraseDelta = deltaDb(cleanVoice, cleanMusic.output, 2.35, 3.55);
    const auto noisyRoomDelta = deltaDb(noisyRoom, noisyRoomMusic.output, 5.10, 6.70);
    const auto streamerRoomDelta = deltaDb(noisyRoom, noisyRoomStreamer.output, 5.10, 6.70);
    const auto betweenPhraseNoiseDelta = deltaDb(noisyVoice, noisyMusic.output, 5.10, 6.70);
    const auto breathDelta = deltaDb(noisyVoice, noisyMusic.output, 1.85, 2.20);
    const auto onsetDelta = deltaDb(noisyVoice, noisyMusic.output, 2.25, 2.42);
    const auto firstSyllableDelta = deltaDb(noisyVoice, noisyMusic.output, 2.25, 2.75);
    const auto quietPhraseDelta = deltaDb(noisyVoice, noisyMusic.output, 7.25, 8.00);
    const auto phraseTailDelta = deltaDb(noisyVoice, noisyMusic.output, 3.95, 4.60);
    const auto spaceTailDelta = deltaDb(noisyVoice, noisyMusic.output, 9.25, 10.25);
    const auto extremeAmount = extremeRoomMusic.extremeAt12s;
    const auto noisyMusicAssistAmount = noisyRoomMusic.noiseAssistAt12s;

    const auto cleanNatural = cleanPhraseDelta > -0.45;
    const auto noisyCleaner = noisyRoomDelta < -2.15 && noisyRoomDelta > streamerRoomDelta - 0.30;
    const auto audibleBetweenPhraseCleanup = betweenPhraseNoiseDelta < -1.70;
    const auto breathPreserved = breathDelta > noisyRoomDelta + 0.80;
    const auto onsetPreserved = onsetDelta > -0.55;
    const auto firstSyllablePreserved = firstSyllableDelta > -0.55;
    const auto quietPreserved = quietPhraseDelta > noisyRoomDelta - 0.80;
    const auto phraseTailPreserved = phraseTailDelta > -1.35;
    const auto spaceTailProtected = spaceTailDelta > noisyRoomDelta - 1.10;
    const auto extremeTriggers = extremeAmount > 0.27;

    std::filesystem::create_directories("Docs/Phase4/MusicNoiseEffectiveness");
    std::ofstream os("Docs/Phase4/MusicNoiseEffectiveness/music_noise_effectiveness_probe.json");
    os << std::fixed << std::setprecision(4)
       << "{\n"
       << "  \"clean_phrase_delta_db\": " << cleanPhraseDelta << ",\n"
       << "  \"noisy_room_delta_db\": " << noisyRoomDelta << ",\n"
       << "  \"streamer_room_delta_db\": " << streamerRoomDelta << ",\n"
       << "  \"between_phrase_noise_delta_db\": " << betweenPhraseNoiseDelta << ",\n"
       << "  \"breath_delta_db\": " << breathDelta << ",\n"
       << "  \"onset_delta_db\": " << onsetDelta << ",\n"
       << "  \"first_syllable_delta_db\": " << firstSyllableDelta << ",\n"
       << "  \"quiet_phrase_delta_db\": " << quietPhraseDelta << ",\n"
       << "  \"phrase_tail_delta_db\": " << phraseTailDelta << ",\n"
       << "  \"space_tail_delta_db\": " << spaceTailDelta << ",\n"
       << "  \"noisy_music_assist_amount_12s\": " << noisyMusicAssistAmount << ",\n"
       << "  \"extreme_amount_12s\": " << extremeAmount << "\n"
       << "}\n";

    std::cout << std::fixed << std::setprecision(4)
              << "clean_phrase_delta_db=" << cleanPhraseDelta << "\n"
              << "noisy_room_delta_db=" << noisyRoomDelta << "\n"
              << "streamer_room_delta_db=" << streamerRoomDelta << "\n"
              << "between_phrase_noise_delta_db=" << betweenPhraseNoiseDelta << "\n"
              << "breath_delta_db=" << breathDelta << "\n"
              << "onset_delta_db=" << onsetDelta << "\n"
              << "first_syllable_delta_db=" << firstSyllableDelta << "\n"
              << "quiet_phrase_delta_db=" << quietPhraseDelta << "\n"
              << "phrase_tail_delta_db=" << phraseTailDelta << "\n"
              << "space_tail_delta_db=" << spaceTailDelta << "\n"
              << "noisy_music_assist_amount_12s=" << noisyMusicAssistAmount << "\n"
              << "extreme_amount_12s=" << extremeAmount << "\n";

    const auto pass = cleanNatural
        && noisyCleaner
        && audibleBetweenPhraseCleanup
        && breathPreserved
        && onsetPreserved
        && firstSyllablePreserved
        && quietPreserved
        && phraseTailPreserved
        && spaceTailProtected
        && extremeTriggers;

    std::cout << "music_noise_effectiveness_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
