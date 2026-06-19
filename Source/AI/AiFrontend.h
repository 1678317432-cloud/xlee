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

    double sampleRate = 48000.0;
    int maxChannels = 0;
    int chunkSizeSamples = 480;
    juce::AbstractFifo fifo { 1 };
    juce::AudioBuffer<float> fifoBuffer;
    juce::AudioBuffer<float> chunkBuffer;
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
    float adaptiveHighCutHz = 20000.0f;
    float adaptiveHighCutNoiseAmount = 0.0f;
    std::vector<float> adaptiveHighCutZ1;
    std::vector<float> adaptiveHighCutZ2;
    int expanderHoldSamples = 0;
    int tailPreserveSamples = 0;
    bool speechGateOpen = false;
};
} // namespace supervox::ai
