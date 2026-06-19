#include "AI/AiFrontend.h"
#include "DSP/SuperDSPBase.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace
{
constexpr double sampleRate = 48000.0;
constexpr int blockSize = 512;
constexpr int channels = 2;
constexpr double pi = 3.1415926535897932384626433832795;

using supervox::dsp::RealtimeState;
using supervox::dsp::SuperDSPBase;
using supervox::ai::AiFrontend;

double dbToGain(double db)
{
    return std::pow(10.0, db / 20.0);
}

double gainToDb(double gain)
{
    return gain > 1.0e-12 ? 20.0 * std::log10(gain) : -240.0;
}

juce::AudioBuffer<float> makeSpeechThenTailProbe()
{
    const int samples = static_cast<int>(sampleRate * 5.0);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        const bool speech = t >= 0.25 && t < 1.10;
        const auto fadeOut = t < 0.95 ? 1.0 : std::max(0.0, (1.10 - t) / 0.15);
        const auto env = speech ? fadeOut : 0.0;
        const auto value = static_cast<float>(env * dbToGain(-20.0)
            * (std::sin(2.0 * pi * 170.0 * t)
               + 0.32 * std::sin(2.0 * pi * 340.0 * t)
               + 0.12 * std::sin(2.0 * pi * 2600.0 * t)));
        buffer.setSample(0, i, value);
        buffer.setSample(1, i, value);
    }

    return buffer;
}

juce::AudioBuffer<float> makeSoftEndingProbe()
{
    const int samples = static_cast<int>(sampleRate * 4.0);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        double env = 0.0;
        if (t >= 0.20 && t < 1.05)
            env = dbToGain(-21.0);
        else if (t >= 1.05 && t < 2.05)
            env = dbToGain(-21.0) * std::exp(-(t - 1.05) / 0.62);
        else if (t >= 2.40 && t < 2.78)
            env = dbToGain(-43.0) * (1.0 - (t - 2.40) / 0.38);

        const auto voice = std::sin(2.0 * pi * 165.0 * t)
            + 0.32 * std::sin(2.0 * pi * 330.0 * t)
            + 0.08 * std::sin(2.0 * pi * 2600.0 * t);
        const auto room = dbToGain(-58.0) * std::sin(2.0 * pi * 97.0 * t);
        const auto value = static_cast<float>(env * voice + room);
        buffer.setSample(0, i, value);
        buffer.setSample(1, i, value);
    }

    return buffer;
}

RealtimeState tailState()
{
    RealtimeState s;
    s.goAmount = 0.65f;
    s.spaceAmount = 1.0f;
    s.delayAmount = 0.45f;
    s.delayFeedback = 0.42f;
    s.reverbMix = 1.0f;
    s.reverbLengthSec = 4.2f;
    s.reverbPredelayMs = 35.0f;
    s.widenerAmount = 0.25f;
    return s;
}

juce::AudioBuffer<float> render(const juce::AudioBuffer<float>& input, bool aiEnabled, bool beastDsp)
{
    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(blockSize), static_cast<juce::uint32>(channels) };
    AiFrontend ai;
    SuperDSPBase dsp;
    ai.prepare(sampleRate, blockSize, channels);
    dsp.prepare(spec);
    ai.reset();
    dsp.reset();

    auto state = tailState();
    state.beastMode = beastDsp;

    juce::AudioBuffer<float> out(channels, input.getNumSamples());
    out.clear();
    juce::AudioBuffer<float> block(channels, blockSize);

    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);
        if (aiEnabled)
            ai.process(block, false);
        dsp.process(block, state);
        for (int channel = 0; channel < channels; ++channel)
            out.copyFrom(channel, pos, block, channel, 0, n);
    }

    return out;
}

juce::AudioBuffer<float> renderAiOnly(const juce::AudioBuffer<float>& input, bool beastMode)
{
    AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();

    juce::AudioBuffer<float> out(channels, input.getNumSamples());
    out.clear();
    juce::AudioBuffer<float> block(channels, blockSize);

    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);
        ai.process(block, beastMode);
        for (int channel = 0; channel < channels; ++channel)
            out.copyFrom(channel, pos, block, channel, 0, n);
    }

    return out;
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

std::string q(const std::string& s)
{
    return "\"" + s + "\"";
}

void writeEnvelopeMetric(std::ofstream& os,
                         const std::string& name,
                         const juce::AudioBuffer<float>& input,
                         const juce::AudioBuffer<float>& output,
                         double start,
                         double end,
                         bool comma)
{
    const auto inDb = rmsDb(input, start, end);
    const auto outDb = rmsDb(output, start, end);
    os << "    " << q(name) << ":{"
       << "\"input_db\":" << inDb
       << ",\"output_db\":" << outDb
       << ",\"delta_db\":" << (outDb - inDb)
       << "}" << (comma ? "," : "") << "\n";
}
} // namespace

int main()
{
    const auto input = makeSpeechThenTailProbe();
    const auto aiOn = render(input, true, false);
    const auto aiOffSharedDsp = render(input, false, false);
    const auto beast = render(input, false, true);
    const auto softEnding = makeSoftEndingProbe();
    const auto aiOnly = renderAiOnly(softEnding, false);
    const auto aiOnlyBeast = renderAiOnly(softEnding, true);

    std::filesystem::create_directories("Docs/Phase4");
    std::ofstream os("Docs/Phase4/space_tail_ai_probe_results.json");
    os << std::fixed << std::setprecision(4);
    os << "{\n";
    for (const auto& item : { std::pair{"ai_on", &aiOn}, std::pair{"ai_off_shared_dsp", &aiOffSharedDsp}, std::pair{"beast_bypass", &beast} })
    {
        os << "  " << q(item.first) << ":{"
           << "\"speech_rms_db\":" << rmsDb(*item.second, 0.35, 1.05)
           << ",\"tail_100_500ms_db\":" << rmsDb(*item.second, 1.20, 1.60)
           << ",\"tail_500_1500ms_db\":" << rmsDb(*item.second, 1.60, 2.60)
           << ",\"tail_1500_3000ms_db\":" << rmsDb(*item.second, 2.60, 4.10)
           << "},\n";
    }
    os << "  \"ai_frontend_envelope\":{\n";
    writeEnvelopeMetric(os, "active_phrase", softEnding, aiOnly, 0.35, 0.95, true);
    writeEnvelopeMetric(os, "early_decay_0_250ms", softEnding, aiOnly, 1.05, 1.30, true);
    writeEnvelopeMetric(os, "mid_decay_250_700ms", softEnding, aiOnly, 1.30, 1.75, true);
    writeEnvelopeMetric(os, "late_decay_700_1000ms", softEnding, aiOnly, 1.75, 2.05, true);
    writeEnvelopeMetric(os, "breath_out", softEnding, aiOnly, 2.40, 2.78, true);
    writeEnvelopeMetric(os, "room_only", softEnding, aiOnly, 3.10, 3.80, false);
    os << "  },\n";
    os << "  \"beast_ai_frontend_bypass\":{\n";
    writeEnvelopeMetric(os, "active_phrase", softEnding, aiOnlyBeast, 0.35, 0.95, true);
    writeEnvelopeMetric(os, "early_decay_0_250ms", softEnding, aiOnlyBeast, 1.05, 1.30, true);
    writeEnvelopeMetric(os, "mid_decay_250_700ms", softEnding, aiOnlyBeast, 1.30, 1.75, true);
    writeEnvelopeMetric(os, "late_decay_700_1000ms", softEnding, aiOnlyBeast, 1.75, 2.05, true);
    writeEnvelopeMetric(os, "breath_out", softEnding, aiOnlyBeast, 2.40, 2.78, true);
    writeEnvelopeMetric(os, "room_only", softEnding, aiOnlyBeast, 3.10, 3.80, false);
    os << "  }\n";
    os << "}\n";
    std::cout << "Wrote Docs/Phase4/space_tail_ai_probe_results.json\n";
}
