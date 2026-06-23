#pragma once

#include <vector>
#include <juce_audio_basics/juce_audio_basics.h>

namespace supervox::ai
{
enum class InputQuality
{
    good,
    poor
};

enum class CleanupProfile
{
    natural,
    streamer,
    noiseSafe,
    lowLatency
};

namespace RNNoise
{
void process(juce::AudioBuffer<float>& buffer) noexcept;
}

namespace LoudnessControl
{
void processAGC(juce::AudioBuffer<float>& buffer) noexcept;
}

class AiFrontend
{
public:
    void prepare(double newSampleRate, int maximumBlockSize, int maximumChannels);
    void reset();

    int getLatencySamples() const noexcept { return 0; }
    float getAdaptiveHighCutDebugHz() const noexcept { return adaptiveHighCutHz; }
    float getMusicNoiseAssistDebugAmount() const noexcept { return musicNoiseAssistAmount; }
    float getMusicExtremeNoiseAssistDebugAmount() const noexcept { return musicExtremeNoiseAssistAmount; }
    InputQuality analyzeInputQuality(const juce::AudioBuffer<float>& buffer) noexcept;
    void process(juce::AudioBuffer<float>& buffer,
                 bool beastMode,
                 CleanupProfile profile = CleanupProfile::natural) noexcept;

private:
    float estimateRmsDb(const juce::AudioBuffer<float>& buffer) const noexcept;
    void updateV2Hooks(CleanupProfile profile,
                       float inputRms,
                       float estimatedNoiseDb,
                       float voicePresence,
                       float adaptiveThresholdDb,
                       float musicExtremeNoiseAssist) noexcept;
    void processExtremeClickGuard(juce::AudioBuffer<float>& buffer) noexcept;

    struct V2HookState
    {
        float dryVoiceConfidence = 0.0f;
        float backgroundNoiseConfidence = 0.0f;
        float adaptiveNoiseThresholdDb = -60.0f;
        float smoothedNoiseFloorDb = -60.0f;
        float streamerDenoisePotential = 0.0f;
        float musicExtremeNoisePotential = 0.0f;
        float musicSmoothCurveAmount = 0.0f;
    };

    double sampleRate = 48000.0;
    int maxChannels = 0;
    int chunkSizeSamples = 480;
    juce::AbstractFifo fifo { 1 };
    juce::AudioBuffer<float> fifoBuffer;
    juce::AudioBuffer<float> chunkBuffer;
    juce::AudioBuffer<float> dryAirBuffer;
    std::vector<float> lookaheadPower;
    std::vector<float> lookaheadMotion;
    std::vector<float> lookaheadPrefix;
    std::vector<float> lookaheadMotionPrefix;
    float qualityFollowerDb = -60.0f;
    float smoothedDetailGain = 1.0f;
    float estimatedNoiseFloor = 0.001f;
    float shortSpeechEnvelope = 0.0f;
    float longSpeechEnvelope = 0.0f;
    float motionEnvelope = 0.0f;
    float expanderGain = 1.0f;
    float cleanupGain = 1.0f;
    float autoDenoiseAmount = 0.0f;
    float loudnessSafetyTrim = 1.0f;
    float musicNoiseAssistAmount = 0.0f;
    float musicExtremeNoiseAssistAmount = 0.0f;
    float musicSpectralCleanupAmount = 0.0f;
    std::vector<float> musicSpectralLowZ;
    std::vector<float> musicSpectralHighZ;
    std::vector<float> musicSpectralNoiseLowZ;
    std::vector<float> musicSpectralNoiseHighZ;
    std::vector<float> musicSpectralLowGainZ;
    std::vector<float> musicSpectralMidGainZ;
    std::vector<float> musicSpectralHighGainZ;
    std::vector<float> naturalAirRestoreDryLowZ;
    std::vector<float> naturalAirRestoreWetLowZ;
    std::vector<float> deEssLowZ;
    std::vector<float> deEssHighZ;
    std::vector<float> deEssBandEnv;
    std::vector<float> deEssFullEnv;
    std::vector<float> deEssGain;
    std::vector<float> extremeClickPrevInput;
    std::vector<float> extremeClickGuardGain;
    float adaptiveHighCutHz = 20000.0f;
    float adaptiveHighCutNoiseAmount = 0.0f;
    V2HookState v2Hooks;
    std::vector<float> adaptiveHighCutZ1;
    std::vector<float> adaptiveHighCutZ2;
    int expanderHoldSamples = 0;
    int tailPreserveSamples = 0;
    bool speechGateOpen = false;
};
} // namespace supervox::ai
