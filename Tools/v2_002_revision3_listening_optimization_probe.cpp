#include "Core/SuperVoxPreset.h"
#include "DSP/SuperDSPBase.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iostream>

namespace
{
constexpr auto sampleRate = 48000.0;
constexpr auto channels = 2;
constexpr auto blockSize = 64;
constexpr auto pi = juce::MathConstants<double>::pi;

struct VoiceProfile
{
    const char* name;
    double fundamentalHz;
    float bodyLevel;
    float sibilanceLevel;
    bool singing;
};

double toDb(double value) noexcept
{
    return value > 1.0e-14 ? 20.0 * std::log10(value) : -280.0;
}

double phraseEnvelope(double time, bool singing) noexcept
{
    if (time < 0.18 || time >= 2.82)
        return 0.0;

    const auto attack = std::min(1.0, (time - 0.18) / (singing ? 0.16 : 0.08));
    const auto release = std::min(1.0, (2.82 - time) / (singing ? 0.28 : 0.14));
    return attack * release;
}

double sibilanceEnvelope(double time) noexcept
{
    constexpr std::array<double, 4> starts {{ 0.62, 1.12, 1.72, 2.30 }};
    for (const auto start : starts)
    {
        constexpr auto length = 0.105;
        if (time >= start && time < start + length)
            return std::sin(pi * (time - start) / length);
    }

    return 0.0;
}

juce::AudioBuffer<float> makeVoice(const VoiceProfile& profile)
{
    const auto sampleCount = static_cast<int>(3.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto time = static_cast<double>(sample) / sampleRate;
        const auto voiceEnv = phraseEnvelope(time, profile.singing);
        const auto vibrato = profile.singing ? 1.0 + 0.012 * std::sin(2.0 * pi * 5.2 * time) : 1.0;
        const auto f0 = profile.fundamentalHz * vibrato;
        const auto body = voiceEnv * profile.bodyLevel
            * (std::sin(2.0 * pi * f0 * time)
               + 0.42 * std::sin(2.0 * pi * f0 * 2.0 * time + 0.17)
               + 0.23 * std::sin(2.0 * pi * 900.0 * time + 0.31)
               + 0.12 * std::sin(2.0 * pi * 2450.0 * time + 0.48));
        const auto essEnv = sibilanceEnvelope(time);
        const auto sibilance = essEnv * profile.sibilanceLevel
            * (0.74 * std::sin(2.0 * pi * 4100.0 * time)
               + 0.92 * std::sin(2.0 * pi * 6100.0 * time + 0.24)
               + 0.70 * std::sin(2.0 * pi * 7900.0 * time + 0.63));
        const auto air = voiceEnv * 0.0022 * std::sin(2.0 * pi * 12500.0 * time + 0.2);
        const auto value = static_cast<float>(body + sibilance + air);
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }

    return buffer;
}

supervox::dsp::RealtimeState neutralState() noexcept
{
    supervox::dsp::RealtimeState state;
    state.mode = supervox::params::ModeSelect::vocalist;
    state.goAmount = 0.85f;
    state.beastMode = true;
    state.eqEnable = false;
    state.compEnable = false;
    state.airExciterEnable = false;
    state.smartEqMix = 0.0f;
    state.colorDrive = 0.0f;
    state.crushAmount = 0.0f;
    state.tubeMod1 = false;
    state.tubeMod2 = false;
    state.parallelCompAmount = 0.0f;
    state.widenerAmount = 0.0f;
    state.spaceAmount = 0.0f;
    state.reverbMix = 0.0f;
    state.delayAmount = 0.0f;
    state.delayFeedback = 0.0f;
    return state;
}

struct RenderResult
{
    juce::AudioBuffer<float> audio;
    float maximumDeEssReductionDb = 0.0f;
    float maximumSpaceDuckingReductionDb = 0.0f;
    float finalSpaceDuckingReductionDb = 0.0f;
};

RenderResult render(const juce::AudioBuffer<float>& input,
                    const supervox::dsp::RealtimeState& state)
{
    supervox::dsp::SuperDSPBase dsp;
    dsp.prepare({ sampleRate, static_cast<juce::uint32>(blockSize), channels });
    dsp.reset();

    RenderResult result { juce::AudioBuffer<float>(channels, input.getNumSamples()) };
    result.audio.clear();
    juce::AudioBuffer<float> block(channels, blockSize);
    for (int position = 0; position < input.getNumSamples(); position += blockSize)
    {
        const auto samples = std::min(blockSize, input.getNumSamples() - position);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, position, samples);

        dsp.process(block, state);
        result.maximumDeEssReductionDb = juce::jmax(result.maximumDeEssReductionDb,
                                                    dsp.getLastMainDeEssReductionDb());
        result.maximumSpaceDuckingReductionDb = juce::jmax(
            result.maximumSpaceDuckingReductionDb,
            dsp.getLastSpaceDuckingReductionDb());
        result.finalSpaceDuckingReductionDb = dsp.getLastSpaceDuckingReductionDb();
        for (int channel = 0; channel < channels; ++channel)
            result.audio.copyFrom(channel, position, block, channel, 0, samples);
    }

    return result;
}

double projectionMagnitude(const juce::AudioBuffer<float>& buffer,
                           double frequencyHz,
                           double startSeconds = 0.30,
                           double endSeconds = 2.75)
{
    const auto start = std::max(0, static_cast<int>(startSeconds * sampleRate));
    const auto end = std::min(buffer.getNumSamples(), static_cast<int>(endSeconds * sampleRate));
    double sinProjection = 0.0;
    double cosProjection = 0.0;
    for (int sample = start; sample < end; ++sample)
    {
        const auto phase = 2.0 * pi * frequencyHz * static_cast<double>(sample) / sampleRate;
        const auto value = static_cast<double>(buffer.getSample(0, sample));
        sinProjection += value * std::sin(phase);
        cosProjection += value * std::cos(phase);
    }

    return std::hypot(sinProjection, cosProjection) / static_cast<double>(std::max(1, end - start));
}

double relativeBandDelta(const juce::AudioBuffer<float>& input,
                         const juce::AudioBuffer<float>& output,
                         const std::array<double, 3>& frequencies)
{
    auto inputSum = 0.0;
    auto outputSum = 0.0;
    for (const auto frequency : frequencies)
    {
        inputSum += projectionMagnitude(input, frequency);
        outputSum += projectionMagnitude(output, frequency);
    }

    const auto inputBody = projectionMagnitude(input, 900.0);
    const auto outputBody = projectionMagnitude(output, 900.0);
    return toDb(outputSum / std::max(1.0e-12, outputBody))
        - toDb(inputSum / std::max(1.0e-12, inputBody));
}

bool finite(const juce::AudioBuffer<float>& buffer) noexcept
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            if (! std::isfinite(buffer.getSample(channel, sample)))
                return false;
    return true;
}

juce::AudioBuffer<float> makeAnalogTone(float level = 0.27f)
{
    const auto sampleCount = static_cast<int>(3.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto time = static_cast<double>(sample) / sampleRate;
        const auto env = phraseEnvelope(time, true);
        const auto value = static_cast<float>(env * level * std::sin(2.0 * pi * 220.0 * time));
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }
    return buffer;
}

struct AnalogFingerprint
{
    double h2Db = -280.0;
    double h3Db = -280.0;
    double rmsDb = -280.0;
};

AnalogFingerprint fingerprint(const juce::AudioBuffer<float>& buffer)
{
    const auto fundamental = projectionMagnitude(buffer, 220.0);
    double squareSum = 0.0;
    int count = 0;
    const auto start = static_cast<int>(0.50 * sampleRate);
    const auto end = static_cast<int>(2.60 * sampleRate);
    for (int sample = start; sample < end; ++sample)
    {
        const auto value = static_cast<double>(buffer.getSample(0, sample));
        squareSum += value * value;
        ++count;
    }

    return {
        toDb(projectionMagnitude(buffer, 440.0) / std::max(1.0e-12, fundamental)),
        toDb(projectionMagnitude(buffer, 660.0) / std::max(1.0e-12, fundamental)),
        toDb(std::sqrt(squareSum / static_cast<double>(std::max(1, count))))
    };
}

bool factoryPresetSpacePass(bool baselineMode)
{
    constexpr std::array<float, 8> revision2Space {{
        0.0960000008f, 0.0659999996f, 0.110000007f, 0.0610000044f,
        0.13000001f, 0.0390000008f, 0.134000003f, 0.111000009f
    }};
    constexpr std::array<float, 8> revision3Space {{
        0.0760000008f, 0.0659999996f, 0.090000007f, 0.0610000044f,
        0.11000001f, 0.0390000008f, 0.114000003f, 0.091000009f
    }};
    const auto& expected = baselineMode ? revision2Space : revision3Space;
    for (std::size_t index = 0; index < expected.size(); ++index)
        if (std::abs(supervox::core::kMusicPresets[index].parameters.spaceAmount - expected[index]) > 1.0e-6f)
            return false;
    return true;
}

bool factoryPresetCompressorThresholdPass(bool baselineMode)
{
    constexpr std::array<float, 8> beforeRevision {{
        -20.6000004f, -17.6000004f, -18.0f, -26.0f,
        -19.6000004f, -24.0f, -19.7999992f, -16.1999989f
    }};
    constexpr std::array<float, 8> afterRevision {{
        -20.6000004f, -19.5f, -19.5f, -26.0f,
        -19.5f, -24.0f, -19.5f, -19.5f
    }};
    const auto& expected = baselineMode ? beforeRevision : afterRevision;
    for (std::size_t index = 0; index < expected.size(); ++index)
        if (std::abs(supervox::core::kMusicPresets[index].parameters.compThresholdDb - expected[index]) > 1.0e-6f)
            return false;
    return true;
}

juce::AudioBuffer<float> makeSpaceDuckingVoice()
{
    const auto sampleCount = static_cast<int>(4.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();
    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto time = static_cast<double>(sample) / sampleRate;
        const auto active = time >= 0.20 && time < 1.60;
        const auto value = active
            ? static_cast<float>(0.13 * std::sin(2.0 * pi * 180.0 * time)
                                 + 0.055 * std::sin(2.0 * pi * 360.0 * time + 0.2)
                                 + 0.022 * std::sin(2.0 * pi * 1450.0 * time + 0.5))
            : 0.0f;
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }
    return buffer;
}
} // namespace

int main(int argc, char** argv)
{
    const auto baselineMode = argc > 1 && std::strcmp(argv[1], "--baseline") == 0;
    constexpr std::array<VoiceProfile, 3> profiles {{
        { "male", 138.0, 0.090f, 0.050f, false },
        { "female", 224.0, 0.080f, 0.057f, false },
        { "singing", 294.0, 0.085f, 0.053f, true }
    }};
    constexpr std::array<double, 3> sibilanceFrequencies {{ 4100.0, 6100.0, 7900.0 }};
    auto pass = true;

    for (const auto& profile : profiles)
    {
        const auto input = makeVoice(profile);
        const auto output = render(input, neutralState());
        const auto targetDelta = relativeBandDelta(input, output.audio, sibilanceFrequencies);
        const auto airDelta = relativeBandDelta(input, output.audio, { 12500.0, 12500.0, 12500.0 });
        std::cout << profile.name << "_sibilance_relative_delta_db=" << targetDelta << '\n'
                  << profile.name << "_air_relative_delta_db=" << airDelta << '\n'
                  << profile.name << "_maximum_deess_reduction_db=" << output.maximumDeEssReductionDb << '\n';
        pass = pass && finite(output.audio)
            && airDelta > -0.35
            && output.maximumDeEssReductionDb <= 6.05f;
        if (! baselineMode)
            pass = pass && targetDelta < -3.15;
    }

    auto printFingerprint = [&pass] (const char* name,
                                    const juce::AudioBuffer<float>& input,
                                    const supervox::dsp::RealtimeState& state)
    {
        const auto result = render(input, state);
        const auto metrics = fingerprint(result.audio);
        std::cout << name << "_h2_db=" << metrics.h2Db << '\n'
                  << name << "_h3_db=" << metrics.h3Db << '\n'
                  << name << "_rms_dbfs=" << metrics.rmsDb << '\n';
        pass = pass && finite(result.audio);
        return metrics;
    };

    const auto analogTone = makeAnalogTone();
    const auto neutralMetrics = printFingerprint("neutral", analogTone, neutralState());

    auto tubeState = neutralState();
    tubeState.crushAmount = 0.62f;
    tubeState.tubeMod1 = true;
    const auto tubeMetrics = printFingerprint("tube", analogTone, tubeState);

    auto tapeState = neutralState();
    tapeState.colorDrive = 0.70f;
    const auto tapeMetrics = printFingerprint("tape", analogTone, tapeState);

    auto parallelState = neutralState();
    parallelState.parallelCompAmount = 0.68f;
    parallelState.parallelCompAttackMs = 12.0f;
    parallelState.parallelCompReleaseMs = 190.0f;
    const auto parallelMetrics = printFingerprint("parallel", analogTone, parallelState);

    auto glueState = neutralState();
    glueState.colorDrive = 0.70f;
    glueState.reverbMix = 0.62f;
    const auto glueMetrics = printFingerprint("post_space_glue", analogTone, glueState);

    const auto goldMetrics = printFingerprint("gold_clip", makeAnalogTone(0.92f), neutralState());

    auto analogState = tubeState;
    analogState.colorDrive = 0.70f;
    analogState.parallelCompAmount = 0.68f;
    analogState.parallelCompAttackMs = 12.0f;
    analogState.parallelCompReleaseMs = 190.0f;
    analogState.reverbMix = 0.62f;
    const auto analogMetrics = printFingerprint("premium_stack", analogTone, analogState);
    pass = pass
        && neutralMetrics.rmsDb > -40.0
        && tubeMetrics.h2Db > -64.20
        && tapeMetrics.h2Db > -54.90
        && parallelMetrics.h3Db > -90.0
        && glueMetrics.h2Db > -54.90
        && goldMetrics.h3Db > -90.0
        && analogMetrics.h2Db > -52.55
        && analogMetrics.h3Db > -90.0;

    const auto presetPass = factoryPresetSpacePass(baselineMode);
    std::cout << "music_factory_space_mapping_pass=" << (presetPass ? 1 : 0) << '\n';
    pass = pass && presetPass;
    const auto compressorThresholdPass = factoryPresetCompressorThresholdPass(baselineMode);
    std::cout << "music_factory_compressor_threshold_mapping_pass="
              << (compressorThresholdPass ? 1 : 0) << '\n';
    pass = pass && compressorThresholdPass;

    auto spaceDuckingState = neutralState();
    spaceDuckingState.spaceAmount = 0.42f;
    spaceDuckingState.reverbMix = 1.0f;
    spaceDuckingState.reverbSmart = true;
    spaceDuckingState.reverbLengthSec = 1.8f;
    spaceDuckingState.reverbPredelayMs = 24.0f;
    spaceDuckingState.reverbHighCutHz = 8200.0f;
    spaceDuckingState.reverbLowCutHz = 180.0f;
    const auto spaceDucking = render(makeSpaceDuckingVoice(), spaceDuckingState);
    const auto spaceDuckingPass = spaceDucking.maximumSpaceDuckingReductionDb >= 2.20f
        && spaceDucking.maximumSpaceDuckingReductionDb <= 2.41f
        && spaceDucking.finalSpaceDuckingReductionDb < 0.05f;
    std::cout << "space_ducking_maximum_reduction_db="
              << spaceDucking.maximumSpaceDuckingReductionDb << '\n'
              << "space_ducking_final_reduction_db="
              << spaceDucking.finalSpaceDuckingReductionDb << '\n'
              << "space_ducking_natural_release_pass=" << (spaceDuckingPass ? 1 : 0) << '\n';
    pass = pass && spaceDuckingPass;

    std::cout << (pass ? "SuperVox V2.002 Revision3 listening optimization probe PASS\n"
                       : "SuperVox V2.002 Revision3 listening optimization probe FAIL\n");
    return pass ? 0 : 1;
}
