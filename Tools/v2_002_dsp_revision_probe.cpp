#include "AI/AiFrontend.h"
#include "DSP/SmartMicLevel.h"
#include "DSP/SuperDSPBase.h"

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <new>

namespace
{
std::atomic<std::size_t> realtimeAllocationCount { 0 };
thread_local bool trackRealtimeAllocations = false;

void countRealtimeAllocation() noexcept
{
    if (trackRealtimeAllocations)
        realtimeAllocationCount.fetch_add(1, std::memory_order_relaxed);
}

float bufferRms(const juce::AudioBuffer<float>& buffer) noexcept
{
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* data = buffer.getReadPointer(channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            sum += static_cast<double>(data[sample]) * data[sample];
            ++count;
        }
    }
    return static_cast<float>(std::sqrt(sum / static_cast<double>(juce::jmax(1, count))));
}

float differenceRms(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b) noexcept
{
    double sum = 0.0;
    int count = 0;
    const auto channels = juce::jmin(a.getNumChannels(), b.getNumChannels());
    const auto samples = juce::jmin(a.getNumSamples(), b.getNumSamples());
    for (int channel = 0; channel < channels; ++channel)
    {
        const auto* aData = a.getReadPointer(channel);
        const auto* bData = b.getReadPointer(channel);
        for (int sample = 0; sample < samples; ++sample)
        {
            const auto delta = static_cast<double>(aData[sample] - bData[sample]);
            sum += delta * delta;
            ++count;
        }
    }
    return static_cast<float>(std::sqrt(sum / static_cast<double>(juce::jmax(1, count))));
}

float toDb(float value) noexcept
{
    return juce::Decibels::gainToDecibels(juce::jmax(1.0e-9f, value), -180.0f);
}

supervox::dsp::RealtimeState neutralState() noexcept
{
    supervox::dsp::RealtimeState state;
    state.goAmount = 1.0f;
    state.beastMode = true;
    state.eqEnable = false;
    state.compEnable = false;
    state.airExciterEnable = false;
    state.smartEqMix = 0.0f;
    state.colorDrive = 0.0f;
    state.parallelCompAmount = 0.0f;
    state.widenerAmount = 0.0f;
    state.spaceAmount = 0.0f;
    state.reverbMix = 0.0f;
    state.delayAmount = 0.0f;
    state.crushAmount = 0.0f;
    state.tubeMod1 = true;
    state.tubeMod2 = false;
    return state;
}

struct TubeIdleResult
{
    float earlyAddedRms = 0.0f;
    float lateAddedRms = 0.0f;
    float activeRms = 0.0f;
    float activeAddedRms = 0.0f;
    float lateParallelWetGain = 0.0f;
};

TubeIdleResult renderTubeIdle()
{
    constexpr auto sampleRate = 48000.0;
    constexpr auto blockSize = 64;
    constexpr auto activeBlocks = 300;
    constexpr auto idleBlocks = 3000;

    supervox::dsp::SuperDSPBase tubeOnDsp;
    supervox::dsp::SuperDSPBase tubeOffDsp;
    tubeOnDsp.prepare({ sampleRate, static_cast<juce::uint32>(blockSize), 2 });
    tubeOffDsp.prepare({ sampleRate, static_cast<juce::uint32>(blockSize), 2 });
    auto tubeOnState = neutralState();
    tubeOnState.crushAmount = 1.0f;
    tubeOnState.tubeMod1 = false;
    tubeOnState.tubeMod2 = true;
    auto tubeOffState = tubeOnState;
    tubeOffState.crushAmount = 0.0f;

    juce::AudioBuffer<float> tubeOnBuffer(2, blockSize);
    juce::AudioBuffer<float> tubeOffBuffer(2, blockSize);
    double phaseA = 0.0;
    double phaseB = 0.0;
    double earlySquares = 0.0;
    double lateSquares = 0.0;
    double activeSquares = 0.0;
    double activeAddedSquares = 0.0;
    int earlyCount = 0;
    int lateCount = 0;
    int activeCount = 0;

    for (int block = 0; block < activeBlocks + idleBlocks; ++block)
    {
        const auto active = block < activeBlocks;
        const auto level = active ? 0.12f : 0.00055f;
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto value = level * static_cast<float>(0.72 * std::sin(phaseA) + 0.28 * std::sin(phaseB));
            phaseA += juce::MathConstants<double>::twoPi * 191.0 / sampleRate;
            phaseB += juce::MathConstants<double>::twoPi * 2761.0 / sampleRate;
            tubeOnBuffer.setSample(0, sample, value);
            tubeOnBuffer.setSample(1, sample, value);
            tubeOffBuffer.setSample(0, sample, value);
            tubeOffBuffer.setSample(1, sample, value);
        }

        tubeOnDsp.process(tubeOnBuffer, tubeOnState);
        tubeOffDsp.process(tubeOffBuffer, tubeOffState);
        const auto rms = bufferRms(tubeOnBuffer);
        const auto addedRms = differenceRms(tubeOnBuffer, tubeOffBuffer);
        if (active && block >= activeBlocks - 80)
        {
            activeSquares += static_cast<double>(rms) * rms;
            activeAddedSquares += static_cast<double>(addedRms) * addedRms;
            ++activeCount;
        }
        else if (! active && block >= activeBlocks + 40 && block < activeBlocks + 120)
        {
            earlySquares += static_cast<double>(addedRms) * addedRms;
            ++earlyCount;
        }
        else if (! active && block >= activeBlocks + idleBlocks - 160)
        {
            lateSquares += static_cast<double>(addedRms) * addedRms;
            ++lateCount;
        }
    }

    return {
        static_cast<float>(std::sqrt(earlySquares / juce::jmax(1, earlyCount))),
        static_cast<float>(std::sqrt(lateSquares / juce::jmax(1, lateCount))),
        static_cast<float>(std::sqrt(activeSquares / juce::jmax(1, activeCount))),
        static_cast<float>(std::sqrt(activeAddedSquares / juce::jmax(1, activeCount))),
        tubeOnDsp.getTubeParallelWetGainForProbe()
    };
}

struct MainDeEssToneResult
{
    float toneDeltaDb = 0.0f;
    float reductionDb = 0.0f;
};

MainDeEssToneResult renderMainDeEssToneDeltaDb(bool musicMode, float frequencyHz, bool airEnabled)
{
    constexpr auto sampleRate = 48000.0;
    constexpr auto blockSize = 128;
    constexpr auto blocks = 420;

    supervox::dsp::SuperDSPBase dsp;
    dsp.prepare({ sampleRate, static_cast<juce::uint32>(blockSize), 2 });
    auto state = neutralState();
    state.mode = musicMode ? supervox::params::ModeSelect::vocalist
                           : supervox::params::ModeSelect::streamer;
    state.tubeMod1 = false;
    state.tubeMod2 = true;
    state.airExciterEnable = airEnabled;
    state.airFreqHz = 11000.0f;
    state.airMix = airEnabled ? 1.0f : 0.0f;
    juce::AudioBuffer<float> buffer(2, blockSize);
    std::array<float, blockSize> highReferenceSin {};
    std::array<float, blockSize> highReferenceCos {};
    double highPhase = 0.0;
    double bodyPhase = 0.0;
    double inputSinProjection = 0.0;
    double inputCosProjection = 0.0;
    double outputSinProjection = 0.0;
    double outputCosProjection = 0.0;
    auto maximumReductionDb = 0.0f;

    for (int block = 0; block < blocks; ++block)
    {
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto highSin = static_cast<float>(std::sin(highPhase));
            const auto highCos = static_cast<float>(std::cos(highPhase));
            const auto body = static_cast<float>(std::sin(bodyPhase));
            const auto slowEnvelope = 0.42f + 0.58f * static_cast<float>(
                0.5 + 0.5 * std::sin(juce::MathConstants<double>::twoPi
                                     * static_cast<double>(block * blockSize + sample)
                                     * 3.1 / sampleRate));
            const auto highLevel = frequencyHz >= 10000.0f ? 0.005f : 0.090f;
            const auto value = slowEnvelope * (0.105f * body + highLevel * highSin);
            highReferenceSin[static_cast<std::size_t>(sample)] = highSin;
            highReferenceCos[static_cast<std::size_t>(sample)] = highCos;
            highPhase += juce::MathConstants<double>::twoPi * frequencyHz / sampleRate;
            bodyPhase += juce::MathConstants<double>::twoPi * 223.0 / sampleRate;
            buffer.setSample(0, sample, value);
            buffer.setSample(1, sample, value);
        }

        if (block >= blocks / 2)
        {
            const auto* input = buffer.getReadPointer(0);
            for (int sample = 0; sample < blockSize; ++sample)
            {
                inputSinProjection += static_cast<double>(input[sample])
                    * highReferenceSin[static_cast<std::size_t>(sample)];
                inputCosProjection += static_cast<double>(input[sample])
                    * highReferenceCos[static_cast<std::size_t>(sample)];
            }
        }
        dsp.process(buffer, state);
        maximumReductionDb = juce::jmax(maximumReductionDb, dsp.getLastMainDeEssReductionDb());
        if (block >= blocks / 2)
        {
            const auto* output = buffer.getReadPointer(0);
            for (int sample = 0; sample < blockSize; ++sample)
            {
                outputSinProjection += static_cast<double>(output[sample])
                    * highReferenceSin[static_cast<std::size_t>(sample)];
                outputCosProjection += static_cast<double>(output[sample])
                    * highReferenceCos[static_cast<std::size_t>(sample)];
            }
        }
    }

    const auto inputMagnitude = std::hypot(inputSinProjection, inputCosProjection);
    const auto outputMagnitude = std::hypot(outputSinProjection, outputCosProjection);
    return {
        toDb(static_cast<float>(outputMagnitude / juce::jmax(1.0e-9, inputMagnitude))),
        maximumReductionDb
    };
}

struct SmartMicOffResult
{
    float previousGain = 1.0f;
    float firstGain = 1.0f;
    float lastGain = 1.0f;
};

SmartMicOffResult measureSmartMicOffTransition()
{
    constexpr auto sampleRate = 48000.0;
    constexpr auto blockSize = 128;

    supervox::dsp::SmartMicLevel smartMic;
    smartMic.prepare(sampleRate, blockSize, 2);
    juce::AudioBuffer<float> buffer(2, blockSize);
    double phase = 0.0;

    for (int block = 0; block < 6200; ++block)
    {
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto time = static_cast<float>(block * blockSize + sample) / static_cast<float>(sampleRate);
            const auto envelope = 0.58f + 0.28f * std::sin(juce::MathConstants<float>::twoPi * 1.7f * time);
            const auto value = juce::Decibels::decibelsToGain(-34.0f) * envelope
                * (0.68f * static_cast<float>(std::sin(phase))
                   + 0.32f * static_cast<float>(std::sin(phase * 2.0 + 0.2))
                   + 0.12f * static_cast<float>(std::sin(phase * (2280.0 / 223.0) + 0.8)));
            phase += juce::MathConstants<double>::twoPi * 223.0 / sampleRate;
            buffer.setSample(0, sample, value);
            buffer.setSample(1, sample, value);
        }
        smartMic.process(buffer, 2, supervox::dsp::SmartMicLevel::Profile::moderate);
    }

    const auto previousGain = juce::Decibels::decibelsToGain(smartMic.getDebugState().appliedGainDb);
    auto firstGain = 0.0f;
    auto lastGain = 0.0f;
    for (int block = 0; block < 32; ++block)
    {
        buffer.clear();
        for (int channel = 0; channel < 2; ++channel)
            for (int sample = 0; sample < blockSize; ++sample)
                buffer.setSample(channel, sample, 0.01f);
        smartMic.process(buffer, 2, supervox::dsp::SmartMicLevel::Profile::off);
        if (block == 0)
            firstGain = buffer.getSample(0, 0) / 0.01f;
        if (block == 31)
            lastGain = buffer.getSample(0, blockSize - 1) / 0.01f;
    }

    return { previousGain, firstGain, lastGain };
}

std::size_t measureRealtimeAllocations()
{
    constexpr auto sampleRate = 48000.0;
    constexpr auto blockSize = 64;
    supervox::dsp::SuperDSPBase dsp;
    dsp.prepare({ sampleRate, static_cast<juce::uint32>(blockSize), 2 });
    auto state = neutralState();
    state.eqEnable = true;
    state.eqGainDbBands[2] = 4.0f;
    juce::AudioBuffer<float> buffer(2, blockSize);
    buffer.clear();
    dsp.process(buffer, state);

    realtimeAllocationCount.store(0, std::memory_order_relaxed);
    state.eqFreqHz[2] = 2375.0f;
    trackRealtimeAllocations = true;
    dsp.process(buffer, state);
    trackRealtimeAllocations = false;
    return realtimeAllocationCount.load(std::memory_order_relaxed);
}
} // namespace

void* operator new(std::size_t size)
{
    countRealtimeAllocation();
    if (auto* memory = std::malloc(size))
        return memory;
    throw std::bad_alloc();
}

void* operator new[](std::size_t size)
{
    return ::operator new(size);
}

void operator delete(void* memory) noexcept
{
    std::free(memory);
}

void operator delete[](void* memory) noexcept
{
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept
{
    std::free(memory);
}

void operator delete[](void* memory, std::size_t) noexcept
{
    std::free(memory);
}

int main()
{
    const auto tube = renderTubeIdle();
    const auto tubeIdleDecayDb = toDb(tube.lateAddedRms / juce::jmax(1.0e-9f, tube.earlyAddedRms));
    constexpr auto revision1ActiveRms = 0.0816306f;
    const auto activeRmsDeltaPercent = std::abs(tube.activeRms - revision1ActiveRms)
        / revision1ActiveRms * 100.0f;
    const auto tubeIdleSuppressionPass = tube.lateAddedRms <= 1.0e-7f
        || tube.lateParallelWetGain == 0.0f;
    const auto tubeActivePreservationPass = tube.activeAddedRms > 0.005f
        && activeRmsDeltaPercent <= 0.5f;
    const auto tubePass = tubeIdleSuppressionPass
        && tubeActivePreservationPass;

    const auto musicLowerSibilance = renderMainDeEssToneDeltaDb(true, 4200.0f, false);
    const auto streamerLowerSibilance = renderMainDeEssToneDeltaDb(false, 4200.0f, false);
    const auto musicCoreSibilance = renderMainDeEssToneDeltaDb(true, 6500.0f, false);
    const auto streamerCoreSibilance = renderMainDeEssToneDeltaDb(false, 6500.0f, false);
    const auto musicAir = renderMainDeEssToneDeltaDb(true, 12000.0f, false);
    const auto deEssSeparationPass = musicLowerSibilance.reductionDb
            >= streamerLowerSibilance.reductionDb + 1.5f
        && musicCoreSibilance.reductionDb >= streamerCoreSibilance.reductionDb + 1.5f
        && musicLowerSibilance.toneDeltaDb <= streamerLowerSibilance.toneDeltaDb - 0.60f
        && musicCoreSibilance.toneDeltaDb <= streamerCoreSibilance.toneDeltaDb - 0.60f
        && musicAir.reductionDb <= 0.15f
        && musicAir.toneDeltaDb >= 0.0f;

    const auto smartOff = measureSmartMicOffTransition();
    const auto smartMicOffSmoothPass = smartOff.previousGain > 1.05f
        && smartOff.firstGain >= smartOff.previousGain - 0.025f
        && smartOff.lastGain <= 1.015f;

    const auto allocations = measureRealtimeAllocations();
    const auto realtimeAllocationPass = allocations == 0;

    std::cout << "tube_idle_early_added_rms=" << tube.earlyAddedRms << "\n";
    std::cout << "tube_idle_late_added_rms=" << tube.lateAddedRms << "\n";
    std::cout << "tube_idle_late_added_dbfs=" << toDb(tube.lateAddedRms) << "\n";
    std::cout << "tube_active_rms=" << tube.activeRms << "\n";
    std::cout << "tube_active_added_rms=" << tube.activeAddedRms << "\n";
    std::cout << "tube_active_rms_delta_percent_vs_revision1=" << activeRmsDeltaPercent << "\n";
    std::cout << "tube_idle_decay_db=" << tubeIdleDecayDb << "\n";
    std::cout << "tube_idle_parallel_wet_gain=" << tube.lateParallelWetGain << "\n";
    std::cout << "tube_idle_suppression_pass=" << tubeIdleSuppressionPass << "\n";
    std::cout << "tube_active_preservation_pass=" << tubeActivePreservationPass << "\n";
    std::cout << "main_deess_music_4k2_delta_db=" << musicLowerSibilance.toneDeltaDb << "\n";
    std::cout << "main_deess_streamer_4k2_delta_db=" << streamerLowerSibilance.toneDeltaDb << "\n";
    std::cout << "main_deess_music_4k2_reduction_db=" << musicLowerSibilance.reductionDb << "\n";
    std::cout << "main_deess_streamer_4k2_reduction_db=" << streamerLowerSibilance.reductionDb << "\n";
    std::cout << "main_deess_music_6k5_delta_db=" << musicCoreSibilance.toneDeltaDb << "\n";
    std::cout << "main_deess_streamer_6k5_delta_db=" << streamerCoreSibilance.toneDeltaDb << "\n";
    std::cout << "main_deess_music_6k5_reduction_db=" << musicCoreSibilance.reductionDb << "\n";
    std::cout << "main_deess_streamer_6k5_reduction_db=" << streamerCoreSibilance.reductionDb << "\n";
    std::cout << "main_deess_music_12k_air_delta_db=" << musicAir.toneDeltaDb << "\n";
    std::cout << "main_deess_music_12k_reduction_db=" << musicAir.reductionDb << "\n";
    std::cout << "deess_separation_pass=" << deEssSeparationPass << "\n";
    std::cout << "smart_mic_previous_gain=" << smartOff.previousGain << "\n";
    std::cout << "smart_mic_off_first_gain=" << smartOff.firstGain << "\n";
    std::cout << "smart_mic_off_last_gain=" << smartOff.lastGain << "\n";
    std::cout << "smart_mic_off_smooth_pass=" << smartMicOffSmoothPass << "\n";
    std::cout << "realtime_allocations=" << allocations << "\n";
    std::cout << "realtime_allocation_pass=" << realtimeAllocationPass << "\n";

    const auto pass = tubePass
        && deEssSeparationPass
        && smartMicOffSmoothPass
        && realtimeAllocationPass;
    std::cout << "v2_002_dsp_revision_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
