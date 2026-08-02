#include "SuperDSPBase.h"

#include <cmath>

namespace supervox::dsp
{
namespace
{
constexpr float kMainDeEssLowHz = 3300.0f;
constexpr float kMainDeEssHighHz = 8300.0f;

float dbToGain(float db) noexcept
{
    return juce::Decibels::decibelsToGain(db);
}

float hardClip(float x) noexcept
{
    const auto limited = juce::jlimit(-3.0f, 3.0f, x);
    const auto magnitude = std::abs(limited);
    constexpr auto knee = 0.89f;

    if (magnitude <= knee)
        return limited;

    const auto excess = magnitude - knee;
    const auto shaped = knee + (1.0f - knee) * std::tanh(excess / (1.0f - knee));
    return std::copysign(juce::jmin(shaped, 0.995f), limited);
}

float softCeiling(float x, float threshold, float ceiling) noexcept
{
    if (! std::isfinite(x))
        return 0.0f;

    const auto magnitude = std::abs(x);
    if (magnitude <= threshold)
        return x;

    const auto range = juce::jmax(0.001f, ceiling - threshold);
    const auto normalised = (magnitude - threshold) / range;
    const auto shaped = threshold + range * (std::tanh(normalised) / std::tanh(1.0f));
    return std::copysign(juce::jmin(shaped, ceiling), x);
}

float cleanSample(float x, float limit = 1.0f) noexcept
{
    if (! std::isfinite(x) || std::abs(x) < 1.0e-20f)
        return 0.0f;

    return juce::jlimit(-limit, limit, x);
}

float clampHz(double sampleRate, float hz) noexcept
{
    return juce::jlimit(20.0f, static_cast<float>(sampleRate * 0.475), hz);
}

float divisionMultiplier(params::DelayDivision division) noexcept
{
    switch (division)
    {
        case params::DelayDivision::quarter: return 1.0f;
        case params::DelayDivision::eighth: return 0.5f;
        case params::DelayDivision::eighthDotted: return 0.75f;
        case params::DelayDivision::eighthTriplet: return 1.0f / 3.0f;
        case params::DelayDivision::sixteenth: return 0.25f;
        case params::DelayDivision::sixteenthDotted: return 0.375f;
        case params::DelayDivision::sixteenthTriplet: return 1.0f / 6.0f;
        default: break;
    }

    return 0.5f;
}

float goDrive(float go) noexcept
{
    // GO should raise processing intensity, not stack linear broadband gain.
    const auto limited = juce::jlimit(0.0f, 1.0f, go);
    return limited * (0.38f + limited * 0.22f);
}

float delayMsForDivision(float bpm, params::DelayDivision division) noexcept
{
    const auto safeBpm = juce::jlimit(30.0f, 300.0f, bpm);
    return (60000.0f / safeBpm) * divisionMultiplier(division);
}

template <typename FilterType>
void setHighPass(FilterType& filter, double sampleRate, float hz, float q) noexcept
{
    *filter.state = juce::dsp::IIR::ArrayCoefficients<float>::makeHighPass(sampleRate, clampHz(sampleRate, hz), q);
}

template <typename FilterType>
void setLowPass(FilterType& filter, double sampleRate, float hz, float q) noexcept
{
    *filter.state = juce::dsp::IIR::ArrayCoefficients<float>::makeLowPass(sampleRate, clampHz(sampleRate, hz), q);
}

template <typename FilterType>
void setPeak(FilterType& filter, double sampleRate, float hz, float q, float gainDb) noexcept
{
    *filter.state = juce::dsp::IIR::ArrayCoefficients<float>::makePeakFilter(sampleRate,
                                                                             clampHz(sampleRate, hz),
                                                                             juce::jlimit(0.12f, 8.0f, q),
                                                                             dbToGain(gainDb));
}

template <typename FilterType>
void setBandPass(FilterType& filter, double sampleRate, float hz, float q) noexcept
{
    *filter.state = juce::dsp::IIR::ArrayCoefficients<float>::makeBandPass(sampleRate,
                                                                            clampHz(sampleRate, hz),
                                                                            juce::jlimit(0.18f, 10.0f, q));
}

template <typename FilterType>
void setLowShelf(FilterType& filter, double sampleRate, float hz, float q, float gainDb) noexcept
{
    *filter.state = juce::dsp::IIR::ArrayCoefficients<float>::makeLowShelf(sampleRate,
                                                                            clampHz(sampleRate, hz),
                                                                            juce::jlimit(0.12f, 2.0f, q),
                                                                            dbToGain(gainDb));
}

template <typename FilterType>
void setHighShelf(FilterType& filter, double sampleRate, float hz, float q, float gainDb) noexcept
{
    *filter.state = juce::dsp::IIR::ArrayCoefficients<float>::makeHighShelf(sampleRate,
                                                                             clampHz(sampleRate, hz),
                                                                             juce::jlimit(0.12f, 2.0f, q),
                                                                             dbToGain(gainDb));
}

int explicitSamplesFor(const juce::AudioBuffer<float>& buffer, int numSamples) noexcept
{
    return juce::jlimit(0, buffer.getNumSamples(), numSamples);
}

int explicitSamplesFor(const juce::AudioBuffer<float>& buffer,
                       const juce::AudioBuffer<float>& workBuffer,
                       int numSamples) noexcept
{
    return juce::jlimit(0, juce::jmin(buffer.getNumSamples(), workBuffer.getNumSamples()), numSamples);
}

void applyGainNoAlloc(juce::AudioBuffer<float>& buffer, int numSamples, float gain) noexcept
{
    const auto samples = explicitSamplesFor(buffer, numSamples);
    if (samples <= 0)
        return;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        buffer.applyGain(channel, 0, samples, gain);
}

void copyBufferNoAlloc(juce::AudioBuffer<float>& target,
                       const juce::AudioBuffer<float>& source,
                       int samplesToCopy) noexcept
{
    const auto channels = juce::jmin(target.getNumChannels(), source.getNumChannels());
    const auto requestedSamples = juce::jlimit(0, target.getNumSamples(), samplesToCopy);
    const auto samples = juce::jmin(requestedSamples, source.getNumSamples());

    for (int channel = 0; channel < channels; ++channel)
        target.copyFrom(channel, 0, source, channel, 0, samples);

    if (samples < requestedSamples)
        for (int channel = 0; channel < channels; ++channel)
            target.clear(channel, samples, requestedSamples - samples);

    for (int channel = channels; channel < target.getNumChannels(); ++channel)
        target.clear(channel, 0, requestedSamples);
}

} // namespace

void SuperDSPBase::prepare(const juce::dsp::ProcessSpec& spec)
{
    sampleRate = spec.sampleRate;
    maxChannels = static_cast<int> (spec.numChannels);
    maxBlock = static_cast<int> (spec.maximumBlockSize);

    crushBuffer.setSize(maxChannels, maxBlock);
    drySafetyBuffer.setSize(maxChannels, maxBlock);
    deEssBuffer.setSize(maxChannels, maxBlock);
    resonanceBuffer.setSize(maxChannels, maxBlock);
    compBuffer.setSize(maxChannels, maxBlock);
    wideBuffer.setSize(maxChannels, maxBlock);
    spaceBuffer.setSize(maxChannels, maxBlock);
    delayReturnBuffer.setSize(maxChannels, maxBlock);
    reverbReturnBuffer.setSize(maxChannels, maxBlock);
    parallelSourceBuffer.setSize(maxChannels, maxBlock);

    crushShaper.functionToUse = [] (float x) { return std::tanh(x * 4.2f) * 0.92f; };
    tapeShaper.functionToUse = [] (float x) { return std::tanh(x * 1.45f) / std::tanh(1.45f); };
    goldClipper.functionToUse = [] (float x) { return hardClip(x); };

    eqCompChain.prepare(spec);
    airExciterChain.prepare(spec);
    for (auto& band : manualEqBands)
        band.prepare(spec);
    for (auto& band : smartResonanceBands)
        band.prepare(spec);
    smartEqLowShelf.prepare(spec);
    smartEqPresence.prepare(spec);
    spaceHighPass.prepare(spec);
    spaceLowPass.prepare(spec);
    delayHighPass.prepare(spec);
    delayLowPass.prepare(spec);
    mainDeEssLowHighSplit.setType(juce::dsp::LinkwitzRileyFilterType::lowpass);
    mainDeEssLowHighSplit.setCutoffFrequency(kMainDeEssLowHz);
    mainDeEssLowHighSplit.prepare(spec);
    mainDeEssSibilanceAirSplit.setType(juce::dsp::LinkwitzRileyFilterType::lowpass);
    mainDeEssSibilanceAirSplit.setCutoffFrequency(kMainDeEssHighHz);
    mainDeEssSibilanceAirSplit.prepare(spec);
    mainDeEssLowPhaseAlign.setType(juce::dsp::LinkwitzRileyFilterType::allpass);
    mainDeEssLowPhaseAlign.setCutoffFrequency(kMainDeEssHighHz);
    mainDeEssLowPhaseAlign.prepare(spec);
    crushDeEsserHighPass.prepare(spec);
    parallelDeEsserHighPass.prepare(spec);
    airMidAirBandPass.prepare(spec);
    airLinkedDeEsserBandPass.prepare(spec);
    deEsserTrim.prepare(spec);
    crushShaper.prepare(spec);
    tapeShaper.prepare(spec);
    goldClipper.prepare(spec);
    crushLeveler.prepare(spec);
    parallelLeveler.prepare(spec);
    haasDelay.prepare(spec);
    spaceDelay.prepare(spec);
    reverbPredelay.prepare(spec);
    reverbDiffuserA.prepare(spec);
    reverbDiffuserB.prepare(spec);
    reverbDiffuserC.prepare(spec);
    reverbDiffuserD.prepare(spec);
    reverb.prepare(spec);
    parallelCompGain.prepare(spec);
    wideGain.prepare(spec);
    spaceGain.prepare(spec);
    preClipGain.prepare(spec);
    postClipGain.prepare(spec);
    specialFxProcessor.prepare(spec);

    setHighPass(eqCompChain.get<highPassIndex>(), sampleRate, 72.0f, 0.70f);
    setPeak(eqCompChain.get<boxCutIndex>(), sampleRate, 620.0f, 1.15f, -4.0f);
    setPeak(eqCompChain.get<presenceIndex>(), sampleRate, 3200.0f, 0.90f, 3.0f);
    setHighPass(airExciterChain.get<airHighCutIndex>(), sampleRate, 8800.0f, 0.62f);
    setHighShelf(airExciterChain.get<airShelfIndex>(), sampleRate, 12600.0f, 0.42f, 7.0f);
    setPeak(airExciterChain.get<resonanceTamerIndex>(), sampleRate, 7900.0f, 4.4f, -2.0f);
    for (std::size_t i = 0; i < manualEqBands.size(); ++i)
        setPeak(manualEqBands[i], sampleRate, 500.0f + static_cast<float>(i) * 900.0f, 0.78f, 0.0f);
    setBandPass(smartResonanceBands[0], sampleRate, 6100.0f, 4.4f);
    setBandPass(smartResonanceBands[1], sampleRate, 7400.0f, 5.2f);
    setBandPass(smartResonanceBands[2], sampleRate, 8800.0f, 4.6f);
    setBandPass(smartResonanceBands[3], sampleRate, 3300.0f, 2.6f);
    setBandPass(smartResonanceBands[4], sampleRate, 1150.0f, 1.8f);
    setLowShelf(smartEqLowShelf, sampleRate, 135.0f, 0.72f, 1.5f);
    setPeak(smartEqPresence, sampleRate, 3600.0f, 0.82f, 2.5f);
    setHighPass(spaceHighPass, sampleRate, 220.0f, 0.70f);
    setLowPass(spaceLowPass, sampleRate, 9800.0f, 0.70f);
    setHighPass(delayHighPass, sampleRate, 260.0f, 0.70f);
    setLowPass(delayLowPass, sampleRate, 7200.0f, 0.62f);
    setHighPass(crushDeEsserHighPass, sampleRate, 6500.0f, 1.10f);
    setHighPass(parallelDeEsserHighPass, sampleRate, 6500.0f, 1.10f);
    setBandPass(airMidAirBandPass, sampleRate, 5200.0f, 0.46f);
    setBandPass(airLinkedDeEsserBandPass, sampleRate, 7350.0f, 1.24f);

    const auto rampSeconds = 0.018;
    crushMixSmoothed.reset(sampleRate, rampSeconds);
    parallelCompSendSmoothed.reset(sampleRate, rampSeconds);
    wideSendSmoothed.reset(sampleRate, rampSeconds);
    spaceSendSmoothed.reset(sampleRate, rampSeconds);
    widthMixSmoothed.reset(sampleRate, rampSeconds);
    delayMixSmoothed.reset(sampleRate, rampSeconds);
    delayFeedbackSmoothed.reset(sampleRate, rampSeconds);
    airMixSmoothed.reset(sampleRate, rampSeconds);

    reset();
}

void SuperDSPBase::reset()
{
    crushBuffer.clear();
    drySafetyBuffer.clear();
    deEssBuffer.clear();
    resonanceBuffer.clear();
    compBuffer.clear();
    wideBuffer.clear();
    spaceBuffer.clear();
    delayReturnBuffer.clear();
    reverbReturnBuffer.clear();
    parallelSourceBuffer.clear();
    spaceFeedbackState = { 0.0f, 0.0f };
    pingPongFeedbackState = { 0.0f, 0.0f };
    spaceDuckingEnvelope = { 0.0f, 0.0f };
    airMixSmoothed.setCurrentAndTargetValue(0.0f);

    eqCompChain.reset();
    airExciterChain.reset();
    for (auto& band : manualEqBands)
        band.reset();
    for (auto& band : smartResonanceBands)
        band.reset();
    smartEqLowShelf.reset();
    smartEqPresence.reset();
    spaceHighPass.reset();
    spaceLowPass.reset();
    delayHighPass.reset();
    delayLowPass.reset();
    mainDeEssLowHighSplit.reset();
    mainDeEssSibilanceAirSplit.reset();
    mainDeEssLowPhaseAlign.reset();
    crushDeEsserHighPass.reset();
    parallelDeEsserHighPass.reset();
    airMidAirBandPass.reset();
    airLinkedDeEsserBandPass.reset();
    deEsserTrim.reset();
    crushShaper.reset();
    tapeShaper.reset();
    goldClipper.reset();
    crushLeveler.reset();
    parallelLeveler.reset();
    haasDelay.reset();
    spaceDelay.reset();
    reverbPredelay.reset();
    reverbDiffuserA.reset();
    reverbDiffuserB.reset();
    reverbDiffuserC.reset();
    reverbDiffuserD.reset();
    reverb.reset();
    parallelCompGain.reset();
    wideGain.reset();
    spaceGain.reset();
    preClipGain.reset();
    postClipGain.reset();
    specialFxProcessor.reset();

    smartResonanceEnvelopes = {};
    smartResonanceReferenceEnvelopes = {};
    airClickGuardEnvelope = { 0.0f, 0.0f };
    airHarmonicDcState = { 0.0f, 0.0f };
    mainDeEssBandPower = 0.0f;
    mainDeEssFullPower = 0.0f;
    mainDeEssReductionDb = 0.0f;
    lastSpaceDuckingReductionDb = 0.0f;
    airLinkedDeEssEnvelope = { 0.0f, 0.0f };
    airLinkedDeEssReferenceEnvelope = { 0.0f, 0.0f };
    airLinkedDeEssReduction = { 0.0f, 0.0f };
    tapeLowState = { 0.0f, 0.0f };
    tapeSmoothState = { 0.0f, 0.0f };
    forcePresetRefresh = true;
    lastAutoGain = 1.0f;
    autoGainInputRms = 0.0f;
    autoGainOutputRms = 0.0f;
    lastCompGainReductionDb = 0.0f;
    reverbModPhase = 0.0f;
    tubeIdleDetectorPower = 0.0f;
    tubeIdleWetGain = 0.0f;
    tubeIdleStateInitialised = false;
    spacePathDisabled = true;
    delayPathDisabled = true;
    reverbPathDisabled = true;
    crushMixSmoothed.setCurrentAndTargetValue(0.0f);
    parallelCompSendSmoothed.setCurrentAndTargetValue(0.0f);
    wideSendSmoothed.setCurrentAndTargetValue(0.0f);
    spaceSendSmoothed.setCurrentAndTargetValue(0.0f);
    widthMixSmoothed.setCurrentAndTargetValue(0.0f);
    delayMixSmoothed.setCurrentAndTargetValue(0.0f);
    delayFeedbackSmoothed.setCurrentAndTargetValue(0.0f);
}

void SuperDSPBase::process(juce::AudioBuffer<float>& buffer, const RealtimeState& state
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
                           , supervox::diagnostics::AudioFlightRecorder* flightRecorder
#endif
                           ) noexcept
{
    const int hostSamples = buffer.getNumSamples();
    if (hostSamples <= 0)
        return;

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    flightRecorderWork = {};
    flightRecorderWork.safeFrames = static_cast<std::uint32_t>(juce::jmin(hostSamples, maxBlock));
    flightRecorderWork.oversizeBlock = hostSamples > maxBlock;
    flightRecorderWork.internalBoundsViolations = hostSamples > maxBlock ? 1u : 0u;
#endif

    updateForState(state);

    const auto inputRms = estimateRms(buffer, hostSamples);
    const auto drySafeSamples = explicitSamplesFor(buffer, drySafetyBuffer, hostSamples);
    if (drySafeSamples > 0)
        copyBufferNoAlloc(drySafetyBuffer, buffer, drySafeSamples);

    if (! state.tubeMod2)
        processTubePreWarm(buffer, state, hostSamples);

    // V2 chain: AI Frontend -> Parallel Tube/Mic pre-warm -> hidden Special FX slot -> Main De-Esser.
    specialFxProcessor.process(buffer, state.specialFxType);
    processMainDeEsser(buffer, state, hostSamples);

    std::array<bool, 5> processedModules {};
    for (const auto module : state.routeOrder)
    {
        if (module < 0 || module >= static_cast<int>(processedModules.size()) || processedModules[static_cast<std::size_t>(module)])
            continue;

        processedModules[static_cast<std::size_t>(module)] = true;
        switch (module)
        {
            case 0: processEqBlock(buffer, state, hostSamples); break;
            case 1: processCompBlock(buffer, state, hostSamples); break;
            case 2: processAirExciter(buffer, state, hostSamples); break;
            case 3: processResonanceTamer(buffer, state, hostSamples); break;
            case 4: processTapeSaturation(buffer, state, hostSamples); break;
            default: break;
        }
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
        if (flightRecorder != nullptr
            && (module == 0 || module == 1)
            && processedModules[0] && processedModules[1])
            flightRecorder->recordStage(supervox::diagnostics::AudioFlightRecorder::Stage::postMainEqComp,
                                        buffer, hostSamples);
        if (flightRecorder != nullptr && module == 4 && ! state.tubeMod2)
            flightRecorder->recordStage(supervox::diagnostics::AudioFlightRecorder::Stage::postTapeTube,
                                        buffer, hostSamples);
#endif
    }

    for (int module = 0; module < static_cast<int>(processedModules.size()); ++module)
    {
        if (processedModules[static_cast<std::size_t>(module)])
            continue;

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
        processedModules[static_cast<std::size_t>(module)] = true;
#endif
        switch (module)
        {
            case 0: processEqBlock(buffer, state, hostSamples); break;
            case 1: processCompBlock(buffer, state, hostSamples); break;
            case 2: processAirExciter(buffer, state, hostSamples); break;
            case 3: processResonanceTamer(buffer, state, hostSamples); break;
            case 4: processTapeSaturation(buffer, state, hostSamples); break;
            default: break;
        }
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
        if (flightRecorder != nullptr
            && (module == 0 || module == 1)
            && processedModules[0] && processedModules[1])
            flightRecorder->recordStage(supervox::diagnostics::AudioFlightRecorder::Stage::postMainEqComp,
                                        buffer, hostSamples);
        if (flightRecorder != nullptr && module == 4 && ! state.tubeMod2)
            flightRecorder->recordStage(supervox::diagnostics::AudioFlightRecorder::Stage::postTapeTube,
                                        buffer, hostSamples);
#endif
    }

    processAirLinkedDeEsser(buffer, state, hostSamples);

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    if (flightRecorder != nullptr)
        flightRecorder->recordStage(supervox::diagnostics::AudioFlightRecorder::Stage::postAir,
                                    buffer, hostSamples);
#endif

    const auto routedDryRms = estimateRms(buffer, hostSamples);

    const auto parallelSourceSamples = explicitSamplesFor(buffer, parallelSourceBuffer, hostSamples);
    if (parallelSourceSamples > 0)
        copyBufferNoAlloc(parallelSourceBuffer, buffer, parallelSourceSamples);
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    processTriplePath(buffer, state, hostSamples, flightRecorder);
#else
    processTriplePath(buffer, state, hostSamples);
#endif
    if (state.tubeMod2)
    {
        processParallelCrush(buffer, parallelSourceBuffer, state, hostSamples);
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
        if (flightRecorder != nullptr)
            flightRecorder->recordStage(supervox::diagnostics::AudioFlightRecorder::Stage::postTapeTube,
                                        buffer, hostSamples);
#endif
    }
    processPostSpaceGlue(buffer, state, hostSamples);
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    if (flightRecorder != nullptr)
        flightRecorder->recordStage(supervox::diagnostics::AudioFlightRecorder::Stage::postParallelBus,
                                    buffer, hostSamples);
#endif
    processGoldClip(buffer, hostSamples);
    processMasterLimiterAndAutoGain(buffer, inputRms, routedDryRms, state.goAmount, hostSamples);
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    if (flightRecorder != nullptr)
    {
        flightRecorder->recordStage(supervox::diagnostics::AudioFlightRecorder::Stage::postClipLimiter,
                                    buffer, hostSamples);
        flightRecorder->annotateWork(flightRecorderWork);
    }
#endif
    sanitizeBuffer(buffer, hostSamples);
    restoreDryIfInvalid(buffer, inputRms, hostSamples);
}

void SuperDSPBase::updateForState(const RealtimeState& state) noexcept
{
    bool eqBandsStable = true;
    for (std::size_t i = 0; i < lastEqFreqHz.size(); ++i)
        eqBandsStable = eqBandsStable
            && std::abs(lastEqFreqHz[i] - state.eqFreqHz[i]) < 1.0f
            && std::abs(lastEqGainDbBands[i] - state.eqGainDbBands[i]) < 0.01f;

    if (! forcePresetRefresh
        && lastRoutingOrder == state.routingOrder
        && lastDelayMode == state.delayMode
        && lastEqEnable == state.eqEnable
        && lastCompEnable == state.compEnable
        && lastAirEnable == state.airExciterEnable
        && lastReverbSmart == state.reverbSmart
        && lastDelaySmart == state.delaySmart
        && lastTubeMod1 == state.tubeMod1
        && lastTubeMod2 == state.tubeMod2
        && std::abs(lastGoAmount - state.goAmount) < 0.001f
        && std::abs(lastCrushAmount - state.crushAmount) < 0.001f
        && std::abs(lastColorDrive - state.colorDrive) < 0.001f
        && std::abs(lastCompThresholdDb - state.compThresholdDb) < 0.01f
        && std::abs(lastCompRatio - state.compRatio) < 0.01f
        && std::abs(lastCompAttackMs - state.compAttackMs) < 0.01f
        && std::abs(lastCompReleaseMs - state.compReleaseMs) < 0.1f
        && std::abs(lastCompGainDb - state.compGainDb) < 0.01f
        && std::abs(lastEqFrequencyHz - state.eqFrequencyHz) < 1.0f
        && std::abs(lastEqGainDb - state.eqGainDb) < 0.01f
        && std::abs(lastAirFreqHz - state.airFreqHz) < 1.0f
        && std::abs(lastAirMix - state.airMix) < 0.001f
        && std::abs(lastSmartEqMix - state.smartEqMix) < 0.001f
        && std::abs(lastParallelCompAmount - state.parallelCompAmount) < 0.001f
        && std::abs(lastParallelCompAttackMs - state.parallelCompAttackMs) < 0.01f
        && std::abs(lastParallelCompReleaseMs - state.parallelCompReleaseMs) < 0.1f
        && std::abs(lastWidenerAmount - state.widenerAmount) < 0.001f
        && std::abs(lastWideRate - state.wideRate) < 0.01f
        && std::abs(lastSpaceAmount - state.spaceAmount) < 0.001f
        && std::abs(lastReverbMix - state.reverbMix) < 0.001f
        && std::abs(lastReverbLength - state.reverbLengthSec) < 0.01f
        && std::abs(lastReverbPredelayMs - state.reverbPredelayMs) < 0.1f
        && std::abs(lastReverbHighCutHz - state.reverbHighCutHz) < 1.0f
        && std::abs(lastReverbLowCutHz - state.reverbLowCutHz) < 1.0f
        && std::abs(lastReverbDampHighHz - state.reverbDampHighHz) < 1.0f
        && std::abs(lastReverbDampLowHz - state.reverbDampLowHz) < 1.0f
        && std::abs(lastDelayAmount - state.delayAmount) < 0.001f
        && std::abs(lastDelayLeftMs - state.delayLeftMs) < 0.1f
        && std::abs(lastDelayRightMs - state.delayRightMs) < 0.1f
        && std::abs(lastDelayFeedback - state.delayFeedback) < 0.001f
        && eqBandsStable)
        return;

    forcePresetRefresh = false;
    lastRoutingOrder = state.routingOrder;
    lastDelayMode = state.delayMode;
    lastEqEnable = state.eqEnable;
    lastCompEnable = state.compEnable;
    lastAirEnable = state.airExciterEnable;
    lastReverbSmart = state.reverbSmart;
    lastDelaySmart = state.delaySmart;
    lastTubeMod1 = state.tubeMod1;
    lastTubeMod2 = state.tubeMod2;
    lastGoAmount = state.goAmount;
    lastCrushAmount = state.crushAmount;
    lastColorDrive = state.colorDrive;
    lastCompThresholdDb = state.compThresholdDb;
    lastCompRatio = state.compRatio;
    lastCompAttackMs = state.compAttackMs;
    lastCompReleaseMs = state.compReleaseMs;
    lastCompGainDb = state.compGainDb;
    lastEqFrequencyHz = state.eqFrequencyHz;
    lastEqGainDb = state.eqGainDb;
    lastAirFreqHz = state.airFreqHz;
    lastAirMix = state.airMix;
    lastSmartEqMix = state.smartEqMix;
    lastParallelCompAmount = state.parallelCompAmount;
    lastParallelCompAttackMs = state.parallelCompAttackMs;
    lastParallelCompReleaseMs = state.parallelCompReleaseMs;
    lastWidenerAmount = state.widenerAmount;
    lastWideRate = state.wideRate;
    lastSpaceAmount = state.spaceAmount;
    lastReverbMix = state.reverbMix;
    lastReverbLength = state.reverbLengthSec;
    lastReverbPredelayMs = state.reverbPredelayMs;
    lastReverbHighCutHz = state.reverbHighCutHz;
    lastReverbLowCutHz = state.reverbLowCutHz;
    lastReverbDampHighHz = state.reverbDampHighHz;
    lastReverbDampLowHz = state.reverbDampLowHz;
    lastDelayAmount = state.delayAmount;
    lastDelayLeftMs = state.delayLeftMs;
    lastDelayRightMs = state.delayRightMs;
    lastDelayFeedback = state.delayFeedback;
    for (std::size_t i = 0; i < lastEqFreqHz.size(); ++i)
    {
        lastEqFreqHz[i] = state.eqFreqHz[i];
        lastEqGainDbBands[i] = state.eqGainDbBands[i];
    }

    const auto go = juce::jlimit(0.0f, 1.0f, state.goAmount);
    const auto goMacro = goDrive(go);
    const auto smartMix = juce::jlimit(0.0f, 1.0f, state.smartEqMix);
    juce::ignoreUnused(smartMix);
    const auto eqSmartWeight = state.eqSmart ? 0.88f : 1.0f;
    const std::array<float, 5> wideQs {{ 0.48f, 0.56f, 0.50f, 0.52f, 0.40f }};
    const auto hp = state.beastMode ? 105.0f : juce::jlimit(70.0f, 140.0f, state.eqFreqHz[0] * 0.62f);
    const auto boxFreq = juce::jlimit(360.0f, 1200.0f, state.eqFreqHz[1]);
    const auto boxGain = state.eqGainDbBands[1] * eqSmartWeight * (state.eqGainDbBands[1] > 0.0f ? 0.68f : 0.78f);
    const auto presenceFreq = clampHz(sampleRate, state.eqFrequencyHz);
    const auto presenceIsHarshZone = presenceFreq >= 2000.0f && presenceFreq <= 8200.0f;
    const auto presenceBoostTrim = state.eqGainDb > 0.0f && presenceIsHarshZone ? 0.76f : 1.0f;
    const auto presenceGain = state.eqGainDb * eqSmartWeight * presenceBoostTrim * (0.10f + goMacro * 0.38f);

    setHighPass(eqCompChain.get<highPassIndex>(), sampleRate, hp, 0.68f);
    setPeak(eqCompChain.get<boxCutIndex>(), sampleRate, boxFreq, 0.78f, boxGain);
    setPeak(eqCompChain.get<presenceIndex>(), sampleRate, presenceFreq, 0.54f, presenceGain);
    for (std::size_t i = 0; i < manualEqBands.size(); ++i)
    {
        const auto freq = state.eqFreqHz[i];
        const auto rawGain = state.eqGainDbBands[i] * eqSmartWeight;
        const auto positiveGain = rawGain > 0.0f;
        const auto passiveTrim = [&]
        {
            if (i == 0 || i == 4)
                return positiveGain ? 0.86f : 0.78f;
            if (i == 3)
                return positiveGain ? 0.98f : 0.82f;
            if (i == 2)
                return positiveGain ? 0.74f : 0.82f;
            return positiveGain ? 0.76f : 0.84f;
        }();
        const auto gain = rawGain * passiveTrim * goMacro;

        if (i == 0)
            setPeak(manualEqBands[i], sampleRate, freq, 0.58f, gain * 1.42f);
        else if (i == 4)
            setHighShelf(manualEqBands[i], sampleRate, freq, 0.46f, gain);
        else
            setPeak(manualEqBands[i], sampleRate, freq, wideQs[i], gain);
    }
    setLowShelf(smartEqLowShelf, sampleRate, juce::jlimit(80.0f, 260.0f, state.eqFreqHz[0]), 0.92f, 0.0f);
    setPeak(smartEqPresence, sampleRate, presenceFreq, 0.74f, 0.0f);

    auto& comp = eqCompChain.get<compressorIndex>();
    const auto compSmartAmount = state.compSmart ? 1.0f : 0.0f;
    const auto fairchildRatio = 1.0f + (state.compRatio - 1.0f) * (1.0f - compSmartAmount * 0.42f);
    const auto fairchildThreshold = state.compThresholdDb + compSmartAmount * 3.2f;
    const auto fairchildAttack = state.compAttackMs * (1.0f + compSmartAmount * 0.18f) + compSmartAmount * 3.5f;
    const auto fairchildRelease = state.compReleaseMs * (1.0f + compSmartAmount * 0.24f) + compSmartAmount * 48.0f;
    comp.setThreshold(fairchildThreshold);
    comp.setRatio(juce::jlimit(1.0f, 12.0f, fairchildRatio));
    comp.setAttack(juce::jlimit(0.5f, 80.0f, fairchildAttack));
    comp.setRelease(juce::jlimit(20.0f, 800.0f, fairchildRelease));
    eqCompChain.get<makeupIndex>().setGainDecibels(state.compEnable ? state.compGainDb * (0.15f + goMacro * 0.19f) : 0.0f);

    const auto airLiftNorm = std::pow(juce::jlimit(0.0f, 1.0f, state.airMix), 0.72f);
    const auto airDriveNorm = std::pow(juce::jlimit(0.0f, 1.0f, state.airMix), 1.45f);
    const auto airFocusHz = clampHz(sampleRate, juce::jlimit(8200.0f, 10400.0f, state.airFreqHz * 0.62f + 2500.0f));
    const auto midAirHz = clampHz(sampleRate, juce::jlimit(4100.0f, 6100.0f, state.airFreqHz * 0.25f + 2500.0f));
    const auto airShelfHz = clampHz(sampleRate, juce::jlimit(10400.0f, 14200.0f, state.airFreqHz * 0.94f + 1200.0f));
    const auto airExciterDb = juce::jlimit(0.0f, 18.0f, 4.8f + airLiftNorm * 13.8f) * (0.52f + goMacro * 0.78f);
    const auto tameFreq = juce::jlimit(7000.0f, 8600.0f, state.airFreqHz * 0.46f + 2300.0f);
    const auto hiddenEssHz = juce::jlimit(6400.0f, 8200.0f, state.airFreqHz * 0.46f + 2350.0f);
    setHighPass(airExciterChain.get<airHighCutIndex>(), sampleRate, airFocusHz, 0.62f);
    setBandPass(airMidAirBandPass, sampleRate, midAirHz, 0.46f);
    setHighShelf(airExciterChain.get<airShelfIndex>(), sampleRate, airShelfHz, 0.42f, airExciterDb);
    setPeak(airExciterChain.get<resonanceTamerIndex>(), sampleRate, tameFreq, 4.4f, -0.8f - goMacro * 2.6f * airDriveNorm);
    setBandPass(airLinkedDeEsserBandPass, sampleRate, hiddenEssHz, 1.24f);

    const auto modeTrimDb = state.mode == params::ModeSelect::vocalist ? -5.50f : -6.20f;
    deEsserTrim.setGainDecibels(modeTrimDb - state.smartEqMix * 2.5f);

    crushLeveler.setThreshold(-42.0f + state.crushAmount * 6.0f);
    crushLeveler.setRatio(16.0f);
    crushLeveler.setAttack(0.5f);
    crushLeveler.setRelease(state.tubeMod2 ? 32.0f : 58.0f);

    parallelLeveler.setThreshold(-36.0f + goMacro * 2.0f);
    parallelLeveler.setRatio(12.0f);
    parallelLeveler.setAttack(juce::jlimit(0.5f, 80.0f, state.parallelCompAttackMs));
    parallelLeveler.setRelease(juce::jlimit(20.0f, 800.0f, state.parallelCompReleaseMs));

    juce::dsp::Reverb::Parameters rev;
    const auto reverbSeconds = juce::jlimit(0.15f, 5.0f, state.reverbLengthSec);
    rev.roomSize = juce::jlimit(0.18f, 0.98f, reverbSeconds * 0.20f + 0.24f);
    rev.damping = juce::jlimit(0.28f, 0.88f, 1.0f - (state.reverbDampHighHz / 18000.0f) * 0.36f);
    rev.wetLevel = 1.0f;
    rev.dryLevel = 0.0f;
    rev.width = juce::jlimit(0.0f, 1.0f, 0.82f + state.widenerAmount * 0.18f);
    rev.freezeMode = 0.0f;
    reverb.setParameters(rev);

    const auto modeLowCut = state.beastMode ? juce::jmax(950.0f, state.reverbLowCutHz) : state.reverbLowCutHz;
    const auto modeHighCut = state.beastMode ? juce::jmin(5200.0f, state.reverbHighCutHz) : juce::jmax(7200.0f, state.reverbHighCutHz);
    setHighPass(spaceHighPass, sampleRate, modeLowCut, 0.76f);
    setLowPass(spaceLowPass, sampleRate, modeHighCut, 0.72f);
    const auto delayLowCut = state.beastMode ? 420.0f : 300.0f;
    const auto delayHighCut = state.beastMode ? 5600.0f : juce::jlimit(6200.0f, 8800.0f, state.reverbHighCutHz + 900.0f);
    setHighPass(delayHighPass, sampleRate, delayLowCut, 0.72f);
    setLowPass(delayLowPass, sampleRate, delayHighCut, 0.64f);

    parallelCompGain.setGainDecibels(0.0f);
    wideGain.setGainDecibels(0.0f);
    spaceGain.setGainDecibels(0.0f);
    preClipGain.setGainDecibels(0.45f);
    postClipGain.setGainDecibels(-0.25f);

    const auto haasMs = juce::jlimit(4.0f, 26.0f, 8.0f + state.wideRate * 4.0f);
    haasDelay.setDelay(juce::jlimit(1.0f, 2048.0f, static_cast<float> (haasMs * sampleRate / 1000.0)));
}

void SuperDSPBase::processParallelCrush(juce::AudioBuffer<float>& buffer,
                                        const juce::AudioBuffer<float>& sourceBuffer,
                                        const RealtimeState& state,
                                        int numSamples) noexcept
{
    const int safeSamples = juce::jlimit(0,
                                         juce::jmin(buffer.getNumSamples(),
                                                    juce::jmin(sourceBuffer.getNumSamples(),
                                                               crushBuffer.getNumSamples())),
                                         numSamples);
    if (safeSamples <= 0)
        return;

    if (state.crushAmount <= 0.001f || state.goAmount <= 0.001f)
    {
        crushMixSmoothed.setCurrentAndTargetValue(0.0f);
        tubeIdleDetectorPower = 0.0f;
        tubeIdleWetGain = 0.0f;
        tubeIdleStateInitialised = false;
        return;
    }

    crushMixSmoothed.setTargetValue(juce::jlimit(0.0f, 0.62f, state.crushAmount * state.goAmount));
    copyBufferNoAlloc(crushBuffer, sourceBuffer, safeSamples);
    processDeEsser(crushBuffer, safeSamples, crushDeEsserHighPass);
    applyGainNoAlloc(crushBuffer, safeSamples, dbToGain(7.0f + state.crushAmount * 8.0f));

    auto wetBlock = juce::dsp::AudioBlock<float>(crushBuffer).getSubBlock(0, static_cast<size_t> (safeSamples));
    crushLeveler.process(juce::dsp::ProcessContextReplacing<float>(wetBlock));
    crushShaper.process(juce::dsp::ProcessContextReplacing<float>(wetBlock));
    applyGainNoAlloc(crushBuffer, safeSamples, dbToGain(state.tubeMod1 ? -9.0f : -12.0f));

    const auto detectorAttack = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.003f));
    const auto detectorRelease = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.220f));
    const auto wetOpen = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0012f));
    const auto wetClose = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.380f));
    constexpr auto idleRms = 0.00160f;
    constexpr auto voiceRms = 0.00630f;
    const auto detectorChannels = juce::jmax(1, juce::jmin(buffer.getNumChannels(), sourceBuffer.getNumChannels()));
    for (int sample = 0; sample < safeSamples; ++sample)
    {
        auto power = 0.0f;
        for (int channel = 0; channel < detectorChannels; ++channel)
        {
            const auto x = cleanSample(sourceBuffer.getSample(channel, sample), 1.2f);
            power += x * x;
        }
        power /= static_cast<float>(detectorChannels);
        const auto detectorCoeff = power > tubeIdleDetectorPower ? detectorAttack : detectorRelease;
        tubeIdleDetectorPower += detectorCoeff * (power - tubeIdleDetectorPower);

        const auto rms = std::sqrt(juce::jmax(0.0f, tubeIdleDetectorPower));
        auto activity = juce::jlimit(0.0f, 1.0f, (rms - idleRms) / (voiceRms - idleRms));
        activity = activity * activity * (3.0f - 2.0f * activity);
        if (! tubeIdleStateInitialised)
        {
            tubeIdleWetGain = activity;
            tubeIdleStateInitialised = true;
        }
        else
        {
            const auto wetCoeff = activity > tubeIdleWetGain ? wetOpen : wetClose;
            tubeIdleWetGain += wetCoeff * (activity - tubeIdleWetGain);
        }

        // Once the parallel return is already far below audibility, make the
        // inactive state exact zero instead of leaving an asymptotic residue.
        if (activity <= 0.0f && tubeIdleWetGain < 1.5e-3f)
            tubeIdleWetGain = 0.0f;

        for (int channel = 0; channel < crushBuffer.getNumChannels(); ++channel)
            crushBuffer.setSample(channel,
                                  sample,
                                  cleanSample(crushBuffer.getSample(channel, sample)
                                                  * tubeIdleWetGain,
                                              0.95f));
    }

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* out = buffer.getWritePointer(channel);
        const auto* wet = crushBuffer.getReadPointer(channel);
        auto mix = crushMixSmoothed;
        for (int sample = 0; sample < safeSamples; ++sample)
        {
            const auto wetMix = mix.getNextValue();
            const auto w = cleanSample(wet[sample], 0.95f);
            out[sample] = cleanSample(out[sample] + w * wetMix, 1.12f);
        }
    }
    crushMixSmoothed.skip(safeSamples);
}

void SuperDSPBase::processTubePreWarm(juce::AudioBuffer<float>& buffer,
                                      const RealtimeState& state,
                                      int numSamples) noexcept
{
    const int safeSamples = explicitSamplesFor(buffer, crushBuffer, numSamples);
    const auto amount = juce::jlimit(0.0f, 1.0f, state.crushAmount * goDrive(state.goAmount));
    if (safeSamples <= 0 || amount <= 0.001f)
        return;

    copyBufferNoAlloc(crushBuffer, buffer, safeSamples);
    applyGainNoAlloc(crushBuffer, safeSamples, dbToGain(1.2f + amount * 3.05f));

    for (int channel = 0; channel < crushBuffer.getNumChannels(); ++channel)
    {
        auto* warm = crushBuffer.getWritePointer(channel);
        for (int sample = 0; sample < safeSamples; ++sample)
        {
            const auto x = cleanSample(warm[sample], 1.0f);
            const auto evenRich = std::tanh(x * (1.18f + amount * 0.74f));
            warm[sample] = cleanSample(evenRich * 0.90f + x * x * 0.039f * amount, 0.98f);
        }
    }

    const auto wetMix = juce::jlimit(0.0f, 0.82f, amount * 0.82f);
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* dry = buffer.getWritePointer(channel);
        const auto* warm = crushBuffer.getReadPointer(channel);
        for (int sample = 0; sample < safeSamples; ++sample)
            dry[sample] = cleanSample(dry[sample] + (warm[sample] - dry[sample]) * wetMix, 1.0f);
    }
}

void SuperDSPBase::processColor(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept
{
    if (state.colorDrive <= 0.001f || state.goAmount <= 0.001f)
        return;

    const int safeSamples = explicitSamplesFor(buffer, numSamples);
    if (safeSamples <= 0)
        return;

    auto block = juce::dsp::AudioBlock<float>(buffer).getSubBlock(0, static_cast<size_t>(safeSamples));
    tapeShaper.process(juce::dsp::ProcessContextReplacing<float>(block));
    applyGainNoAlloc(buffer, safeSamples, 1.0f + state.colorDrive * goDrive(state.goAmount) * 0.10f);
}

void SuperDSPBase::processDeEsser(juce::AudioBuffer<float>& buffer, int numSamples, Filter& filter) noexcept
{
    const int safeSamples = explicitSamplesFor(buffer, deEssBuffer, numSamples);
    if (safeSamples <= 0)
        return;

    copyBufferNoAlloc(deEssBuffer, buffer, safeSamples);
    auto essBlock = juce::dsp::AudioBlock<float>(deEssBuffer).getSubBlock(0, static_cast<size_t> (safeSamples));
    filter.process(juce::dsp::ProcessContextReplacing<float>(essBlock));
    deEsserTrim.process(juce::dsp::ProcessContextReplacing<float>(essBlock));

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* dry = buffer.getWritePointer(channel);
        const auto* ess = deEssBuffer.getReadPointer(channel);
        for (int sample = 0; sample < safeSamples; ++sample)
            dry[sample] -= ess[sample];
    }
}

void SuperDSPBase::processMainDeEsser(juce::AudioBuffer<float>& buffer,
                                      const RealtimeState& state,
                                      int numSamples) noexcept
{
    const auto safeSamples = explicitSamplesFor(buffer, numSamples);
    const auto channels = juce::jmin(2, juce::jmin(maxChannels, buffer.getNumChannels()));
    if (safeSamples <= 0 || channels <= 0)
        return;

    const auto musicMode = state.specialFxType != core::SpecialFxType::telephone
        && state.mode == params::ModeSelect::vocalist;
    const auto bandAttack = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate)
                                                                   * (musicMode ? 0.00042f : 0.00048f)));
    const auto bandRelease = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate)
                                                                    * (musicMode ? 0.020f : 0.0205f)));
    const auto fullAttack = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0025f));
    const auto fullRelease = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.055f));
    const auto gainAttack = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate)
                                                                   * (musicMode ? 0.00038f : 0.00058f)));
    const auto gainRelease = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate)
                                                                    * (musicMode ? 0.020f : 0.020f)));
    const auto maximumReductionDb = musicMode ? 5.8f : 2.7f;
    const auto detectorDrive = musicMode ? (9.55f / 5.8f) : (7.35f / 2.7f);
    const auto ratioStart = musicMode ? 0.088f : 0.120f;
    const auto ratioRange = musicMode ? 0.215f : 0.275f;
    const auto levelStart = musicMode ? 0.00012f : 0.00022f;
    const auto levelRange = musicMode ? 0.00275f : 0.0042f;
    const auto absoluteLevelFloor = musicMode ? 0.25f : 0.15f;

    std::array<float*, 2> channelData {};
    for (int channel = 0; channel < channels; ++channel)
        channelData[static_cast<std::size_t>(channel)] = buffer.getWritePointer(channel);

    for (int sample = 0; sample < safeSamples; ++sample)
    {
        std::array<float, 2> lowAligned {};
        std::array<float, 2> sibilance {};
        std::array<float, 2> air {};
        auto instantBandPower = 0.0f;
        auto instantFullPower = 0.0f;

        for (int channel = 0; channel < channels; ++channel)
        {
            const auto index = static_cast<std::size_t>(channel);
            const auto x = cleanSample(channelData[index][sample], 1.2f);
            auto low = 0.0f;
            auto upper = 0.0f;
            mainDeEssLowHighSplit.processSample(channel, x, low, upper);
            mainDeEssSibilanceAirSplit.processSample(channel, upper, sibilance[index], air[index]);
            lowAligned[index] = mainDeEssLowPhaseAlign.processSample(channel, low);
            instantBandPower += sibilance[index] * sibilance[index];
            instantFullPower += x * x;
        }

        instantBandPower /= static_cast<float>(channels);
        instantFullPower /= static_cast<float>(channels);
        mainDeEssBandPower += (instantBandPower > mainDeEssBandPower ? bandAttack : bandRelease)
            * (instantBandPower - mainDeEssBandPower);
        mainDeEssFullPower += (instantFullPower > mainDeEssFullPower ? fullAttack : fullRelease)
            * (instantFullPower - mainDeEssFullPower);

        const auto bandRms = std::sqrt(juce::jmax(0.0f, mainDeEssBandPower));
        const auto fullRms = std::sqrt(juce::jmax(0.0f, mainDeEssFullPower));
        const auto ratio = bandRms / juce::jmax(1.0e-6f, fullRms);
        const auto ratioEvent = juce::jlimit(0.0f, 1.0f, (ratio - ratioStart) / ratioRange);
        const auto levelEvent = juce::jlimit(0.0f, 1.0f, (bandRms - levelStart) / levelRange);
        const auto eventConfidence = juce::jmax(ratioEvent, levelEvent * absoluteLevelFloor);
        const auto reductionDemand = juce::jlimit(0.0f, 1.0f, eventConfidence * levelEvent * detectorDrive);
        const auto targetReductionDb = maximumReductionDb * reductionDemand;
        mainDeEssReductionDb += (targetReductionDb > mainDeEssReductionDb ? gainAttack : gainRelease)
            * (targetReductionDb - mainDeEssReductionDb);
        const auto sibilanceGain = dbToGain(-mainDeEssReductionDb);

        for (int channel = 0; channel < channels; ++channel)
        {
            const auto index = static_cast<std::size_t>(channel);
            channelData[index][sample] = cleanSample(lowAligned[index]
                                                     + sibilance[index] * sibilanceGain
                                                     + air[index],
                                                     1.12f);
        }
    }

    mainDeEssLowHighSplit.snapToZero();
    mainDeEssSibilanceAirSplit.snapToZero();
    mainDeEssLowPhaseAlign.snapToZero();
}

void SuperDSPBase::processManualEq(juce::AudioBuffer<float>& buffer, int numSamples) noexcept
{
    const int safeSamples = explicitSamplesFor(buffer, numSamples);
    if (safeSamples <= 0)
        return;

    auto block = juce::dsp::AudioBlock<float>(buffer).getSubBlock(0, static_cast<size_t> (safeSamples));
    for (auto& band : manualEqBands)
        band.process(juce::dsp::ProcessContextReplacing<float>(block));
}

void SuperDSPBase::processEqBlock(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept
{
    const int safeSamples = explicitSamplesFor(buffer, numSamples);
    if (safeSamples <= 0)
        return;

    auto block = juce::dsp::AudioBlock<float>(buffer).getSubBlock(0, static_cast<size_t> (safeSamples));
    eqCompChain.get<highPassIndex>().process(juce::dsp::ProcessContextReplacing<float>(block));

    if (! state.eqEnable)
        return;

    eqCompChain.get<boxCutIndex>().process(juce::dsp::ProcessContextReplacing<float>(block));
    smartEqLowShelf.process(juce::dsp::ProcessContextReplacing<float>(block));
    processManualEq(buffer, safeSamples);
    smartEqPresence.process(juce::dsp::ProcessContextReplacing<float>(block));
    eqCompChain.get<presenceIndex>().process(juce::dsp::ProcessContextReplacing<float>(block));
}

void SuperDSPBase::processCompBlock(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept
{
    if (! state.compEnable)
    {
        lastCompGainReductionDb = 0.0f;
        return;
    }

    const int safeSamples = explicitSamplesFor(buffer, compBuffer, numSamples);
    if (safeSamples <= 0)
        return;

    copyBufferNoAlloc(compBuffer, buffer, safeSamples);
    const auto beforeRms = estimateRms(buffer, safeSamples);
    auto block = juce::dsp::AudioBlock<float>(buffer).getSubBlock(0, static_cast<size_t> (safeSamples));
    eqCompChain.get<compressorIndex>().process(juce::dsp::ProcessContextReplacing<float>(block));
    if (state.compSmart)
    {
        const auto ratioNorm = juce::jlimit(0.0f, 1.0f, (state.compRatio - 1.0f) / 11.0f);
        const auto toneAmount = juce::jlimit(0.0f, 0.075f, 0.016f + ratioNorm * 0.052f);
        const auto dryBlend = juce::jlimit(0.06f, 0.18f, 0.075f + ratioNorm * 0.055f);
        const auto densityDrive = 1.0f + toneAmount * 4.2f;
        const auto asymmetry = 0.010f + ratioNorm * 0.014f;
        const auto inaudibleInput = juce::jlimit(0.0f,
                                                 1.0f,
                                                 (0.0012f - beforeRms) / 0.0010f);
        const auto idleCentering = juce::jlimit(0.0f,
                                                1.0f,
                                                state.aiResidualNoiseConfidence * inaudibleInput);

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* wet = buffer.getWritePointer(channel);
            const auto* dry = compBuffer.getReadPointer(channel);
            for (int sample = 0; sample < safeSamples; ++sample)
            {
                const auto wetSample = cleanSample(wet[sample], 1.0f);
                const auto drySample = cleanSample(dry[sample], 1.0f);
                const auto rounded = std::tanh(wetSample * densityDrive) / std::tanh(densityDrive);
                const auto even = (rounded * rounded - 0.045f * (1.0f - idleCentering)) * asymmetry;
                const auto colored = cleanSample(rounded + even, 1.0f);
                wet[sample] = cleanSample(colored + (drySample - colored) * dryBlend, 1.02f);
            }
        }
    }
    const auto afterRms = estimateRms(buffer, safeSamples);
    const auto beforeDb = juce::Decibels::gainToDecibels(beforeRms, -90.0f);
    const auto afterDb = juce::Decibels::gainToDecibels(afterRms, -90.0f);
    lastCompGainReductionDb = juce::jlimit(0.0f, 24.0f, beforeDb - afterDb);
    eqCompChain.get<makeupIndex>().process(juce::dsp::ProcessContextReplacing<float>(block));
}

void SuperDSPBase::processAirExciter(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept
{
    if (! state.airExciterEnable || state.goAmount <= 0.001f || state.airMix <= 0.001f)
    {
        airClickGuardEnvelope = { 0.0f, 0.0f };
        airHarmonicDcState = { 0.0f, 0.0f };
        return;
    }

    const int safeSamples = juce::jmin(explicitSamplesFor(buffer, resonanceBuffer, numSamples),
                                       explicitSamplesFor(buffer, deEssBuffer, numSamples));
    if (safeSamples <= 0)
        return;

    copyBufferNoAlloc(resonanceBuffer, buffer, safeSamples);
    copyBufferNoAlloc(deEssBuffer, buffer, safeSamples);
    auto wetBlock = juce::dsp::AudioBlock<float>(resonanceBuffer).getSubBlock(0, static_cast<size_t> (safeSamples));
    airExciterChain.get<airHighCutIndex>().process(juce::dsp::ProcessContextReplacing<float>(wetBlock));
    airExciterChain.get<airShelfIndex>().process(juce::dsp::ProcessContextReplacing<float>(wetBlock));
    airExciterChain.get<resonanceTamerIndex>().process(juce::dsp::ProcessContextReplacing<float>(wetBlock));
    auto midBlock = juce::dsp::AudioBlock<float>(deEssBuffer).getSubBlock(0, static_cast<size_t> (safeSamples));
    airMidAirBandPass.process(juce::dsp::ProcessContextReplacing<float>(midBlock));

    const auto airLiftTarget = std::pow(juce::jlimit(0.0f, 1.0f, state.airMix), 0.72f);
    airMixSmoothed.setTargetValue(airLiftTarget);
    const auto goMacro = goDrive(state.goAmount);
    const auto airWeight = 0.52f + goMacro * 0.78f;
    const auto clickAttackCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.00032f));
    const auto clickReleaseCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0065f));
    const auto harmonicDcCoeff = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 1500.0f
                                                 / static_cast<float>(sampleRate));
    auto clickEnvelope = airClickGuardEnvelope;
    auto harmonicDcState = airHarmonicDcState;
    const auto airMixIsSmoothing = airMixSmoothed.isSmoothing();
    auto airLiftNorm = airMixSmoothed.getCurrentValue();
    auto intensity = 0.0f;
    auto midCurve = 0.0f;
    auto highCurve = 0.0f;
    auto midMix = 0.0f;
    auto highMix = 0.0f;
    const auto updateAirMixCurves = [&]
    {
        intensity = std::pow(airLiftNorm, 1.35f);
        midCurve = std::pow(airLiftNorm, 0.92f);
        highCurve = std::pow(airLiftNorm, 1.18f);
        const auto midPresenceTrim = 1.0f
            - juce::jlimit(0.0f, 0.14f, std::pow(airLiftNorm, 2.5f) * 0.14f);
        midMix = juce::jlimit(0.0f,
                             0.54f,
                             (0.024f + midCurve * 0.50f) * airWeight * midPresenceTrim);
        highMix = juce::jlimit(0.0f, 1.24f, (0.07f + highCurve * 1.16f) * airWeight);
    };

    if (! airMixIsSmoothing)
        updateAirMixCurves();

    for (int sample = 0; sample < safeSamples; ++sample)
    {
        if (airMixIsSmoothing)
        {
            airLiftNorm = airMixSmoothed.getNextValue();
            updateAirMixCurves();
        }

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* out = buffer.getWritePointer(channel);
            const auto* wet = resonanceBuffer.getReadPointer(channel);
            const auto* midWet = deEssBuffer.getReadPointer(channel);
            const auto dry = cleanSample(out[sample], 1.08f);
            const auto w = std::isfinite(wet[sample]) ? wet[sample] : dry;
            const auto m = std::isfinite(midWet[sample]) ? midWet[sample] : 0.0f;
            const auto midAir = cleanSample(m, 0.42f);
            const auto airBand = cleanSample(w, 0.62f);
            const auto stateIndex = static_cast<std::size_t>(juce::jmin(channel, 1));
            const auto previousClickEnv = clickEnvelope[stateIndex];
            const auto airBandAbs = std::abs(airBand);
            const auto spikeOverEnv = airBandAbs - (previousClickEnv * 1.72f + 0.0065f);
            const auto spikeRatio = spikeOverEnv > 0.0f
                ? spikeOverEnv / juce::jmax(0.004f, previousClickEnv + 0.004f)
                : 0.0f;
            const auto clickGuard = 1.0f - juce::jlimit(0.0f, 0.24f, spikeRatio * (0.10f + airLiftNorm * 0.12f));
            const auto sheen = (std::tanh(airBand * (2.0f + intensity * 5.4f)) - std::tanh(airBand * 0.82f))
                * (0.009f + intensity * 0.040f) * airWeight;
            const auto harmonicSource = midAir * 0.76f + airBand * 0.24f;
            const auto squaredHarmonic = harmonicSource * harmonicSource;
            auto& harmonicDc = harmonicDcState[stateIndex];
            harmonicDc += harmonicDcCoeff * (squaredHarmonic - harmonicDc);
            const auto premiumAirTexture = (squaredHarmonic - harmonicDc)
                * (0.22f + intensity * 0.72f)
                * midCurve
                * airWeight;
            out[sample] = cleanSample(dry
                                      + midAir * midMix
                                      + (airBand * highMix + sheen + premiumAirTexture) * clickGuard,
                                      1.10f);

            clickEnvelope[stateIndex] = airBandAbs
                + ((airBandAbs > previousClickEnv) ? clickAttackCoeff : clickReleaseCoeff) * (previousClickEnv - airBandAbs);
        }
    }

    airClickGuardEnvelope = clickEnvelope;
    airHarmonicDcState = harmonicDcState;
}

void SuperDSPBase::processAirLinkedDeEsser(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept
{
    const auto air = juce::jlimit(0.0f, 1.0f, state.airMix);
    if (! state.airExciterEnable || state.goAmount <= 0.001f || air <= 0.001f)
    {
        airLinkedDeEssEnvelope = { 0.0f, 0.0f };
        airLinkedDeEssReferenceEnvelope = { 0.0f, 0.0f };
        airLinkedDeEssReduction = { 0.0f, 0.0f };
        return;
    }

    const int safeSamples = explicitSamplesFor(buffer, deEssBuffer, numSamples);
    if (safeSamples <= 0)
        return;

    const auto goMacro = goDrive(state.goAmount);
    const auto airLink = std::pow(air, 1.35f) * (0.20f + goMacro * 1.05f);
    const auto maxReduction = juce::jlimit(0.0f, 0.44f, 0.025f + airLink * 0.38f);
    if (maxReduction <= 0.002f)
        return;

    copyBufferNoAlloc(deEssBuffer, buffer, safeSamples);
    auto essBlock = juce::dsp::AudioBlock<float>(deEssBuffer).getSubBlock(0, static_cast<size_t> (safeSamples));
    airLinkedDeEsserBandPass.process(juce::dsp::ProcessContextReplacing<float>(essBlock));

    const auto attackCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.00045f));
    const auto releaseCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0075f));
    const auto refAttackCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0014f));
    const auto refReleaseCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0160f));
    const auto reductionAttackCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.00032f));
    const auto reductionReleaseCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0032f));
    const auto channelCount = juce::jmin(buffer.getNumChannels(),
                                        deEssBuffer.getNumChannels(),
                                        static_cast<int>(airLinkedDeEssEnvelope.size()));

    for (int channel = 0; channel < channelCount; ++channel)
    {
        auto* dry = buffer.getWritePointer(channel);
        const auto* ess = deEssBuffer.getReadPointer(channel);
        auto bandEnv = airLinkedDeEssEnvelope[static_cast<std::size_t>(channel)];
        auto refEnv = airLinkedDeEssReferenceEnvelope[static_cast<std::size_t>(channel)];
        auto reductionEnv = airLinkedDeEssReduction[static_cast<std::size_t>(channel)];

        for (int sample = 0; sample < safeSamples; ++sample)
        {
            const auto x = cleanSample(dry[sample], 1.10f);
            const auto band = cleanSample(ess[sample], 0.84f);
            const auto bandAbs = std::abs(band);
            const auto refAbs = std::abs(x);

            bandEnv = bandAbs + ((bandAbs > bandEnv) ? attackCoeff : releaseCoeff) * (bandEnv - bandAbs);
            refEnv = refAbs + ((refAbs > refEnv) ? refAttackCoeff : refReleaseCoeff) * (refEnv - refAbs);

            const auto ratio = bandEnv / juce::jmax(1.0e-6f, refEnv * (0.31f - juce::jmin(0.07f, airLink * 0.04f)));
            const auto ratioConfidence = juce::jlimit(0.0f, 1.0f, (ratio - 0.84f) / 1.55f);
            const auto bandConfidence = juce::jlimit(0.0f,
                                                     1.0f,
                                                     (bandEnv - (0.00032f + refEnv * 0.006f)) / (0.0045f + refEnv * 0.030f));
            const auto bodyDominance = juce::jlimit(0.0f, 1.0f, (refEnv - bandEnv * 1.35f) / juce::jmax(0.0010f, refEnv));
            const auto tinyEventGuard = juce::jlimit(0.0f, 1.0f, (0.0015f - bandEnv) / 0.0015f);
            const auto confidence = ratioConfidence * bandConfidence * (1.0f - bodyDominance * 0.86f) * (1.0f - tinyEventGuard * 0.72f);
            const auto targetReduction = confidence * maxReduction;
            reductionEnv = targetReduction
                + ((targetReduction > reductionEnv) ? reductionAttackCoeff : reductionReleaseCoeff) * (reductionEnv - targetReduction);
            const auto reduction = juce::jlimit(0.0f, maxReduction, reductionEnv);

            dry[sample] = cleanSample(x - band * reduction, 1.10f);
        }

        airLinkedDeEssEnvelope[static_cast<std::size_t>(channel)] = bandEnv;
        airLinkedDeEssReferenceEnvelope[static_cast<std::size_t>(channel)] = refEnv;
        airLinkedDeEssReduction[static_cast<std::size_t>(channel)] = cleanSample(reductionEnv, 1.0f);
    }
}

void SuperDSPBase::processResonanceTamer(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept
{
    if (state.smartEqMix <= 0.001f || state.goAmount <= 0.001f)
        return;

    const int safeSamples = explicitSamplesFor(buffer, numSamples);
    if (safeSamples <= 0)
        return;

    const auto depth = juce::jlimit(0.0f, 1.0f, state.smartEqMix) * (0.82f + goDrive(state.goAmount) * 0.18f);
    processSmartResonanceBand(buffer, safeSamples, 0, depth * 0.86f, 0.112f, 0.22f, 12.0f, 115.0f);
    processSmartResonanceBand(buffer, safeSamples, 1, depth, 0.102f, 0.32f, 10.0f, 130.0f);
    processSmartResonanceBand(buffer, safeSamples, 2, depth * 0.92f, 0.098f, 0.26f, 9.0f, 110.0f);
    processSmartResonanceBand(buffer, safeSamples, 3, depth * 0.28f, 0.180f, 0.08f, 18.0f, 150.0f);
    processSmartResonanceBand(buffer, safeSamples, 4, depth * 0.18f, 0.210f, 0.05f, 24.0f, 190.0f);
}

void SuperDSPBase::processSmartResonanceBand(juce::AudioBuffer<float>& buffer,
                                             int numSamples,
                                             std::size_t bandIndex,
                                             float depth,
                                             float ratioThreshold,
                                             float maxReduction,
                                             float attackMs,
                                             float releaseMs) noexcept
{
    if (bandIndex >= smartResonanceBands.size() || depth <= 0.001f)
        return;

    const int safeSamples = explicitSamplesFor(buffer, resonanceBuffer, numSamples);
    if (safeSamples <= 0)
        return;

    copyBufferNoAlloc(resonanceBuffer, buffer, safeSamples);
    auto resonanceBlock = juce::dsp::AudioBlock<float>(resonanceBuffer).getSubBlock(0, static_cast<size_t> (safeSamples));
    smartResonanceBands[bandIndex].process(juce::dsp::ProcessContextReplacing<float>(resonanceBlock));

    const auto attackCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * attackMs * 0.001f));
    const auto releaseCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * releaseMs * 0.001f));
    const auto refAttackCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.018f));
    const auto refReleaseCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.140f));
    const auto reductionCeiling = juce::jlimit(0.0f, 0.55f, maxReduction * juce::jlimit(0.0f, 1.0f, depth));

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* out = buffer.getWritePointer(channel);
        const auto* band = resonanceBuffer.getReadPointer(channel);
        auto env = smartResonanceEnvelopes[bandIndex][static_cast<std::size_t>(juce::jmin(channel, 1))];
        auto refEnv = smartResonanceReferenceEnvelopes[bandIndex][static_cast<std::size_t>(juce::jmin(channel, 1))];

        for (int sample = 0; sample < safeSamples; ++sample)
        {
            const auto dry = cleanSample(out[sample], 1.08f);
            const auto resonant = cleanSample(band[sample], 0.72f);
            const auto bandAbs = std::abs(resonant);
            const auto dryAbs = std::abs(dry);

            env = bandAbs + (bandAbs > env ? attackCoeff : releaseCoeff) * (env - bandAbs);
            refEnv = dryAbs + (dryAbs > refEnv ? refAttackCoeff : refReleaseCoeff) * (refEnv - dryAbs);

            const auto ratio = env / (refEnv + 0.0025f);
            const auto excess = juce::jmax(0.0f, ratio - ratioThreshold);
            const auto targetReduction = refEnv > 0.004f
                ? juce::jmin(reductionCeiling, excess * 1.85f * depth)
                : 0.0f;

            out[sample] = cleanSample(dry - resonant * targetReduction, 1.08f);
        }

        smartResonanceEnvelopes[bandIndex][static_cast<std::size_t>(juce::jmin(channel, 1))] = env;
        smartResonanceReferenceEnvelopes[bandIndex][static_cast<std::size_t>(juce::jmin(channel, 1))] = refEnv;
    }
}

void SuperDSPBase::processTapeSaturation(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept
{
    if (state.colorDrive <= 0.001f || state.goAmount <= 0.001f)
        return;

    const int safeSamples = explicitSamplesFor(buffer, numSamples);
    if (safeSamples <= 0)
        return;

    const auto amount = juce::jlimit(0.0f, 1.0f, state.colorDrive * goDrive(state.goAmount));
    const auto drive = 1.0f + amount * (state.tubeMod1 ? 1.02f : 0.82f);
    const auto wet = juce::jlimit(0.0f, 0.62f, 0.12f + amount * 0.58f);
    const auto asymmetry = 0.012f + amount * 0.042f;
    const auto bodyAmount = amount * 0.028f;
    const auto hfSmoothAmount = juce::jlimit(0.0f, 0.105f, 0.028f + amount * 0.092f);
    const auto lowCoeff = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 155.0f / static_cast<float>(sampleRate));
    const auto hfCutHz = 15000.0f - amount * 2800.0f;
    const auto hfCoeff = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * hfCutHz / static_cast<float>(sampleRate));
    const auto trim = dbToGain(-amount * 4.60f);
    const auto residualIdleConfidence = juce::jlimit(0.0f, 1.0f, state.aiResidualNoiseConfidence);

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* samples = buffer.getWritePointer(channel);
        const auto stateIndex = static_cast<std::size_t>(juce::jmin(channel, 1));
        auto lowState = tapeLowState[stateIndex];
        auto smoothState = tapeSmoothState[stateIndex];
        auto channelPeak = 0.0f;

        for (int sample = 0; sample < safeSamples; ++sample)
            channelPeak = juce::jmax(channelPeak, std::abs(cleanSample(samples[sample], 1.08f)));

        if (channelPeak <= 1.0e-9f)
        {
            tapeLowState[stateIndex] = 0.0f;
            tapeSmoothState[stateIndex] = 0.0f;
            buffer.clear(channel, 0, safeSamples);
            continue;
        }

        const auto inaudibleInput = juce::jlimit(0.0f,
                                                 1.0f,
                                                 (0.0012f - channelPeak) / 0.0010f);
        const auto idleCentering = residualIdleConfidence * inaudibleInput;
        for (int sample = 0; sample < safeSamples; ++sample)
        {
            const auto dry = cleanSample(samples[sample], 1.08f);
            lowState += lowCoeff * (dry - lowState);

            const auto driven = cleanSample(dry * drive, 1.35f);
            const auto odd = std::tanh(driven) / std::tanh(drive);
            const auto even = (odd * odd - 0.040f * (1.0f - idleCentering)) * asymmetry;
            const auto thirdDensity = (odd * odd * odd - odd) * amount * 0.0235f;
            auto colored = cleanSample(odd + even + thirdDensity + lowState * bodyAmount, 1.08f);

            smoothState += hfCoeff * (colored - smoothState);
            colored += (smoothState - colored) * hfSmoothAmount;
            colored = cleanSample(colored * trim, 1.08f);

            samples[sample] = cleanSample(dry + (colored - dry) * wet, 1.08f);
        }

        tapeLowState[stateIndex] = cleanSample(lowState, 1.0f);
        tapeSmoothState[stateIndex] = cleanSample(smoothState, 1.0f);
    }
}

void SuperDSPBase::processSpaceDelay(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept
{
    const int safeSamples = explicitSamplesFor(buffer, numSamples);
    if (safeSamples <= 0)
        return;

    if (state.delayAmount <= 0.001f)
    {
        buffer.clear(0, safeSamples);
        spaceFeedbackState = { 0.0f, 0.0f };
        pingPongFeedbackState = { 0.0f, 0.0f };
        delayMixSmoothed.setCurrentAndTargetValue(0.0f);
        delayFeedbackSmoothed.setCurrentAndTargetValue(0.0f);
        if (! delayPathDisabled)
        {
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
            flightRecorderWork.resetMask |= 1u << 1;
            flightRecorderWork.resetCount += 3;
            flightRecorderWork.largeResetBytes += static_cast<std::uint64_t>(spaceDelay.getMaximumDelayInSamples())
                * static_cast<std::uint64_t>(juce::jmax(1, maxChannels)) * sizeof(float);
#endif
            spaceDelay.reset();
            delayHighPass.reset();
            delayLowPass.reset();
        }
        delayPathDisabled = true;
        return;
    }

    delayPathDisabled = false;

    const auto maxDelay = static_cast<float>(spaceDelay.getMaximumDelayInSamples() - 2);
    const auto baseLeft = state.delayBpmSync ? delayMsForDivision(state.tempoBpm, state.delayLeftDivision)
                                             : state.delayLeftMs;
    const auto baseRight = state.delayBpmSync ? delayMsForDivision(state.tempoBpm, state.delayRightDivision)
                                              : state.delayRightMs;
    auto leftSamples = juce::jlimit(1.0f, maxDelay, baseLeft * static_cast<float>(sampleRate) / 1000.0f);
    auto rightSamples = juce::jlimit(1.0f, maxDelay, baseRight * static_cast<float>(sampleRate) / 1000.0f);
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    const auto rawLeftSamples = baseLeft * static_cast<float>(sampleRate) / 1000.0f;
    const auto rawRightSamples = baseRight * static_cast<float>(sampleRate) / 1000.0f;
    if (! std::isfinite(rawLeftSamples) || ! std::isfinite(rawRightSamples)
        || rawLeftSamples < 0.0f || rawRightSamples < 0.0f
        || rawLeftSamples > maxDelay || rawRightSamples > maxDelay)
        ++flightRecorderWork.illegalDelayIndices;
#endif
    if (state.delayMode == params::DelayMode::mono)
        rightSamples = leftSamples = juce::jlimit(1.0f, maxDelay, ((baseLeft + baseRight) * 0.5f) * static_cast<float>(sampleRate) / 1000.0f);
    else if (state.delayMode == params::DelayMode::tapeStereo)
        rightSamples = juce::jlimit(1.0f, maxDelay, rightSamples * 1.08f);

    delayFeedbackSmoothed.setTargetValue(juce::jlimit(0.0f, 0.48f, state.delayFeedback));
    delayMixSmoothed.setTargetValue(juce::jlimit(0.0f, 0.78f, state.delayAmount * 0.80f));

    if (buffer.getNumChannels() >= 2)
    {
        auto* left = buffer.getWritePointer(0);
        auto* right = buffer.getWritePointer(1);
        auto fbL = spaceFeedbackState[0];
        auto fbR = spaceFeedbackState[1];
        auto feedbackSmoother = delayFeedbackSmoothed;
        auto mixSmoother = delayMixSmoothed;

        for (int sample = 0; sample < safeSamples; ++sample)
        {
            const auto feedback = feedbackSmoother.getNextValue();
            const auto delayMix = mixSmoother.getNextValue();
            const auto inL = cleanSample(left[sample], 1.0f);
            const auto inR = cleanSample(right[sample], 1.0f);
            const auto pingL = state.delayMode == params::DelayMode::pingPong ? fbR : fbL;
            const auto pingR = state.delayMode == params::DelayMode::pingPong ? fbL : fbR;

            if (state.delayMode == params::DelayMode::mono)
            {
                const auto mono = (inL + inR) * 0.5f;
                const auto fb = cleanSample((fbL + fbR) * 0.5f, 1.0f);
                spaceDelay.pushSample(0, cleanSample(mono + fb * feedback, 1.15f));
                spaceDelay.pushSample(1, cleanSample(mono + fb * feedback, 1.15f));
            }
            else
            {
                spaceDelay.pushSample(0, cleanSample(inL + cleanSample(pingL, 1.0f) * feedback, 1.15f));
                spaceDelay.pushSample(1, cleanSample(inR + cleanSample(pingR, 1.0f) * feedback, 1.15f));
            }

            auto delayedL = spaceDelay.popSample(0, leftSamples);
            auto delayedR = spaceDelay.popSample(1, rightSamples);

            if (state.delayMode == params::DelayMode::tapeStereo)
            {
                delayedL = std::tanh(delayedL * 1.03f) * 0.985f;
                delayedR = std::tanh(delayedR * 1.04f) * 0.980f;
            }

            fbL = cleanSample(delayedL, 1.0f);
            fbR = cleanSample(delayedR, 1.0f);
            const auto stereoTrim = state.delayMode == params::DelayMode::pingPong ? 0.90f : 0.90f;
            left[sample] = cleanSample(delayedL * delayMix * stereoTrim, 1.0f);
            right[sample] = cleanSample(delayedR * delayMix * stereoTrim, 1.0f);
        }

        spaceFeedbackState[0] = cleanSample(fbL, 1.0f);
        spaceFeedbackState[1] = cleanSample(fbR, 1.0f);
        pingPongFeedbackState = spaceFeedbackState;
    }
    else
    {
        auto* samples = buffer.getWritePointer(0);
        auto fb = spaceFeedbackState[0];
        auto feedbackSmoother = delayFeedbackSmoothed;
        auto mixSmoother = delayMixSmoothed;

        for (int sample = 0; sample < safeSamples; ++sample)
        {
            const auto feedback = feedbackSmoother.getNextValue();
            const auto delayMix = mixSmoother.getNextValue();
            const auto input = cleanSample(samples[sample], 1.0f);
            spaceDelay.pushSample(0, cleanSample(input + cleanSample(fb, 1.0f) * feedback, 1.15f));
            auto delayed = spaceDelay.popSample(0, leftSamples);
            if (state.delayMode == params::DelayMode::tapeStereo)
                delayed = std::tanh(delayed * 1.035f) * 0.982f;
            fb = cleanSample(delayed, 1.0f);
            samples[sample] = cleanSample(delayed * delayMix * 0.88f, 1.0f);
        }

        spaceFeedbackState[0] = cleanSample(fb, 1.0f);
        spaceFeedbackState[1] = spaceFeedbackState[0];
        pingPongFeedbackState = spaceFeedbackState;
    }

    delayFeedbackSmoothed.skip(safeSamples);
    delayMixSmoothed.skip(safeSamples);
}

float SuperDSPBase::processReverbAllpass(DelayLine& delay,
                                         int channel,
                                         float input,
                                         float delaySamples,
                                         float feedback) noexcept
{
    const auto delayed = delay.popSample(channel, delaySamples);
    const auto next = cleanSample(input + delayed * feedback, 1.0f);
    delay.pushSample(channel, next);
    return cleanSample(delayed - input * feedback, 1.0f);
}

void SuperDSPBase::applyValhallaStyleLatePolish(juce::AudioBuffer<float>& reverbReturn,
                                                const RealtimeState& state,
                                                int numSamples) noexcept
{
    const int safeSamples = explicitSamplesFor(reverbReturn, numSamples);
    if (safeSamples <= 0 || state.reverbMix <= 0.001f || state.spaceAmount <= 0.001f)
        return;

    const auto wetDepth = juce::jlimit(0.0f, 1.0f, state.spaceAmount * state.reverbMix);
    const auto blend = 0.18f + wetDepth * 0.14f;
    const auto feedbackA = 0.58f + wetDepth * 0.06f;
    const auto feedbackB = 0.52f + wetDepth * 0.05f;
    const auto modRate = state.beastMode ? 0.055f : 0.082f;
    const auto modDepthSamples = state.beastMode ? 0.35f : 0.82f;
    const auto phaseStep = juce::MathConstants<float>::twoPi * modRate / static_cast<float>(sampleRate);

    for (int sample = 0; sample < safeSamples; ++sample)
    {
        const auto modA = std::sin(reverbModPhase) * modDepthSamples;
        const auto modB = std::sin(reverbModPhase * 0.713f + 1.91f) * modDepthSamples;
        reverbModPhase += phaseStep;
        if (reverbModPhase >= juce::MathConstants<float>::twoPi)
            reverbModPhase -= juce::MathConstants<float>::twoPi;

        if (reverbReturn.getNumChannels() >= 2)
        {
            auto* left = reverbReturn.getWritePointer(0);
            auto* right = reverbReturn.getWritePointer(1);
            const auto inL = cleanSample(left[sample], 1.0f);
            const auto inR = cleanSample(right[sample], 1.0f);
            const auto mid = (inL + inR) * 0.5f;
            const auto side = (inL - inR) * 0.5f;
            const auto decorrelatedL = cleanSample(mid + side * 0.72f, 1.0f);
            const auto decorrelatedR = cleanSample(mid - side * 0.72f, 1.0f);

            auto diffL = processReverbAllpass(reverbDiffuserA, 0, decorrelatedL, 347.0f + modA, feedbackA);
            diffL = processReverbAllpass(reverbDiffuserB, 0, diffL, 911.0f - modB, feedbackB);
            auto diffR = processReverbAllpass(reverbDiffuserC, 1, decorrelatedR, 421.0f - modB, feedbackA);
            diffR = processReverbAllpass(reverbDiffuserD, 1, diffR, 1031.0f + modA, feedbackB);

            const auto crossL = diffL * 0.88f + diffR * 0.12f;
            const auto crossR = diffR * 0.88f + diffL * 0.12f;
            left[sample] = cleanSample(inL + (crossL - inL) * blend, 0.98f);
            right[sample] = cleanSample(inR + (crossR - inR) * blend, 0.98f);
        }
        else
        {
            auto* mono = reverbReturn.getWritePointer(0);
            const auto in = cleanSample(mono[sample], 1.0f);
            auto diff = processReverbAllpass(reverbDiffuserA, 0, in, 347.0f + modA, feedbackA);
            diff = processReverbAllpass(reverbDiffuserB, 0, diff, 911.0f - modB, feedbackB);
            mono[sample] = cleanSample(in + (diff - in) * blend, 0.98f);
        }
    }
}

void SuperDSPBase::processTriplePath(juce::AudioBuffer<float>& buffer,
                                     const RealtimeState& state,
                                     int numSamples
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
                                     , supervox::diagnostics::AudioFlightRecorder* flightRecorder
#endif
                                     ) noexcept
{
    const int safeSamples = explicitSamplesFor(buffer, compBuffer, numSamples);
    if (safeSamples <= 0)
        return;

    copyBufferNoAlloc(compBuffer, buffer, safeSamples);
    processDeEsser(compBuffer, safeSamples, parallelDeEsserHighPass);

    copyBufferNoAlloc(wideBuffer, compBuffer, safeSamples);
    copyBufferNoAlloc(spaceBuffer, compBuffer, safeSamples);

    auto compBlock = juce::dsp::AudioBlock<float>(compBuffer).getSubBlock(0, static_cast<size_t> (safeSamples));
    parallelLeveler.process(juce::dsp::ProcessContextReplacing<float>(compBlock));
    tapeShaper.process(juce::dsp::ProcessContextReplacing<float>(compBlock));
    const auto parallelDensity = juce::jlimit(0.0f,
                                              0.10f,
                                              state.parallelCompAmount * goDrive(state.goAmount) * 0.12f);
    if (parallelDensity > 0.001f)
    {
        constexpr auto densityDrive = 1.18f;
        const auto densityNorm = 1.0f / std::tanh(densityDrive);
        for (int channel = 0; channel < compBuffer.getNumChannels(); ++channel)
        {
            auto* samples = compBuffer.getWritePointer(channel);
            for (int sample = 0; sample < safeSamples; ++sample)
            {
                const auto dry = cleanSample(samples[sample], 0.98f);
                const auto rounded = std::tanh(dry * densityDrive) * densityNorm;
                samples[sample] = cleanSample(dry + (rounded - dry) * parallelDensity, 0.98f);
            }
        }
    }
    sanitizeBuffer(compBuffer, safeSamples);
    parallelCompGain.process(juce::dsp::ProcessContextReplacing<float>(compBlock));

    auto wideBlock = juce::dsp::AudioBlock<float>(wideBuffer).getSubBlock(0, static_cast<size_t> (safeSamples));
    haasDelay.process(juce::dsp::ProcessContextReplacing<float>(wideBlock));
    if (wideBuffer.getNumChannels() > 1)
    {
        auto* left = wideBuffer.getWritePointer(0);
        auto* right = wideBuffer.getWritePointer(1);
            widthMixSmoothed.setTargetValue(juce::jlimit(0.0f, 0.26f, state.widenerAmount * goDrive(state.goAmount)));
        auto widthSmoother = widthMixSmoothed;
        for (int sample = 0; sample < safeSamples; ++sample)
        {
            const auto width = widthSmoother.getNextValue();
            const auto mid = (left[sample] + right[sample]) * 0.5f;
            const auto side = (left[sample] - right[sample]) * 0.5f;
            left[sample] = mid + side * (1.0f + width);
            right[sample] = mid - side * (1.0f + width);
        }
        widthMixSmoothed.skip(safeSamples);
    }
    wideGain.process(juce::dsp::ProcessContextReplacing<float>(wideBlock));

    if (state.spaceAmount <= 0.001f)
    {
        spaceBuffer.clear(0, safeSamples);
        delayReturnBuffer.clear(0, safeSamples);
        reverbReturnBuffer.clear(0, safeSamples);
        spaceFeedbackState = { 0.0f, 0.0f };
        pingPongFeedbackState = { 0.0f, 0.0f };
        spaceDuckingEnvelope = { 0.0f, 0.0f };
        lastSpaceDuckingReductionDb = 0.0f;
        spaceSendSmoothed.setCurrentAndTargetValue(0.0f);
        delayMixSmoothed.setCurrentAndTargetValue(0.0f);
        delayFeedbackSmoothed.setCurrentAndTargetValue(0.0f);
        if (! spacePathDisabled)
        {
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
            flightRecorderWork.resetMask |= 1u << 0;
            flightRecorderWork.resetCount += 11;
            flightRecorderWork.largeResetBytes += static_cast<std::uint64_t>(
                spaceDelay.getMaximumDelayInSamples()
                + reverbPredelay.getMaximumDelayInSamples()
                + reverbDiffuserA.getMaximumDelayInSamples()
                + reverbDiffuserB.getMaximumDelayInSamples()
                + reverbDiffuserC.getMaximumDelayInSamples()
                + reverbDiffuserD.getMaximumDelayInSamples())
                * static_cast<std::uint64_t>(juce::jmax(1, maxChannels)) * sizeof(float);
#endif
            spaceDelay.reset();
            delayHighPass.reset();
            delayLowPass.reset();
            reverbPredelay.reset();
            spaceHighPass.reset();
            spaceLowPass.reset();
            reverbDiffuserA.reset();
            reverbDiffuserB.reset();
            reverbDiffuserC.reset();
            reverbDiffuserD.reset();
            reverb.reset();
            reverbModPhase = 0.0f;
        }
        spacePathDisabled = true;
        delayPathDisabled = true;
        reverbPathDisabled = true;
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
        flightRecorderWork.tailClearSamples += static_cast<std::uint32_t>(safeSamples * 3);
        flightRecorderWork.tailClearBytes += static_cast<std::uint64_t>(safeSamples)
            * static_cast<std::uint64_t>(juce::jmax(1, maxChannels)) * sizeof(float) * 3u;
#endif
    }
    else
    {
        spacePathDisabled = false;
        auto renderReverb = [this, &state, safeSamples] (juce::AudioBuffer<float>& target) noexcept
        {
            auto reverbBlock = juce::dsp::AudioBlock<float>(target).getSubBlock(0, static_cast<size_t> (safeSamples));
            spaceHighPass.process(juce::dsp::ProcessContextReplacing<float>(reverbBlock));
            spaceLowPass.process(juce::dsp::ProcessContextReplacing<float>(reverbBlock));
            sanitizeBuffer(target, safeSamples);

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
            const auto maximumPredelay = static_cast<float>(reverbPredelay.getMaximumDelayInSamples() - 2);
            const auto rawPredelaySamples = state.reverbPredelayMs * static_cast<float>(sampleRate) / 1000.0f;
            if (! std::isfinite(rawPredelaySamples)
                || rawPredelaySamples < 0.0f
                || rawPredelaySamples > maximumPredelay)
                ++flightRecorderWork.illegalDelayIndices;
#endif
            const auto predelaySamples = juce::jlimit(1.0f,
                                                      static_cast<float>(reverbPredelay.getMaximumDelayInSamples() - 2),
                                                      state.reverbPredelayMs * static_cast<float>(sampleRate) / 1000.0f);
            for (int channel = 0; channel < target.getNumChannels(); ++channel)
            {
                auto* samples = target.getWritePointer(channel);
                for (int sample = 0; sample < safeSamples; ++sample)
                {
                    const auto input = cleanSample(samples[sample], 1.0f);
                    reverbPredelay.pushSample(channel, input);
                    samples[sample] = cleanSample(reverbPredelay.popSample(channel, predelaySamples), 1.0f);
                }
            }

            reverb.process(juce::dsp::ProcessContextReplacing<float>(reverbBlock));
            applyValhallaStyleLatePolish(target, state, safeSamples);
            applyGainNoAlloc(target, safeSamples, juce::jlimit(0.0f, 1.0f, state.reverbMix));
            sanitizeBuffer(target, safeSamples);
        };

        if (state.spaceRouting == params::SpaceRouting::delayIntoReverb)
        {
            copyBufferNoAlloc(delayReturnBuffer, spaceBuffer, safeSamples);
            processSpaceDelay(delayReturnBuffer, state, safeSamples);
            {
                auto delayBlock = juce::dsp::AudioBlock<float>(delayReturnBuffer).getSubBlock(0, static_cast<size_t> (safeSamples));
                delayHighPass.process(juce::dsp::ProcessContextReplacing<float>(delayBlock));
                delayLowPass.process(juce::dsp::ProcessContextReplacing<float>(delayBlock));
            }
            sanitizeBuffer(delayReturnBuffer, safeSamples);

            if (state.reverbMix <= 0.001f)
            {
                reverbReturnBuffer.clear(0, safeSamples);
                if (! reverbPathDisabled)
                {
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
                    flightRecorderWork.resetMask |= 1u << 2;
                    flightRecorderWork.resetCount += 8;
                    flightRecorderWork.largeResetBytes += static_cast<std::uint64_t>(
                        reverbPredelay.getMaximumDelayInSamples()
                        + reverbDiffuserA.getMaximumDelayInSamples()
                        + reverbDiffuserB.getMaximumDelayInSamples()
                        + reverbDiffuserC.getMaximumDelayInSamples()
                        + reverbDiffuserD.getMaximumDelayInSamples())
                        * static_cast<std::uint64_t>(juce::jmax(1, maxChannels)) * sizeof(float);
#endif
                    reverbPredelay.reset();
                    spaceHighPass.reset();
                    spaceLowPass.reset();
                    reverbDiffuserA.reset();
                    reverbDiffuserB.reset();
                    reverbDiffuserC.reset();
                    reverbDiffuserD.reset();
                    reverb.reset();
                    reverbModPhase = 0.0f;
                }
                reverbPathDisabled = true;
            }
            else
            {
                reverbPathDisabled = false;
                copyBufferNoAlloc(reverbReturnBuffer, spaceBuffer, safeSamples);

                const auto delayToReverb = juce::jlimit(0.0f, 0.16f, state.delayAmount * 0.12f);
                if (delayToReverb > 0.001f)
                {
                    for (int channel = 0; channel < reverbReturnBuffer.getNumChannels(); ++channel)
                    {
                        auto* rev = reverbReturnBuffer.getWritePointer(channel);
                        const auto* delay = delayReturnBuffer.getReadPointer(channel);
                        for (int sample = 0; sample < safeSamples; ++sample)
                            rev[sample] = cleanSample(rev[sample] + delay[sample] * delayToReverb, 1.0f);
                    }
                }

                renderReverb(reverbReturnBuffer);
            }
        }
        else
        {
            if (state.reverbMix <= 0.001f)
            {
                reverbReturnBuffer.clear(0, safeSamples);
                if (! reverbPathDisabled)
                {
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
                    flightRecorderWork.resetMask |= 1u << 2;
                    flightRecorderWork.resetCount += 8;
                    flightRecorderWork.largeResetBytes += static_cast<std::uint64_t>(
                        reverbPredelay.getMaximumDelayInSamples()
                        + reverbDiffuserA.getMaximumDelayInSamples()
                        + reverbDiffuserB.getMaximumDelayInSamples()
                        + reverbDiffuserC.getMaximumDelayInSamples()
                        + reverbDiffuserD.getMaximumDelayInSamples())
                        * static_cast<std::uint64_t>(juce::jmax(1, maxChannels)) * sizeof(float);
#endif
                    reverbPredelay.reset();
                    spaceHighPass.reset();
                    spaceLowPass.reset();
                    reverbDiffuserA.reset();
                    reverbDiffuserB.reset();
                    reverbDiffuserC.reset();
                    reverbDiffuserD.reset();
                    reverb.reset();
                    reverbModPhase = 0.0f;
                }
                reverbPathDisabled = true;
            }
            else
            {
                reverbPathDisabled = false;
                copyBufferNoAlloc(reverbReturnBuffer, spaceBuffer, safeSamples);
                renderReverb(reverbReturnBuffer);
            }

            if (state.delayAmount <= 0.001f)
            {
                delayReturnBuffer.clear(0, safeSamples);
                spaceFeedbackState = { 0.0f, 0.0f };
                pingPongFeedbackState = { 0.0f, 0.0f };
                delayMixSmoothed.setCurrentAndTargetValue(0.0f);
                delayFeedbackSmoothed.setCurrentAndTargetValue(0.0f);
                if (! delayPathDisabled)
                {
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
                    flightRecorderWork.resetMask |= 1u << 1;
                    flightRecorderWork.resetCount += 3;
                    flightRecorderWork.largeResetBytes += static_cast<std::uint64_t>(spaceDelay.getMaximumDelayInSamples())
                        * static_cast<std::uint64_t>(juce::jmax(1, maxChannels)) * sizeof(float);
#endif
                    spaceDelay.reset();
                    delayHighPass.reset();
                    delayLowPass.reset();
                }
                delayPathDisabled = true;
            }
            else
            {
                delayPathDisabled = false;
                copyBufferNoAlloc(delayReturnBuffer, spaceBuffer, safeSamples);

                const auto reverbToDelay = juce::jlimit(0.0f, 0.14f, state.reverbMix * 0.10f);
                if (reverbToDelay > 0.001f)
                {
                    for (int channel = 0; channel < delayReturnBuffer.getNumChannels(); ++channel)
                    {
                        auto* delay = delayReturnBuffer.getWritePointer(channel);
                        const auto* rev = reverbReturnBuffer.getReadPointer(channel);
                        for (int sample = 0; sample < safeSamples; ++sample)
                            delay[sample] = cleanSample(delay[sample] + rev[sample] * reverbToDelay, 1.0f);
                    }
                }

                processSpaceDelay(delayReturnBuffer, state, safeSamples);
                {
                    auto delayBlock = juce::dsp::AudioBlock<float>(delayReturnBuffer).getSubBlock(0, static_cast<size_t> (safeSamples));
                    delayHighPass.process(juce::dsp::ProcessContextReplacing<float>(delayBlock));
                    delayLowPass.process(juce::dsp::ProcessContextReplacing<float>(delayBlock));
                }
                sanitizeBuffer(delayReturnBuffer, safeSamples);
            }
        }

        for (int channel = 0; channel < spaceBuffer.getNumChannels(); ++channel)
        {
            auto* space = spaceBuffer.getWritePointer(channel);
            const auto* delay = delayReturnBuffer.getReadPointer(channel);
            const auto* rev = reverbReturnBuffer.getReadPointer(channel);
            for (int sample = 0; sample < safeSamples; ++sample)
                space[sample] = softCeiling(cleanSample(delay[sample] + rev[sample], 1.0f), 0.62f, 0.92f);
        }

        applyHiddenSpacePolish(spaceBuffer, buffer, safeSamples);
        auto spaceBlock = juce::dsp::AudioBlock<float>(spaceBuffer).getSubBlock(0, static_cast<size_t> (safeSamples));
        spaceGain.process(juce::dsp::ProcessContextReplacing<float>(spaceBlock));
    }

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    if (flightRecorder != nullptr)
    {
        flightRecorder->recordStage(supervox::diagnostics::AudioFlightRecorder::Stage::postDelay,
                                    delayReturnBuffer, safeSamples);
        flightRecorder->recordStage(supervox::diagnostics::AudioFlightRecorder::Stage::postReverb,
                                    reverbReturnBuffer, safeSamples);
        flightRecorder->recordStage(supervox::diagnostics::AudioFlightRecorder::Stage::postSpaceSum,
                                    spaceBuffer, safeSamples);
    }
#endif

    const auto go = juce::jlimit(0.0f, 1.0f, state.goAmount);
    const auto goMacro = goDrive(go);
    const auto parallelMacro = 0.30f + goMacro * 0.42f;
    if (state.parallelCompAmount <= 0.001f)
        parallelCompSendSmoothed.setCurrentAndTargetValue(0.0f);
    else
        parallelCompSendSmoothed.setTargetValue(dbToGain(-36.5f + state.parallelCompAmount * parallelMacro * 17.0f));

    if (state.widenerAmount <= 0.001f)
        wideSendSmoothed.setCurrentAndTargetValue(0.0f);
    else
        wideSendSmoothed.setTargetValue(dbToGain(-42.0f + state.widenerAmount * parallelMacro * 14.0f));

    if (state.spaceAmount <= 0.001f)
        spaceSendSmoothed.setCurrentAndTargetValue(0.0f);
    else
        spaceSendSmoothed.setTargetValue(juce::jlimit(0.0f, 0.70f, state.spaceAmount * 0.70f));

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* out = buffer.getWritePointer(channel);
        const auto* comp = compBuffer.getReadPointer(channel);
        const auto* wide = wideBuffer.getReadPointer(channel);
        const auto* space = spaceBuffer.getReadPointer(channel);
        auto compSend = parallelCompSendSmoothed;
        auto wideSend = wideSendSmoothed;
        auto spaceSend = spaceSendSmoothed;
        for (int sample = 0; sample < safeSamples; ++sample)
        {
            const auto compGain = compSend.getNextValue();
            const auto wideGainValue = wideSend.getNextValue();
            const auto spaceGainValue = spaceSend.getNextValue();
            const auto summed = cleanSample(out[sample], 1.0f)
                + cleanSample(comp[sample], 0.92f) * compGain
                + cleanSample(wide[sample], 0.88f) * wideGainValue
                + cleanSample(space[sample], 1.0f) * spaceGainValue;
            out[sample] = cleanSample(summed, 1.12f);
        }
    }

    parallelCompSendSmoothed.skip(safeSamples);
    wideSendSmoothed.skip(safeSamples);
    spaceSendSmoothed.skip(safeSamples);
}

void SuperDSPBase::applyHiddenSpacePolish(juce::AudioBuffer<float>& spaceReturn,
                                          const juce::AudioBuffer<float>& dryVocal,
                                          int numSamples) noexcept
{
    const int safeSamples = explicitSamplesFor(spaceReturn, dryVocal, numSamples);
    if (safeSamples <= 0)
        return;

    const auto attackCoeff = std::exp(-1.0f / static_cast<float>(sampleRate * 0.006));
    const auto releaseCoeff = std::exp(-1.0f / static_cast<float>(sampleRate * 0.240));
    auto maximumDuckDb = 0.0f;

    for (int channel = 0; channel < spaceReturn.getNumChannels(); ++channel)
    {
        auto* wet = spaceReturn.getWritePointer(channel);
        const auto* dry = dryVocal.getReadPointer(juce::jmin(channel, dryVocal.getNumChannels() - 1));
        auto env = spaceDuckingEnvelope[static_cast<std::size_t>(juce::jmin(channel, 1))];

        for (int sample = 0; sample < safeSamples; ++sample)
        {
            const auto detector = std::abs(cleanSample(dry[sample], 1.0f));
            const auto coeff = detector > env ? attackCoeff : releaseCoeff;
            env = detector + coeff * (env - detector);

            const auto duckAmount = juce::jlimit(0.0f, 1.0f, (env - 0.025f) / 0.100f);
            const auto smoothDuckAmount = duckAmount * duckAmount * (3.0f - 2.0f * duckAmount);
            const auto duckDb = smoothDuckAmount * 2.4f;
            maximumDuckDb = juce::jmax(maximumDuckDb, duckDb);
            const auto duckGain = dbToGain(-duckDb);
            const auto colored = std::tanh(cleanSample(wet[sample], 1.0f) * 1.015f) * 0.985f;
            wet[sample] = cleanSample(colored * duckGain, 0.95f);
        }

        spaceDuckingEnvelope[static_cast<std::size_t>(juce::jmin(channel, 1))] = juce::jlimit(0.0f, 1.0f, env);
    }

    lastSpaceDuckingReductionDb = maximumDuckDb;
}

void SuperDSPBase::processPostSpaceGlue(juce::AudioBuffer<float>& buffer,
                                        const RealtimeState& state,
                                        int numSamples) noexcept
{
    const int safeSamples = explicitSamplesFor(buffer, numSamples);
    const auto go = juce::jlimit(0.0f, 1.0f, state.goAmount);
    const auto spaceWeight = juce::jlimit(0.0f, 1.0f, state.spaceAmount * 0.65f + state.reverbMix * 0.20f + state.delayAmount * 0.15f);
    const auto amount = juce::jlimit(0.0f, 1.0f, (0.22f + goDrive(go) * 0.72f) * state.colorDrive * spaceWeight);
    if (safeSamples <= 0 || amount <= 0.001f)
        return;

    // Decapitator Mode A direction, but deliberately below obvious distortion:
    // a post-space glue stage for density, transient rounding, and mid-high cohesion.
    const auto drive = 1.0f + amount * 0.58f;
    const auto wet = 0.058f + amount * 0.142f;
    const auto even = amount * 0.0105f;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* samples = buffer.getWritePointer(channel);
        for (int sample = 0; sample < safeSamples; ++sample)
        {
            const auto dry = cleanSample(samples[sample], 1.08f);
            const auto shaped = std::tanh(dry * drive) / std::tanh(drive);
            const auto asymmetric = shaped + (shaped * shaped - 0.18f * std::abs(shaped)) * even;
            const auto thirdDensity = asymmetric + (asymmetric * asymmetric * asymmetric - asymmetric) * amount * 0.022f;
            const auto rounded = cleanSample(dry + (thirdDensity - dry) * wet, 1.08f);
            samples[sample] = cleanSample(rounded * (1.0f - amount * 0.021f), 1.08f);
        }
    }
}

void SuperDSPBase::processGoldClip(juce::AudioBuffer<float>& buffer, int numSamples) noexcept
{
    const int safeSamples = explicitSamplesFor(buffer, numSamples);
    if (safeSamples <= 0)
        return;

    auto block = juce::dsp::AudioBlock<float>(buffer).getSubBlock(0, static_cast<size_t> (safeSamples));
    auto context = juce::dsp::ProcessContextReplacing<float>(block);
    preClipGain.process(context);
    goldClipper.process(context);
    postClipGain.process(context);
}

void SuperDSPBase::processMasterLimiterAndAutoGain(juce::AudioBuffer<float>& buffer,
                                                   float inputRms,
                                                   float routedDryRms,
                                                   float goAmount,
                                                   int numSamples) noexcept
{
    const int safeSamples = explicitSamplesFor(buffer, numSamples);
    if (safeSamples <= 0)
        return;

    const auto dryActive = inputRms > 3.0e-4f;
    const auto detectorRms = juce::jmax(0.0f, routedDryRms);
    const auto tailOnly = ! dryActive;
    const auto rmsCoeff = 1.0f - std::exp(-static_cast<float>(safeSamples)
                                          / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.280f));
    if (dryActive)
    {
        autoGainInputRms += (inputRms - autoGainInputRms) * rmsCoeff;
        autoGainOutputRms += (detectorRms - autoGainOutputRms) * rmsCoeff;
    }
    else if (! tailOnly)
    {
        const auto idleCoeff = 1.0f - std::exp(-static_cast<float>(safeSamples)
                                               / juce::jmax(1.0f, static_cast<float>(sampleRate) * 3.0f));
        autoGainInputRms += (0.0f - autoGainInputRms) * idleCoeff;
        autoGainOutputRms += (0.0f - autoGainOutputRms) * idleCoeff;
    }

    if (autoGainOutputRms > 1.0e-6f && autoGainInputRms > 1.0e-6f)
    {
        const auto strictMatch = autoGainInputRms / autoGainOutputRms;
        // Internal loudness match keeps GO from winning by level; this tiny post-match
        // lift restores premium presence without reviving the old AGC-style loudness jump.
        const auto go = juce::jlimit(0.0f, 1.0f, goAmount);
        const auto liftDb = 0.35f + 0.65f * go;
        const auto effectLift = dbToGain(liftDb);
        auto targetGain = juce::jlimit(dbToGain(-14.0f), dbToGain(1.50f), strictMatch * effectLift);
        if (tailOnly)
            targetGain = lastAutoGain < 1.0f ? juce::jmin(1.0f, lastAutoGain + 0.0005f) : lastAutoGain;

        const auto timeSeconds = tailOnly ? 2.5f : (targetGain < lastAutoGain ? 0.950f : 0.220f);
        const auto matchSpeed = 1.0f - std::exp(-static_cast<float>(safeSamples)
                                                / juce::jmax(1.0f, static_cast<float>(sampleRate) * timeSeconds));
        lastAutoGain += (targetGain - lastAutoGain) * matchSpeed;
        applyGainNoAlloc(buffer, safeSamples, lastAutoGain);
    }
    else
    {
        lastAutoGain += (1.0f - lastAutoGain) * 0.02f;
    }

    const auto ceiling = dbToGain(-1.0f);
    const auto threshold = dbToGain(-3.4f);
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* samples = buffer.getWritePointer(channel);
        for (int sample = 0; sample < safeSamples; ++sample)
            samples[sample] = softCeiling(samples[sample], threshold, ceiling);
    }
}

float SuperDSPBase::estimateRms(const juce::AudioBuffer<float>& buffer, int numSamples) const noexcept
{
    const int safeSamples = explicitSamplesFor(buffer, numSamples);
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* samples = buffer.getReadPointer(channel);
        for (int sample = 0; sample < safeSamples; ++sample)
        {
            sum += static_cast<double> (samples[sample]) * samples[sample];
            ++count;
        }
    }
    return static_cast<float> (std::sqrt(sum / static_cast<double> (juce::jmax(1, count))));
}

void SuperDSPBase::sanitizeBuffer(juce::AudioBuffer<float>& buffer, int numSamples) noexcept
{
    const int safeSamples = explicitSamplesFor(buffer, numSamples);
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* samples = buffer.getWritePointer(channel);
        for (int sample = 0; sample < safeSamples; ++sample)
        {
            const auto x = samples[sample];
            samples[sample] = std::isfinite(x) ? juce::jlimit(-1.0f, 1.0f, x) : 0.0f;
        }
    }
}

void SuperDSPBase::restoreDryIfInvalid(juce::AudioBuffer<float>& buffer, float inputRms, int numSamples) noexcept
{
    const int safeSamples = explicitSamplesFor(buffer, drySafetyBuffer, numSamples);
    if (inputRms <= 1.0e-5f || safeSamples <= 0)
        return;

    const auto outputRms = estimateRms(buffer, safeSamples);
    if (std::isfinite(outputRms) && outputRms > 1.0e-6f)
        return;

    const auto channels = juce::jmin(buffer.getNumChannels(), drySafetyBuffer.getNumChannels());
    for (int channel = 0; channel < channels; ++channel)
        buffer.copyFrom(channel, 0, drySafetyBuffer, channel, 0, safeSamples);
}
} // namespace supervox::dsp
