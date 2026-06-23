#pragma once

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <cstdint>
#include <vector>

#include "Core/SpecialFxTypes.h"
#include "signalsmith-stretch.h"

namespace supervox::dsp
{
class SpecialFxProcessor
{
public:
    void prepare(const juce::dsp::ProcessSpec& spec);
    void reset() noexcept;
    void process(juce::AudioBuffer<float>& buffer, core::SpecialFxType type) noexcept;

private:
    static constexpr int maxFxChannels = 2;
    static constexpr int robotBandCount = 16;

    struct Biquad
    {
        void reset() noexcept;
        float process(float x) noexcept;
        void setBypassed() noexcept;
        void setHighPass(double sr, double hz, double q) noexcept;
        void setLowPass(double sr, double hz, double q) noexcept;
        void setBandPass(double sr, double hz, double q) noexcept;
        void setPeak(double sr, double hz, double q, double gainDb) noexcept;

        double b0 = 1.0;
        double b1 = 0.0;
        double b2 = 0.0;
        double a1 = 0.0;
        double a2 = 0.0;
        double z1 = 0.0;
        double z2 = 0.0;
    };

    struct ElectricTracker
    {
        void reset() noexcept;

        float env = 0.0f;
        float last = 0.0f;
        float filtered = 0.0f;
        float rawPitchHz = 165.0f;
        float pitchHz = 165.0f;
        float targetHz = 165.0f;
        float confidence = 0.0f;
        float correctionRatio = 1.0f;
        float shiftSemitones = 0.0f;
        std::array<float, 5> pitchHistory {};
        int pitchHistoryIndex = 0;
        int pitchHistoryCount = 0;
        int samplesSinceCrossing = 0;
        double phase = 0.0;
    };

    void processTelephone(juce::AudioBuffer<float>& buffer) noexcept;
    void processRobot(juce::AudioBuffer<float>& buffer) noexcept;
    void processElectric(juce::AudioBuffer<float>& buffer) noexcept;
    void processMonster(juce::AudioBuffer<float>& buffer) noexcept;
    void processMinion(juce::AudioBuffer<float>& buffer) noexcept;
    void processFunhouse(juce::AudioBuffer<float>& buffer) noexcept;
    void configureFilters() noexcept;
    void configureCleanPitchEngine();
    void resetCleanPitchEngine() noexcept;
    void resetModeState() noexcept;
    void processMonoCentered(juce::AudioBuffer<float>& buffer, core::SpecialFxType type) noexcept;
    float nextTransitionMix() noexcept;
    float updatePitchTracker(ElectricTracker& tracker, float x, bool quantizeToChromatic) noexcept;
    float adaptiveMonsterSemitones(float pitchHz) const noexcept;
    float adaptiveMinionSemitones(float pitchHz) const noexcept;
    void processCleanPitchBlock(juce::AudioBuffer<float>& buffer,
                                core::SpecialFxType mode,
                                float semitones,
                                float formantSemitones,
                                float formantBaseHz) noexcept;
    float applyDynamicBoxControl(int channel,
                                 float x,
                                 std::array<Biquad, maxFxChannels>& boxBand,
                                 std::array<float, maxFxChannels>& boxEnv,
                                 float threshold,
                                 float depth) noexcept;
    float applySpecialFxDeBurr(int channel,
                               float x,
                               std::array<Biquad, maxFxChannels>& burrBand,
                               std::array<float, maxFxChannels>& burrEnv,
                               float threshold,
                               float depth) noexcept;
    float applyPitchFxFullWetBodyReject(int channel,
                                        float x,
                                        std::array<Biquad, maxFxChannels>& bodyBand,
                                        std::array<float, maxFxChannels>& bodyEnv,
                                        float threshold,
                                        float depth) noexcept;
    float applyPitchFxQualityPolish(int channel,
                                    float x,
                                    std::array<Biquad, maxFxChannels>& burrBand,
                                    std::array<float, maxFxChannels>& burrEnv,
                                    float threshold,
                                    float depth) noexcept;
    float applyMonsterFormantCharacter(int channel, float x, float monsterFormantDownAmount) noexcept;
    float applyMinionFormantCharacter(int channel, float x, float minionFormantUpAmount) noexcept;
    float applyFunhouseFormantPolish(int channel, float x, float amount) noexcept;
    float applyRobotClarityVocoder(int channel, float sawCarrierBand, float robotEnvelope, int band, float env) noexcept;
    float robotSpeechBandWeight(int band) const noexcept;
    float kHsStylePitchQualitySmoothing(core::SpecialFxType mode) const noexcept;
    float processElectricSample(int channel, float x) noexcept;
    float analyseHardTuneShift(juce::AudioBuffer<float>& buffer) noexcept;
    float processRobotSample(int channel, float x) noexcept;
    float polySawCarrier(int channel, float carrierHz, float env) noexcept;
    float advanceRobotSawPhase(double& phase, double hz) const noexcept;
    float nextFunhouseSemitones(int sampleCount) noexcept;
    float nextNoise(int channel) noexcept;
    static float cleanSample(float x, float limit = 1.2f) noexcept;
    static float softClip(float x, float drive, float makeup = 1.0f) noexcept;
    static float polyBlep(double t, double dt) noexcept;

    double sampleRate = 48000.0;
    int maxBlock = 0;
    int maxChannels = 0;
    core::SpecialFxType activeType = core::SpecialFxType::none;
    float transitionMix = 0.0f;
    float transitionStep = 1.0f;

    signalsmith::stretch::SignalsmithStretch<float> cleanPitchEngine { 19427 };
    std::array<std::vector<float>, maxFxChannels> cleanPitchInput;
    std::array<std::vector<float>, maxFxChannels> cleanPitchOutput;
    std::array<float*, maxFxChannels> cleanPitchInputPtrs {};
    std::array<float*, maxFxChannels> cleanPitchOutputPtrs {};
    std::vector<float> monoScratch;
    core::SpecialFxType cleanPitchEngineType = core::SpecialFxType::none;
    float cleanPitchSmoothedSemitones = 0.0f;

    std::array<double, maxFxChannels> funhouseLfoPhase {};
    std::array<double, maxFxChannels> funhouseDriftPhase {};

    std::array<Biquad, maxFxChannels> telephoneHp;
    std::array<Biquad, maxFxChannels> telephoneLp;
    std::array<Biquad, maxFxChannels> telephoneGuardLp;
    std::array<Biquad, maxFxChannels> telephonePresence;
    std::array<Biquad, maxFxChannels> telephoneBite;

    std::array<Biquad, maxFxChannels> electricShine;
    std::array<Biquad, maxFxChannels> electricPresence;
    std::array<Biquad, maxFxChannels> electricHarshTrim;
    std::array<Biquad, maxFxChannels> electricConsonantHp;
    std::array<ElectricTracker, maxFxChannels> electricTrackers;

    std::array<Biquad, maxFxChannels> minionHp;
    std::array<Biquad, maxFxChannels> minionPresence;
    std::array<Biquad, maxFxChannels> minionHarshTrim;
    std::array<Biquad, maxFxChannels> minionAirLimit;
    std::array<Biquad, maxFxChannels> minionBoxBand;
    std::array<Biquad, maxFxChannels> minionClarityHp;
    std::array<Biquad, maxFxChannels> minionFormantBody;
    std::array<Biquad, maxFxChannels> minionFormantFocus;
    std::array<Biquad, maxFxChannels> minionFormantSmile;
    std::array<Biquad, maxFxChannels> minionBurrBand;
    std::array<Biquad, maxFxChannels> minionFullWetBodyBand;
    std::array<float, maxFxChannels> minionBoxEnv {};
    std::array<float, maxFxChannels> minionBurrEnv {};
    std::array<float, maxFxChannels> minionFullWetBodyEnv {};
    std::array<ElectricTracker, maxFxChannels> minionTrackers;

    std::array<Biquad, maxFxChannels> monsterHp;
    std::array<Biquad, maxFxChannels> monsterMudTrim;
    std::array<Biquad, maxFxChannels> monsterPresence;
    std::array<Biquad, maxFxChannels> monsterDarkLimit;
    std::array<Biquad, maxFxChannels> monsterBoxBand;
    std::array<Biquad, maxFxChannels> monsterClarityHp;
    std::array<Biquad, maxFxChannels> monsterFormantBody;
    std::array<Biquad, maxFxChannels> monsterFormantChest;
    std::array<Biquad, maxFxChannels> monsterFormantHonkTrim;
    std::array<Biquad, maxFxChannels> monsterBurrBand;
    std::array<Biquad, maxFxChannels> monsterFullWetBodyBand;
    std::array<float, maxFxChannels> monsterBoxEnv {};
    std::array<float, maxFxChannels> monsterBurrEnv {};
    std::array<float, maxFxChannels> monsterFullWetBodyEnv {};
    std::array<ElectricTracker, maxFxChannels> monsterTrackers;

    std::array<Biquad, maxFxChannels> funhouseHp;
    std::array<Biquad, maxFxChannels> funhousePresence;
    std::array<Biquad, maxFxChannels> funhouseHarshTrim;
    std::array<Biquad, maxFxChannels> funhouseAirLimit;
    std::array<Biquad, maxFxChannels> funhouseBoxBand;
    std::array<Biquad, maxFxChannels> funhouseClarityHp;
    std::array<Biquad, maxFxChannels> funhouseFormantFocus;
    std::array<Biquad, maxFxChannels> funhouseFormantBody;
    std::array<Biquad, maxFxChannels> funhouseBurrBand;
    std::array<Biquad, maxFxChannels> funhouseFullWetBodyBand;
    std::array<float, maxFxChannels> funhouseBoxEnv {};
    std::array<float, maxFxChannels> funhouseBurrEnv {};
    std::array<float, maxFxChannels> funhouseFullWetBodyEnv {};
    std::array<ElectricTracker, maxFxChannels> funhouseTrackers;

    std::array<std::array<Biquad, robotBandCount>, maxFxChannels> robotModBands;
    std::array<std::array<Biquad, robotBandCount>, maxFxChannels> robotCarrierBands;
    std::array<Biquad, maxFxChannels> robotConsonantHp;
    std::array<Biquad, maxFxChannels> robotBurrBand;
    std::array<std::array<float, robotBandCount>, maxFxChannels> robotEnvelopes {};
    std::array<float, maxFxChannels> robotBurrEnv {};
    std::array<ElectricTracker, maxFxChannels> robotTrackers;
    std::array<double, maxFxChannels> robotCarrierPhaseRoot {};
    std::array<double, maxFxChannels> robotCarrierPhaseDetune {};
    std::array<double, maxFxChannels> robotCarrierPhaseUnisonA {};
    std::array<double, maxFxChannels> robotCarrierPhaseUnisonB {};
    std::array<double, maxFxChannels> robotCarrierPhaseThird {};
    std::array<double, maxFxChannels> robotCarrierPhaseOctave {};
    std::array<double, maxFxChannels> robotCarrierPhaseFifth {};
    std::array<double, maxFxChannels> robotCarrierPhaseSub {};
    std::array<float, maxFxChannels> robotCarrierHeldHz {};
    std::array<std::uint32_t, maxFxChannels> noiseState { 0x12345678u, 0x87654321u };
};
} // namespace supervox::dsp
