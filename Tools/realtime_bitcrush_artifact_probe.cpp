#include "AI/AiFrontend.h"
#include "DSP/RealtimeState.h"
#include "DSP/SmartMicLevel.h"
#include "DSP/SuperDSPBase.h"
#include "DSP/SuperVoxAudioEngine.h"

#include <algorithm>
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
constexpr int channels = 2;
constexpr double pi = 3.1415926535897932384626433832795;

using supervox::ai::AiFrontend;
using supervox::ai::CleanupProfile;
using supervox::dsp::RealtimeState;

double dbToGain(double db)
{
    return std::pow(10.0, db / 20.0);
}

double gainToDb(double gain)
{
    return gain > 1.0e-14 ? 20.0 * std::log10(gain) : -280.0;
}

double deterministicNoise(int sample, double seed)
{
    const auto x = std::sin((static_cast<double>(sample) + 1.0) * (13.137 + seed) + seed * 71.91) * 31537.141;
    return 2.0 * (x - std::floor(x)) - 1.0;
}

enum class InputKind { cleanVocal, noisyVocal, quietVocal, breathTailSilence, rightOnlyNoisy };
enum class StageKind { input, aiOnly, dspOnly, fullChain, streamerFull };

struct Metrics
{
    double rmsDb = -280.0;
    double peakDb = -280.0;
    double residualDb = -280.0;
    double roughness = 0.0;
    double roughnessDeltaDb = 0.0;
    double zeroCrossRate = 0.0;
    double maxStep = 0.0;
    double maxBoundaryExcess = 0.0;
    int clickBlocks = 0;
    int nonFinite = 0;
    bool pass = false;
};

double envelope(double t, bool quiet)
{
    const auto level = quiet ? 0.28 : 1.0;
    if (t >= 0.22 && t < 1.90)
        return level * std::min(1.0, (t - 0.22) / 0.018) * std::min(1.0, (1.90 - t) / 0.180);
    if (t >= 3.20 && t < 5.35)
        return level * 0.84 * std::min(1.0, (t - 3.20) / 0.024) * std::min(1.0, (5.35 - t) / 0.260);
    return 0.0;
}

juce::AudioBuffer<float> makeInput(InputKind kind)
{
    const int samples = static_cast<int>(sampleRate * 7.0);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        const auto quiet = kind == InputKind::quietVocal || kind == InputKind::breathTailSilence;
        const auto env = kind == InputKind::breathTailSilence ? 0.0 : envelope(t, quiet);
        const auto breath = ((t > 0.06 && t < 0.19) || (t > 2.76 && t < 3.08))
            ? dbToGain(-42.0) * (0.45 * deterministicNoise(i, 2.5) + 0.22 * std::sin(2.0 * pi * 6200.0 * t))
            : 0.0;
        const auto tail = (kind == InputKind::breathTailSilence && t > 4.3)
            ? dbToGain(-48.0) * std::exp(-(t - 4.3) / 0.70) * std::sin(2.0 * pi * 440.0 * t)
            : 0.0;
        const auto consonant = std::fmod(t + 0.025, 0.61) < 0.024
            ? dbToGain(-39.0) * std::sin(2.0 * pi * 7200.0 * t)
            : 0.0;
        const auto voice = env * dbToGain(-23.0)
            * (std::sin(2.0 * pi * 173.0 * t)
               + 0.43 * std::sin(2.0 * pi * 346.0 * t + 0.17)
               + 0.18 * std::sin(2.0 * pi * 2280.0 * t + 0.52))
            + consonant * env + breath + tail;
        const auto room = dbToGain(-61.0)
            * (0.40 * deterministicNoise(i, 1.0)
               + 0.20 * std::sin(2.0 * pi * 128.0 * t)
               + 0.16 * std::sin(2.0 * pi * 7800.0 * t + 0.8));
        const auto noise = (kind == InputKind::noisyVocal || kind == InputKind::rightOnlyNoisy)
            ? dbToGain(-39.0)
                * (0.52 * deterministicNoise(i, 7.0)
                   + 0.24 * std::sin(2.0 * pi * 3700.0 * t)
                   + 0.18 * std::sin(2.0 * pi * 9600.0 * t + 1.5))
            : 0.0;
        const auto value = static_cast<float>(voice + room + noise);
        const auto idle = static_cast<float>(dbToGain(-68.0) * std::sin(2.0 * pi * 8100.0 * t + 0.5));

        if (kind == InputKind::rightOnlyNoisy)
        {
            buffer.setSample(0, i, idle);
            buffer.setSample(1, i, value);
        }
        else
        {
            buffer.setSample(0, i, value);
            buffer.setSample(1, i, value);
        }
    }

    return buffer;
}

RealtimeState musicState()
{
    RealtimeState state;
    state.mode = supervox::params::ModeSelect::vocalist;
    state.aiCleanupProfile = CleanupProfile::natural;
    state.goAmount = 0.70f;
    state.spaceAmount = 0.10f;
    state.reverbMix = 0.35f;
    state.delayAmount = 0.10f;
    state.crushAmount = 0.38f;
    state.colorDrive = 0.50f;
    state.parallelCompAmount = 0.42f;
    state.widenerAmount = 0.20f;
    return state;
}

RealtimeState streamerState()
{
    auto state = musicState();
    state.mode = supervox::params::ModeSelect::streamer;
    state.aiCleanupProfile = CleanupProfile::streamer;
    state.spaceAmount = 0.01f;
    state.reverbMix = 0.02f;
    state.delayAmount = 0.0f;
    state.crushAmount = 0.28f;
    state.parallelCompAmount = 0.30f;
    state.widenerAmount = 0.04f;
    return state;
}

juce::AudioBuffer<float> render(const juce::AudioBuffer<float>& input, StageKind stage, int blockSize)
{
    juce::AudioBuffer<float> output(channels, input.getNumSamples());
    output.clear();
    juce::AudioBuffer<float> block(channels, blockSize);
    const juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(blockSize), static_cast<juce::uint32>(channels) };
    AiFrontend ai;
    supervox::dsp::SuperDSPBase dsp;
    supervox::dsp::SuperVoxAudioEngine engine;
    ai.prepare(sampleRate, blockSize, channels);
    dsp.prepare(spec);
    engine.prepare(spec);
    auto state = stage == StageKind::streamerFull ? streamerState() : musicState();

    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int ch = 0; ch < channels; ++ch)
            block.copyFrom(ch, 0, input, ch, pos, n);

        juce::ScopedNoDenormals noDenormals;
        switch (stage)
        {
            case StageKind::input:
                break;
            case StageKind::aiOnly:
                ai.process(block, false, CleanupProfile::natural);
                break;
            case StageKind::dspOnly:
                dsp.process(block, state);
                break;
            case StageKind::fullChain:
                engine.process(block, state);
                break;
            case StageKind::streamerFull:
                engine.process(block, state);
                break;
        }

        for (int ch = 0; ch < channels; ++ch)
            output.copyFrom(ch, pos, block, ch, 0, n);
    }

    return output;
}

Metrics measure(const juce::AudioBuffer<float>& reference,
                const juce::AudioBuffer<float>& output,
                int blockSize)
{
    Metrics m;
    double sum = 0.0;
    double peak = 0.0;
    double residual = 0.0;
    double derivative = 0.0;
    double residualDerivative = 0.0;
    double refDerivative = 0.0;
    int zeroCross = 0;
    int total = 0;
    for (int ch = 0; ch < output.getNumChannels(); ++ch)
    {
        float prev = 0.0f;
        float prevRef = 0.0f;
        float prevResidual = 0.0f;
        for (int i = 0; i < output.getNumSamples(); ++i)
        {
            const auto raw = output.getSample(ch, i);
            const auto rawRef = reference.getSample(ch, i);
            if (! std::isfinite(raw))
                ++m.nonFinite;
            const auto x = std::isfinite(raw) ? static_cast<double>(raw) : 0.0;
            const auto ref = std::isfinite(rawRef) ? static_cast<double>(rawRef) : 0.0;
            const auto diff = x - ref;
            sum += x * x;
            peak = std::max(peak, std::abs(x));
            residual += diff * diff;
            const auto dx = static_cast<double>(raw - prev);
            const auto dRef = static_cast<double>(rawRef - prevRef);
            const auto dRes = static_cast<double>(static_cast<float>(diff) - prevResidual);
            derivative += dx * dx;
            refDerivative += dRef * dRef;
            residualDerivative += dRes * dRes;
            m.maxStep = std::max(m.maxStep, std::abs(dx));
            if ((raw >= 0.0f) != (prev >= 0.0f))
                ++zeroCross;
            prev = raw;
            prevRef = rawRef;
            prevResidual = static_cast<float>(diff);
            ++total;
        }
    }

    for (int pos = blockSize; pos < output.getNumSamples(); pos += blockSize)
    {
        auto maxOut = 0.0;
        auto maxRef = 0.0;
        for (int ch = 0; ch < output.getNumChannels(); ++ch)
        {
            maxOut = std::max(maxOut, std::abs(static_cast<double>(output.getSample(ch, pos) - output.getSample(ch, pos - 1))));
            maxRef = std::max(maxRef, std::abs(static_cast<double>(reference.getSample(ch, pos) - reference.getSample(ch, pos - 1))));
        }
        const auto excess = std::max(0.0, maxOut - (maxRef * 2.5 + 0.010));
        m.maxBoundaryExcess = std::max(m.maxBoundaryExcess, excess);
        if (excess > 0.045)
            ++m.clickBlocks;
    }

    m.rmsDb = gainToDb(std::sqrt(sum / static_cast<double>(std::max(1, total))));
    m.peakDb = gainToDb(peak);
    m.residualDb = gainToDb(std::sqrt(residual / static_cast<double>(std::max(1, total))));
    m.roughness = std::sqrt(derivative / static_cast<double>(std::max(1, total)));
    const auto residualRoughness = std::sqrt(residualDerivative / static_cast<double>(std::max(1, total)));
    const auto refRoughness = std::sqrt(refDerivative / static_cast<double>(std::max(1, total)));
    m.roughnessDeltaDb = gainToDb(residualRoughness / std::max(1.0e-9, refRoughness));
    m.zeroCrossRate = static_cast<double>(zeroCross) / static_cast<double>(std::max(1, total));
    m.pass = m.nonFinite == 0
        && m.clickBlocks == 0
        && m.maxBoundaryExcess < 0.045
        && m.roughnessDeltaDb < 7.5
        && m.residualDb < -12.0;
    return m;
}

void writeMetrics(std::ofstream& os, const Metrics& m)
{
    os << "{"
       << "\"pass\":" << (m.pass ? "true" : "false")
       << ",\"rms_db\":" << m.rmsDb
       << ",\"peak_db\":" << m.peakDb
       << ",\"residual_db\":" << m.residualDb
       << ",\"roughness\":" << m.roughness
       << ",\"roughness_delta_db\":" << m.roughnessDeltaDb
       << ",\"zero_cross_rate\":" << m.zeroCrossRate
       << ",\"max_step\":" << m.maxStep
       << ",\"max_boundary_excess\":" << m.maxBoundaryExcess
       << ",\"click_blocks\":" << m.clickBlocks
       << ",\"non_finite\":" << m.nonFinite
       << "}";
}

const char* stageName(StageKind stage)
{
    switch (stage)
    {
        case StageKind::input: return "input";
        case StageKind::aiOnly: return "ai_only";
        case StageKind::dspOnly: return "dsp_only";
        case StageKind::fullChain: return "full_chain";
        case StageKind::streamerFull: return "streamer_full";
    }
    return "unknown";
}

const char* inputName(InputKind kind)
{
    switch (kind)
    {
        case InputKind::cleanVocal: return "clean_vocal";
        case InputKind::noisyVocal: return "noisy_vocal";
        case InputKind::quietVocal: return "quiet_vocal";
        case InputKind::breathTailSilence: return "breath_tail_silence";
        case InputKind::rightOnlyNoisy: return "right_only_noisy";
    }
    return "unknown";
}

} // namespace

int main()
{
    std::filesystem::create_directories("Docs/Phase4/LowBufferRealtimeFix");
    const std::vector<int> blockSizes { 32, 64, 128, 256, 512, 1024 };
    const std::vector<InputKind> inputs { InputKind::cleanVocal, InputKind::noisyVocal, InputKind::quietVocal,
                                          InputKind::breathTailSilence, InputKind::rightOnlyNoisy };
    const std::vector<StageKind> stages { StageKind::aiOnly, StageKind::dspOnly, StageKind::fullChain, StageKind::streamerFull };

    bool allPass = true;
    std::ofstream os("Docs/Phase4/LowBufferRealtimeFix/realtime_bitcrush_artifact_probe.json");
    os << std::fixed << std::setprecision(6)
       << "{\n"
       << "  \"sample_rate\": " << sampleRate << ",\n"
       << "  \"cases\": {\n";

    auto caseIndex = 0;
    const auto totalCases = inputs.size() * blockSizes.size() * stages.size();
    for (auto inputKind : inputs)
    {
        const auto input = makeInput(inputKind);
        for (auto blockSize : blockSizes)
        {
            const auto reference = render(input, StageKind::input, blockSize);
            for (auto stage : stages)
            {
                const auto output = render(input, stage, blockSize);
                const auto metrics = measure(reference, output, blockSize);
                allPass = allPass && metrics.pass;
                const auto name = std::string(inputName(inputKind)) + "_" + stageName(stage) + "_" + std::to_string(blockSize);
                std::cout << name
                          << " pass=" << (metrics.pass ? "true" : "false")
                          << " residual_db=" << metrics.residualDb
                          << " roughness_delta_db=" << metrics.roughnessDeltaDb
                          << " boundary=" << metrics.maxBoundaryExcess
                          << " nonfinite=" << metrics.nonFinite
                          << "\n";

                os << "    \"" << name << "\": ";
                writeMetrics(os, metrics);
                os << (++caseIndex < static_cast<int>(totalCases) ? "," : "") << "\n";
            }
        }
    }

    os << "  },\n"
       << "  \"overall_pass\": " << (allPass ? "true" : "false") << "\n"
       << "}\n";

    std::cout << "realtime_bitcrush_artifact_probe=" << (allPass ? "PASS" : "FAIL") << "\n";
    return allPass ? 0 : 1;
}
