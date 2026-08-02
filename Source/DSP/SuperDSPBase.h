#pragma once

#include <array>
#include <juce_dsp/juce_dsp.h>
#include "RealtimeState.h"
#include "SpecialFxProcessor.h"

#ifndef SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
#define SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER 0
#endif

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
#include "Diagnostics/AudioFlightRecorder.h"
#endif

namespace supervox::dsp
{
class SuperDSPBase
{
public:
    void prepare(const juce::dsp::ProcessSpec& spec);
    void reset();
    void process(juce::AudioBuffer<float>& buffer, const RealtimeState& state
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
                 , supervox::diagnostics::AudioFlightRecorder* flightRecorder
#endif
                 ) noexcept;
    float getLastAutoGainOffset() const noexcept { return lastAutoGain; }
    float getLastCompGainReductionDb() const noexcept { return lastCompGainReductionDb; }
    float getLastMainDeEssReductionDb() const noexcept { return mainDeEssReductionDb; }
    float getLastSpaceDuckingReductionDb() const noexcept { return lastSpaceDuckingReductionDb; }
    float getTubeParallelWetGainForProbe() const noexcept { return tubeIdleWetGain; }

private:
    using Filter = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>>;
    using EqCompChain = juce::dsp::ProcessorChain<Filter, Filter, Filter, juce::dsp::Compressor<float>, juce::dsp::Gain<float>>;
    using AirExciterChain = juce::dsp::ProcessorChain<Filter, Filter, Filter>;
    using DelayLine = juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear>;

    enum EqCompIndex { highPassIndex, boxCutIndex, presenceIndex, compressorIndex, makeupIndex };
    enum AirExciterIndex { airHighCutIndex, airShelfIndex, resonanceTamerIndex };

    void updateForState(const RealtimeState& state) noexcept;
    void processParallelCrush(juce::AudioBuffer<float>& buffer,
                              const juce::AudioBuffer<float>& sourceBuffer,
                              const RealtimeState& state,
                              int numSamples) noexcept;
    void processTubePreWarm(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept;
    void processDeEsser(juce::AudioBuffer<float>& buffer, int numSamples, Filter& filter) noexcept;
    void processMainDeEsser(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept;
    void processManualEq(juce::AudioBuffer<float>& buffer, int numSamples) noexcept;
    void processEqBlock(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept;
    void processCompBlock(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept;
    void processColor(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept;
    void processAirExciter(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept;
    void processAirLinkedDeEsser(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept;
    void processResonanceTamer(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept;
    void processSmartResonanceBand(juce::AudioBuffer<float>& buffer,
                                   int numSamples,
                                   std::size_t bandIndex,
                                   float depth,
                                   float ratioThreshold,
                                   float maxReduction,
                                   float attackMs,
                                   float releaseMs) noexcept;
    void processTapeSaturation(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept;
    void processSpaceDelay(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept;
    float processReverbAllpass(DelayLine& delay,
                               int channel,
                               float input,
                               float delaySamples,
                               float feedback) noexcept;
    void applyValhallaStyleLatePolish(juce::AudioBuffer<float>& reverbReturn,
                                      const RealtimeState& state,
                                      int numSamples) noexcept;
    void processTriplePath(juce::AudioBuffer<float>& buffer,
                           const RealtimeState& state,
                           int numSamples
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
                           , supervox::diagnostics::AudioFlightRecorder* flightRecorder
#endif
                           ) noexcept;
    void applyHiddenSpacePolish(juce::AudioBuffer<float>& spaceReturn,
                                const juce::AudioBuffer<float>& dryVocal,
                                int numSamples) noexcept;
    void processPostSpaceGlue(juce::AudioBuffer<float>& buffer, const RealtimeState& state, int numSamples) noexcept;
    void processGoldClip(juce::AudioBuffer<float>& buffer, int numSamples) noexcept;
    void processMasterLimiterAndAutoGain(juce::AudioBuffer<float>& buffer,
                                          float inputRms,
                                          float routedDryRms,
                                          float goAmount,
                                          int numSamples) noexcept;
    void sanitizeBuffer(juce::AudioBuffer<float>& buffer, int numSamples) noexcept;
    void restoreDryIfInvalid(juce::AudioBuffer<float>& buffer, float inputRms, int numSamples) noexcept;
    float estimateRms(const juce::AudioBuffer<float>& buffer, int numSamples) const noexcept;

    juce::dsp::WaveShaper<float> crushShaper;
    juce::dsp::WaveShaper<float> tapeShaper;
    juce::dsp::WaveShaper<float> goldClipper;
    EqCompChain eqCompChain;
    AirExciterChain airExciterChain;
    std::array<Filter, 5> manualEqBands;
    std::array<Filter, 5> smartResonanceBands;
    Filter smartEqLowShelf;
    Filter smartEqPresence;
    Filter spaceHighPass;
    Filter spaceLowPass;
    Filter delayHighPass;
    Filter delayLowPass;
    juce::dsp::LinkwitzRileyFilter<float> mainDeEssLowHighSplit;
    juce::dsp::LinkwitzRileyFilter<float> mainDeEssSibilanceAirSplit;
    juce::dsp::LinkwitzRileyFilter<float> mainDeEssLowPhaseAlign;
    Filter crushDeEsserHighPass;
    Filter parallelDeEsserHighPass;
    Filter airMidAirBandPass;
    Filter airLinkedDeEsserBandPass;
    juce::dsp::Gain<float> deEsserTrim;
    juce::dsp::Compressor<float> crushLeveler;
    juce::dsp::Compressor<float> parallelLeveler;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> haasDelay { 4096 };
    DelayLine spaceDelay { 96000 };
    DelayLine reverbPredelay { 96000 };
    DelayLine reverbDiffuserA { 4096 };
    DelayLine reverbDiffuserB { 4096 };
    DelayLine reverbDiffuserC { 4096 };
    DelayLine reverbDiffuserD { 4096 };
    juce::dsp::Reverb reverb;
    juce::dsp::Gain<float> parallelCompGain;
    juce::dsp::Gain<float> wideGain;
    juce::dsp::Gain<float> spaceGain;
    juce::dsp::Gain<float> preClipGain;
    juce::dsp::Gain<float> postClipGain;
    SpecialFxProcessor specialFxProcessor;

    juce::AudioBuffer<float> crushBuffer;
    juce::AudioBuffer<float> drySafetyBuffer;
    juce::AudioBuffer<float> deEssBuffer;
    juce::AudioBuffer<float> resonanceBuffer;
    juce::AudioBuffer<float> compBuffer;
    juce::AudioBuffer<float> wideBuffer;
    juce::AudioBuffer<float> spaceBuffer;
    juce::AudioBuffer<float> delayReturnBuffer;
    juce::AudioBuffer<float> reverbReturnBuffer;
    juce::AudioBuffer<float> parallelSourceBuffer;
    std::array<std::array<float, 2>, 5> smartResonanceEnvelopes {};
    std::array<std::array<float, 2>, 5> smartResonanceReferenceEnvelopes {};
    std::array<float, 2> airClickGuardEnvelope { 0.0f, 0.0f };
    std::array<float, 2> airHarmonicDcState { 0.0f, 0.0f };
    float mainDeEssBandPower = 0.0f;
    float mainDeEssFullPower = 0.0f;
    float mainDeEssReductionDb = 0.0f;
    std::array<float, 2> airLinkedDeEssEnvelope { 0.0f, 0.0f };
    std::array<float, 2> airLinkedDeEssReferenceEnvelope { 0.0f, 0.0f };
    std::array<float, 2> airLinkedDeEssReduction { 0.0f, 0.0f };
    std::array<float, 2> tapeLowState { 0.0f, 0.0f };
    std::array<float, 2> tapeSmoothState { 0.0f, 0.0f };
    std::array<float, 2> spaceFeedbackState { 0.0f, 0.0f };
    std::array<float, 2> pingPongFeedbackState { 0.0f, 0.0f };
    std::array<float, 2> spaceDuckingEnvelope { 0.0f, 0.0f };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> crushMixSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> parallelCompSendSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> wideSendSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> spaceSendSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> widthMixSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> delayMixSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> delayFeedbackSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> airMixSmoothed;

    double sampleRate = 48000.0;
    int maxChannels = 0;
    int maxBlock = 0;
    bool forcePresetRefresh = true;
    float lastGoAmount = -1.0f;
    float lastCrushAmount = -1.0f;
    float lastColorDrive = -1.0f;
    float lastCompThresholdDb = 100.0f;
    float lastCompRatio = -1.0f;
    float lastCompAttackMs = -1.0f;
    float lastCompReleaseMs = -1.0f;
    float lastEqFrequencyHz = -1.0f;
    float lastEqGainDb = -100.0f;
    float lastSpaceAmount = -1.0f;
    float lastReverbLength = -1.0f;
    bool lastEqEnable = false;
    bool lastCompEnable = false;
    bool lastAirEnable = false;
    bool lastReverbSmart = false;
    bool lastDelaySmart = false;
    bool lastTubeMod1 = false;
    bool lastTubeMod2 = false;
    float lastCompGainDb = -100.0f;
    float lastAirFreqHz = -1.0f;
    float lastAirMix = -1.0f;
    float lastSmartEqMix = -1.0f;
    float lastParallelCompAmount = -1.0f;
    float lastParallelCompAttackMs = -1.0f;
    float lastParallelCompReleaseMs = -1.0f;
    float lastWidenerAmount = -1.0f;
    float lastWideRate = -1.0f;
    float lastReverbMix = -1.0f;
    float lastReverbPredelayMs = -1.0f;
    float lastReverbHighCutHz = -1.0f;
    float lastReverbLowCutHz = -1.0f;
    float lastReverbDampHighHz = -1.0f;
    float lastReverbDampLowHz = -1.0f;
    float lastDelayAmount = -1.0f;
    float lastDelayLeftMs = -1.0f;
    float lastDelayRightMs = -1.0f;
    float lastDelayFeedback = -1.0f;
    params::RoutingOrder lastRoutingOrder = params::RoutingOrder::eqCompColor;
    params::DelayMode lastDelayMode = params::DelayMode::pingPong;
    std::array<float, 5> lastEqFreqHz { -1.0f, -1.0f, -1.0f, -1.0f, -1.0f };
    std::array<float, 5> lastEqGainDbBands { -100.0f, -100.0f, -100.0f, -100.0f, -100.0f };
    float lastAutoGain = 1.0f;
    float autoGainInputRms = 0.0f;
    float autoGainOutputRms = 0.0f;
    float lastCompGainReductionDb = 0.0f;
    float lastSpaceDuckingReductionDb = 0.0f;
    float reverbModPhase = 0.0f;
    float tubeIdleDetectorPower = 0.0f;
    float tubeIdleWetGain = 0.0f;
    bool tubeIdleStateInitialised = false;
    bool spacePathDisabled = true;
    bool delayPathDisabled = true;
    bool reverbPathDisabled = true;
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    supervox::diagnostics::AudioFlightRecorder::WorkCounters flightRecorderWork {};
#endif
};
} // namespace supervox::dsp
