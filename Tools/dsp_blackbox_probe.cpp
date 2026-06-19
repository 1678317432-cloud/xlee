#include "DSP/SuperVoxAudioEngine.h"

#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <numeric>
#include <sstream>
#include <string>
#include <vector>

namespace
{
constexpr double sampleRate = 48000.0;
constexpr int blockSize = 512;
constexpr int channels = 2;
constexpr double pi = 3.1415926535897932384626433832795;

using supervox::dsp::RealtimeState;
using supervox::dsp::SuperVoxAudioEngine;

struct Metrics
{
    double rmsDeltaDb = 0.0;
    double peakDeltaDb = 0.0;
    double sibDeltaDb = 0.0;
    double presenceDeltaDb = 0.0;
    double lowMidDeltaDb = 0.0;
    double correlation = 0.0;
};

double dbToGain(double db)
{
    return std::pow(10.0, db / 20.0);
}

double gainToDb(double gain, double floorDb = -240.0)
{
    return gain > 1.0e-12 ? 20.0 * std::log10(gain) : floorDb;
}

double rms(const std::vector<float>& x, int start = 0)
{
    double sum = 0.0;
    int count = 0;
    for (int i = std::max(0, start); i < static_cast<int>(x.size()); ++i)
    {
        sum += static_cast<double>(x[static_cast<size_t>(i)]) * x[static_cast<size_t>(i)];
        ++count;
    }
    return std::sqrt(sum / static_cast<double>(std::max(1, count)));
}

double peak(const std::vector<float>& x)
{
    double p = 0.0;
    for (auto v : x)
        p = std::max(p, std::abs(static_cast<double>(v)));
    return p;
}

std::vector<float> mono(const juce::AudioBuffer<float>& b)
{
    std::vector<float> out(static_cast<size_t>(b.getNumSamples()), 0.0f);
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            out[static_cast<size_t>(i)] += b.getSample(c, i) / static_cast<float>(b.getNumChannels());
    return out;
}

double dftMag(const std::vector<float>& x, double hz, int start = 0, int end = -1)
{
    if (end < 0 || end > static_cast<int>(x.size()))
        end = static_cast<int>(x.size());

    double re = 0.0;
    double im = 0.0;
    const auto omega = 2.0 * pi * hz / sampleRate;
    for (int i = std::max(0, start); i < end; ++i)
    {
        const auto phase = omega * static_cast<double>(i);
        const auto w = 0.5 - 0.5 * std::cos(2.0 * pi * static_cast<double>(i - start) / std::max(1, end - start - 1));
        re += static_cast<double>(x[static_cast<size_t>(i)]) * w * std::cos(phase);
        im -= static_cast<double>(x[static_cast<size_t>(i)]) * w * std::sin(phase);
    }
    return std::sqrt(re * re + im * im) * 2.0 / static_cast<double>(std::max(1, end - start));
}

double bandEnergyDb(const std::vector<float>& x, double lo, double hi)
{
    static constexpr std::array<double, 30> freqs {
        80, 120, 180, 250, 350, 500, 700, 900, 1200, 1600,
        2000, 2600, 3200, 4000, 5000, 5600, 6300, 7100, 8000, 9000,
        10000, 11000, 12000, 14000, 16000, 18000, 20000, 22000, 3000, 600
    };
    double sum = 0.0;
    int count = 0;
    for (auto f : freqs)
    {
        if (f < lo || f > hi)
            continue;
        const auto mag = dftMag(x, f, static_cast<int>(0.25 * sampleRate));
        sum += mag * mag;
        ++count;
    }
    return 10.0 * std::log10(std::max(sum / static_cast<double>(std::max(1, count)), 1.0e-24));
}

double correlation(const juce::AudioBuffer<float>& b)
{
    if (b.getNumChannels() < 2)
        return 1.0;

    double lr = 0.0;
    double ll = 0.0;
    double rr = 0.0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const auto l = static_cast<double>(b.getSample(0, i));
        const auto r = static_cast<double>(b.getSample(1, i));
        lr += l * r;
        ll += l * l;
        rr += r * r;
    }
    return lr / std::sqrt(std::max(ll * rr, 1.0e-24));
}

juce::AudioBuffer<float> makeSine(double hz, double ampDb, double seconds)
{
    const int n = static_cast<int>(seconds * sampleRate);
    juce::AudioBuffer<float> b(channels, n);
    const auto amp = static_cast<float>(dbToGain(ampDb));
    for (int i = 0; i < n; ++i)
    {
        const auto v = amp * std::sin(2.0 * pi * hz * static_cast<double>(i) / sampleRate);
        b.setSample(0, i, v);
        b.setSample(1, i, v);
    }
    return b;
}

juce::AudioBuffer<float> makeImpulse(double seconds, float amp = 0.8f)
{
    juce::AudioBuffer<float> b(channels, static_cast<int>(seconds * sampleRate));
    b.clear();
    b.setSample(0, 0, amp);
    b.setSample(1, 0, amp);
    return b;
}

juce::AudioBuffer<float> makeNoise(double ampDb, double seconds, bool sideOnly = false)
{
    juce::Random rng(4107);
    juce::AudioBuffer<float> b(channels, static_cast<int>(seconds * sampleRate));
    const auto amp = static_cast<float>(dbToGain(ampDb));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const auto v = (rng.nextFloat() * 2.0f - 1.0f) * amp;
        b.setSample(0, i, v);
        b.setSample(1, i, sideOnly ? -v : v);
    }
    return b;
}

juce::AudioBuffer<float> render(const juce::AudioBuffer<float>& input, RealtimeState state)
{
    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(blockSize), static_cast<juce::uint32>(channels) };
    SuperVoxAudioEngine engine;
    engine.prepare(spec);
    engine.reset();

    juce::AudioBuffer<float> out(input.getNumChannels(), input.getNumSamples());
    out.clear();
    juce::AudioBuffer<float> block(input.getNumChannels(), blockSize);

    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int c = 0; c < input.getNumChannels(); ++c)
            block.copyFrom(c, 0, input, c, pos, n);
        engine.process(block, state);
        for (int c = 0; c < input.getNumChannels(); ++c)
            out.copyFrom(c, pos, block, c, 0, n);
    }

    return out;
}

RealtimeState baseState()
{
    RealtimeState s;
    s.goAmount = 0.65f;
    return s;
}

RealtimeState neutralState()
{
    RealtimeState s;
    s.goAmount = 0.0f;
    s.eqEnable = false;
    s.compEnable = false;
    s.airExciterEnable = false;
    s.smartEqMix = 0.0f;
    s.colorDrive = 0.0f;
    s.crushAmount = 0.0f;
    s.parallelCompAmount = 0.0f;
    s.widenerAmount = 0.0f;
    s.spaceAmount = 0.0f;
    s.tubeMod1 = false;
    s.tubeMod2 = false;
    return s;
}

Metrics measure(const juce::AudioBuffer<float>& input, const juce::AudioBuffer<float>& output)
{
    const auto in = mono(input);
    const auto out = mono(output);
    Metrics m;
    m.rmsDeltaDb = gainToDb(rms(out) / std::max(rms(in), 1.0e-12));
    m.peakDeltaDb = gainToDb(peak(out) / std::max(peak(in), 1.0e-12));
    m.sibDeltaDb = bandEnergyDb(out, 5500.0, 10500.0) - bandEnergyDb(in, 5500.0, 10500.0);
    m.presenceDeltaDb = bandEnergyDb(out, 2000.0, 5000.0) - bandEnergyDb(in, 2000.0, 5000.0);
    m.lowMidDeltaDb = bandEnergyDb(out, 180.0, 800.0) - bandEnergyDb(in, 180.0, 800.0);
    m.correlation = correlation(output);
    return m;
}

std::string q(const std::string& s)
{
    return "\"" + s + "\"";
}

void writeMetric(std::ostream& os, const std::string& name, const Metrics& m, bool comma)
{
    os << "    " << q(name) << ": {"
       << "\"rms_delta_db\":" << m.rmsDeltaDb
       << ",\"peak_delta_db\":" << m.peakDeltaDb
       << ",\"sibilance_5k5_10k5_delta_db\":" << m.sibDeltaDb
       << ",\"presence_2k_5k_delta_db\":" << m.presenceDeltaDb
       << ",\"low_mid_180_800_delta_db\":" << m.lowMidDeltaDb
       << ",\"stereo_correlation\":" << m.correlation
       << "}" << (comma ? "," : "") << "\n";
}

double harmonicDb(const juce::AudioBuffer<float>& b, double harmonic)
{
    const auto x = mono(b);
    const auto f1 = dftMag(x, 1000.0, static_cast<int>(0.5 * sampleRate));
    const auto fh = dftMag(x, 1000.0 * harmonic, static_cast<int>(0.5 * sampleRate));
    return gainToDb(fh / std::max(f1, 1.0e-12));
}

double outputRmsDbForSine(double inputDb, const RealtimeState& state)
{
    auto in = makeSine(1000.0, inputDb, 2.0);
    auto out = render(in, state);
    return gainToDb(rms(mono(out), static_cast<int>(0.75 * sampleRate)));
}

std::map<std::string, double> freqResponse(const RealtimeState& state)
{
    std::map<std::string, double> result;
    for (double f : { 80.0, 180.0, 500.0, 1000.0, 3000.0, 6000.0, 8000.0, 12000.0, 16000.0 })
    {
        auto in = makeSine(f, -30.0, 2.0);
        auto out = render(in, state);
        const auto inMono = mono(in);
        const auto outMono = mono(out);
        result[std::to_string(static_cast<int>(f))] = gainToDb(dftMag(outMono, f, static_cast<int>(0.75 * sampleRate))
                                                               / std::max(dftMag(inMono, f, static_cast<int>(0.75 * sampleRate)), 1.0e-12));
    }
    return result;
}

double tailRmsDb(const juce::AudioBuffer<float>& b, double startSeconds)
{
    return gainToDb(rms(mono(b), static_cast<int>(startSeconds * sampleRate)));
}

void writeMap(std::ostream& os, const std::map<std::string, double>& values)
{
    os << "{";
    bool first = true;
    for (const auto& [k, v] : values)
    {
        os << (first ? "" : ",") << q(k) << ":" << v;
        first = false;
    }
    os << "}";
}

} // namespace

int main()
{
    std::filesystem::path outDir = "Docs/Phase4/PluginDoctor";
    std::filesystem::create_directories(outDir);
    std::ofstream os(outDir / "dsp_blackbox_probe_results.json");
    os << std::fixed << std::setprecision(4);

    const auto phrase = makeNoise(-30.0, 4.0);
    const auto side = makeNoise(-30.0, 4.0, true);
    const auto silence = juce::AudioBuffer<float>(channels, static_cast<int>(2.0 * sampleRate));

    std::vector<std::pair<std::string, RealtimeState>> states;
    states.push_back({ "neutral_minimum_processing", neutralState() });
    for (auto modeName : { std::string("streamer"), std::string("music") })
    {
        for (auto go : { 0.0f, 0.5f, 1.0f })
        {
            auto s = baseState();
            s.mode = modeName == "streamer" ? supervox::params::ModeSelect::streamer : supervox::params::ModeSelect::vocalist;
            s.goAmount = go;
            states.push_back({ modeName + "_go_" + std::to_string(static_cast<int>(go * 100.0f)), s });
        }
    }
    auto beast = baseState();
    beast.beastMode = true;
    states.push_back({ "beast_low_latency", beast });

    auto space0 = baseState(); space0.spaceAmount = 0.0f; states.push_back({ "space_0", space0 });
    auto space50 = baseState(); space50.spaceAmount = 0.5f; states.push_back({ "space_50", space50 });
    auto space100 = baseState(); space100.spaceAmount = 1.0f; states.push_back({ "space_100", space100 });
    auto delayOnly = baseState(); delayOnly.spaceAmount = 0.7f; delayOnly.reverbMix = 0.0f; delayOnly.delayAmount = 0.55f; states.push_back({ "delay_only", delayOnly });
    auto reverbOnly = baseState(); reverbOnly.spaceAmount = 0.7f; reverbOnly.delayAmount = 0.0f; reverbOnly.reverbMix = 1.0f; states.push_back({ "reverb_only", reverbOnly });
    auto revToDelay = baseState(); revToDelay.spaceAmount = 0.7f; revToDelay.spaceRouting = supervox::params::SpaceRouting::reverbIntoDelay; states.push_back({ "reverb_into_delay", revToDelay });

    os << "{\n";
    os << "  \"sample_rate\":" << sampleRate << ",\n";
    os << "  \"block_size\":" << blockSize << ",\n";
    os << "  \"plugin_doctor_gui_path\":\"/Applications/PluginDoctor.app\",\n";
    os << "  \"level_metrics\":{\n";
    for (size_t i = 0; i < states.size(); ++i)
        writeMetric(os, states[i].first, measure(phrase, render(phrase, states[i].second)), i + 1 < states.size());
    os << "  },\n";

    os << "  \"width_side_signal_metrics\":{\n";
    for (size_t i = 0; i < states.size(); ++i)
        writeMetric(os, states[i].first, measure(side, render(side, states[i].second)), i + 1 < states.size());
    os << "  },\n";

    os << "  \"silence_output_rms_db\":{\n";
    for (size_t i = 0; i < states.size(); ++i)
    {
        auto out = render(silence, states[i].second);
        os << "    " << q(states[i].first) << ":" << gainToDb(rms(mono(out))) << (i + 1 < states.size() ? "," : "") << "\n";
    }
    os << "  },\n";

    os << "  \"frequency_response_db\":{\n";
    for (size_t i = 0; i < states.size(); ++i)
    {
        os << "    " << q(states[i].first) << ":";
        writeMap(os, freqResponse(states[i].second));
        os << (i + 1 < states.size() ? "," : "") << "\n";
    }
    os << "  },\n";

    os << "  \"harmonics_1k_relative_db\":{\n";
    for (size_t i = 0; i < states.size(); ++i)
    {
        auto low = render(makeSine(1000.0, -18.0, 2.0), states[i].second);
        auto hot = render(makeSine(1000.0, -6.0, 2.0), states[i].second);
        os << "    " << q(states[i].first) << ":{"
           << "\"h2_at_minus18\":" << harmonicDb(low, 2.0)
           << ",\"h3_at_minus18\":" << harmonicDb(low, 3.0)
           << ",\"h2_at_minus6\":" << harmonicDb(hot, 2.0)
           << ",\"h3_at_minus6\":" << harmonicDb(hot, 3.0)
           << "}" << (i + 1 < states.size() ? "," : "") << "\n";
    }
    os << "  },\n";

    os << "  \"dynamics_curve_output_rms_db\":{\n";
    for (size_t i = 0; i < states.size(); ++i)
    {
        os << "    " << q(states[i].first) << ":{";
        bool first = true;
        for (double inputDb : { -48.0, -36.0, -24.0, -18.0, -12.0, -6.0, -3.0 })
        {
            os << (first ? "" : ",") << q(std::to_string(static_cast<int>(inputDb))) << ":" << outputRmsDbForSine(inputDb, states[i].second);
            first = false;
        }
        os << "}" << (i + 1 < states.size() ? "," : "") << "\n";
    }
    os << "  },\n";

    os << "  \"space_tail_rms_db\":{\n";
    for (size_t i = 0; i < states.size(); ++i)
    {
        auto out = render(makeImpulse(4.0), states[i].second);
        os << "    " << q(states[i].first) << ":{"
           << "\"tail_after_200ms\":" << tailRmsDb(out, 0.2)
           << ",\"tail_after_1s\":" << tailRmsDb(out, 1.0)
           << ",\"peak_db\":" << gainToDb(peak(mono(out)))
           << "}" << (i + 1 < states.size() ? "," : "") << "\n";
    }
    os << "  },\n";

    os << "  \"ai_frontend_real_vocal_metrics_file\":\"Docs/Phase4/VocalTests/Reports/real_vocal_ai_frontend_metrics.json\"\n";
    os << "}\n";
    os.close();

    std::cout << "Wrote " << (outDir / "dsp_blackbox_probe_results.json") << "\n";
    return 0;
}
