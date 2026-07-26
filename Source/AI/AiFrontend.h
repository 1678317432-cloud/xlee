#pragma once

#include <array>
#include <cmath>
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

class AiFrontend
{
public:
    void prepare(double newSampleRate, int maximumBlockSize, int maximumChannels);
    void reset();

    float getAdaptiveHighCutDebugHz() const noexcept { return adaptiveHighCutHz; }
    float getMusicNoiseAssistDebugAmount() const noexcept { return musicNoiseAssistAmount; }
    float getMusicExtremeNoiseAssistDebugAmount() const noexcept { return musicExtremeNoiseAssistAmount; }
    float getAutoDenoiseDebugAmount() const noexcept { return autoDenoiseAmount; }
    float getMusicDecisionDebugAmount() const noexcept { return musicDecisionAmount; }
    float getMusicSpectralCleanupDebugAmount() const noexcept { return musicSpectralCleanupAmount; }
    float getMusicNoiseReferenceDebugRms() const noexcept { return musicNoiseReferenceRms; }
    float getDryVoiceConfidenceDebugAmount() const noexcept { return v2Hooks.dryVoiceConfidence; }
    float getBackgroundNoiseConfidenceDebugAmount() const noexcept { return v2Hooks.backgroundNoiseConfidence; }
    float getMusicResidualNoiseConfidence() const noexcept { return musicResidualNoiseConfidence; }
    float getNoiseSafetyDebugGain() const noexcept { return noiseSafetyGain; }
    float getCleanupGainDebug() const noexcept { return cleanupGain; }
    float getCleanupMaximumRiseStepDebug() const noexcept { return cleanupMaximumRiseStepDebug; }
    float getCleanupMaximumFallStepDebug() const noexcept { return cleanupMaximumFallStepDebug; }
    float getMusicSpeechProtectionDebugAmount() const noexcept { return musicSpeechProtectionAmount; }
    float getCleanupSpeechProtectionDebugAmount() const noexcept { return cleanupSpeechProtectionAmount; }
    float getMusicInputRmsDebug() const noexcept { return musicInputRmsDebug; }
    float getMusicOutputRmsDebug() const noexcept { return musicOutputRmsDebug; }
    float getMusicDecisionNoiseFloorRmsDebug() const noexcept
    {
        return musicDecisionNoiseFloorRmsDebug;
    }
    float getMusicSpeechProbabilityDebug() const noexcept { return musicSpeechProbabilityDebug; }
    float getMusicVoiceCandidateProgressDebug() const noexcept
    {
        return musicVoiceCandidateProgressDebug;
    }
    float getMusicCleanupTargetDebug() const noexcept { return musicCleanupTargetDebug; }
    bool getMusicVoiceCandidateDebug() const noexcept { return musicVoiceCandidateDebug; }
    bool getMusicVoiceConfirmedDebug() const noexcept { return musicVoiceConfirmedDebug; }
    bool getMusicLowLevelVetoDebug() const noexcept { return musicLowLevelVetoDebug; }
    float getStreamerVoiceCandidateDebugAmount() const noexcept { return streamerVoiceCandidateAmount; }
    float getStreamerVoiceConfirmedDebugAmount() const noexcept { return streamerVoiceConfirmedAmount; }
    float getStreamerNoiseConfidenceDebugAmount() const noexcept { return streamerNoiseConfidenceAmount; }
    bool getStreamerVoiceCandidateEvidenceDebug() const noexcept { return streamerVoiceCandidateEvidenceDebug; }
    float getMusicSustainedEssRatioDebug() const noexcept { return musicSustainedEssRatioDebug; }
    float getMusicSustainedPresenceRatioDebug() const noexcept { return musicSustainedPresenceRatioDebug; }
    float getMusicBlockEssRatioDebug() const noexcept { return musicBlockEssRatioDebug; }
    float getMusicBlockPresenceRatioDebug() const noexcept { return musicBlockPresenceRatioDebug; }
    float getMusicOnsetEssRatioDebug() const noexcept
    {
        return std::sqrt(musicOnsetDeltaPower
                         / juce::jmax(1.0e-12f, musicOnsetFullPower));
    }
    float getMusicOnsetPresenceRatioDebug() const noexcept
    {
        return std::sqrt(musicOnsetPresencePower
                         / juce::jmax(1.0e-12f, musicOnsetFullPower));
    }
    float getMusicStationaryEssDeviationDebug() const noexcept
    {
        return musicStationaryEssDeviation;
    }
    float getMusicStationaryPresenceDeviationDebug() const noexcept
    {
        return musicStationaryPresenceDeviation;
    }
    float getMusicStationaryEssReferenceDebug() const noexcept { return musicStationaryEssReference; }
    float getMusicStationaryPresenceReferenceDebug() const noexcept
    {
        return musicStationaryPresenceReference;
    }
    float getStreamerStationaryRmsReferenceDebug() const noexcept
    {
        return streamerStationaryRmsReference;
    }
    float getMusicSpectralNoveltyDebug() const noexcept { return musicSpectralNovelty; }
    float getMusicPitchPeriodicityDebug() const noexcept { return musicPitchPeriodicity; }
    bool getMusicStationaryNoiseDebug() const noexcept { return musicStationaryNoiseDebug; }
    int getTailPreserveDebugSamples() const noexcept { return tailPreserveSamples; }
    bool getSpeechGateDebugOpen() const noexcept { return speechGateOpen; }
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
                       float musicExtremeNoiseAssist,
                       int numSamples) noexcept;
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
    juce::AudioBuffer<float> dryAirBuffer;
    std::vector<float> lookaheadPower;
    std::vector<float> lookaheadMotion;
    std::vector<float> lookaheadPrefix;
    std::vector<float> lookaheadMotionPrefix;
    std::vector<float> decisionPreviousInput;
    std::vector<float> decisionPresenceLowZ;
    std::vector<float> decisionPresenceHighZ;
    float qualityFollowerDb = -60.0f;
    float smoothedDetailGain = 1.0f;
    float estimatedNoiseFloor = 0.001f;
    float shortSpeechEnvelope = 0.0f;
    float longSpeechEnvelope = 0.0f;
    float motionEnvelope = 0.0f;
    float expanderGain = 1.0f;
    float cleanupGain = 1.0f;
    float cleanupMaximumRiseStepDebug = 0.0f;
    float cleanupMaximumFallStepDebug = 0.0f;
    float autoDenoiseAmount = 0.0f;
    float loudnessSafetyTrim = 1.0f;
    float musicNoiseAssistAmount = 0.0f;
    float musicExtremeNoiseAssistAmount = 0.0f;
    float musicSpectralCleanupAmount = 0.0f;
    float musicDecisionConfidence = 0.0f;
    float musicDecisionAmount = 0.0f;
    float musicSpeechProtectionAmount = 0.0f;
    float musicOnsetConfidence = 0.0f;
    float cleanupSpeechProtectionAmount = 0.0f;
    float musicInputRmsDebug = 0.0f;
    float musicOutputRmsDebug = 0.0f;
    float musicDecisionNoiseFloorRmsDebug = 0.0f;
    float musicSpeechProbabilityDebug = 0.0f;
    float musicVoiceCandidateProgressDebug = 0.0f;
    float musicCleanupTargetDebug = 1.0f;
    float streamerVoiceCandidateAmount = 0.0f;
    float streamerVoiceConfirmedAmount = 0.0f;
    float streamerNoiseConfidenceAmount = 0.0f;
    float musicResidualNoiseConfidence = 0.0f;
    float musicNoiseReferenceRms = 0.001f;
    float musicRoughnessEnvelope = 0.0f;
    float musicNoiseRoughnessReference = 0.0f;
    float musicFastInputPower = 0.0f;
    float musicOnsetFullPower = 0.0f;
    float musicOnsetDeltaPower = 0.0f;
    float musicOnsetPresencePower = 0.0f;
    float musicTonalFullPower = 0.0f;
    float musicTonalDeltaPower = 0.0f;
    float musicPresenceBandPower = 0.0f;
    float musicSustainedEssRatioDebug = 0.0f;
    float musicSustainedPresenceRatioDebug = 0.0f;
    float musicBlockEssRatioDebug = 0.0f;
    float musicBlockPresenceRatioDebug = 0.0f;
    float musicStationaryEssReference = 0.0f;
    float musicStationaryPresenceReference = 0.0f;
    float musicStationaryEssDeviation = 0.0f;
    float musicStationaryPresenceDeviation = 0.0f;
    float streamerStationaryRmsReference = 0.0f;
    float musicSpectralNovelty = 0.0f;
    std::array<float, 512> musicPitchHistory {};
    float musicPitchDecimationAccumulator = 0.0f;
    float musicPitchPeriodicity = 0.0f;
    int musicPitchWriteIndex = 0;
    int musicPitchHistorySamples = 0;
    int musicPitchDecimationSamples = 0;
    int musicPitchAnalysisCountdown = 0;
    float musicPreviousInputRms = 0.001f;
    float noiseSafetyGain = 1.0f;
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
    float adaptiveHighCutHz = 16500.0f;
    float adaptiveHighCutNoiseAmount = 0.0f;
    V2HookState v2Hooks;
    std::vector<float> adaptiveHighCutZ1;
    std::vector<float> adaptiveHighCutZ2;
    int expanderHoldSamples = 0;
    int tailPreserveSamples = 0;
    int musicVoiceContextSamples = 0;
    int musicVoiceOnsetSamples = 0;
    int musicVoiceCandidateSamples = 0;
    int musicUnvoicedContextSamples = 0;
    int musicUnvoicedCooldownSamples = 0;
    int musicNoveltyPersistenceSamples = 0;
    int musicStationaryTonalSamples = 0;
    int musicStationaryDepartureSamples = 0;
    int musicVoicePreviewHoldSamples = 0;
    int musicBroadbandOnsetHoldSamples = 0;
    int musicDecisionHoldSamples = 0;
    int musicLowLevelObservationSamples = 0;
    int streamerVoiceCandidateSamples = 0;
    int streamerVoiceHoldSamples = 0;
    bool speechGateOpen = false;
    bool streamerVoiceConfirmed = false;
    bool streamerVoiceCandidateEvidenceDebug = false;
    bool musicDecisionActive = false;
    bool musicStationaryNoiseDebug = false;
    bool musicStationaryReferenceConfirmed = false;
    bool musicVoiceCandidateDebug = false;
    bool musicVoiceConfirmedDebug = false;
    bool musicLowLevelVetoDebug = false;
    CleanupProfile previousProfile = CleanupProfile::natural;
};
} // namespace supervox::ai
