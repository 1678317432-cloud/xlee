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
    return gain > 1.0e-14 ? 20.0 * std::log10(gain) : -280.0;
}

double deterministicNoise(int sample, double seed = 0.0)
{
    const auto x = std::sin((static_cast<double>(sample) + 1.0) * (12.9898 + seed) + seed * 78.233) * 43758.5453;
    return 2.0 * (x - std::floor(x)) - 1.0;
}

supervox::dsp::RealtimeState baseState()
{
    supervox::dsp::RealtimeState state;
    state.goAmount = 1.0f;
    state.eqEnable = false;
    state.compEnable = false;
    state.airExciterEnable = false;
    state.smartEqMix = 0.0f;
    state.crushAmount = 0.0f;
    state.colorDrive = 0.0f;
    state.parallelCompAmount = 0.0f;
    state.widenerAmount = 0.0f;
    state.spaceAmount = 0.0f;
    state.reverbMix = 0.0f;
    state.delayAmount = 0.0f;
    state.delayFeedback = 0.0f;
    state.tubeMod1 = false;
    state.tubeMod2 = false;
    return state;
}

juce::AudioBuffer<float> makeSine(double hz, double ampDb, double seconds)
{
    const int samples = static_cast<int>(seconds * sampleRate);
    juce::AudioBuffer<float> buffer(channels, samples);
    const auto amp = static_cast<float>(dbToGain(ampDb));
    for (int sample = 0; sample < samples; ++sample)
    {
        const auto value = amp * static_cast<float>(std::sin(2.0 * pi * hz * static_cast<double>(sample) / sampleRate));
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }
    return buffer;
}

juce::AudioBuffer<float> makeNoise(double ampDb, double seconds)
{
    const int samples = static_cast<int>(seconds * sampleRate);
    juce::AudioBuffer<float> buffer(channels, samples);
    const auto amp = static_cast<float>(dbToGain(ampDb));
    for (int sample = 0; sample < samples; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto value = static_cast<float>(amp * (0.36 * deterministicNoise(sample, 1.0)
            + 0.20 * std::sin(2.0 * pi * 120.0 * t)
            + 0.16 * std::sin(2.0 * pi * 380.0 * t + 0.3)
            + 0.13 * std::sin(2.0 * pi * 2400.0 * t + 1.1)
            + 0.11 * std::sin(2.0 * pi * 11800.0 * t + 0.7)));
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }
    return buffer;
}

juce::AudioBuffer<float> makeVocalTransientProbe()
{
    const int samples = static_cast<int>(4.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();
    for (int sample = 0; sample < samples; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        auto phrase = 0.0;
        if (t >= 0.35 && t < 2.60)
        {
            const auto attack = std::min(1.0, (t - 0.35) / 0.018);
            const auto release = std::min(1.0, (2.60 - t) / 0.240);
            phrase = std::min(attack, release);
        }

        const auto frontEdge = (t >= 0.350 && t < 0.385) ? std::exp(-(t - 0.350) / 0.010) : 0.0;
        const auto body = phrase * dbToGain(-18.0)
            * (std::sin(2.0 * pi * 170.0 * t)
               + 0.46 * std::sin(2.0 * pi * 340.0 * t + 0.2)
               + 0.20 * std::sin(2.0 * pi * 1150.0 * t + 0.5)
               + 0.11 * std::sin(2.0 * pi * 3200.0 * t + 0.9));
        const auto transient = frontEdge * dbToGain(-11.0)
            * (std::sin(2.0 * pi * 2100.0 * t)
               + 0.38 * std::sin(2.0 * pi * 4200.0 * t)
               + 0.16 * std::sin(2.0 * pi * 8200.0 * t));
        const auto value = static_cast<float>(body + transient);
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }
    return buffer;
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
    output.clear();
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

std::vector<float> mono(const juce::AudioBuffer<float>& buffer)
{
    std::vector<float> out(static_cast<std::size_t>(buffer.getNumSamples()), 0.0f);
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            out[static_cast<std::size_t>(sample)] += buffer.getSample(channel, sample) / static_cast<float>(buffer.getNumChannels());
    return out;
}

double rms(const juce::AudioBuffer<float>& buffer, int startSample = 0, int endSample = -1)
{
    if (endSample < 0 || endSample > buffer.getNumSamples())
        endSample = buffer.getNumSamples();

    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        for (int sample = std::max(0, startSample); sample < endSample; ++sample)
        {
            const auto value = static_cast<double>(buffer.getSample(channel, sample));
            sum += value * value;
            ++count;
        }
    }
    return std::sqrt(sum / static_cast<double>(std::max(1, count)));
}

double peak(const juce::AudioBuffer<float>& buffer, int startSample = 0, int endSample = -1)
{
    if (endSample < 0 || endSample > buffer.getNumSamples())
        endSample = buffer.getNumSamples();

    double value = 0.0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = std::max(0, startSample); sample < endSample; ++sample)
            value = std::max(value, std::abs(static_cast<double>(buffer.getSample(channel, sample))));
    return value;
}

double dftMag(const juce::AudioBuffer<float>& buffer, double hz, double startSeconds = 0.65, double endSeconds = 1.90)
{
    const auto x = mono(buffer);
    const auto start = std::max(0, static_cast<int>(startSeconds * sampleRate));
    const auto end = std::min(static_cast<int>(x.size()), static_cast<int>(endSeconds * sampleRate));
    const auto omega = 2.0 * pi * hz / sampleRate;
    double re = 0.0;
    double im = 0.0;
    for (int sample = start; sample < end; ++sample)
    {
        const auto window = 0.5 - 0.5 * std::cos(2.0 * pi * static_cast<double>(sample - start) / std::max(1, end - start - 1));
        const auto phase = omega * static_cast<double>(sample);
        const auto value = static_cast<double>(x[static_cast<std::size_t>(sample)]) * window;
        re += value * std::cos(phase);
        im -= value * std::sin(phase);
    }
    return std::sqrt(re * re + im * im) * 2.0 / static_cast<double>(std::max(1, end - start));
}

double responseDeltaDb(double hz, const supervox::dsp::RealtimeState& state)
{
    const auto input = makeSine(hz, -30.0, 2.25);
    const auto baseline = renderDsp(input, baseState(), 256);
    const auto output = renderDsp(input, state, 256);
    return gainToDb(dftMag(output, hz) / std::max(dftMag(baseline, hz), 1.0e-14));
}

double bandRmsDb(const juce::AudioBuffer<float>& buffer, double lowHz, double highHz)
{
    const auto lowCoeff = 1.0 - std::exp(-2.0 * pi * lowHz / sampleRate);
    const auto highCoeff = highHz >= sampleRate * 0.49 ? 0.0 : 1.0 - std::exp(-2.0 * pi * highHz / sampleRate);
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        double lowState = 0.0;
        double highState = 0.0;
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const auto input = static_cast<double>(buffer.getSample(channel, sample));
            lowState += lowCoeff * (input - lowState);
            if (highHz < sampleRate * 0.49)
                highState += highCoeff * (input - highState);

            if (sample >= static_cast<int>(0.55 * sampleRate))
            {
                const auto band = highHz >= sampleRate * 0.49 ? input - lowState : highState - lowState;
                sum += band * band;
                ++count;
            }
        }
    }
    return gainToDb(std::sqrt(sum / static_cast<double>(std::max(1, count))));
}

double harmonicDb(const juce::AudioBuffer<float>& buffer, double harmonic)
{
    const auto fundamental = dftMag(buffer, 1000.0, 0.70, 1.85);
    const auto overtone = dftMag(buffer, 1000.0 * harmonic, 0.70, 1.85);
    return gainToDb(overtone / std::max(fundamental, 1.0e-14));
}

bool finiteAndBoundarySafe(const juce::AudioBuffer<float>& output, double maxBoundary)
{
    for (int channel = 0; channel < output.getNumChannels(); ++channel)
    {
        for (int sample = 0; sample < output.getNumSamples(); ++sample)
        {
            if (! std::isfinite(output.getSample(channel, sample)))
                return false;
        }
    }

    double previous = 0.0;
    double maxStep = 0.0;
    for (int sample = 0; sample < output.getNumSamples(); ++sample)
    {
        const auto current = static_cast<double>(output.getSample(0, sample));
        maxStep = std::max(maxStep, std::abs(current - previous));
        previous = current;
    }
    return maxStep < maxBoundary;
}
} // namespace

int main()
{
    std::cout << std::fixed << std::setprecision(4);

    auto lowEq = baseState();
    lowEq.eqEnable = true;
    lowEq.eqSmart = false;
    lowEq.eqGainDbBands = { 12.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    lowEq.eqGainDb = 0.0f;
    const auto low80 = responseDeltaDb(80.0, lowEq);
    const auto low180 = responseDeltaDb(180.0, lowEq);
    const auto low500 = responseDeltaDb(500.0, lowEq);

    auto highEq = baseState();
    highEq.eqEnable = true;
    highEq.eqSmart = false;
    highEq.eqGainDbBands = { 0.0f, 0.0f, 0.0f, 0.0f, 12.0f };
    highEq.eqGainDb = 0.0f;
    const auto high8k = responseDeltaDb(8000.0, highEq);
    const auto high12k = responseDeltaDb(12000.0, highEq);
    const auto high16k = responseDeltaDb(16000.0, highEq);

    auto presenceEq = baseState();
    presenceEq.eqEnable = true;
    presenceEq.eqSmart = false;
    presenceEq.eqGainDbBands = { 0.0f, 0.0f, 0.0f, 12.0f, 0.0f };
    presenceEq.eqGainDb = 0.0f;
    const auto presence3k = responseDeltaDb(3000.0, presenceEq);
    const auto presence6k = responseDeltaDb(6000.0, presenceEq);
    const auto presence9k = responseDeltaDb(9000.0, presenceEq);

    auto comp = baseState();
    comp.compEnable = true;
    comp.compSmart = true;
    comp.compThresholdDb = -28.0f;
    comp.compRatio = 6.0f;
    comp.compAttackMs = 8.0f;
    comp.compReleaseMs = 150.0f;
    comp.compGainDb = 0.0f;
    const auto vocal = makeVocalTransientProbe();
    const auto vocalBase = renderDsp(vocal, baseState(), 128);
    const auto vocalComp = renderDsp(vocal, comp, 128);
    const auto transientStart = static_cast<int>(0.350 * sampleRate);
    const auto transientEnd = static_cast<int>(0.430 * sampleRate);
    const auto bodyStart = static_cast<int>(0.700 * sampleRate);
    const auto bodyEnd = static_cast<int>(2.250 * sampleRate);
    const auto compTransientDelta = gainToDb(peak(vocalComp, transientStart, transientEnd)
                                             / std::max(peak(vocalBase, transientStart, transientEnd), 1.0e-14));
    const auto compBodyDelta = gainToDb(rms(vocalComp, bodyStart, bodyEnd)
                                        / std::max(rms(vocalBase, bodyStart, bodyEnd), 1.0e-14));
    const auto compTone = renderDsp(makeSine(1000.0, -10.0, 2.25), comp, 128);
    const auto compH2 = harmonicDb(compTone, 2.0);
    const auto compH3 = harmonicDb(compTone, 3.0);

    auto tape = baseState();
    tape.colorDrive = 0.86f;
    const auto tapeTone = renderDsp(makeSine(1000.0, -12.0, 2.25), tape, 128);
    const auto tapeH2 = harmonicDb(tapeTone, 2.0);
    const auto tapeH3 = harmonicDb(tapeTone, 3.0);
    const auto texture = makeNoise(-24.0, 2.50);
    const auto textureBase = renderDsp(texture, baseState(), 128);
    const auto textureTape = renderDsp(texture, tape, 128);
    const auto tapeRmsDelta = gainToDb(rms(textureTape, static_cast<int>(0.55 * sampleRate))
                                       / std::max(rms(textureBase, static_cast<int>(0.55 * sampleRate)), 1.0e-14));
    const auto tapeBodyDelta = bandRmsDb(textureTape, 100.0, 330.0) - bandRmsDb(textureBase, 100.0, 330.0);
    const auto tapeAirDelta = bandRmsDb(textureTape, 9000.0, 18000.0) - bandRmsDb(textureBase, 9000.0, 18000.0);

    bool lowBufferSafe = true;
    for (const auto blockSize : { 32, 64, 128 })
        lowBufferSafe = lowBufferSafe && finiteAndBoundarySafe(renderDsp(texture, tape, blockSize), 0.45);

    const auto highMaximum = std::max({ high8k, high12k, high16k });
    const auto highMinimum = std::min({ high8k, high12k, high16k });
    const auto eqPass = low80 > 1.15
        && low180 > 2.65
        && low500 < low180 - 0.85
        && high8k > 0.50
        && high12k > 0.40
        && high16k > 0.85
        && highMaximum - highMinimum < 1.50
        && presence6k > 2.40
        && presence6k - presence3k < 3.40
        && presence6k - presence9k < 4.50;

    const auto compPass = compBodyDelta < -1.25
        && compTransientDelta > -3.25
        && compH2 > -72.0
        && compH2 < -42.0
        && compH3 > -78.0
        && compH3 < -38.0;

    const auto tapePass = tapeH2 > -70.0
        && tapeH2 < -38.0
        && tapeH3 > -68.0
        && tapeH3 < -30.0
        && tapeRmsDelta > -0.85
        && tapeRmsDelta < 0.85
        && tapeBodyDelta > -0.30
        && tapeAirDelta > -1.15
        && tapeAirDelta < 0.75
        && lowBufferSafe;

    std::cout << "eq_low80_delta_db=" << low80 << "\n"
              << "eq_low180_delta_db=" << low180 << "\n"
              << "eq_low500_delta_db=" << low500 << "\n"
              << "eq_high8k_delta_db=" << high8k << "\n"
              << "eq_high12k_delta_db=" << high12k << "\n"
              << "eq_high16k_delta_db=" << high16k << "\n"
              << "eq_presence3k_delta_db=" << presence3k << "\n"
              << "eq_presence6k_delta_db=" << presence6k << "\n"
              << "eq_presence9k_delta_db=" << presence9k << "\n"
              << "comp_transient_delta_db=" << compTransientDelta << "\n"
              << "comp_body_delta_db=" << compBodyDelta << "\n"
              << "comp_h2_db=" << compH2 << "\n"
              << "comp_h3_db=" << compH3 << "\n"
              << "tape_h2_db=" << tapeH2 << "\n"
              << "tape_h3_db=" << tapeH3 << "\n"
              << "tape_rms_delta_db=" << tapeRmsDelta << "\n"
              << "tape_body_delta_db=" << tapeBodyDelta << "\n"
              << "tape_air_delta_db=" << tapeAirDelta << "\n"
              << "low_buffer_safe=" << (lowBufferSafe ? 1 : 0) << "\n"
              << "eq_pass=" << (eqPass ? 1 : 0) << "\n"
              << "comp_pass=" << (compPass ? 1 : 0) << "\n"
              << "tape_pass=" << (tapePass ? 1 : 0) << "\n";

    const auto pass = eqPass && compPass && tapePass;
    std::cout << "v2_a3_eq_comp_tape_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
