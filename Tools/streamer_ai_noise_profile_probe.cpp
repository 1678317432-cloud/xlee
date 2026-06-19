#include "AI/AiFrontend.h"

#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>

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

std::string q(const std::string& text)
{
    return "\"" + text + "\"";
}

juce::AudioBuffer<float> makeProbe(double noiseDb)
{
    const int samples = static_cast<int>(sampleRate * 6.0);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        const auto room = dbToGain(noiseDb)
            * (0.72 * std::sin(2.0 * pi * 83.0 * t)
               + 0.24 * std::sin(2.0 * pi * 997.0 * t)
               + 0.18 * std::sin(2.0 * pi * 3310.0 * t));

        double env = 0.0;
        if (t >= 0.45 && t < 1.50)
            env = 1.0;
        else if (t >= 1.50 && t < 2.35)
            env = std::exp(-(t - 1.50) / 0.50);
        else if (t >= 3.05 && t < 4.30)
            env = 1.0;

        const auto voice = env * dbToGain(-25.0)
            * (std::sin(2.0 * pi * 170.0 * t)
               + 0.35 * std::sin(2.0 * pi * 340.0 * t)
               + 0.10 * std::sin(2.0 * pi * 2600.0 * t));

        const auto breath = (t >= 2.55 && t < 2.85)
            ? dbToGain(-46.0) * std::sin(2.0 * pi * 1600.0 * t) * (1.0 - (t - 2.55) / 0.30)
            : 0.0;

        const auto value = static_cast<float>(room + voice + breath);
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
    output.clear();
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

void writeRegion(std::ofstream& os,
                 const char* name,
                 const juce::AudioBuffer<float>& input,
                 const juce::AudioBuffer<float>& output,
                 double start,
                 double end,
                 bool comma)
{
    const auto inDb = rmsDb(input, start, end);
    const auto outDb = rmsDb(output, start, end);
    os << "        " << q(name) << ":{"
       << "\"input_db\":" << inDb
       << ",\"output_db\":" << outDb
       << ",\"delta_db\":" << (outDb - inDb)
       << "}" << (comma ? "," : "") << "\n";
}
} // namespace

int main()
{
    using supervox::ai::CleanupProfile;
    const std::array<std::pair<const char*, CleanupProfile>, 4> profiles {{
        { "music_natural", CleanupProfile::natural },
        { "live_ready_streamer", CleanupProfile::streamer },
        { "noise_safe", CleanupProfile::noiseSafe },
        { "zero_lag_game", CleanupProfile::lowLatency }
    }};

    const std::array<std::pair<const char*, double>, 3> rooms {{
        { "clean_room_-60db", -60.0 },
        { "medium_room_-48db", -48.0 },
        { "noisy_room_-40db", -40.0 }
    }};

    std::filesystem::create_directories("Docs/Phase4");
    std::ofstream os("Docs/Phase4/streamer_ai_noise_profile_probe.json");
    os << std::fixed << std::setprecision(4);
    os << "{\n  \"sample_rate\":" << sampleRate << ",\n  \"rooms\":{\n";

    for (std::size_t roomIndex = 0; roomIndex < rooms.size(); ++roomIndex)
    {
        const auto input = makeProbe(rooms[roomIndex].second);
        os << "    " << q(rooms[roomIndex].first) << ":{\n";
        for (std::size_t profileIndex = 0; profileIndex < profiles.size(); ++profileIndex)
        {
            const auto output = render(input, profiles[profileIndex].second);
            os << "      " << q(profiles[profileIndex].first) << ":{\n";
            writeRegion(os, "normal_speech", input, output, 0.65, 1.35, true);
            writeRegion(os, "phrase_tail", input, output, 1.55, 2.25, true);
            writeRegion(os, "breath", input, output, 2.55, 2.85, true);
            writeRegion(os, "short_pause_noise", input, output, 2.60, 3.00, true);
            writeRegion(os, "long_room_noise", input, output, 4.60, 5.65, false);
            os << "      }" << (profileIndex + 1 < profiles.size() ? "," : "") << "\n";
        }
        os << "    }" << (roomIndex + 1 < rooms.size() ? "," : "") << "\n";
    }

    os << "  }\n}\n";
    std::cout << "Wrote Docs/Phase4/streamer_ai_noise_profile_probe.json\n";
}
