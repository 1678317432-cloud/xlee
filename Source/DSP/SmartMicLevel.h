#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace supervox::dsp
{
class SmartMicLevel
{
public:
    enum class Profile
    {
        off = 0,
        light = 1,
        moderate = 2,
        conservative = 3,
        musicSafety = 4
    };

    struct DebugState
    {
        float appliedGainDb = 0.0f;
        float targetGainDb = 0.0f;
        float speechRmsDb = -120.0f;
        float inputPeakDb = -120.0f;
        float noiseFloorDb = -120.0f;
        float sustainedLoudSeconds = 0.0f;
        float analysisSeconds = 0.0f;
        float silenceSeconds = 0.0f;
        bool speechActive = false;
        bool calibrated = false;
        bool clippingSuspected = false;
    };

    void prepare(double sampleRate, int maximumBlockSize, int numChannels);
    void reset() noexcept;
    void process(juce::AudioBuffer<float>& buffer, int numChannels, Profile profile) noexcept;

    DebugState getDebugState() const noexcept { return debugState; }

private:
    struct ProfileSettings
    {
        float maxBoostDb = 0.0f;
        float maxCutDb = 0.0f;
        float targetLowDb = -24.0f;
        float targetHighDb = -18.0f;
        float upwardSeconds = 6.0f;
        float downwardSeconds = 7.0f;
        float sustainedLoudHoldSeconds = 5.0f;
        float speechGateAboveNoiseDb = 12.0f;
        float speechMinRmsDb = -58.0f;
        float noiseBoostCeilingDb = -58.0f;
        float initialAnalysisSeconds = 3.0f;
        float recalibrationHoldSeconds = 6.0f;
        float silenceStaleSeconds = 10.0f;
        float levelChangeDb = 5.0f;
        bool allowUpwardCorrection = true;
    };

    static ProfileSettings settingsFor(Profile profile) noexcept;
    static float dbToGain(float db) noexcept;
    static float gainToDb(float gain, float minusInfinityDb = -120.0f) noexcept;
    static float coefficientForSeconds(float seconds, double sampleRate, int samples) noexcept;

    double currentSampleRate = 48000.0;
    int preparedChannels = 2;
    float currentGainDb = 0.0f;
    float targetGainDb = 0.0f;
    float noiseFloorDb = -90.0f;
    float sustainedLoudSeconds = 0.0f;
    float analysisSeconds = 0.0f;
    float silenceSeconds = 0.0f;
    float speechRmsAverageDb = -120.0f;
    float candidateGainDb = 0.0f;
    float stableCandidateSeconds = 0.0f;
    bool calibrated = false;
    bool clippingSuspected = false;
    Profile previousProfile = Profile::off;
    DebugState debugState;
};
} // namespace supervox::dsp
