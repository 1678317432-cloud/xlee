#include "AiFrontend.h"

#include <algorithm>
#include <cmath>

namespace supervox::ai
{
void AiFrontend::prepare(double newSampleRate, int maximumBlockSize, int maximumChannels)
{
    sampleRate = newSampleRate;
    maxChannels = maximumChannels;

    dryAirBuffer.setSize(maxChannels, juce::jmax(1, maximumBlockSize));
    lookaheadPower.assign(static_cast<std::size_t>(juce::jmax(1, maximumBlockSize)), 0.0f);
    lookaheadMotion.assign(static_cast<std::size_t>(juce::jmax(1, maximumBlockSize)), 0.0f);
    lookaheadPrefix.assign(static_cast<std::size_t>(juce::jmax(2, maximumBlockSize + 1)), 0.0f);
    lookaheadMotionPrefix.assign(static_cast<std::size_t>(juce::jmax(2, maximumBlockSize + 1)), 0.0f);
    decisionPreviousInput.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    decisionPresenceLowZ.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    decisionPresenceHighZ.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    adaptiveHighCutZ1.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    adaptiveHighCutZ2.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    musicSpectralLowZ.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    musicSpectralHighZ.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    musicSpectralNoiseLowZ.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    musicSpectralNoiseHighZ.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    musicSpectralLowGainZ.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 1.0f);
    musicSpectralMidGainZ.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 1.0f);
    musicSpectralHighGainZ.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 1.0f);
    naturalAirRestoreDryLowZ.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    naturalAirRestoreWetLowZ.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    deEssLowZ.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    deEssHighZ.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    deEssBandEnv.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    deEssFullEnv.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    deEssGain.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 1.0f);
    extremeClickPrevInput.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    extremeClickGuardGain.assign(static_cast<std::size_t>(juce::jmax(1, maximumChannels)), 0.0f);
    reset();
}

void AiFrontend::reset()
{
    dryAirBuffer.clear();
    std::fill(lookaheadPower.begin(), lookaheadPower.end(), 0.0f);
    std::fill(lookaheadMotion.begin(), lookaheadMotion.end(), 0.0f);
    std::fill(lookaheadPrefix.begin(), lookaheadPrefix.end(), 0.0f);
    std::fill(lookaheadMotionPrefix.begin(), lookaheadMotionPrefix.end(), 0.0f);
    std::fill(decisionPreviousInput.begin(), decisionPreviousInput.end(), 0.0f);
    std::fill(decisionPresenceLowZ.begin(), decisionPresenceLowZ.end(), 0.0f);
    std::fill(decisionPresenceHighZ.begin(), decisionPresenceHighZ.end(), 0.0f);
    std::fill(adaptiveHighCutZ1.begin(), adaptiveHighCutZ1.end(), 0.0f);
    std::fill(adaptiveHighCutZ2.begin(), adaptiveHighCutZ2.end(), 0.0f);
    std::fill(musicSpectralLowZ.begin(), musicSpectralLowZ.end(), 0.0f);
    std::fill(musicSpectralHighZ.begin(), musicSpectralHighZ.end(), 0.0f);
    std::fill(musicSpectralNoiseLowZ.begin(), musicSpectralNoiseLowZ.end(), 0.0f);
    std::fill(musicSpectralNoiseHighZ.begin(), musicSpectralNoiseHighZ.end(), 0.0f);
    std::fill(musicSpectralLowGainZ.begin(), musicSpectralLowGainZ.end(), 1.0f);
    std::fill(musicSpectralMidGainZ.begin(), musicSpectralMidGainZ.end(), 1.0f);
    std::fill(musicSpectralHighGainZ.begin(), musicSpectralHighGainZ.end(), 1.0f);
    std::fill(naturalAirRestoreDryLowZ.begin(), naturalAirRestoreDryLowZ.end(), 0.0f);
    std::fill(naturalAirRestoreWetLowZ.begin(), naturalAirRestoreWetLowZ.end(), 0.0f);
    std::fill(deEssLowZ.begin(), deEssLowZ.end(), 0.0f);
    std::fill(deEssHighZ.begin(), deEssHighZ.end(), 0.0f);
    std::fill(deEssBandEnv.begin(), deEssBandEnv.end(), 0.0f);
    std::fill(deEssFullEnv.begin(), deEssFullEnv.end(), 0.0f);
    std::fill(deEssGain.begin(), deEssGain.end(), 1.0f);
    std::fill(extremeClickPrevInput.begin(), extremeClickPrevInput.end(), 0.0f);
    std::fill(extremeClickGuardGain.begin(), extremeClickGuardGain.end(), 0.0f);
    qualityFollowerDb = -60.0f;
    smoothedDetailGain = 1.0f;
    estimatedNoiseFloor = 0.001f;
    shortSpeechEnvelope = 0.0f;
    longSpeechEnvelope = 0.0f;
    motionEnvelope = 0.0f;
    expanderGain = 1.0f;
    cleanupGain = 1.0f;
    cleanupMaximumRiseStepDebug = 0.0f;
    cleanupMaximumFallStepDebug = 0.0f;
    autoDenoiseAmount = 0.0f;
    loudnessSafetyTrim = 1.0f;
    musicNoiseAssistAmount = 0.0f;
    musicExtremeNoiseAssistAmount = 0.0f;
    musicSpectralCleanupAmount = 0.0f;
    musicDecisionConfidence = 0.0f;
    musicDecisionAmount = 0.0f;
    musicSpeechProtectionAmount = 0.0f;
    musicOnsetConfidence = 0.0f;
    cleanupSpeechProtectionAmount = 0.0f;
    musicInputRmsDebug = 0.0f;
    musicOutputRmsDebug = 0.0f;
    musicDecisionNoiseFloorRmsDebug = 0.0f;
    musicSpeechProbabilityDebug = 0.0f;
    musicVoiceCandidateProgressDebug = 0.0f;
    musicCleanupTargetDebug = 1.0f;
    streamerVoiceCandidateAmount = 0.0f;
    streamerVoiceConfirmedAmount = 0.0f;
    streamerNoiseConfidenceAmount = 0.0f;
    musicResidualNoiseConfidence = 0.0f;
    musicNoiseReferenceRms = 0.001f;
    musicRoughnessEnvelope = 0.0f;
    musicNoiseRoughnessReference = 0.0f;
    musicFastInputPower = 0.0f;
    musicOnsetFullPower = 0.0f;
    musicOnsetDeltaPower = 0.0f;
    musicOnsetPresencePower = 0.0f;
    musicTonalFullPower = 0.0f;
    musicTonalDeltaPower = 0.0f;
    musicPresenceBandPower = 0.0f;
    musicSustainedEssRatioDebug = 0.0f;
    musicSustainedPresenceRatioDebug = 0.0f;
    musicBlockEssRatioDebug = 0.0f;
    musicBlockPresenceRatioDebug = 0.0f;
    musicStationaryEssReference = 0.0f;
    musicStationaryPresenceReference = 0.0f;
    musicStationaryEssDeviation = 0.0f;
    musicStationaryPresenceDeviation = 0.0f;
    streamerStationaryRmsReference = 0.0f;
    musicSpectralNovelty = 0.0f;
    musicPitchHistory.fill(0.0f);
    musicPitchDecimationAccumulator = 0.0f;
    musicPitchPeriodicity = 0.0f;
    musicPitchWriteIndex = 0;
    musicPitchHistorySamples = 0;
    musicPitchDecimationSamples = 0;
    musicPitchAnalysisCountdown = 0;
    musicPreviousInputRms = 0.001f;
    noiseSafetyGain = 1.0f;
    adaptiveHighCutHz = 16500.0f;
    adaptiveHighCutNoiseAmount = 0.0f;
    v2Hooks = {};
    expanderHoldSamples = 0;
    tailPreserveSamples = 0;
    musicVoiceContextSamples = 0;
    musicVoiceOnsetSamples = 0;
    musicVoiceCandidateSamples = 0;
    musicUnvoicedContextSamples = 0;
    musicUnvoicedCooldownSamples = 0;
    musicNoveltyPersistenceSamples = 0;
    musicStationaryTonalSamples = 0;
    musicStationaryDepartureSamples = 0;
    musicVoicePreviewHoldSamples = 0;
    musicBroadbandOnsetHoldSamples = 0;
    musicDecisionHoldSamples = 0;
    musicLowLevelObservationSamples = 0;
    streamerVoiceCandidateSamples = 0;
    streamerVoiceHoldSamples = 0;
    speechGateOpen = false;
    streamerVoiceConfirmed = false;
    streamerVoiceCandidateEvidenceDebug = false;
    musicDecisionActive = false;
    musicStationaryNoiseDebug = false;
    musicStationaryReferenceConfirmed = false;
    musicVoiceCandidateDebug = false;
    musicVoiceConfirmedDebug = false;
    musicLowLevelVetoDebug = false;
    previousProfile = CleanupProfile::natural;
}

InputQuality AiFrontend::analyzeInputQuality(const juce::AudioBuffer<float>& buffer) noexcept
{
    const auto rmsDb = estimateRmsDb(buffer);
    qualityFollowerDb = qualityFollowerDb * 0.98f + rmsDb * 0.02f;
    return qualityFollowerDb < -34.0f ? InputQuality::poor : InputQuality::good;
}

void AiFrontend::process(juce::AudioBuffer<float>& buffer,
                         bool beastMode,
                         CleanupProfile profile) noexcept
{
    if (beastMode)
        return;

    const auto channels = buffer.getNumChannels();
    const auto samples = buffer.getNumSamples();
    if (channels <= 0 || samples <= 0)
        return;

    const auto dryAirSamples = juce::jmin(samples, dryAirBuffer.getNumSamples());
    const auto dryAirChannels = juce::jmin(channels, dryAirBuffer.getNumChannels());
    if (profile == CleanupProfile::natural && dryAirSamples > 0 && dryAirChannels > 0)
    {
        dryAirBuffer.clear();
        for (int channel = 0; channel < dryAirChannels; ++channel)
            dryAirBuffer.copyFrom(channel, 0, buffer, channel, 0, dryAirSamples);
    }

    struct ProfileSettings
    {
        float wetAmount;
        float maxDetailReduction;
        float minThresholdDb;
        float maxThresholdDb;
        float thresholdOffsetDb;
        float noiseFloorMinRms;
        float noiseFloorMaxRms;
        float sustainedNoiseGain;
        float uncertainNoiseGain;
        float tailPreserveSeconds;
        float nonSpeechReleaseSeconds;
        float cleanupReleaseSeconds;
        float cleanupRestoreSeconds;
        float spectralReduceSeconds;
        float spectralRestoreSeconds;
        float highNoiseThresholdLiftDb;
    };

    const auto settings = [profile]
    {
        switch (profile)
        {
            case CleanupProfile::noiseSafe:
                return ProfileSettings { 0.28f, 0.58f, -50.0f, -32.0f, 8.0f, 0.00016f, 0.0200f, 0.14f, 0.54f, 0.850f, 0.320f, 0.380f, 0.050f, 0.050f, 0.240f, 0.0f };
            case CleanupProfile::streamer:
                return ProfileSettings { 0.22f, 0.30f, -52.0f, -34.0f, 9.0f, 0.00014f, 0.0160f, 0.24f, 0.68f, 0.900f, 0.360f, 0.450f, 0.150f, 0.060f, 0.320f, 0.0f };
            case CleanupProfile::lowLatency:
                return ProfileSettings { 0.18f, 0.34f, -53.0f, -36.0f, 10.0f, 0.00014f, 0.0120f, 0.40f, 0.78f, 0.650f, 0.360f, 0.340f, 0.040f, 0.040f, 0.220f, 0.0f };
            case CleanupProfile::natural:
            default:
                return ProfileSettings { 0.15f, 0.24f, -58.0f, -42.0f, 12.0f, 0.00012f, 0.0080f, 0.94f, 0.97f, 0.850f, 0.360f, 1.050f, 0.065f, 0.180f, 0.205f, 2.5f };
        }
    }();

    if (profile != previousProfile)
    {
        if (profile == CleanupProfile::natural || previousProfile == CleanupProfile::natural)
        {
            musicSpectralCleanupAmount = 0.0f;
            musicDecisionConfidence = 0.0f;
            musicDecisionAmount = 0.0f;
            musicSpeechProtectionAmount = 0.0f;
            musicOnsetConfidence = 0.0f;
            cleanupSpeechProtectionAmount = 0.0f;
            streamerVoiceCandidateAmount = 0.0f;
            streamerVoiceConfirmedAmount = 0.0f;
            streamerNoiseConfidenceAmount = 0.0f;
            musicNoiseReferenceRms = 0.001f;
            musicRoughnessEnvelope = 0.0f;
            musicNoiseRoughnessReference = 0.0f;
            musicFastInputPower = 0.0f;
            musicOnsetFullPower = 0.0f;
            musicOnsetDeltaPower = 0.0f;
            musicOnsetPresencePower = 0.0f;
            musicTonalFullPower = 0.0f;
            musicTonalDeltaPower = 0.0f;
            musicPresenceBandPower = 0.0f;
            musicStationaryEssReference = 0.0f;
            musicStationaryPresenceReference = 0.0f;
            musicStationaryEssDeviation = 0.0f;
            musicStationaryPresenceDeviation = 0.0f;
            streamerStationaryRmsReference = 0.0f;
            musicSpectralNovelty = 0.0f;
            musicPitchHistory.fill(0.0f);
            musicPitchDecimationAccumulator = 0.0f;
            musicPitchPeriodicity = 0.0f;
            musicPitchWriteIndex = 0;
            musicPitchHistorySamples = 0;
            musicPitchDecimationSamples = 0;
            musicPitchAnalysisCountdown = 0;
            musicPreviousInputRms = 0.001f;
            musicDecisionHoldSamples = 0;
            musicVoiceContextSamples = 0;
            musicVoiceOnsetSamples = 0;
            musicUnvoicedContextSamples = 0;
            musicUnvoicedCooldownSamples = 0;
            musicNoveltyPersistenceSamples = 0;
            musicStationaryTonalSamples = 0;
            musicStationaryDepartureSamples = 0;
            musicStationaryReferenceConfirmed = false;
            musicVoicePreviewHoldSamples = 0;
            musicBroadbandOnsetHoldSamples = 0;
            musicLowLevelObservationSamples = 0;
            musicDecisionActive = false;
            std::fill(musicSpectralLowZ.begin(), musicSpectralLowZ.end(), 0.0f);
            std::fill(musicSpectralHighZ.begin(), musicSpectralHighZ.end(), 0.0f);
            std::fill(musicSpectralNoiseLowZ.begin(), musicSpectralNoiseLowZ.end(), 0.0f);
            std::fill(musicSpectralNoiseHighZ.begin(), musicSpectralNoiseHighZ.end(), 0.0f);
            std::fill(musicSpectralLowGainZ.begin(), musicSpectralLowGainZ.end(), 1.0f);
            std::fill(musicSpectralMidGainZ.begin(), musicSpectralMidGainZ.end(), 1.0f);
            std::fill(musicSpectralHighGainZ.begin(), musicSpectralHighGainZ.end(), 1.0f);
        }
        previousProfile = profile;
    }

    // Phase 4: this frontend is not an AGC-first vocal rider. It should behave
    // like low-presence cleanup. Streamer profiles use adaptive noise-floor
    // tracking for low-level detail control only; the global expander/gate gain
    // remains bypassed so phrase endings and Space tails are not chopped.
    const auto baseWetAmount = settings.wetAmount;
    static constexpr auto noiseFloorRms = 0.0010f;
    const auto maxDownwardDetailReduction = settings.maxDetailReduction;
    static constexpr auto maxSibilanceSafetyReduction = 0.04f;
    static constexpr auto maxLoudnessTrimDb = 0.55f;
    static constexpr auto activeSpeechFloor = 0.985f;
    static constexpr auto uncertainFloor = 0.07f;
    const auto nonSpeechFloor = profile == CleanupProfile::natural
        ? 0.120f
        : (profile == CleanupProfile::lowLatency ? 0.0030f : 0.0f);

    const auto desiredLookaheadSamples = static_cast<int>(sampleRate * 0.016);
    const auto lookaheadSamples = juce::jlimit(1, samples, desiredLookaheadSamples);
    const auto shortHostBlock = samples < desiredLookaheadSamples;
    const auto holdSeconds = profile == CleanupProfile::natural
        ? 0.580f
        : (profile == CleanupProfile::streamer
            ? 0.680f
            : (profile == CleanupProfile::noiseSafe ? 0.720f : 0.550f));
    const auto holdSamples = static_cast<int>(sampleRate * holdSeconds);
    const auto maxTailPreserveSamples = static_cast<int>(sampleRate * settings.tailPreserveSeconds);
    const auto shortAttackCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.003f));
    const auto shortReleaseCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.070f));
    const auto longAttackCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.055f));
    const auto longReleaseCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.180f));
    const auto motionCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.024f));
    const auto openCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.003f));
    const auto preOpenCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.008f));
    const auto fastReleaseCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * settings.nonSpeechReleaseSeconds));
    const auto normalReleaseCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.720f));
    const auto tailReleaseCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 1.100f));
    const auto cleanupReleaseCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * settings.cleanupReleaseSeconds));
    const auto confirmedNoiseReleaseSeconds = profile == CleanupProfile::natural
        ? 1.050f
        : (profile == CleanupProfile::streamer
            ? 0.320f
            : (profile == CleanupProfile::noiseSafe ? 0.280f : 0.250f));
    const auto confirmedNoiseReleaseCoeff = std::exp(-1.0f / juce::jmax(
        1.0f,
        static_cast<float>(sampleRate) * confirmedNoiseReleaseSeconds));

    double inputSquares = 0.0;
    int count = 0;
    double essSquares = 0.0;
    double fullBandSquares = 0.0;
    double presenceBandSquares = 0.0;
    const auto presenceLowCoeff = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi
                                                   * 1200.0f / static_cast<float>(sampleRate));
    const auto presenceHighCoeff = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi
                                                    * 4200.0f / static_cast<float>(sampleRate));
    for (int channel = 0; channel < channels; ++channel)
    {
        const auto* input = buffer.getReadPointer(channel);
        auto previous = channel < static_cast<int>(decisionPreviousInput.size())
            ? decisionPreviousInput[static_cast<std::size_t>(channel)]
            : 0.0f;
        auto presenceLowZ = channel < static_cast<int>(decisionPresenceLowZ.size())
            ? decisionPresenceLowZ[static_cast<std::size_t>(channel)]
            : 0.0f;
        auto presenceHighZ = channel < static_cast<int>(decisionPresenceHighZ.size())
            ? decisionPresenceHighZ[static_cast<std::size_t>(channel)]
            : 0.0f;
        for (int sample = 0; sample < samples; ++sample)
        {
            const auto x = std::isfinite(input[sample]) ? input[sample] : 0.0f;
            const auto delta = x - previous;
            previous = x;
            inputSquares += static_cast<double>(x) * x;
            fullBandSquares += static_cast<double>(x) * x;
            essSquares += static_cast<double>(delta) * delta;
            presenceLowZ += presenceLowCoeff * (x - presenceLowZ);
            presenceHighZ += presenceHighCoeff * (x - presenceHighZ);
            const auto presenceBand = presenceHighZ - presenceLowZ;
            presenceBandSquares += static_cast<double>(presenceBand) * presenceBand;
            if (channel == 0)
            {
                musicPitchDecimationAccumulator += presenceBand;
                ++musicPitchDecimationSamples;
                if (musicPitchDecimationSamples >= 4)
                {
                    musicPitchHistory[static_cast<std::size_t>(musicPitchWriteIndex)]
                        = musicPitchDecimationAccumulator * 0.25f;
                    musicPitchWriteIndex = (musicPitchWriteIndex + 1)
                        % static_cast<int>(musicPitchHistory.size());
                    musicPitchHistorySamples = juce::jmin(
                        static_cast<int>(musicPitchHistory.size()),
                        musicPitchHistorySamples + 1);
                    musicPitchDecimationAccumulator = 0.0f;
                    musicPitchDecimationSamples = 0;
                }
            }
            ++count;
        }
        if (channel < static_cast<int>(decisionPreviousInput.size()))
            decisionPreviousInput[static_cast<std::size_t>(channel)] = previous;
        if (channel < static_cast<int>(decisionPresenceLowZ.size()))
            decisionPresenceLowZ[static_cast<std::size_t>(channel)] = presenceLowZ;
        if (channel < static_cast<int>(decisionPresenceHighZ.size()))
            decisionPresenceHighZ[static_cast<std::size_t>(channel)] = presenceHighZ;
    }

    const auto inputRms = static_cast<float>(std::sqrt(inputSquares / static_cast<double>(juce::jmax(1, count))));
    musicInputRmsDebug = inputRms;
    const auto essRms = std::sqrt(essSquares / static_cast<double>(juce::jmax(1, count)));
    const auto fullBandRms = std::sqrt(fullBandSquares / static_cast<double>(juce::jmax(1, count)));
    const auto essRatio = static_cast<float>(essRms / juce::jmax(1.0e-6, fullBandRms));
    const auto voicedTonalEvidence = juce::jlimit(0.0f, 1.0f, (0.18f - essRatio) / 0.11f);
    const auto tonalPowerSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                    / juce::jmax(1.0f,
                                                                 static_cast<float>(sampleRate) * 0.080f));
    const auto blockFullPower = static_cast<float>(fullBandSquares
                                                    / static_cast<double>(juce::jmax(1, count)));
    const auto blockDeltaPower = static_cast<float>(essSquares
                                                     / static_cast<double>(juce::jmax(1, count)));
    const auto blockPresencePower = static_cast<float>(presenceBandSquares
                                                        / static_cast<double>(juce::jmax(1, count)));
    const auto blockPresenceRatio = std::sqrt(
        blockPresencePower / juce::jmax(1.0e-12f, blockFullPower));
    musicBlockEssRatioDebug = essRatio;
    musicBlockPresenceRatioDebug = blockPresenceRatio;
    const auto fastPowerSmoothing = 1.0f - std::exp(
        -static_cast<float>(samples)
        / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.012f));
    musicFastInputPower += (blockFullPower - musicFastInputPower)
        * fastPowerSmoothing;
    const auto onsetFeatureSmoothing = 1.0f - std::exp(
        -static_cast<float>(samples)
        / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.006f));
    musicOnsetFullPower += (blockFullPower - musicOnsetFullPower)
        * onsetFeatureSmoothing;
    musicOnsetDeltaPower += (blockDeltaPower - musicOnsetDeltaPower)
        * onsetFeatureSmoothing;
    musicOnsetPresencePower += (blockPresencePower - musicOnsetPresencePower)
        * onsetFeatureSmoothing;
    musicTonalFullPower += (blockFullPower - musicTonalFullPower) * tonalPowerSmoothing;
    musicTonalDeltaPower += (blockDeltaPower - musicTonalDeltaPower) * tonalPowerSmoothing;
    musicPresenceBandPower += (blockPresencePower - musicPresenceBandPower) * tonalPowerSmoothing;
    const auto sustainedEssRatio = std::sqrt(musicTonalDeltaPower
                                             / juce::jmax(1.0e-12f, musicTonalFullPower));
    const auto sustainedPresenceRatio = std::sqrt(musicPresenceBandPower
                                                  / juce::jmax(1.0e-12f, musicTonalFullPower));
    musicSustainedEssRatioDebug = sustainedEssRatio;
    musicSustainedPresenceRatioDebug = sustainedPresenceRatio;
    musicPitchAnalysisCountdown -= samples;
    if (musicPitchAnalysisCountdown <= 0)
    {
        const auto decimatedRate = static_cast<float>(sampleRate * 0.25);
        const auto minimumLag = juce::jmax(8, static_cast<int>(decimatedRate / 500.0f));
        const auto maximumLag = juce::jmin(
            150,
            static_cast<int>(decimatedRate / 90.0f));
        const auto correlationSamples = juce::jlimit(
            120,
            260,
            static_cast<int>(decimatedRate * 0.020f));
        auto rawPeriodicity = 0.0f;

        if (musicPitchHistorySamples >= correlationSamples + maximumLag)
        {
            const auto historySize = static_cast<int>(musicPitchHistory.size());
            std::array<double, 512> pitchWindow {};
            const auto pitchWindowSamples = correlationSamples + maximumLag;
            for (int age = 0; age < pitchWindowSamples; ++age)
            {
                auto index = musicPitchWriteIndex - 1 - age;
                while (index < 0)
                    index += historySize;
                pitchWindow[static_cast<std::size_t>(age)]
                    = static_cast<double>(
                        musicPitchHistory[static_cast<std::size_t>(index % historySize)]);
            }

            double meanX = 0.0;
            for (int index = 0; index < correlationSamples; ++index)
                meanX += pitchWindow[static_cast<std::size_t>(index)];
            meanX /= static_cast<double>(correlationSamples);

            std::array<double, 260> centeredX {};
            double sumXX = 0.0;
            for (int index = 0; index < correlationSamples; ++index)
            {
                const auto x = pitchWindow[static_cast<std::size_t>(index)] - meanX;
                centeredX[static_cast<std::size_t>(index)] = x;
                sumXX += x * x;
            }

            for (int lag = minimumLag; lag <= maximumLag; lag += 2)
            {
                double sumXY = 0.0;
                double sumYY = 0.0;
                double meanY = 0.0;
                for (int index = 0; index < correlationSamples; ++index)
                    meanY += pitchWindow[static_cast<std::size_t>(index + lag)];
                meanY /= static_cast<double>(correlationSamples);

                for (int index = 0; index < correlationSamples; ++index)
                {
                    const auto x = centeredX[static_cast<std::size_t>(index)];
                    const auto y = pitchWindow[static_cast<std::size_t>(index + lag)] - meanY;
                    sumXY += x * y;
                    sumYY += y * y;
                }

                const auto denominator = std::sqrt(sumXX * sumYY);
                if (denominator > 1.0e-14)
                    rawPeriodicity = juce::jmax(
                        rawPeriodicity,
                        static_cast<float>(sumXY / denominator));
            }
        }

        rawPeriodicity = juce::jlimit(0.0f, 1.0f, rawPeriodicity);
        const auto periodicityTime = rawPeriodicity > musicPitchPeriodicity
            ? 0.025f
            : 0.100f;
        const auto periodicitySmoothing = 1.0f - std::exp(
            -0.010f / periodicityTime);
        musicPitchPeriodicity += (rawPeriodicity - musicPitchPeriodicity)
            * periodicitySmoothing;
        musicPitchAnalysisCountdown = juce::jmax(
            1,
            static_cast<int>(sampleRate * 0.010));
    }
    const auto sustainedInputRms = std::sqrt(musicTonalFullPower);
    const auto fastInputRms = std::sqrt(musicFastInputPower);
    const auto stationaryTonalHoldSamples = static_cast<int>(sampleRate * 0.360);
    const auto supportsStationaryTonalNoise = profile == CleanupProfile::natural
        || profile == CleanupProfile::streamer
        || profile == CleanupProfile::noiseSafe;
    auto stationaryTonalNoiseShape = supportsStationaryTonalNoise
        && musicStationaryTonalSamples >= stationaryTonalHoldSamples;
    // Streamer profiles need to learn a one-sided mic's room floor quickly
    // before speech opens the detector. Seed only from clearly low-level blocks
    // inside the profile's allowed noise range; vocal blocks are above this and
    // are not treated as room tone.
    const auto blockLooksSafeForNoiseLearning = profile == CleanupProfile::natural
        || (voicedTonalEvidence < 0.12f
            && blockPresenceRatio < 0.15f
            && (! musicStationaryReferenceConfirmed || musicSpectralNovelty < 0.10f));
    if (blockLooksSafeForNoiseLearning
        && inputRms > settings.noiseFloorMinRms
        && inputRms < settings.noiseFloorMaxRms)
    {
        const auto seedTimeSeconds = profile == CleanupProfile::natural ? 0.066f : 0.016f;
        const auto seedCoeff = 1.0f - std::exp(
            -static_cast<float>(samples)
            / juce::jmax(1.0f,
                         static_cast<float>(sampleRate) * seedTimeSeconds));
        estimatedNoiseFloor += (inputRms - estimatedNoiseFloor) * seedCoeff;
    }

    const auto estimatedNoiseDb = juce::Decibels::gainToDecibels(juce::jmax(settings.noiseFloorMinRms, estimatedNoiseFloor), -120.0f);
    const auto usesVoiceNoiseShapeDecision = profile == CleanupProfile::natural
        || profile == CleanupProfile::streamer
        || profile == CleanupProfile::noiseSafe;
    if (profile == CleanupProfile::natural)
    {
        const auto blockNoiseCandidateDb = inputRms < 0.060f
                && (voicedTonalEvidence < 0.35f || stationaryTonalNoiseShape)
            ? juce::Decibels::gainToDecibels(juce::jmax(settings.noiseFloorMinRms, inputRms), -120.0f)
            : estimatedNoiseDb;
        const auto noisyRoomEvidenceDb = juce::jmax(estimatedNoiseDb, blockNoiseCandidateDb);
        const auto noisyRoomTarget = juce::jlimit(0.0f, 1.0f, (noisyRoomEvidenceDb - -52.0f) / 10.0f);
        const auto assistTimeSeconds = noisyRoomTarget > musicNoiseAssistAmount
            ? (noisyRoomTarget > 0.55f ? 0.12f : 0.22f)
            : 7.5f;
        const auto assistSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                     / juce::jmax(1.0f, static_cast<float>(sampleRate) * assistTimeSeconds));
        musicNoiseAssistAmount += (noisyRoomTarget - musicNoiseAssistAmount) * assistSmoothing;

        const auto extremeBlockNoiseCandidateDb = inputRms < 0.140f
                && (voicedTonalEvidence < 0.35f || stationaryTonalNoiseShape)
            ? juce::Decibels::gainToDecibels(juce::jmax(settings.noiseFloorMinRms, inputRms), -120.0f)
            : estimatedNoiseDb;
        const auto extremeNoiseEvidenceDb = juce::jmax(noisyRoomEvidenceDb, extremeBlockNoiseCandidateDb);
        const auto poorSnrEvidence = inputRms < 0.140f
            ? (stationaryTonalNoiseShape ? 1.0f : 1.0f - voicedTonalEvidence * 0.92f)
            : 0.0f;
        const auto extremeNoiseTarget = juce::jlimit(0.0f,
                                                     1.0f,
                                                     (extremeNoiseEvidenceDb - -43.0f) / 7.0f) * poorSnrEvidence;
        const auto extremeTimeSeconds = extremeNoiseTarget > musicExtremeNoiseAssistAmount
            ? (extremeNoiseTarget > 0.45f ? 0.18f : 0.32f)
            : 11.0f;
        const auto extremeSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                      / juce::jmax(1.0f, static_cast<float>(sampleRate) * extremeTimeSeconds));
        musicExtremeNoiseAssistAmount += (extremeNoiseTarget - musicExtremeNoiseAssistAmount) * extremeSmoothing;
    }
    else
    {
        musicNoiseAssistAmount = 0.0f;
        musicExtremeNoiseAssistAmount = 0.0f;
    }

    const auto musicNoiseAssist = profile == CleanupProfile::natural ? musicNoiseAssistAmount : 0.0f;
    const auto musicExtremeNoiseAssist = profile == CleanupProfile::natural ? musicExtremeNoiseAssistAmount : 0.0f;
    const auto musicExtremeNoiseAssistCore = juce::jlimit(0.0f, 1.0f, (musicExtremeNoiseAssist - 0.22f) / 0.78f);
    if (profile == CleanupProfile::natural)
    {
        const auto canLearnNoiseReference = inputRms < 0.060f
            && (voicedTonalEvidence < 0.42f || stationaryTonalNoiseShape)
            && (musicNoiseAssist > 0.025f || inputRms < 0.012f);
        const auto referenceTarget = canLearnNoiseReference
            ? juce::jlimit(settings.noiseFloorMinRms, 0.055f, inputRms * 0.92f)
            : musicNoiseReferenceRms;
        const auto referenceTimeSeconds = referenceTarget < musicNoiseReferenceRms
            ? 0.65f
            : (musicNoiseAssist > 0.15f ? 0.60f : 2.20f);
        const auto referenceSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                        / juce::jmax(1.0f,
                                                                     static_cast<float>(sampleRate)
                                                                         * referenceTimeSeconds));
        musicNoiseReferenceRms += (referenceTarget - musicNoiseReferenceRms) * referenceSmoothing;
    }
    else
    {
        musicNoiseReferenceRms = 0.001f;
    }

    const auto decisionNoiseFloorRms = profile == CleanupProfile::natural
        ? juce::jmax(estimatedNoiseFloor, musicNoiseReferenceRms * 1.10f)
        : estimatedNoiseFloor;
    musicDecisionNoiseFloorRmsDebug = decisionNoiseFloorRms;
    const auto levelRiseDb = juce::Decibels::gainToDecibels(
        inputRms / juce::jmax(settings.noiseFloorMinRms, musicPreviousInputRms),
        -120.0f);
    auto voiceShapeOnsetEvidence = false;
    auto musicVoicePreviewBlock = false;
    auto musicFastBreathPreviewBlock = false;
    auto streamerStationaryReferenceMatch = false;
    auto streamerStableReferenceMatch = false;
    if (usesVoiceNoiseShapeDecision)
    {
        const auto broadbandOnsetTonalLimit = profile == CleanupProfile::natural ? 0.035f : 0.18f;
        const auto onsetDetectorPrimed = musicPitchHistorySamples >= juce::jmin(
            static_cast<int>(musicPitchHistory.size()),
            static_cast<int>(sampleRate * 0.020 / 4.0));
        const auto abruptBroadbandNoiseOnset = onsetDetectorPrimed
            && levelRiseDb > 12.0f
            && voicedTonalEvidence < broadbandOnsetTonalLimit
            && musicVoiceContextSamples <= 0;
        if (abruptBroadbandNoiseOnset)
        {
            musicBroadbandOnsetHoldSamples = static_cast<int>(sampleRate * 0.650);
            musicUnvoicedCooldownSamples = musicBroadbandOnsetHoldSamples;
            musicRoughnessEnvelope = sustainedEssRatio;
            musicNoiseRoughnessReference = sustainedEssRatio;
            musicSpectralNovelty = 0.0f;
            musicUnvoicedContextSamples = 0;
            musicNoveltyPersistenceSamples = 0;
            musicVoiceOnsetSamples = 0;
            musicVoiceCandidateSamples = 0;
            expanderHoldSamples = 0;
            tailPreserveSamples = 0;
            speechGateOpen = false;
        }
        else
        {
            musicBroadbandOnsetHoldSamples = juce::jmax(0, musicBroadbandOnsetHoldSamples - samples);
        }

        if (musicNoiseRoughnessReference <= 0.0f)
        {
            musicRoughnessEnvelope = sustainedEssRatio;
            musicNoiseRoughnessReference = sustainedEssRatio;
        }
        else
        {
            const auto roughnessSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                            / juce::jmax(1.0f,
                                                                         static_cast<float>(sampleRate)
                                                                             * 0.030f));
            musicRoughnessEnvelope += (sustainedEssRatio - musicRoughnessEnvelope)
                * roughnessSmoothing;
        }

        if (musicBroadbandOnsetHoldSamples > 0)
        {
            const auto onsetReferenceSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                                 / juce::jmax(1.0f,
                                                                              static_cast<float>(sampleRate)
                                                                                  * 0.080f));
            musicNoiseRoughnessReference += (musicRoughnessEnvelope - musicNoiseRoughnessReference)
                * onsetReferenceSmoothing;
        }

        const auto roughnessDelta = std::abs(musicRoughnessEnvelope - musicNoiseRoughnessReference);
        const auto rawSpectralNovelty = musicBroadbandOnsetHoldSamples > 0
            ? 0.0f
            : juce::jlimit(0.0f, 1.0f, (roughnessDelta - 0.035f) / 0.090f);
        const auto noveltyTimeSeconds = rawSpectralNovelty > musicSpectralNovelty ? 0.025f : 0.180f;
        const auto noveltySmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                      / juce::jmax(1.0f,
                                                                   static_cast<float>(sampleRate)
                                                                       * noveltyTimeSeconds));
        musicSpectralNovelty += (rawSpectralNovelty - musicSpectralNovelty) * noveltySmoothing;

        // A low-level fan can be as periodic as a vowel for a short window.
        // Only reclassify it after sustained stationarity; this keeps the
        // detector causal while preventing a tonal room source from refreshing
        // voice protection forever.
        const auto stationaryNoiseLevelCeiling = profile == CleanupProfile::natural
            ? 0.040f
            : juce::jmin(0.024f, settings.noiseFloorMaxRms * 1.35f);
        const auto stationaryNoiseLevelQualified = supportsStationaryTonalNoise
            && sustainedInputRms > settings.noiseFloorMinRms * 2.0f
            && sustainedInputRms < stationaryNoiseLevelCeiling;
        const auto narrowHarmonicNoiseCandidate = stationaryNoiseLevelQualified
            && sustainedEssRatio < 0.065f
            && sustainedPresenceRatio < 0.125f
            && musicPitchPeriodicity > 0.80f;
        const auto normalStationaryContext = musicSpeechProtectionAmount < 0.20f
            && musicVoicePreviewHoldSamples <= 0
            && musicVoiceContextSamples <= 0
            && musicVoiceOnsetSamples <= 0;
        const auto streamerStationaryLearningMatch = profile != CleanupProfile::natural
            && supportsStationaryTonalNoise
            && stationaryNoiseLevelQualified
            && musicStationaryEssReference > 0.0f
            && musicStationaryPresenceReference > 0.0f
            && std::abs(essRatio - musicStationaryEssReference)
                < juce::jmax(0.035f, musicStationaryEssReference * 0.38f)
            && std::abs(blockPresenceRatio - musicStationaryPresenceReference)
                < juce::jmax(0.040f, musicStationaryPresenceReference * 0.36f)
            && musicSpectralNovelty < 0.08f;
        streamerStationaryReferenceMatch = profile != CleanupProfile::natural
            && supportsStationaryTonalNoise
            && stationaryNoiseLevelQualified
            && musicStationaryReferenceConfirmed
            && musicStationaryEssReference > 0.0f
            && musicStationaryPresenceReference > 0.0f
            && std::abs(sustainedEssRatio - musicStationaryEssReference)
                < juce::jmax(0.025f, musicStationaryEssReference * 0.32f)
            && std::abs(sustainedPresenceRatio - musicStationaryPresenceReference)
                < juce::jmax(0.025f, musicStationaryPresenceReference * 0.30f);
        streamerStableReferenceMatch = profile != CleanupProfile::natural
            && supportsStationaryTonalNoise
            && stationaryNoiseLevelQualified
            && musicStationaryEssReference > 0.0f
            && musicStationaryPresenceReference > 0.0f
            && std::abs(sustainedEssRatio - musicStationaryEssReference)
                < juce::jmax(0.025f, musicStationaryEssReference * 0.32f)
            && std::abs(sustainedPresenceRatio - musicStationaryPresenceReference)
                < juce::jmax(0.025f, musicStationaryPresenceReference * 0.30f)
            ;
        const auto stationaryWasActive = stationaryTonalNoiseShape;
        const auto stationaryTonalCandidate = stationaryNoiseLevelQualified
            && sustainedEssRatio < 0.170f
            && sustainedPresenceRatio < 0.245f
            && (normalStationaryContext
                || narrowHarmonicNoiseCandidate
                || streamerStationaryLearningMatch
                || streamerStationaryReferenceMatch)
            && musicBroadbandOnsetHoldSamples <= 0;
        const auto stationaryConfirmationSamples = narrowHarmonicNoiseCandidate
            ? static_cast<int>(sampleRate * 0.120)
            : (streamerStationaryReferenceMatch
                ? static_cast<int>(sampleRate * 0.080)
                : (streamerStationaryLearningMatch
                    ? static_cast<int>(sampleRate * 0.220)
                    : stationaryTonalHoldSamples));
        if (stationaryTonalCandidate)
            musicStationaryTonalSamples = juce::jmin(stationaryConfirmationSamples,
                                                     musicStationaryTonalSamples + samples);
        else if (! stationaryWasActive || profile == CleanupProfile::natural)
            musicStationaryTonalSamples = juce::jmax(0,
                                                     musicStationaryTonalSamples - samples * 4);
        stationaryTonalNoiseShape = musicStationaryTonalSamples
            >= stationaryConfirmationSamples;
        if (stationaryTonalNoiseShape)
            musicStationaryReferenceConfirmed = true;

        if (stationaryTonalCandidate && musicStationaryDepartureSamples <= 0)
        {
            if (musicStationaryEssReference <= 0.0f
                || musicStationaryPresenceReference <= 0.0f)
            {
                musicStationaryEssReference = sustainedEssRatio;
                musicStationaryPresenceReference = sustainedPresenceRatio;
                streamerStationaryRmsReference = sustainedInputRms;
            }
            else
            {
                const auto profileTimeSeconds = stationaryTonalNoiseShape ? 1.80f : 0.42f;
                const auto profileSmoothing = 1.0f - std::exp(
                    -static_cast<float>(samples)
                    / juce::jmax(1.0f,
                                 static_cast<float>(sampleRate) * profileTimeSeconds));
                musicStationaryEssReference += (sustainedEssRatio
                                                - musicStationaryEssReference)
                    * profileSmoothing;
                musicStationaryPresenceReference += (sustainedPresenceRatio
                                                     - musicStationaryPresenceReference)
                    * profileSmoothing;
                streamerStationaryRmsReference += (sustainedInputRms
                                                   - streamerStationaryRmsReference)
                    * profileSmoothing;
            }
        }

        const auto essDeparture = sustainedEssRatio
            > musicStationaryEssReference
                + juce::jmax(0.038f, musicStationaryEssReference * 0.42f);
        const auto presenceDeparture = sustainedPresenceRatio
            > musicStationaryPresenceReference
                + juce::jmax(0.032f, musicStationaryPresenceReference * 0.22f);
        const auto textureDeparture = musicSpectralNovelty > 0.20f
            && essDeparture
            && presenceDeparture;
        const auto harmonicDeparture = musicSpectralNovelty > 0.12f
            && musicPitchPeriodicity > 0.50f
            && (essDeparture || presenceDeparture);
        const auto stationaryProfileDeparture = stationaryTonalNoiseShape
            && inputRms > decisionNoiseFloorRms * 1.02f
            && (textureDeparture || harmonicDeparture);
        if (stationaryProfileDeparture)
            musicStationaryDepartureSamples = juce::jmin(
                static_cast<int>(sampleRate * 0.120),
                musicStationaryDepartureSamples + samples);
        else
            musicStationaryDepartureSamples = juce::jmax(
                0,
                musicStationaryDepartureSamples - samples * 2);

        const auto stationaryDepartureConfirmed = musicStationaryDepartureSamples
            >= static_cast<int>(sampleRate
                * (profile == CleanupProfile::natural ? 0.016 : 0.055));
        const auto stationaryStateReleasedByContent = stationaryWasActive
            && ! stationaryTonalNoiseShape
            && (essDeparture
                || presenceDeparture
                || musicSpectralNovelty > 0.08f);
        if (stationaryDepartureConfirmed || stationaryStateReleasedByContent)
        {
            musicStationaryTonalSamples = 0;
            musicStationaryDepartureSamples = 0;
            musicVoicePreviewHoldSamples = static_cast<int>(sampleRate * 0.360);
            stationaryTonalNoiseShape = false;
        }
        musicStationaryNoiseDebug = stationaryTonalNoiseShape;
        if (stationaryTonalNoiseShape && ! stationaryProfileDeparture)
        {
            musicVoiceContextSamples = 0;
            musicVoiceOnsetSamples = 0;
            musicVoiceCandidateSamples = 0;
            musicUnvoicedContextSamples = 0;
            expanderHoldSamples = 0;
            tailPreserveSamples = juce::jmin(
                tailPreserveSamples,
                static_cast<int>(sampleRate * 0.120));
        }

        const auto stationaryDeparturePreview = stationaryTonalNoiseShape
            && musicStationaryDepartureSamples > 0;
        musicFastBreathPreviewBlock = stationaryTonalNoiseShape
            && essRatio > 0.14f
            && blockPresenceRatio
                > musicStationaryPresenceReference
                    + juce::jmax(0.018f,
                                 musicStationaryPresenceReference * 0.10f)
            && inputRms > decisionNoiseFloorRms * 1.02f;
        if (musicVoicePreviewHoldSamples > 0)
            musicVoicePreviewHoldSamples = juce::jmax(
                0,
                musicVoicePreviewHoldSamples - samples);
        musicUnvoicedCooldownSamples = juce::jmax(0, musicUnvoicedCooldownSamples - samples);
        const auto unvoicedSpeechShape = essRatio > 0.20f
            && sustainedPresenceRatio > 0.12f
            && (sustainedEssRatio > 0.10f || musicSpectralNovelty > 0.42f);
        const auto unvoicedPreviewContext = stationaryTonalNoiseShape
            || musicVoicePreviewHoldSamples > 0
            || musicVoiceContextSamples > 0
            || musicVoiceOnsetSamples > 0
            || musicUnvoicedContextSamples > 0;
        const auto unvoicedVoicePreview = unvoicedSpeechShape
            && unvoicedPreviewContext
            && musicSpectralNovelty > 0.25f
            && inputRms > decisionNoiseFloorRms * 1.08f
            && fastInputRms > sustainedInputRms * 1.06f;
        const auto stationaryLevelReference = juce::jmax(
            decisionNoiseFloorRms,
            streamerStationaryRmsReference);
        const auto fastStationaryLevelDeparture = profile == CleanupProfile::natural
            && fastInputRms > stationaryLevelReference * 1.18f;
        const auto fastOnsetEssRatio = std::sqrt(
            musicOnsetDeltaPower
            / juce::jmax(1.0e-12f, musicOnsetFullPower));
        const auto fastOnsetPresenceRatio = std::sqrt(
            musicOnsetPresencePower
            / juce::jmax(1.0e-12f, musicOnsetFullPower));
        const auto fastEssDeviation = std::abs(
            fastOnsetEssRatio - musicStationaryEssReference);
        const auto fastPresenceDeviation = std::abs(
            fastOnsetPresenceRatio - musicStationaryPresenceReference);
        const auto lowLevelStableLearning = profile == CleanupProfile::natural
            && inputRms < juce::Decibels::decibelsToGain(-36.0f)
            && musicSpectralNovelty < 0.08f
            && sustainedPresenceRatio < 0.08f
            && ! speechGateOpen;
        if (((stationaryTonalNoiseShape
                && musicOnsetConfidence <= 0.08f)
                || lowLevelStableLearning)
            && musicVoiceContextSamples <= 0
            && musicVoiceOnsetSamples <= 0
            && musicUnvoicedContextSamples <= 0)
        {
            const auto deviationSmoothing = 1.0f - std::exp(
                -static_cast<float>(samples)
                / juce::jmax(1.0f,
                             static_cast<float>(sampleRate) * 0.80f));
            musicStationaryEssDeviation += (fastEssDeviation
                                            - musicStationaryEssDeviation)
                * deviationSmoothing;
            musicStationaryPresenceDeviation += (fastPresenceDeviation
                                                 - musicStationaryPresenceDeviation)
                * deviationSmoothing;
        }
        const auto adaptiveEssDeparture = juce::jmax(
            0.012f,
            musicStationaryEssDeviation * 2.60f);
        const auto adaptivePresenceDeparture = juce::jmax(
            0.008f,
            musicStationaryPresenceDeviation * 2.60f);
        const auto fastStationaryProfileDistance
            = musicStationaryEssReference > 0.0f
            && musicStationaryPresenceReference > 0.0f
            && (fastEssDeviation > juce::jmax(
                    adaptiveEssDeparture,
                    musicStationaryEssReference * 0.10f)
                || fastPresenceDeviation > juce::jmax(
                    adaptivePresenceDeparture,
                    musicStationaryPresenceReference * 0.07f));
        const auto fastStationaryProfileDeparture
            = fastStationaryLevelDeparture
            && fastStationaryProfileDistance;
        const auto fastProfileVoiceOnset = fastStationaryProfileDeparture
            && ((fastOnsetEssRatio < 0.18f
                    && musicPitchPeriodicity > 0.38f)
                || (fastOnsetEssRatio > 0.18f
                    && fastOnsetPresenceRatio > 0.12f
                    && musicSpectralNovelty > 0.08f));
        // Breathy H/S/F onsets are broadband but differ from the learned fan
        // profile in both the presence and sibilance bands.
        const auto broadbandBreathyVoicePreview
            = profile == CleanupProfile::natural
            && inputRms > decisionNoiseFloorRms * 1.02f
            && inputRms < 0.060f
            && (musicBroadbandOnsetHoldSamples > 0
                || musicSpectralNovelty > 0.05f
                || levelRiseDb > 0.15f)
            && fastOnsetPresenceRatio > 0.140f
            && fastOnsetEssRatio > 0.080f;
        const auto tonalVoicePreview = profile == CleanupProfile::natural
            && inputRms > decisionNoiseFloorRms * 1.08f
            && fastInputRms > sustainedInputRms * 1.10f
            && voicedTonalEvidence > 0.040f
            && sustainedPresenceRatio > 0.145f
            && musicPitchPeriodicity > 0.42f;
        const auto sustainedTonalVoice = profile == CleanupProfile::natural
            && ! stationaryTonalNoiseShape
            && inputRms > decisionNoiseFloorRms * 1.35f
            && sustainedPresenceRatio > 0.130f
            && musicPitchPeriodicity > 0.54f
            && (musicSpectralNovelty > 0.08f
                || fastInputRms > sustainedInputRms * 1.08f);
        const auto rawMusicVoicePreview = stationaryDeparturePreview
            || musicFastBreathPreviewBlock
            || musicVoicePreviewHoldSamples > 0
            || tonalVoicePreview
            || unvoicedVoicePreview
            || sustainedTonalVoice
            || fastProfileVoiceOnset
            || broadbandBreathyVoicePreview;
        const auto lowLevelTransition = profile == CleanupProfile::natural
            && inputRms < juce::Decibels::decibelsToGain(-36.0f);
        const auto retainedVoiceState = musicVoiceContextSamples > 0
            || musicVoiceOnsetSamples > 0
            || musicUnvoicedContextSamples > 0
            || tailPreserveSamples > 0
            || speechGateOpen;
        const auto stationaryProfileAvailable = musicStationaryReferenceConfirmed
            && musicStationaryEssReference > 0.0f
            && musicStationaryPresenceReference > 0.0f;
        const auto reliableLowLevelVoiceEvidence
            = (tonalVoicePreview
                && (! stationaryProfileAvailable
                    || fastStationaryProfileDeparture))
            || (unvoicedVoicePreview
                && (! stationaryProfileAvailable
                    || fastStationaryProfileDeparture))
            || musicFastBreathPreviewBlock
            || stationaryProfileDeparture
            || fastProfileVoiceOnset
            || broadbandBreathyVoicePreview
            || (sustainedTonalVoice
                && (! stationaryProfileAvailable
                    || fastStationaryProfileDeparture)
                && musicPitchPeriodicity > 0.58f
                && musicSpectralNovelty > 0.10f);
        const auto lowLevelObservationEligible = lowLevelTransition
            && ! retainedVoiceState
            && musicSpectralNovelty < 0.08f;
        if (lowLevelObservationEligible)
            musicLowLevelObservationSamples = juce::jmin(
                static_cast<int>(sampleRate * 0.60),
                musicLowLevelObservationSamples + samples);
        else
            musicLowLevelObservationSamples = 0;
        const auto stableLowLevelNonSpeech
            = musicLowLevelObservationSamples
                >= static_cast<int>(sampleRate * 0.30);
        const auto stableLowLevelVoiceOverride = musicFastBreathPreviewBlock
            || stationaryProfileDeparture
            || fastProfileVoiceOnset
            || broadbandBreathyVoicePreview;
        const auto lowLevelNonSpeechVeto = lowLevelTransition
            && ! retainedVoiceState
            && (stableLowLevelNonSpeech
                ? ! stableLowLevelVoiceOverride
                : ! reliableLowLevelVoiceEvidence);
        if (profile == CleanupProfile::natural)
        {
            const auto onsetTarget = rawMusicVoicePreview && ! lowLevelNonSpeechVeto
                ? 1.0f
                : 0.0f;
            const auto onsetTimeSeconds = onsetTarget > musicOnsetConfidence
                ? 0.0015f
                : 0.060f;
            const auto onsetSmoothing = 1.0f - std::exp(
                -static_cast<float>(samples)
                / juce::jmax(1.0f,
                             static_cast<float>(sampleRate) * onsetTimeSeconds));
            musicOnsetConfidence += (onsetTarget - musicOnsetConfidence)
                * onsetSmoothing;
            musicVoicePreviewBlock = retainedVoiceState
                || musicOnsetConfidence > 0.08f;
        }
        else
        {
            musicOnsetConfidence = 0.0f;
            musicVoicePreviewBlock = rawMusicVoicePreview;
        }
        musicLowLevelVetoDebug = lowLevelNonSpeechVeto;
        const auto candidateEvidence = ! lowLevelNonSpeechVeto
            && (musicFastBreathPreviewBlock
                || tonalVoicePreview
                || unvoicedVoicePreview
                || sustainedTonalVoice
                || stationaryProfileDeparture
                || fastProfileVoiceOnset
                || broadbandBreathyVoicePreview);
        if (candidateEvidence)
            musicVoiceCandidateSamples = juce::jmin(
                static_cast<int>(sampleRate * 0.160),
                musicVoiceCandidateSamples + samples);
        else
            musicVoiceCandidateSamples = juce::jmax(
                0,
                musicVoiceCandidateSamples - samples * 2);
        const auto articulatedVoiceEvidence = musicSpectralNovelty > 0.10f
            || sustainedEssRatio > 0.10f
            || fastInputRms > sustainedInputRms * 1.16f;
        const auto voiceCandidateConfirmed = musicVoiceCandidateSamples
                >= static_cast<int>(sampleRate * 0.120)
            && musicPitchPeriodicity > 0.50f
            && articulatedVoiceEvidence
            && ! lowLevelNonSpeechVeto;
        musicVoiceCandidateDebug = musicVoiceCandidateSamples
            >= static_cast<int>(sampleRate * 0.024);
        musicVoiceConfirmedDebug = voiceCandidateConfirmed;
        musicVoiceCandidateProgressDebug = juce::jlimit(
            0.0f,
            1.0f,
            static_cast<float>(musicVoiceCandidateSamples)
                / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.120f));
        const auto provisionalBreathyOnset
            = broadbandBreathyVoicePreview
            && candidateEvidence
            && ! lowLevelNonSpeechVeto
            && musicVoiceCandidateSamples
                >= static_cast<int>(sampleRate * 0.012);
        // Pre-open after a short causal confirmation window; stable noise never
        // reaches this state, while the first consonant no longer waits 120 ms.
        if (provisionalBreathyOnset)
            musicVoiceOnsetSamples = juce::jmax(
                musicVoiceOnsetSamples,
                static_cast<int>(sampleRate * 0.180));
        const auto voicedRecoveryDuringBroadbandHold = usesVoiceNoiseShapeDecision
            && musicBroadbandOnsetHoldSamples > 0
            && inputRms > decisionNoiseFloorRms * 1.08f
            && (voiceCandidateConfirmed || provisionalBreathyOnset);
        if (voicedRecoveryDuringBroadbandHold)
        {
            musicBroadbandOnsetHoldSamples = 0;
            musicUnvoicedCooldownSamples = 0;
            musicVoiceOnsetSamples = static_cast<int>(sampleRate * 0.180);
        }

        const auto voiceOnsetLevelQualified = inputRms > decisionNoiseFloorRms
            * (profile == CleanupProfile::natural ? 1.20f : 1.75f);
        voiceShapeOnsetEvidence = (musicBroadbandOnsetHoldSamples <= 0
                || voicedRecoveryDuringBroadbandHold)
            && voiceOnsetLevelQualified
            && voiceCandidateConfirmed;
        if (voiceShapeOnsetEvidence)
        {
            musicStationaryTonalSamples = 0;
            stationaryTonalNoiseShape = false;
            musicStationaryNoiseDebug = false;
        }
        if ((musicBroadbandOnsetHoldSamples <= 0 || voicedRecoveryDuringBroadbandHold)
            && musicUnvoicedCooldownSamples <= 0
            && voiceShapeOnsetEvidence
            && unvoicedVoicePreview
            && levelRiseDb > 0.15f
            && levelRiseDb < 10.0f
            && inputRms > decisionNoiseFloorRms * 1.06f
            && inputRms < 0.120f)
        {
            musicUnvoicedContextSamples = static_cast<int>(sampleRate * 0.680);
            musicUnvoicedCooldownSamples = static_cast<int>(sampleRate * 0.650);
        }
        else
        {
            musicUnvoicedContextSamples = juce::jmax(0, musicUnvoicedContextSamples - samples);
        }

        const auto unprotectedNovelty = musicSpectralNovelty > 0.30f
            && musicUnvoicedContextSamples <= 0
            && musicVoiceContextSamples <= 0
            && musicVoiceOnsetSamples <= 0
            && musicBroadbandOnsetHoldSamples <= 0;
        if (unprotectedNovelty)
            musicNoveltyPersistenceSamples = juce::jmin(static_cast<int>(sampleRate),
                                                        musicNoveltyPersistenceSamples + samples);
        else
            musicNoveltyPersistenceSamples = 0;

        const auto persistentNoiseShape = (musicDecisionActive || autoDenoiseAmount > 0.42f)
            && musicNoveltyPersistenceSamples > static_cast<int>(sampleRate * 0.240);
        const auto canTrackNoiseShape = (rawSpectralNovelty < 0.16f || persistentNoiseShape)
            && musicUnvoicedContextSamples <= 0
            && musicVoiceContextSamples <= 0
            && inputRms < 0.120f;
        if (canTrackNoiseShape)
        {
            const auto referenceSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                            / juce::jmax(1.0f,
                                                                         static_cast<float>(sampleRate)
                                                                             * (persistentNoiseShape
                                                                                 ? 0.180f
                                                                                 : 0.800f)));
            musicNoiseRoughnessReference += (musicRoughnessEnvelope - musicNoiseRoughnessReference)
                * referenceSmoothing;
        }
        musicPreviousInputRms = inputRms;
    }
    else
    {
        musicRoughnessEnvelope = 0.0f;
        musicNoiseRoughnessReference = 0.0f;
        musicTonalFullPower = 0.0f;
        musicTonalDeltaPower = 0.0f;
        musicPresenceBandPower = 0.0f;
        musicSpectralNovelty = 0.0f;
        musicPreviousInputRms = 0.001f;
        musicUnvoicedContextSamples = 0;
        musicUnvoicedCooldownSamples = 0;
        musicNoveltyPersistenceSamples = 0;
        musicStationaryTonalSamples = 0;
        musicBroadbandOnsetHoldSamples = 0;
    }
    const auto broadNoiseDb = inputRms < 0.030f
            && (profile != CleanupProfile::natural || voicedTonalEvidence < 0.35f)
        ? juce::Decibels::gainToDecibels(juce::jmax(settings.noiseFloorMinRms, inputRms), -120.0f)
        : estimatedNoiseDb;
    const auto rawHighCutNoise = juce::jlimit(0.0f, 1.0f, (broadNoiseDb - -64.0f) / 18.0f);
    const auto streamerLowNoiseHighCutGuard = profile == CleanupProfile::streamer
        ? juce::jlimit(0.0f, 1.0f, (-58.0f - broadNoiseDb) / 12.0f)
        : 0.0f;
    const auto naturalLearnedNoiseEvidence = juce::jlimit(0.0f, 1.0f, (musicNoiseAssist - 0.20f) / 0.50f);
    const auto naturalBroadNoiseEvidence = juce::jlimit(0.0f, 1.0f, (rawHighCutNoise - 0.42f) / 0.50f);
    const auto naturalHighCutEvidence = juce::jmax(naturalLearnedNoiseEvidence, naturalBroadNoiseEvidence)
        * (0.95f + musicExtremeNoiseAssistCore * 0.05f);
    const auto profileHighCutBias = profile == CleanupProfile::streamer
        ? 1.12f * (1.0f - streamerLowNoiseHighCutGuard * 0.35f)
        : profile == CleanupProfile::noiseSafe ? 1.26f
        : 1.00f;
    const auto baseHighCutNoise = profile == CleanupProfile::natural
        ? juce::jlimit(0.0f, 1.0f, rawHighCutNoise * naturalHighCutEvidence)
        : juce::jlimit(0.0f, 1.0f, rawHighCutNoise * profileHighCutBias);
    const auto extremeAbsoluteHighCutEvidence = juce::jlimit(0.0f, 1.0f, (broadNoiseDb - -40.0f) / 6.0f);
    const auto targetHighCutNoise = baseHighCutNoise
        * (0.72f + extremeAbsoluteHighCutEvidence * 0.28f);
    const auto highCutTimeSeconds = targetHighCutNoise > adaptiveHighCutNoiseAmount
        ? (profile == CleanupProfile::natural ? 1.10f : 0.95f)
        : 6.5f;
    const auto highCutSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                 / juce::jmax(1.0f, static_cast<float>(sampleRate) * highCutTimeSeconds));
    adaptiveHighCutNoiseAmount += (targetHighCutNoise - adaptiveHighCutNoiseAmount) * highCutSmoothing;
    constexpr auto minimumHighCutHz = 14500.0f;
    constexpr auto maximumHighCutHz = 16500.0f;
    constexpr auto highCutRangeHz = maximumHighCutHz - minimumHighCutHz;
    const auto targetHighCutHz = profile == CleanupProfile::streamer
        ? 16000.0f
        : maximumHighCutHz - adaptiveHighCutNoiseAmount * highCutRangeHz;
    const auto cutoffTimeSeconds = profile == CleanupProfile::streamer ? 0.35f : 0.75f;
    const auto cutoffSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                / juce::jmax(1.0f,
                                                             static_cast<float>(sampleRate)
                                                                 * cutoffTimeSeconds));
    adaptiveHighCutHz += (juce::jlimit(minimumHighCutHz,
                                       maximumHighCutHz,
                                       targetHighCutHz) - adaptiveHighCutHz) * cutoffSmoothing;

    const auto highNoiseLiftDb = settings.highNoiseThresholdLiftDb > 0.0f
        ? juce::jlimit(0.0f,
                       settings.highNoiseThresholdLiftDb + 1.4f,
                       musicNoiseAssist * settings.highNoiseThresholdLiftDb + musicExtremeNoiseAssistCore * 1.4f)
        : 0.0f;
    const auto adaptiveThresholdDb = juce::jlimit(settings.minThresholdDb,
                                                 settings.maxThresholdDb,
                                                 estimatedNoiseDb + settings.thresholdOffsetDb + highNoiseLiftDb);
    const auto adaptiveThresholdRms = juce::Decibels::decibelsToGain(adaptiveThresholdDb);
    const auto decisionNoiseFloorMaxRms = profile == CleanupProfile::natural
        ? 0.090f
        : settings.noiseFloorMaxRms;
    const auto adaptiveOpenRmsForBlock = juce::jlimit(settings.noiseFloorMinRms * 2.0f,
                                                     decisionNoiseFloorMaxRms,
                                                     juce::jmax(adaptiveThresholdRms,
                                                                decisionNoiseFloorRms * 2.2f
                                                                    + inputRms * 0.025f));
    const auto voicePresence = juce::jlimit(0.0f,
                                           1.0f,
                                           (inputRms - decisionNoiseFloorRms)
                                               / juce::jmax(settings.noiseFloorMinRms * 4.0f,
                                                            adaptiveOpenRmsForBlock
                                                                - decisionNoiseFloorRms));
    const auto articulatedRetainedOnset = musicVoiceOnsetSamples > 0
        && (musicSpectralNovelty > 0.10f
            || sustainedEssRatio > 0.10f
            || blockPresenceRatio > 0.135f);
    const auto retainedSpeechContext = musicVoiceContextSamples > 0
        || musicUnvoicedContextSamples > 0
        || articulatedRetainedOnset;
    const auto naturalVoiceFeatureQualified = profile != CleanupProfile::natural
        || retainedSpeechContext
        || voiceShapeOnsetEvidence;
    const auto profileAllowsTonalEvidence = ! stationaryTonalNoiseShape
        && naturalVoiceFeatureQualified;
    const auto tonalSpeechEvidence = usesVoiceNoiseShapeDecision && profileAllowsTonalEvidence
        ? juce::jlimit(0.0f, 1.0f, (voicedTonalEvidence - 0.008f) / 0.060f)
        : (usesVoiceNoiseShapeDecision ? 0.0f : 1.0f);
    const auto retainedSpeechEvidence = usesVoiceNoiseShapeDecision
            && retainedSpeechContext
        ? (profile == CleanupProfile::natural ? 0.88f : 0.94f)
        : 0.0f;
    const auto featureQualifiedVoicePresence = voicePresence
        * juce::jmax(tonalSpeechEvidence, retainedSpeechEvidence);
    const auto continuousVoicePresence = profile == CleanupProfile::natural
        ? juce::jmax(featureQualifiedVoicePresence,
                     musicOnsetConfidence * 0.97f)
        : featureQualifiedVoicePresence;
    musicSpeechProbabilityDebug = continuousVoicePresence;
    updateV2Hooks(profile,
                  inputRms,
                  estimatedNoiseDb,
                  continuousVoicePresence,
                  adaptiveThresholdDb,
                  musicExtremeNoiseAssist,
                  samples);
    const auto blockNoiseDb = juce::Decibels::gainToDecibels(juce::jmax(settings.noiseFloorMinRms, inputRms), -120.0f);
    const auto noiseAboveFloor = juce::jlimit(0.0f, 1.0f, (blockNoiseDb - estimatedNoiseDb - 1.5f) / 18.0f);
    const auto absoluteStreamerNoise = juce::jlimit(0.0f, 1.0f, (broadNoiseDb - -62.0f) / 15.0f);
    const auto absoluteMusicNoise = juce::jlimit(0.0f, 1.0f, (broadNoiseDb - -46.0f) / 11.0f);
    const auto streamerAbsoluteNoiseGate = juce::jlimit(0.0f, 1.0f, (broadNoiseDb - -64.0f) / 14.0f);
    const auto instantNonVoice = juce::jlimit(0.0f, 1.0f, 1.0f - voicePresence);
    const auto nonVoiceConfidence = juce::jlimit(0.0f, 1.0f, 1.0f - v2Hooks.dryVoiceConfidence * 0.82f);
    const auto streamerAutoTarget = juce::jlimit(0.0f,
                                                 1.0f,
                                                 v2Hooks.backgroundNoiseConfidence * streamerAbsoluteNoiseGate * 0.90f
                                                     + noiseAboveFloor * nonVoiceConfidence * streamerAbsoluteNoiseGate * 0.74f
                                                     + absoluteStreamerNoise * (0.42f + instantNonVoice * 0.78f) * (0.30f + nonVoiceConfidence * 0.70f));
    const auto musicAutoTarget = juce::jlimit(0.0f,
                                              1.0f,
                                              v2Hooks.musicExtremeNoisePotential * 0.58f
                                                  + v2Hooks.musicSmoothCurveAmount * 0.32f
                                                  + musicExtremeNoiseAssistCore * nonVoiceConfidence * 0.26f
                                                  + absoluteMusicNoise * instantNonVoice * 0.24f);
    if (profile == CleanupProfile::natural)
    {
        const auto rawMusicDecision = juce::jlimit(0.0f,
                                                  1.0f,
                                                  juce::jmax((musicNoiseAssist - 0.045f) / 0.62f,
                                                             musicExtremeNoiseAssistCore,
                                                             v2Hooks.musicSmoothCurveAmount * 0.74f
                                                                 + absoluteMusicNoise * instantNonVoice * 0.26f));
        const auto decisionTimeSeconds = rawMusicDecision > musicDecisionConfidence ? 0.085f : 2.40f;
        const auto decisionSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                       / juce::jmax(1.0f,
                                                                    static_cast<float>(sampleRate) * decisionTimeSeconds));
        musicDecisionConfidence += (rawMusicDecision - musicDecisionConfidence) * decisionSmoothing;

        constexpr auto decisionOpenThreshold = 0.14f;
        constexpr auto decisionCloseThreshold = 0.065f;
        const auto decisionHoldLength = static_cast<int>(sampleRate * 0.90);
        if (musicDecisionConfidence >= decisionOpenThreshold)
        {
            musicDecisionActive = true;
            musicDecisionHoldSamples = decisionHoldLength;
        }
        else if (musicDecisionActive)
        {
            musicDecisionHoldSamples = juce::jmax(0, musicDecisionHoldSamples - samples);
            if (musicDecisionConfidence < decisionCloseThreshold && musicDecisionHoldSamples <= 0)
                musicDecisionActive = false;
        }

        const auto decisionTarget = musicDecisionActive
            ? juce::jlimit(0.0f, 1.0f, (musicDecisionConfidence - 0.035f) / 0.42f)
            : 0.0f;
        const auto decisionAmountTime = decisionTarget > musicDecisionAmount ? 0.065f : 1.80f;
        const auto decisionAmountSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                             / juce::jmax(1.0f,
                                                                          static_cast<float>(sampleRate)
                                                                              * decisionAmountTime));
        musicDecisionAmount += (decisionTarget - musicDecisionAmount) * decisionAmountSmoothing;
    }
    else
    {
        musicDecisionConfidence = 0.0f;
        musicDecisionAmount = 0.0f;
        musicDecisionHoldSamples = 0;
        musicDecisionActive = false;
    }

    const auto persistentMusicNoiseTarget = musicDecisionAmount
        * (0.10f + musicNoiseAssist * 0.18f + musicExtremeNoiseAssistCore * 0.34f);
    const auto stableMusicAutoTarget = juce::jlimit(0.0f,
                                                   0.82f,
                                                   juce::jmax(musicAutoTarget,
                                                              persistentMusicNoiseTarget));
    const auto targetAutoDenoise = profile == CleanupProfile::natural
        ? stableMusicAutoTarget
        : (profile == CleanupProfile::lowLatency ? streamerAutoTarget * 0.62f : streamerAutoTarget);
    const auto autoRiseSeconds = profile == CleanupProfile::natural ? 0.26f : 0.260f;
    const auto autoFallSeconds = profile == CleanupProfile::natural
        ? 2.80f
        : 0.32f;
    const auto autoTimeSeconds = targetAutoDenoise > autoDenoiseAmount ? autoRiseSeconds : autoFallSeconds;
    const auto autoSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                               / juce::jmax(1.0f, static_cast<float>(sampleRate) * autoTimeSeconds));
    autoDenoiseAmount += (targetAutoDenoise - autoDenoiseAmount) * autoSmoothing;
    const auto voiceProtection = juce::jlimit(0.0f, 1.0f, voicePresence * 0.55f + v2Hooks.dryVoiceConfidence * 0.45f);
    const auto streamerLowNoiseProtection = profile == CleanupProfile::streamer
        ? juce::jlimit(0.0f, 1.0f, (0.34f - autoDenoiseAmount) / 0.34f)
            * juce::jlimit(0.0f, 1.0f, (0.72f - v2Hooks.backgroundNoiseConfidence) / 0.72f)
            * juce::jlimit(0.0f, 1.0f, voiceProtection * 1.15f)
        : 0.0f;
    const auto naturalLowNoiseAirRelease = profile == CleanupProfile::natural
        ? juce::jlimit(0.0f, 1.0f, (0.26f - autoDenoiseAmount) / 0.26f)
            * juce::jlimit(0.0f, 1.0f, (0.16f - musicExtremeNoiseAssistCore) / 0.16f)
            * juce::jlimit(0.0f, 1.0f, voiceProtection * 1.26f)
        : 0.0f;
    const auto detailAutoLift = profile == CleanupProfile::natural
        ? autoDenoiseAmount * (1.0f - voiceProtection) * 0.08f
        : autoDenoiseAmount * (1.0f - voiceProtection * 0.72f) * 0.18f * (1.0f - streamerLowNoiseProtection * 0.45f);
    const auto effectiveDetailReduction = juce::jlimit(0.0f,
                                                       0.48f,
                                                       maxDownwardDetailReduction + detailAutoLift + musicNoiseAssist * 0.08f + musicExtremeNoiseAssistCore * 0.05f);
    const auto blockTransientProtection = juce::jlimit(0.0f, 0.92f, (essRatio - 0.12f) / 0.28f)
        * juce::jlimit(0.0f,
                       1.0f,
                       (inputRms - estimatedNoiseFloor * 1.08f)
                           / juce::jmax(settings.noiseFloorMinRms * 2.4f, adaptiveOpenRmsForBlock * 0.82f));
    const auto confirmedVoicedMusicBlock = usesVoiceNoiseShapeDecision
        && ! stationaryTonalNoiseShape
        && v2Hooks.dryVoiceConfidence > 0.30f
        && voicedTonalEvidence > 0.035f
        && naturalVoiceFeatureQualified
        && inputRms > (profile == CleanupProfile::natural
            ? decisionNoiseFloorRms * 1.45f
            : adaptiveOpenRmsForBlock * 1.05f);
    const auto contextualUnvoicedOnset = musicUnvoicedContextSamples > 0
        && (musicSpectralNovelty > 0.12f
            || essRatio > 0.16f
            || blockTransientProtection > 0.18f);
    const auto freshVoiceOnsetEvidence = confirmedVoicedMusicBlock
        || voiceShapeOnsetEvidence
        || contextualUnvoicedOnset;
    const auto immediateNaturalVoiceCore = profile == CleanupProfile::natural
        && inputRms > juce::jmax(0.035f, decisionNoiseFloorRms * 1.45f)
        && musicPitchPeriodicity > 0.55f
        && essRatio < 0.14f;
    const auto musicVoiceOnsetBlock = usesVoiceNoiseShapeDecision
        && ! stationaryTonalNoiseShape
        && naturalVoiceFeatureQualified
        && freshVoiceOnsetEvidence
        && voicePresence > (profile == CleanupProfile::natural ? 0.28f : 0.38f)
        && inputRms > decisionNoiseFloorRms
            * (profile == CleanupProfile::natural ? 1.12f : 1.28f);
    const auto profiledMusicBreathDeparture = profile == CleanupProfile::natural
        && musicVoicePreviewHoldSamples > 0
        && essRatio > 0.20f
        && blockPresenceRatio > 0.14f
        && musicSpectralNovelty > 0.12f
        && inputRms > decisionNoiseFloorRms * 1.04f
        && inputRms < 0.025f;
    const auto immediateMusicBreathOnset = profile == CleanupProfile::natural
        && ! stationaryTonalNoiseShape
        && inputRms > decisionNoiseFloorRms * 1.06f
        && ((musicUnvoicedContextSamples > 0
                && (musicSpectralNovelty > 0.18f || essRatio > 0.18f))
            || profiledMusicBreathDeparture);
    if (musicVoiceOnsetBlock || immediateMusicBreathOnset)
        musicVoiceOnsetSamples = static_cast<int>(sampleRate * 0.220);

    const auto featureConfirmedMusicNoiseBlock = profile == CleanupProfile::natural
        && (stationaryTonalNoiseShape
            || (musicDecisionActive
                && musicDecisionAmount > 0.18f
                && v2Hooks.dryVoiceConfidence < 0.24f
                && voicedTonalEvidence < 0.035f
                && musicSpectralNovelty < 0.30f))
        && musicVoiceContextSamples <= 0
        && musicVoiceOnsetSamples <= 0
        && musicUnvoicedContextSamples <= 0;
    const auto stationaryStreamerNoiseShape = profile != CleanupProfile::natural
        && musicBroadbandOnsetHoldSamples <= 0
        && musicSpectralNovelty < 0.30f
        && (stationaryTonalNoiseShape || streamerStationaryReferenceMatch);
    const auto streamerQuietVoiceDeparture = profile != CleanupProfile::natural
        && musicStationaryReferenceConfirmed
        && inputRms < 0.020f
        && ((musicSpectralNovelty > 0.18f
                && essRatio > 0.14f
                && blockPresenceRatio > 0.16f)
            || (musicPitchPeriodicity > 0.55f
                && musicSpectralNovelty > 0.08f
                && blockPresenceRatio
                    > musicStationaryPresenceReference + 0.035f));
    const auto streamerLowLevelStationaryBurst = profile != CleanupProfile::natural
        && musicStationaryReferenceConfirmed
        && inputRms < 0.025f
        && ! streamerQuietVoiceDeparture;
    const auto streamerNoiseContextClear = (musicUnvoicedContextSamples <= 0
            && musicVoiceOnsetSamples <= 0
            && musicVoiceContextSamples <= 0)
        || streamerStationaryReferenceMatch;
    const auto featureConfirmedStreamerNoiseBlock = streamerLowLevelStationaryBurst
        || (((profile == CleanupProfile::streamer
                || profile == CleanupProfile::noiseSafe)
            && autoDenoiseAmount > 0.20f
            && v2Hooks.dryVoiceConfidence < 0.28f
            && (voicedTonalEvidence < 0.035f || stationaryStreamerNoiseShape)
            && streamerNoiseContextClear
            && inputRms < 0.050f));
    if (profile != CleanupProfile::natural)
    {
        const auto voicedCandidateShape = musicPitchPeriodicity > 0.42f
            && sustainedPresenceRatio < 0.34f
            && sustainedEssRatio < 0.20f;
        const auto presenceDeparture = sustainedPresenceRatio
            - musicStationaryPresenceReference;
        const auto essDeparture = sustainedEssRatio
            - musicStationaryEssReference;
        const auto referenceReady = musicStationaryPresenceReference > 0.0f
            && musicStationaryEssReference > 0.0f;
        const auto levelDepartureForCandidate
            = streamerStationaryRmsReference > settings.noiseFloorMinRms
            && sustainedInputRms > streamerStationaryRmsReference * 1.65f;
        const auto streamerReturnedToNoiseFloor
            = streamerStationaryRmsReference > settings.noiseFloorMinRms
            && sustainedInputRms <= streamerStationaryRmsReference * 1.10f;
        const auto referenceDepartureForCandidate = ! referenceReady
            || levelDepartureForCandidate
            || presenceDeparture
                > juce::jmax(0.018f,
                             musicStationaryPresenceReference * 0.14f)
            || (presenceDeparture > 0.008f
                && essDeparture
                    > juce::jmax(0.006f,
                                 musicStationaryEssReference * 0.12f));
        const auto unvoicedCandidateShape = presenceDeparture > 0.008f
            && essDeparture
                > juce::jmax(0.006f,
                             musicStationaryEssReference * 0.12f)
            && sustainedPresenceRatio < 0.36f;
        const auto stationaryCandidateBlocked = (stationaryTonalNoiseShape
                || streamerStationaryReferenceMatch
                || streamerStableReferenceMatch)
            && ! referenceDepartureForCandidate
            && ! streamerQuietVoiceDeparture;
        const auto fastCandidateEvidence = inputRms > decisionNoiseFloorRms * 1.015f
            && ! stationaryCandidateBlocked
            && referenceDepartureForCandidate
            && (voicedCandidateShape || unvoicedCandidateShape);
        const auto confirmationLevelQualified = sustainedInputRms
            > decisionNoiseFloorRms * 1.30f;
        const auto candidateContinuation = streamerVoiceCandidateSamples > 0
            && confirmationLevelQualified
            && ! streamerStableReferenceMatch;
        const auto candidateActiveEvidence = fastCandidateEvidence
            || candidateContinuation;
        streamerVoiceCandidateEvidenceDebug = candidateActiveEvidence;
        const auto candidateTarget = candidateActiveEvidence ? 1.0f : 0.0f;
        const auto candidateSeconds = candidateTarget > streamerVoiceCandidateAmount
            ? 0.0010f
            : (streamerNoiseConfidenceAmount > 0.65f ? 0.006f : 0.060f);
        const auto candidateSmoothing = 1.0f - std::exp(
            -static_cast<float>(samples)
            / juce::jmax(1.0f,
                         static_cast<float>(sampleRate) * candidateSeconds));
        streamerVoiceCandidateAmount += (candidateTarget - streamerVoiceCandidateAmount)
            * candidateSmoothing;

        if (candidateActiveEvidence)
            streamerVoiceCandidateSamples = juce::jmin(
                static_cast<int>(sampleRate * 0.060),
                streamerVoiceCandidateSamples + samples);
        else
            streamerVoiceCandidateSamples = juce::jmax(
                0,
                streamerVoiceCandidateSamples - juce::jmax(1, samples / 4));

        if (streamerVoiceCandidateSamples >= static_cast<int>(sampleRate * 0.008))
        {
            streamerVoiceConfirmed = true;
            streamerVoiceHoldSamples = static_cast<int>(sampleRate * 2.000);
        }
        else if (streamerVoiceConfirmed)
        {
            if (streamerStableReferenceMatch
                && streamerReturnedToNoiseFloor
                && ! candidateActiveEvidence)
            {
                streamerVoiceHoldSamples = 0;
                streamerVoiceConfirmed = false;
            }
            else
            {
                streamerVoiceHoldSamples = juce::jmax(
                    0,
                    streamerVoiceHoldSamples - samples);
                if (streamerVoiceHoldSamples <= 0)
                    streamerVoiceConfirmed = false;
            }
        }

        const auto confirmedTarget = streamerVoiceConfirmed ? 1.0f : 0.0f;
        const auto confirmedSeconds = confirmedTarget > streamerVoiceConfirmedAmount
            ? 0.012f
            : ((streamerStableReferenceMatch
                && streamerReturnedToNoiseFloor
                && ! candidateActiveEvidence)
                ? 0.120f
                : 1.500f);
        const auto confirmedSmoothing = 1.0f - std::exp(
            -static_cast<float>(samples)
            / juce::jmax(1.0f,
                         static_cast<float>(sampleRate) * confirmedSeconds));
        streamerVoiceConfirmedAmount += (confirmedTarget - streamerVoiceConfirmedAmount)
            * confirmedSmoothing;

        const auto noiseTarget = streamerStableReferenceMatch
            ? 1.0f
            : ((featureConfirmedStreamerNoiseBlock
                    || stationaryTonalNoiseShape
                    || streamerStationaryReferenceMatch)
                && streamerVoiceCandidateAmount < 0.20f
                && streamerVoiceConfirmedAmount < 0.20f)
            ? 1.0f
            : 0.0f;
        const auto noiseSeconds = noiseTarget > streamerNoiseConfidenceAmount
            ? 0.055f
            : 0.650f;
        const auto noiseSmoothing = 1.0f - std::exp(
            -static_cast<float>(samples)
            / juce::jmax(1.0f,
                         static_cast<float>(sampleRate) * noiseSeconds));
        streamerNoiseConfidenceAmount += (noiseTarget - streamerNoiseConfidenceAmount)
            * noiseSmoothing;
        if (streamerNoiseConfidenceAmount > 0.80f
            && (streamerStableReferenceMatch
                || (streamerVoiceCandidateAmount < 0.10f
                    && streamerVoiceConfirmedAmount < 0.10f)))
        {
            const auto referenceSmoothing = 1.0f - std::exp(
                -static_cast<float>(samples)
                / juce::jmax(1.0f,
                             static_cast<float>(sampleRate) * 1.80f));
            musicStationaryEssReference += (sustainedEssRatio
                                            - musicStationaryEssReference)
                * referenceSmoothing;
            musicStationaryPresenceReference += (sustainedPresenceRatio
                                                 - musicStationaryPresenceReference)
                * referenceSmoothing;
            const auto rmsReferenceTimeSeconds
                = streamerVoiceCandidateAmount > 0.10f
                    || streamerVoiceConfirmedAmount > 0.10f
                ? 8.0f
                : 1.80f;
            const auto rmsReferenceSmoothing = 1.0f - std::exp(
                -static_cast<float>(samples)
                / juce::jmax(1.0f,
                             static_cast<float>(sampleRate)
                                 * rmsReferenceTimeSeconds));
            streamerStationaryRmsReference += (sustainedInputRms
                                               - streamerStationaryRmsReference)
                * rmsReferenceSmoothing;
        }
    }
    else
    {
        streamerVoiceCandidateAmount = 0.0f;
        streamerVoiceConfirmedAmount = 0.0f;
        streamerNoiseConfidenceAmount = 0.0f;
        streamerVoiceCandidateSamples = 0;
        streamerVoiceHoldSamples = 0;
        streamerVoiceConfirmed = false;
        streamerVoiceCandidateEvidenceDebug = false;
    }
    if (profile == CleanupProfile::natural)
    {
        const auto transientVoiceProtection = ! stationaryTonalNoiseShape
            && blockTransientProtection > 0.30f
            && inputRms > decisionNoiseFloorRms * 1.10f
            && essRatio > 0.20f
            && sustainedPresenceRatio > 0.12f
            && (musicFastBreathPreviewBlock
                || musicVoicePreviewHoldSamples > 0
                || musicVoiceContextSamples > 0
                || musicVoiceOnsetSamples > 0
                || musicUnvoicedContextSamples > 0);
        const auto candidateProtection = 0.965f
            + juce::jlimit(0.0f, 1.0f, musicOnsetConfidence) * 0.020f;
        const auto speechProtectionTarget = stationaryTonalNoiseShape
                && musicVoiceCandidateSamples
                    < static_cast<int>(sampleRate * 0.024)
            ? 0.0f
            : ((musicVoiceOnsetBlock || immediateMusicBreathOnset
                    || immediateNaturalVoiceCore)
                ? 1.0f
                : (confirmedVoicedMusicBlock
                    ? 0.985f
                    : ((musicVoiceContextSamples > 0 || musicUnvoicedContextSamples > 0)
                        ? 0.965f
                        : (transientVoiceProtection
                            ? juce::jmax(0.72f, candidateProtection)
                            : (musicVoicePreviewBlock ? candidateProtection : 0.0f)))));
        const auto protectionTimeSeconds = speechProtectionTarget > musicSpeechProtectionAmount
            ? ((musicVoiceOnsetBlock || immediateMusicBreathOnset
                    || immediateNaturalVoiceCore)
                ? 0.0015f
                : (musicVoicePreviewBlock ? 0.0025f : 0.010f))
            : (stationaryTonalNoiseShape
                ? 0.140f
                : ((musicSpeechProtectionAmount < 0.85f
                    && musicVoiceContextSamples <= 0
                    && musicUnvoicedContextSamples <= 0)
                ? 0.80f
                : 1.30f));
        const auto protectionSmoothing = 1.0f - std::exp(
            -static_cast<float>(samples)
            / juce::jmax(1.0f,
                         static_cast<float>(sampleRate) * protectionTimeSeconds));
        musicSpeechProtectionAmount += (speechProtectionTarget - musicSpeechProtectionAmount)
            * protectionSmoothing;
        if (musicOnsetConfidence > 0.08f)
            musicSpeechProtectionAmount = juce::jmax(
                musicSpeechProtectionAmount,
                0.965f);
        if (musicVoiceOnsetBlock || immediateMusicBreathOnset
            || immediateNaturalVoiceCore)
            musicSpeechProtectionAmount = juce::jmax(musicSpeechProtectionAmount, 0.99f);
    }
    else
    {
        musicSpeechProtectionAmount = 0.0f;
    }

    const auto tubeVoiceProtection = confirmedVoicedMusicBlock
        || musicVoiceOnsetBlock
        || immediateNaturalVoiceCore
        || musicVoiceContextSamples > 0
        || musicUnvoicedContextSamples > 0
        || musicSpeechProtectionAmount > 0.70f
        || (blockTransientProtection > 0.35f
            && voicePresence > 0.45f
            && (v2Hooks.dryVoiceConfidence > 0.40f || voicedTonalEvidence > 0.035f));
    const auto rawResidualNoiseEvidence = profile == CleanupProfile::natural && ! tubeVoiceProtection
        ? musicDecisionAmount
            * (0.58f + musicNoiseAssist * 0.24f + musicExtremeNoiseAssistCore * 0.18f)
        : 0.0f;
    auto residualNoiseTarget = juce::jlimit(0.0f,
                                            1.0f,
                                            (rawResidualNoiseEvidence - 0.12f) / 0.48f);
    residualNoiseTarget = residualNoiseTarget * residualNoiseTarget
        * (3.0f - 2.0f * residualNoiseTarget);
    const auto residualNoiseTime = residualNoiseTarget > musicResidualNoiseConfidence
        ? 0.085f
        : 0.010f;
    const auto residualNoiseSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                        / juce::jmax(1.0f,
                                                                     static_cast<float>(sampleRate)
                                                                         * residualNoiseTime));
    musicResidualNoiseConfidence += (residualNoiseTarget - musicResidualNoiseConfidence)
        * residualNoiseSmoothing;

    const auto transientDetailProtection = blockTransientProtection * (profile == CleanupProfile::natural ? 0.64f : 0.94f);
    const auto protectedDetailReduction = effectiveDetailReduction
        * (1.0f - streamerLowNoiseProtection * 0.12f)
        * (1.0f - naturalLowNoiseAirRelease * 0.38f);
    const auto targetDetailGain = 1.0f - (1.0f - voicePresence) * protectedDetailReduction * (1.0f - transientDetailProtection);
    const auto previousDetailGain = smoothedDetailGain;
    const auto detailTimeSeconds = targetDetailGain < smoothedDetailGain
        ? (profile == CleanupProfile::natural ? 0.105f : 0.090f)
        : (blockTransientProtection > 0.24f
            ? (profile == CleanupProfile::natural ? 0.064f : 0.032f)
            : (naturalLowNoiseAirRelease > 0.35f ? 0.220f : 0.260f));
    const auto smoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                           / juce::jmax(1.0f, static_cast<float>(sampleRate) * detailTimeSeconds));
    smoothedDetailGain += (targetDetailGain - smoothedDetailGain) * smoothing;

    const auto wetAmount = baseWetAmount * (1.0f - naturalLowNoiseAirRelease * 0.34f);
    const auto dryAmount = 1.0f - wetAmount;
    const auto sibilanceSafety = 1.0f - juce::jlimit(0.0f, 1.0f, (essRatio - 0.22f) / 0.50f)
        * maxSibilanceSafetyReduction
        * wetAmount
        * (profile == CleanupProfile::natural ? 0.28f : 1.0f + musicNoiseAssist * 0.09f + musicExtremeNoiseAssistCore * 0.18f);
    double outputSquares = 0.0;

    for (int channel = 0; channel < channels; ++channel)
    {
        auto* out = buffer.getWritePointer(channel);
        for (int sample = 0; sample < samples; ++sample)
        {
            const auto dry = std::isfinite(out[sample]) ? out[sample] : 0.0f;
            const auto ramp = samples > 1 ? static_cast<float>(sample) / static_cast<float>(samples - 1) : 1.0f;
            const auto detailGain = previousDetailGain + (smoothedDetailGain - previousDetailGain) * ramp;
            auto wet = dry * detailGain * sibilanceSafety;
            const auto mixed = dry * dryAmount + wet * wetAmount;
            out[sample] = juce::jlimit(-0.98f, 0.98f, mixed);
            }
    }

    if (static_cast<int>(deEssLowZ.size()) >= channels
        && static_cast<int>(deEssHighZ.size()) >= channels
        && static_cast<int>(deEssBandEnv.size()) >= channels
        && static_cast<int>(deEssFullEnv.size()) >= channels
        && static_cast<int>(deEssGain.size()) >= channels)
    {
        const auto lowCoeff = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 5600.0f / static_cast<float>(sampleRate));
        const auto highCoeff = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 9200.0f / static_cast<float>(sampleRate));
        const auto envAttack = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0018f));
        const auto envRelease = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0035f));
        const auto gainAttack = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0012f));
        const auto gainRelease = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0035f));
        const auto maxDeEssDb = profile == CleanupProfile::natural
            ? 14.90f
            : (profile == CleanupProfile::lowLatency ? 4.60f : 4.0f);
        const auto ratioScale = profile == CleanupProfile::natural ? 0.34f
            : (profile == CleanupProfile::lowLatency ? 0.44f : 0.48f);
        const auto ratioStart = profile == CleanupProfile::lowLatency ? 0.030f : 0.035f;
        const auto bandStart = profile == CleanupProfile::lowLatency ? 0.000020f : 0.000025f;

        for (int channel = 0; channel < channels; ++channel)
        {
            auto* out = buffer.getWritePointer(channel);
            auto lowZ = deEssLowZ[static_cast<std::size_t>(channel)];
            auto highZ = deEssHighZ[static_cast<std::size_t>(channel)];
            auto bandEnv = deEssBandEnv[static_cast<std::size_t>(channel)];
            auto fullEnv = deEssFullEnv[static_cast<std::size_t>(channel)];
            auto gain = deEssGain[static_cast<std::size_t>(channel)];

            for (int sample = 0; sample < samples; ++sample)
            {
                const auto x = std::isfinite(out[sample]) ? out[sample] : 0.0f;
                lowZ += lowCoeff * (x - lowZ);
                highZ += highCoeff * (x - highZ);
                const auto band = highZ - lowZ;
                const auto bandAbs = std::abs(band);
                const auto airAbs = std::abs(x - highZ);
                const auto fullAbs = std::abs(x);

                bandEnv += ((bandAbs > bandEnv) ? envAttack : envRelease) * (bandAbs - bandEnv);
                fullEnv += ((fullAbs > fullEnv) ? envAttack : envRelease) * (fullAbs - fullEnv);

                const auto ratio = bandEnv / juce::jmax(1.0e-5f, fullEnv * ratioScale);
                const auto airProtection = profile == CleanupProfile::natural
                    ? juce::jlimit(0.0f, 0.98f, (airAbs / juce::jmax(1.0e-6f, bandAbs) - 0.12f) / 0.42f)
                    : juce::jlimit(0.0f, 0.95f, (airAbs / juce::jmax(1.0e-6f, bandAbs) - 0.18f) / 0.55f);
                const auto strongEssEvent = profile == CleanupProfile::natural
                    ? juce::jlimit(0.0f, 0.86f, (bandEnv - 0.00135f) / 0.0058f)
                    : juce::jlimit(0.0f, 0.70f, (bandEnv - 0.0016f) / 0.0065f);
                const auto effectiveAirProtection = airProtection * (1.0f - strongEssEvent);
                const auto eventAmount = juce::jlimit(0.0f, 1.0f, (ratio - ratioStart) / 0.22f)
                    * juce::jlimit(0.0f, 1.0f, (bandEnv - bandStart) / 0.0032f)
                    * (1.0f - effectiveAirProtection);
                const auto targetGain = juce::Decibels::decibelsToGain(-eventAmount * maxDeEssDb);
                gain += ((targetGain < gain) ? gainAttack : gainRelease) * (targetGain - gain);
                out[sample] = juce::jlimit(-0.98f, 0.98f, x - band * (1.0f - gain));
            }

            deEssLowZ[static_cast<std::size_t>(channel)] = lowZ;
            deEssHighZ[static_cast<std::size_t>(channel)] = highZ;
            deEssBandEnv[static_cast<std::size_t>(channel)] = bandEnv;
            deEssFullEnv[static_cast<std::size_t>(channel)] = fullEnv;
            deEssGain[static_cast<std::size_t>(channel)] = gain;
        }
    }

    if (! adaptiveHighCutZ1.empty() && ! adaptiveHighCutZ2.empty())
    {
        const auto cutoff = juce::jlimit(minimumHighCutHz,
                                        static_cast<float>(sampleRate * 0.475),
                                        adaptiveHighCutHz);
        const auto onePoleCoeff = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * cutoff / static_cast<float>(sampleRate));
        const auto channelCount = juce::jmin(channels, static_cast<int>(adaptiveHighCutZ1.size()), static_cast<int>(adaptiveHighCutZ2.size()));

        for (int channel = 0; channel < channelCount; ++channel)
        {
            auto* out = buffer.getWritePointer(channel);
            auto z1 = adaptiveHighCutZ1[static_cast<std::size_t>(channel)];
            auto z2 = adaptiveHighCutZ2[static_cast<std::size_t>(channel)];

            for (int sample = 0; sample < samples; ++sample)
            {
                const auto x = std::isfinite(out[sample]) ? out[sample] : 0.0f;
                z1 += onePoleCoeff * (x - z1);
                z2 += onePoleCoeff * (z1 - z2);
                out[sample] = z2;
            }

            adaptiveHighCutZ1[static_cast<std::size_t>(channel)] = z1;
            adaptiveHighCutZ2[static_cast<std::size_t>(channel)] = z2;
        }
    }

    if (profile == CleanupProfile::natural
        && static_cast<int>(musicSpectralLowZ.size()) >= channels
        && static_cast<int>(musicSpectralHighZ.size()) >= channels
        && static_cast<int>(musicSpectralNoiseLowZ.size()) >= channels
        && static_cast<int>(musicSpectralNoiseHighZ.size()) >= channels
        && static_cast<int>(musicSpectralLowGainZ.size()) >= channels
        && static_cast<int>(musicSpectralMidGainZ.size()) >= channels
        && static_cast<int>(musicSpectralHighGainZ.size()) >= channels)
    {
        const auto rawSpectralCleanup = juce::jlimit(0.0f,
                                                    1.0f,
                                                    (musicNoiseAssist - 0.08f) / 0.70f
                                                        + musicExtremeNoiseAssistCore * 0.52f);
        const auto targetSpectralCleanup = musicDecisionActive
            ? rawSpectralCleanup * (0.24f + musicDecisionAmount * 0.76f)
            : 0.0f;
        const auto spectralTimeSeconds = targetSpectralCleanup > musicSpectralCleanupAmount ? 0.160f : 0.680f;
        const auto spectralSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                       / juce::jmax(1.0f, static_cast<float>(sampleRate) * spectralTimeSeconds));
        musicSpectralCleanupAmount += (targetSpectralCleanup - musicSpectralCleanupAmount) * spectralSmoothing;

        const auto lowCoeff = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 260.0f / static_cast<float>(sampleRate));
        const auto highCoeff = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 3600.0f / static_cast<float>(sampleRate));
        const auto noiseTrackCoeff = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.060f));
        const auto noiseClearCoeff = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.380f));
        const auto musicDenoiseFloor = 0.72f - musicExtremeNoiseAssistCore * 0.04f;
        const auto activeVocalReduction = 0.015f + musicExtremeNoiseAssistCore * 0.010f;
        const auto breathReduction = 0.045f + musicExtremeNoiseAssistCore * 0.020f;
        const auto nonVocalReduction = 0.78f + autoDenoiseAmount * 0.18f + musicExtremeNoiseAssistCore * 0.20f;
        const auto uncertainReduction = 0.20f + musicExtremeNoiseAssistCore * 0.08f;
        const auto learnedNoiseDominance = v2Hooks.dryVoiceConfidence < 0.48f
            && v2Hooks.backgroundNoiseConfidence > 0.28f;
        const auto noiseDominantMusicBlock = musicDecisionActive
            && musicDecisionAmount > 0.42f
            && musicNoiseAssist > 0.30f
            && musicSpeechProtectionAmount < 0.85f
            && ! confirmedVoicedMusicBlock
            && musicVoiceContextSamples <= 0
            && musicVoiceOnsetSamples <= 0
            && (featureConfirmedMusicNoiseBlock
                || (voicePresence < 0.40f && blockTransientProtection < 0.24f)
                || learnedNoiseDominance);
        const auto detectedBlockSpeechProtection = musicVoiceOnsetSamples > 0
            ? 0.90f
            : (inputRms > adaptiveOpenRmsForBlock * 1.20f
                ? juce::jlimit(0.0f, 0.94f, voicePresence * 0.94f)
                    * (1.0f - musicExtremeNoiseAssistCore * 0.25f)
                    * (noiseDominantMusicBlock ? 0.08f : 1.0f)
                : 0.0f);
        const auto blockSpeechProtection = juce::jmax(
            detectedBlockSpeechProtection,
            musicSpeechProtectionAmount * 0.96f);
        const auto blockTailProtection = tailPreserveSamples > 0
            && ! noiseDominantMusicBlock
            && inputRms > estimatedNoiseFloor * 2.4f
            ? juce::jlimit(0.0f, 0.94f, 0.78f + musicNoiseAssist * 0.16f)
            : 0.0f;
        for (int channel = 0; channel < channels; ++channel)
        {
            auto* out = buffer.getWritePointer(channel);
            auto lowZ = musicSpectralLowZ[static_cast<std::size_t>(channel)];
            auto highZ = musicSpectralHighZ[static_cast<std::size_t>(channel)];
            auto noiseLowZ = musicSpectralNoiseLowZ[static_cast<std::size_t>(channel)];
            auto noiseHighZ = musicSpectralNoiseHighZ[static_cast<std::size_t>(channel)];
            auto lowGainZ = musicSpectralLowGainZ[static_cast<std::size_t>(channel)];
            auto midGainZ = musicSpectralMidGainZ[static_cast<std::size_t>(channel)];
            auto highGainZ = musicSpectralHighGainZ[static_cast<std::size_t>(channel)];
            const auto spectralGainReduceCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * settings.spectralReduceSeconds));
            // Keep candidate recovery continuous instead of switching from the
            // 205 ms noise path directly to the 12 ms confirmed-voice path.
            const auto previewRestoreSeconds = 0.060f
                - juce::jlimit(0.0f, 1.0f, musicOnsetConfidence) * 0.040f;
            const auto spectralRestoreSeconds = musicVoiceOnsetSamples > 0
                ? 0.012f
                : (musicVoicePreviewBlock
                    ? previewRestoreSeconds
                    : settings.spectralRestoreSeconds);
            const auto spectralGainRestoreCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * spectralRestoreSeconds));

            for (int sample = 0; sample < samples; ++sample)
            {
                const auto x = std::isfinite(out[sample]) ? out[sample] : 0.0f;
                lowZ += lowCoeff * (x - lowZ);
                highZ += highCoeff * (x - highZ);

                const auto low = lowZ;
                const auto high = x - highZ;
                const auto mid = x - low - high;
                const auto absLow = std::abs(low);
                const auto absHigh = std::abs(high);

                const auto noiseCoeffForSample = musicSpectralCleanupAmount > 0.12f ? noiseTrackCoeff : noiseClearCoeff;
                noiseLowZ += noiseCoeffForSample * (absLow - noiseLowZ);
                noiseHighZ += noiseCoeffForSample * (absHigh - noiseHighZ);

                const auto sampleEnergy = std::abs(x);
                const auto localNoise = juce::jmax(decisionNoiseFloorRms + (noiseLowZ + noiseHighZ) * 0.42f,
                                                   inputRms * musicExtremeNoiseAssistCore * 0.42f);
                const auto localSnr = sampleEnergy / juce::jmax(settings.noiseFloorMinRms, localNoise);
                const auto vocalSnrThreshold = 1.85f + musicExtremeNoiseAssistCore * 0.15f;
                const auto onsetLike = (std::abs(high) > std::abs(mid) * (0.42f + musicExtremeNoiseAssistCore * 0.10f)
                    && localSnr > 0.92f + musicExtremeNoiseAssistCore * 0.10f)
                    || (blockTransientProtection > 0.30f && localSnr > 0.72f);
                const auto breathLike = absHigh > absLow * 1.16f
                    && sampleEnergy < adaptiveOpenRmsForBlock * 1.92f
                    && localSnr > 0.48f;
                const auto vocalLike = localSnr > vocalSnrThreshold || onsetLike;
                const auto tailLike = localSnr > 1.05f && sampleEnergy > decisionNoiseFloorRms * 1.45f;

                const auto protection = juce::jmax(blockSpeechProtection,
                                                   blockTailProtection,
                                                   blockTransientProtection,
                                                   vocalLike ? 1.0f : (breathLike ? 0.76f : (tailLike ? 0.54f : 0.0f)));
                const auto baseReduction = vocalLike
                    ? activeVocalReduction
                    : (breathLike ? breathReduction : (tailLike ? uncertainReduction : nonVocalReduction));
                const auto steadyNoiseLike = ! vocalLike && ! breathLike && ! tailLike && protection < 0.30f;
                const auto highHissLike = steadyNoiseLike
                    && absHigh > absLow * 1.18f
                    && sampleEnergy < adaptiveOpenRmsForBlock * 1.80f;
                const auto spectralStrength = musicSpectralCleanupAmount * juce::jlimit(0.0f, 1.0f, 1.0f - protection * 0.98f);
                const auto lowReduction = steadyNoiseLike
                    ? (0.42f + musicExtremeNoiseAssistCore * 0.10f + autoDenoiseAmount * 0.08f)
                    : baseReduction * 0.10f;
                const auto midReduction = steadyNoiseLike
                    ? (0.08f + musicExtremeNoiseAssistCore * 0.035f)
                    : baseReduction * 0.018f;
                const auto highReduction = highHissLike
                    ? (0.13f + musicExtremeNoiseAssistCore * 0.06f)
                    : (steadyNoiseLike ? 0.045f : baseReduction * 0.012f);
                const auto lowGain = juce::jlimit(musicDenoiseFloor,
                                                  1.0f,
                                                  1.0f - spectralStrength * lowReduction);
                const auto midGain = juce::jlimit(0.88f,
                                                  1.0f,
                                                  1.0f - spectralStrength * midReduction);
                const auto highGain = juce::jlimit(0.90f,
                                                   1.0f,
                                                   1.0f - spectralStrength * highReduction);
                lowGainZ = lowGain + (lowGain < lowGainZ ? spectralGainReduceCoeff : spectralGainRestoreCoeff) * (lowGainZ - lowGain);
                midGainZ = midGain + (midGain < midGainZ ? spectralGainReduceCoeff : spectralGainRestoreCoeff) * (midGainZ - midGain);
                highGainZ = highGain + (highGain < highGainZ ? spectralGainReduceCoeff : spectralGainRestoreCoeff) * (highGainZ - highGain);
                const auto cleaned = low * lowGainZ + mid * midGainZ + high * highGainZ;
                out[sample] = juce::jlimit(-0.98f, 0.98f, cleaned);
            }

            musicSpectralLowZ[static_cast<std::size_t>(channel)] = lowZ;
            musicSpectralHighZ[static_cast<std::size_t>(channel)] = highZ;
            musicSpectralNoiseLowZ[static_cast<std::size_t>(channel)] = noiseLowZ;
            musicSpectralNoiseHighZ[static_cast<std::size_t>(channel)] = noiseHighZ;
            musicSpectralLowGainZ[static_cast<std::size_t>(channel)] = lowGainZ;
            musicSpectralMidGainZ[static_cast<std::size_t>(channel)] = midGainZ;
            musicSpectralHighGainZ[static_cast<std::size_t>(channel)] = highGainZ;
        }
    }

    if (static_cast<int>(lookaheadPower.size()) < samples || static_cast<int>(lookaheadMotion.size()) < samples)
        return;

    for (int sample = 0; sample < samples; ++sample)
    {
        double sampleSquares = 0.0;
        double sampleMotion = 0.0;
        for (int channel = 0; channel < channels; ++channel)
        {
            const auto* out = buffer.getReadPointer(channel);
            const auto x = std::isfinite(out[sample]) ? out[sample] : 0.0f;
            const auto previous = sample > 0 ? (std::isfinite(out[sample - 1]) ? out[sample - 1] : 0.0f) : x;
            sampleSquares += static_cast<double>(x) * x;
            sampleMotion += std::abs(static_cast<double>(x - previous));
        }
        lookaheadPower[static_cast<std::size_t>(sample)] = static_cast<float>(sampleSquares / static_cast<double>(channels));
        lookaheadMotion[static_cast<std::size_t>(sample)] = static_cast<float>(sampleMotion / static_cast<double>(channels));
    }

    lookaheadPrefix[0] = 0.0f;
    lookaheadMotionPrefix[0] = 0.0f;
    for (int sample = 0; sample < samples; ++sample)
    {
        lookaheadPrefix[static_cast<std::size_t>(sample + 1)] = lookaheadPrefix[static_cast<std::size_t>(sample)]
            + lookaheadPower[static_cast<std::size_t>(sample)];
        lookaheadMotionPrefix[static_cast<std::size_t>(sample + 1)] = lookaheadMotionPrefix[static_cast<std::size_t>(sample)]
            + lookaheadMotion[static_cast<std::size_t>(sample)];
    }

    for (int sample = 0; sample < samples; ++sample)
    {
        const auto lookaheadEnd = juce::jmin(samples, sample + lookaheadSamples);
        const auto windowPower = lookaheadPrefix[static_cast<std::size_t>(lookaheadEnd)] - lookaheadPrefix[static_cast<std::size_t>(sample)];
        const auto windowMotion = lookaheadMotionPrefix[static_cast<std::size_t>(lookaheadEnd)] - lookaheadMotionPrefix[static_cast<std::size_t>(sample)];
        auto detector = static_cast<float>(std::sqrt(windowPower / static_cast<float>(juce::jmax(1, lookaheadEnd - sample))));
        if (shortHostBlock)
            detector = juce::jmax(detector, inputRms * 0.92f);
        const auto motion = windowMotion / static_cast<float>(juce::jmax(1, lookaheadEnd - sample));
        const auto shortCoeff = detector > shortSpeechEnvelope ? shortAttackCoeff : shortReleaseCoeff;
        shortSpeechEnvelope = detector + shortCoeff * (shortSpeechEnvelope - detector);
        const auto longCoeff = detector > longSpeechEnvelope ? longAttackCoeff : longReleaseCoeff;
        longSpeechEnvelope = detector + longCoeff * (longSpeechEnvelope - detector);
        motionEnvelope = motion + motionCoeff * (motionEnvelope - motion);

        const auto noiseCoeff = detector > estimatedNoiseFloor ? 0.0008f : 0.0060f;
        const auto noiseLearningAllowed = profile == CleanupProfile::natural
            ? (! speechGateOpen
                && expanderHoldSamples <= 0
                && musicOnsetConfidence <= 0.08f)
            : (streamerNoiseConfidenceAmount > 0.55f
                && streamerVoiceCandidateAmount < 0.12f
                && streamerVoiceConfirmedAmount < 0.12f);
        if (noiseLearningAllowed)
            estimatedNoiseFloor += (juce::jlimit(settings.noiseFloorMinRms, settings.noiseFloorMaxRms, detector) - estimatedNoiseFloor) * noiseCoeff;
        // All profiles share Music's adaptive gate threshold curve. Streamer
        // keeps its stronger cleanup targets, but no longer has a second hard
        // output gate that can discard low-level speech.
        const auto levelBias = juce::jlimit(0.0f, 0.0140f, inputRms * 0.060f);
        constexpr auto musicGateNoiseFloorMinRms = 0.00012f;
        constexpr auto musicGateDecisionFloorMaxRms = 0.090f;
        const auto musicGateMinThresholdDb = profile == CleanupProfile::natural ? -58.0f : -52.0f;
        const auto musicGateMaxThresholdDb = profile == CleanupProfile::natural ? -40.0f : -36.0f;
        constexpr auto musicGateThresholdOffsetDb = 12.0f;
        const auto gateNoiseFloorRms = profile == CleanupProfile::natural
            ? decisionNoiseFloorRms
            : estimatedNoiseFloor;
        const auto localNoiseDb = juce::Decibels::gainToDecibels(juce::jmax(musicGateNoiseFloorMinRms,
                                                                          gateNoiseFloorRms),
                                                                -120.0f);
        const auto localHighNoiseLiftDb = settings.highNoiseThresholdLiftDb > 0.0f
            ? juce::jlimit(0.0f,
                           settings.highNoiseThresholdLiftDb + 1.4f,
                           musicNoiseAssist * settings.highNoiseThresholdLiftDb + musicExtremeNoiseAssistCore * 1.4f)
            : 0.0f;
        const auto localThresholdDb = juce::jlimit(musicGateMinThresholdDb,
                                                  musicGateMaxThresholdDb,
                                                  localNoiseDb
                                                      + musicGateThresholdOffsetDb
                                                      + localHighNoiseLiftDb);
        const auto adaptiveOpenThreshold = juce::Decibels::decibelsToGain(localThresholdDb);
        const auto openThreshold = juce::jlimit(
            musicGateNoiseFloorMinRms * 2.0f,
            musicGateDecisionFloorMaxRms,
            juce::jmax(adaptiveOpenThreshold,
                       gateNoiseFloorRms * 1.85f + levelBias));
        const auto closeThreshold = juce::jlimit(
            musicGateNoiseFloorMinRms * 1.4f,
            musicGateDecisionFloorMaxRms * 0.65f,
            juce::jmax(adaptiveOpenThreshold * 0.56f,
                       gateNoiseFloorRms * 1.18f + levelBias * 0.16f));
        const auto motionThreshold = juce::jlimit(0.000018f,
                                                 0.0040f,
                                                 decisionNoiseFloorRms * 0.070f);
        const auto relativeMotion = motionEnvelope / juce::jmax(0.00008f, shortSpeechEnvelope);
        const auto aboveNoise = shortSpeechEnvelope > decisionNoiseFloorRms * 1.18f
            || longSpeechEnvelope > decisionNoiseFloorRms * 1.10f;
        const auto speechMotion = aboveNoise && (motionEnvelope > motionThreshold || relativeMotion > 0.024f);

        const auto strongSpeechLevel = shortSpeechEnvelope > openThreshold * 1.60f;
        const auto clearSpeechMotion = speechMotion && shortSpeechEnvelope > closeThreshold * 1.05f;
        const auto naturalNoiseAssistActive = profile == CleanupProfile::natural
            && musicDecisionActive
            && musicDecisionAmount > 0.12f;
        const auto naturalSpeechQualified = profile != CleanupProfile::natural
            || confirmedVoicedMusicBlock
            || musicVoiceOnsetBlock
            || immediateMusicBreathOnset
            || musicVoiceOnsetSamples > 0
            || musicVoiceContextSamples > 0
            || musicUnvoicedContextSamples > 0;
        const auto naturalSpeechQualificationExpired = profile == CleanupProfile::natural
            && ! naturalSpeechQualified
            && musicSpeechProtectionAmount < 0.10f
            && expanderHoldSamples <= 0
            && tailPreserveSamples <= 0;

        if (speechGateOpen)
        {
            const auto musicHangoverComplete = expanderHoldSamples <= 0
                && (profile != CleanupProfile::natural
                    || (musicSpeechProtectionAmount < 0.10f
                        && tailPreserveSamples <= 0));
            if (stationaryTonalNoiseShape
                || featureConfirmedStreamerNoiseBlock
                || naturalSpeechQualificationExpired
                || (musicHangoverComplete
                    && shortSpeechEnvelope < closeThreshold
                    && longSpeechEnvelope < closeThreshold * 1.20f))
                speechGateOpen = false;
        }
        else if (! stationaryTonalNoiseShape
                 && ! featureConfirmedStreamerNoiseBlock
                 && ((strongSpeechLevel && naturalSpeechQualified)
                 || (! naturalNoiseAssistActive
                     && naturalSpeechQualified
                     && shortSpeechEnvelope > closeThreshold
                     && longSpeechEnvelope > openThreshold * 0.58f)
                 || (naturalSpeechQualified
                     && shortSpeechEnvelope > openThreshold * (naturalNoiseAssistActive ? 0.72f : 0.42f)
                     && clearSpeechMotion)))
        {
            speechGateOpen = true;
        }

        const auto rawPreOpen = juce::jlimit(0.0f, 1.0f, (shortSpeechEnvelope - closeThreshold * 0.82f) / juce::jmax(0.0004f, openThreshold - closeThreshold * 0.82f));
        const auto preOpen = (clearSpeechMotion || strongSpeechLevel || shortSpeechEnvelope > openThreshold * 0.86f) ? rawPreOpen : 0.0f;
        const auto motionPresence = speechMotion && shortSpeechEnvelope > closeThreshold * 1.20f ? 0.42f : (speechMotion ? 0.18f : 0.0f);
        const auto presence = juce::jlimit(0.0f, 1.0f, juce::jmax(preOpen, motionPresence));
        const auto activeSpeech = shortSpeechEnvelope > openThreshold * 0.88f
            || (clearSpeechMotion && shortSpeechEnvelope > openThreshold * 0.62f);
        const auto confidentSpeech = speechGateOpen && activeSpeech && (clearSpeechMotion || strongSpeechLevel);
        if (confidentSpeech)
            expanderHoldSamples = holdSamples;
        else if (expanderHoldSamples > 0)
            --expanderHoldSamples;

        if (confirmedVoicedMusicBlock)
        {
            const auto voiceContextSeconds = profile == CleanupProfile::natural
                ? settings.tailPreserveSeconds
                : (profile == CleanupProfile::noiseSafe ? 0.090f : 0.140f);
            musicVoiceContextSamples = static_cast<int>(sampleRate * voiceContextSeconds);
        }
        else if (musicVoiceContextSamples > 0)
            --musicVoiceContextSamples;

        const auto noiseDominantMusicSample = profile == CleanupProfile::natural
            && musicDecisionActive
            && musicDecisionAmount > 0.42f
            && musicNoiseAssist > 0.30f
            && musicSpeechProtectionAmount < 0.85f
            && ! confirmedVoicedMusicBlock
            && musicVoiceContextSamples <= 0
            && musicVoiceOnsetSamples <= 0
            && (featureConfirmedMusicNoiseBlock
                || (voicePresence < 0.40f && blockTransientProtection < 0.24f)
                || (v2Hooks.dryVoiceConfidence < 0.48f
                    && v2Hooks.backgroundNoiseConfidence > 0.28f));
        const auto musicTailSeed = profile == CleanupProfile::natural
            && ! noiseDominantMusicSample
            && (confirmedVoicedMusicBlock || musicVoiceOnsetBlock);
        if ((confidentSpeech && ! noiseDominantMusicSample) || musicTailSeed)
            tailPreserveSamples = maxTailPreserveSamples;
        else if (tailPreserveSamples > 0)
            --tailPreserveSamples;

        const auto sustainedSilence = longSpeechEnvelope < closeThreshold * 1.10f
            && shortSpeechEnvelope < closeThreshold * 0.92f
            && expanderHoldSamples <= 0
            && tailPreserveSamples <= 0;
        const auto speechDecay = tailPreserveSamples > 0
            && longSpeechEnvelope > closeThreshold * 1.08f
            && shortSpeechEnvelope > closeThreshold * 0.70f;
        const auto persistentMusicTail = profile == CleanupProfile::natural
            && tailPreserveSamples > 0;
        const auto heldSpeechTail = expanderHoldSamples > 0
            || (speechDecay && longSpeechEnvelope > closeThreshold * 1.02f)
            || persistentMusicTail;
        const auto targetFloor = confidentSpeech
            ? activeSpeechFloor
            : (heldSpeechTail ? 0.92f : (sustainedSilence ? nonSpeechFloor : uncertainFloor));
        const auto targetGain = juce::jlimit(nonSpeechFloor,
                                             1.0f,
                                             targetFloor + (1.0f - targetFloor) * presence);
        // Attack remains fast for consonants. Release is intentionally much
        // slower and exponential, because the AI frontend should not behave like
        // a gate on phrase endings before Space / Delay / Reverb are generated.
        const auto coeff = targetGain > expanderGain
            ? (speechGateOpen ? openCoeff : preOpenCoeff)
            : (heldSpeechTail ? tailReleaseCoeff : (sustainedSilence ? fastReleaseCoeff : normalReleaseCoeff));
        expanderGain = targetGain + coeff * (expanderGain - targetGain);
        if (confidentSpeech || heldSpeechTail)
            expanderGain = juce::jmax(expanderGain, heldSpeechTail ? 0.92f : activeSpeechFloor);

        // The expander is a speech-core controller, not a global gate. Its
        // gain reduction must not be applied to phrase decay, reverb-like
        // energy, delay feedback, or sustained ambience, because those regions
        // need to excite downstream Space naturally. Only confident active
        // speech gets the full control signal; transition material gets a
        // partial amount; tails pass through unchanged.
        const auto speechCoreMask = confidentSpeech
            ? 1.0f
            : ((activeSpeech && ! heldSpeechTail) ? juce::jlimit(0.0f, 0.35f, presence * 0.35f) : 0.0f);
        juce::ignoreUnused(speechCoreMask);
        // Apply only profile-scoped low-level cleanup. This is not the old
        // global expander: active speech and preserved tails stay at unity,
        // while sustained non-speech room tone can fade down smoothly.
        const auto cleanupPresence = profile == CleanupProfile::natural
            ? presence * juce::jlimit(0.10f, 1.0f, 1.0f - musicNoiseAssist * 0.70f - musicExtremeNoiseAssistCore * 0.18f)
            : presence;
        const auto lowLevelBreathLikeContent = profile == CleanupProfile::natural
            && ! stationaryTonalNoiseShape
            && essRatio > 0.22f
            && inputRms > decisionNoiseFloorRms * 1.18f
            && inputRms < (0.030f + musicExtremeNoiseAssist * 0.030f);
        const auto breathContinuationOnset = lowLevelBreathLikeContent
            && heldSpeechTail
            && levelRiseDb > 1.25f
            && levelRiseDb < 12.0f;
        if (breathContinuationOnset)
        {
            musicUnvoicedContextSamples = juce::jmax(
                musicUnvoicedContextSamples,
                static_cast<int>(sampleRate * 0.680));
        }
        const auto confirmedBreathLikeContent = lowLevelBreathLikeContent
            && inputRms > decisionNoiseFloorRms * 1.28f
            && musicUnvoicedContextSamples > 0;
        const auto streamerBreathPreview = profile != CleanupProfile::natural
            && essRatio > 0.24f
            && blockPresenceRatio > 0.16f
            && musicSpectralNovelty > 0.18f
            && inputRms > decisionNoiseFloorRms * 1.04f
            && inputRms < 0.025f;
        const auto transientCandidate = blockTransientProtection > (profile == CleanupProfile::natural ? 0.24f : 0.18f)
            && inputRms > decisionNoiseFloorRms * (profile == CleanupProfile::natural ? 1.22f : 1.08f);
        const auto transientVoiceOverride = profile == CleanupProfile::natural
            && blockTransientProtection > 0.35f
            && (v2Hooks.dryVoiceConfidence > 0.40f
                || voicedTonalEvidence > 0.035f
                || musicUnvoicedContextSamples > 0);
        const auto transientLikeContent = transientCandidate
            && ! stationaryTonalNoiseShape
            && (! noiseDominantMusicSample || transientVoiceOverride)
            && (activeSpeech
                || clearSpeechMotion
                || strongSpeechLevel
                || lowLevelBreathLikeContent
                || voicePresence > (profile == CleanupProfile::natural ? 0.46f : 0.32f));
        const auto confirmedMusicNoiseGap = profile == CleanupProfile::natural
            && musicDecisionActive
            && musicDecisionAmount > 0.06f
            && (autoDenoiseAmount > 0.035f || musicExtremeNoiseAssistCore > 0.10f)
            && inputRms < (0.040f + musicExtremeNoiseAssistCore * 0.080f)
            && ! heldSpeechTail
            && ! lowLevelBreathLikeContent
            && ! transientLikeContent
            && (! strongSpeechLevel || noiseDominantMusicSample);
        const auto lowLevelMusicNoise = profile == CleanupProfile::natural
            && musicDecisionActive
            && musicDecisionAmount > 0.10f
            && musicNoiseAssist > 0.20f
            && inputRms < (0.020f + musicExtremeNoiseAssist * 0.040f)
            && ! heldSpeechTail
            && ! lowLevelBreathLikeContent
            && ! transientLikeContent
            && (! strongSpeechLevel || noiseDominantMusicSample)
            && (! activeSpeech || noiseDominantMusicSample)
            && ! clearSpeechMotion
            && voicePresence < 0.35f;
        const auto extremeSteadyNoise = profile == CleanupProfile::natural
            && musicDecisionActive
            && musicExtremeNoiseAssist > 0.30f
            && inputRms < (0.042f + musicExtremeNoiseAssistCore * 0.110f)
            && ! heldSpeechTail
            && ! lowLevelBreathLikeContent
            && ! transientLikeContent
            && (! strongSpeechLevel || noiseDominantMusicSample)
            && (! activeSpeech || noiseDominantMusicSample)
            && ! clearSpeechMotion
            && voicePresence < 0.32f;
        const auto autoNoiseTakingOver = profile != CleanupProfile::natural
            && (featureConfirmedStreamerNoiseBlock
                || (streamerNoiseConfidenceAmount > 0.80f
                    && streamerVoiceConfirmedAmount < 0.18f)
                || (autoDenoiseAmount > 0.42f
                    && ! activeSpeech
                    && ! clearSpeechMotion
                    && ! strongSpeechLevel
                    && shortSpeechEnvelope < openThreshold * 0.78f));
        const auto streamerConfirmedNoiseState = profile != CleanupProfile::natural
            && streamerNoiseConfidenceAmount > 0.80f
            && streamerVoiceCandidateAmount < 0.18f
            && streamerVoiceConfirmedAmount < 0.18f;
        // Preserve the initial speech tail while allowing confirmed stationary
        // noise to take over before it can repeatedly reopen the cleanup path.
        const auto streamerNaturalHoldProtection = profile != CleanupProfile::natural
            && expanderHoldSamples > static_cast<int>(static_cast<float>(holdSamples) * 0.55f)
            && (streamerNoiseConfidenceAmount < 0.80f
                || streamerVoiceConfirmedAmount > 0.18f);
        const auto heldTailProtectedForCleanup = heldSpeechTail
            && (! autoNoiseTakingOver || streamerNaturalHoldProtection);
        const auto protectedMusicContent = ! stationaryTonalNoiseShape
            && (((confidentSpeech || activeSpeech || clearSpeechMotion || strongSpeechLevel)
                    && ! noiseDominantMusicSample
                    && ! featureConfirmedStreamerNoiseBlock
                    && ! lowLevelMusicNoise
                    && ! extremeSteadyNoise
                    && ! confirmedMusicNoiseGap)
                || heldTailProtectedForCleanup
                || musicVoiceOnsetSamples > 0
                || musicUnvoicedContextSamples > 0
                || confirmedBreathLikeContent
                || (transientLikeContent && ! featureConfirmedStreamerNoiseBlock));
        const auto transientContentProtection = juce::jlimit(0.0f, 0.24f, blockTransientProtection * 0.28f);
        const auto autoNoiseFloorMin = profile == CleanupProfile::natural
            ? juce::jlimit(0.48f, 0.76f, 0.66f - autoDenoiseAmount * 0.18f)
            : juce::jlimit(0.34f, 0.94f, 0.94f - autoDenoiseAmount * 0.58f);
        const auto assistedNoiseFloor = extremeSteadyNoise
            ? juce::jlimit(autoNoiseFloorMin,
                           1.0f,
                           settings.sustainedNoiseGain - musicNoiseAssist * 0.20f - musicExtremeNoiseAssist * 0.14f - autoDenoiseAmount * 0.18f + transientContentProtection)
            : (lowLevelMusicNoise
                ? juce::jlimit(autoNoiseFloorMin,
                               1.0f,
                               settings.sustainedNoiseGain - musicNoiseAssist * 0.50f - autoDenoiseAmount * 0.16f + transientContentProtection)
                : (confirmedMusicNoiseGap
                    ? juce::jlimit(autoNoiseFloorMin, 1.0f, settings.sustainedNoiseGain - musicNoiseAssist * 0.38f - musicExtremeNoiseAssistCore * 0.18f - autoDenoiseAmount * 0.22f + transientContentProtection)
                    : juce::jlimit(autoNoiseFloorMin, 1.0f, settings.sustainedNoiseGain - musicNoiseAssist * 0.22f - musicExtremeNoiseAssistCore * 0.08f - autoDenoiseAmount * 0.12f + transientContentProtection)));
        const auto assistedUncertainFloor = juce::jlimit(profile == CleanupProfile::natural ? 0.88f : 0.62f,
                                                         1.0f,
                                                         settings.uncertainNoiseGain - musicNoiseAssist * 0.10f - musicExtremeNoiseAssistCore * 0.06f - autoDenoiseAmount * 0.12f + transientContentProtection * 0.60f);
        auto naturalGateConfidence = juce::jlimit(0.0f,
                                                  1.0f,
                                                  (musicDecisionAmount - 0.06f) / 0.54f);
        naturalGateConfidence = naturalGateConfidence * naturalGateConfidence
            * (3.0f - 2.0f * naturalGateConfidence);
        if (featureConfirmedStreamerNoiseBlock)
        {
            naturalGateConfidence = 1.0f;
        }
        if (streamerConfirmedNoiseState)
            naturalGateConfidence = 1.0f;
        if (stationaryTonalNoiseShape)
            naturalGateConfidence = 1.0f;
        if (sustainedSilence)
            naturalGateConfidence = 1.0f;
        const auto confirmedNoiseFloor = assistedNoiseFloor
            + (nonSpeechFloor - assistedNoiseFloor) * naturalGateConfidence;
        const auto unconfirmedMusicPreview = profile == CleanupProfile::natural
            && musicVoicePreviewBlock
            && ! confirmedVoicedMusicBlock
            && musicVoiceOnsetSamples <= 0
            && musicVoiceContextSamples <= 0
            && musicUnvoicedContextSamples <= 0;
        const auto unprotectedCleanupTarget = sustainedSilence
                || lowLevelMusicNoise
                || extremeSteadyNoise
                || confirmedMusicNoiseGap
                || noiseDominantMusicSample
                || featureConfirmedStreamerNoiseBlock
                || streamerConfirmedNoiseState
                || unconfirmedMusicPreview
            ? confirmedNoiseFloor
            : juce::jmax(assistedUncertainFloor,
                         assistedNoiseFloor
                             + (settings.uncertainNoiseGain - settings.sustainedNoiseGain)
                                 * cleanupPresence);
        auto fastCleanupVoiceRestore = false;
        auto breathCleanupVoiceRestore = false;
        if (profile == CleanupProfile::natural)
        {
            cleanupSpeechProtectionAmount = musicSpeechProtectionAmount;
        }
        else
        {
            const auto fastVoiceCandidate = streamerVoiceCandidateAmount > 0.18f;
            const auto stableVoiceConfirmation = streamerVoiceConfirmedAmount > 0.18f;
            const auto stableNoiseOverridesUnconfirmedCandidate
                = streamerNoiseConfidenceAmount > 0.80f
                && ! stableVoiceConfirmation
                && levelRiseDb < 2.0f;
            const auto confirmedNoiseForProtection = (stationaryTonalNoiseShape
                    || featureConfirmedStreamerNoiseBlock
                    || autoNoiseTakingOver
                    || streamerNoiseConfidenceAmount > 0.62f)
                && ! streamerNaturalHoldProtection
                && ! confirmedBreathLikeContent
                && ! streamerBreathPreview
                && (! fastVoiceCandidate
                    || stableNoiseOverridesUnconfirmedCandidate)
                && ! stableVoiceConfirmation;
            const auto confirmedVoiceForProtection = ! confirmedNoiseForProtection
                && ((fastVoiceCandidate
                        && ! stableNoiseOverridesUnconfirmedCandidate)
                    || stableVoiceConfirmation
                    || confirmedVoicedMusicBlock
                    || (musicVoiceOnsetSamples > 0 && freshVoiceOnsetEvidence)
                    || confirmedBreathLikeContent
                    || streamerBreathPreview);
            fastCleanupVoiceRestore = confirmedVoiceForProtection;
            breathCleanupVoiceRestore = streamerBreathPreview;
            const auto uncertainVoiceForProtection = ! confirmedNoiseForProtection
                && protectedMusicContent;
            const auto protectionTarget = confirmedNoiseForProtection
                ? 0.0f
                : (confirmedVoiceForProtection
                    ? juce::jmax(0.985f,
                                 juce::jmax(streamerVoiceCandidateAmount * 0.985f,
                                            streamerVoiceConfirmedAmount))
                    : (heldTailProtectedForCleanup
                        ? 0.90f
                        : (uncertainVoiceForProtection
                            ? (transientLikeContent ? 0.62f : 0.38f)
                            : 0.0f)));
            const auto protectionTimeSeconds = protectionTarget > cleanupSpeechProtectionAmount
                ? (streamerBreathPreview
                    ? 0.010f
                    : (fastVoiceCandidate ? 0.0005f
                        : (confirmedVoiceForProtection ? 0.006f : 0.055f)))
                : (confirmedNoiseForProtection ? 0.240f : 0.900f);
            const auto protectionCoeff = std::exp(
                -1.0f / juce::jmax(1.0f,
                                   static_cast<float>(sampleRate) * protectionTimeSeconds));
            cleanupSpeechProtectionAmount = protectionTarget
                + protectionCoeff * (cleanupSpeechProtectionAmount - protectionTarget);
        }
        const auto continuousContentProtection = cleanupSpeechProtectionAmount;
        const auto cleanupTarget = unprotectedCleanupTarget
            + (1.0f - unprotectedCleanupTarget) * continuousContentProtection;
        musicCleanupTargetDebug = cleanupTarget;
        const auto cleanupRestoreSeconds = profile != CleanupProfile::natural
                && fastCleanupVoiceRestore
            ? (breathCleanupVoiceRestore ? 0.010f
                : (streamerVoiceCandidateAmount > 0.18f ? 0.0008f : 0.0045f))
            : (profile == CleanupProfile::natural
                && musicVoicePreviewBlock
            ? 0.0008f
            : (musicUnvoicedContextSamples > 0
            ? (profile == CleanupProfile::natural ? 0.0015f : 0.002f)
            : (profile != CleanupProfile::natural && musicVoiceOnsetSamples > 0
            ? 0.002f
            : (profile == CleanupProfile::natural && musicVoiceOnsetSamples > 0
            ? 0.0015f
            : (profile == CleanupProfile::natural && confirmedBreathLikeContent
            ? 0.012f
            : (profile == CleanupProfile::natural && protectedMusicContent
            ? 0.030f
            : (transientLikeContent
            ? (profile == CleanupProfile::natural
                ? juce::jmax(0.020f, settings.cleanupRestoreSeconds * 0.28f)
                : juce::jmax(0.008f, settings.cleanupRestoreSeconds * 0.18f))
            : (confidentSpeech
                ? juce::jmax(0.028f, settings.cleanupRestoreSeconds * 0.76f)
                : settings.cleanupRestoreSeconds))))))));
        const auto cleanupAttackCoeff = cleanupTarget > cleanupGain
            ? std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * cleanupRestoreSeconds))
            : ((noiseDominantMusicSample || featureConfirmedStreamerNoiseBlock)
                ? confirmedNoiseReleaseCoeff
                : cleanupReleaseCoeff);
        const auto previousCleanupGain = cleanupGain;
        cleanupGain = cleanupTarget + cleanupAttackCoeff * (cleanupGain - cleanupTarget);
        const auto cleanupStep = cleanupGain - previousCleanupGain;
        cleanupMaximumRiseStepDebug = juce::jmax(cleanupMaximumRiseStepDebug,
                                                juce::jmax(0.0f, cleanupStep));
        cleanupMaximumFallStepDebug = juce::jmax(cleanupMaximumFallStepDebug,
                                                juce::jmax(0.0f, -cleanupStep));

        for (int channel = 0; channel < channels; ++channel)
        {
            auto* out = buffer.getWritePointer(channel);
            out[sample] = juce::jlimit(-0.98f, 0.98f, out[sample] * cleanupGain);
            outputSquares += static_cast<double>(out[sample]) * out[sample];
        }
        if (musicVoiceOnsetSamples > 0)
            --musicVoiceOnsetSamples;
    }

    const auto naturalAirRestore = profile == CleanupProfile::natural
        ? naturalLowNoiseAirRelease
            * juce::jlimit(0.0f, 1.0f, 1.0f - musicExtremeNoiseAssistCore * 1.20f)
            * juce::jlimit(0.0f, 1.0f, 1.0f - (essRatio - 0.20f) / 0.25f)
            * 0.62f
        : 0.0f;
    if (naturalAirRestore > 0.001f
        && dryAirSamples >= samples
        && dryAirChannels >= channels
        && static_cast<int>(naturalAirRestoreDryLowZ.size()) >= channels
        && static_cast<int>(naturalAirRestoreWetLowZ.size()) >= channels)
    {
        const auto airCoeff = 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * 10000.0f / static_cast<float>(sampleRate));
        for (int channel = 0; channel < channels; ++channel)
        {
            const auto* dry = dryAirBuffer.getReadPointer(channel);
            auto* out = buffer.getWritePointer(channel);
            auto dryLow = naturalAirRestoreDryLowZ[static_cast<std::size_t>(channel)];
            auto wetLow = naturalAirRestoreWetLowZ[static_cast<std::size_t>(channel)];

            for (int sample = 0; sample < samples; ++sample)
            {
                const auto drySample = std::isfinite(dry[sample]) ? dry[sample] : 0.0f;
                const auto wetSample = std::isfinite(out[sample]) ? out[sample] : 0.0f;
                dryLow += airCoeff * (drySample - dryLow);
                wetLow += airCoeff * (wetSample - wetLow);
                const auto dryAir = drySample - dryLow;
                const auto wetAir = wetSample - wetLow;
                const auto missingAir = dryAir - wetAir;
                const auto restoreScale = std::abs(wetAir) < std::abs(dryAir) ? naturalAirRestore : naturalAirRestore * 0.35f;
                out[sample] = juce::jlimit(-0.98f, 0.98f, wetSample + missingAir * restoreScale);
            }

            naturalAirRestoreDryLowZ[static_cast<std::size_t>(channel)] = dryLow;
            naturalAirRestoreWetLowZ[static_cast<std::size_t>(channel)] = wetLow;
        }
    }

    processExtremeClickGuard(buffer);

    outputSquares = 0.0;
    for (int channel = 0; channel < channels; ++channel)
    {
        const auto* out = buffer.getReadPointer(channel);
        for (int sample = 0; sample < samples; ++sample)
            outputSquares += static_cast<double>(out[sample]) * out[sample];
    }

    const auto outputRms = static_cast<float>(std::sqrt(outputSquares / static_cast<double>(juce::jmax(1, count))));
    musicOutputRmsDebug = outputRms;
    const auto noiseOnlyConfidence = profile == CleanupProfile::natural
        ? musicDecisionAmount * (1.0f - voiceProtection) * (1.0f - blockTransientProtection * 0.72f)
        : v2Hooks.backgroundNoiseConfidence * (1.0f - voiceProtection) * (1.0f - blockTransientProtection * 0.60f);
    const auto confirmedLowLevelMusicNoise = profile == CleanupProfile::natural
        && musicDecisionAmount > 0.68f
        && inputRms < juce::jmax(0.012f, decisionNoiseFloorRms * 1.35f);
    const auto confirmedNoiseOnly = (noiseOnlyConfidence > 0.10f && voiceProtection < 0.42f)
        || confirmedLowLevelMusicNoise;
    auto targetNoiseSafetyGain = 1.0f;
    if (confirmedNoiseOnly && outputRms > juce::jmax(1.0e-9f, inputRms * 1.004f))
        targetNoiseSafetyGain = juce::jlimit(0.0f, 1.0f, (inputRms / outputRms) * 0.996f);

    if (targetNoiseSafetyGain < noiseSafetyGain)
    {
        // Do not let stale filter energy escape while a noise-only block drops.
        noiseSafetyGain = targetNoiseSafetyGain;
    }

    if (noiseSafetyGain < 0.9999f || targetNoiseSafetyGain < 0.9999f)
    {
        const auto releaseSeconds = voiceProtection > 0.42f ? 0.0018f : 0.095f;
        const auto releaseCoeff = std::exp(-1.0f / juce::jmax(1.0f,
                                                             static_cast<float>(sampleRate) * releaseSeconds));
        for (int sample = 0; sample < samples; ++sample)
        {
            if (targetNoiseSafetyGain > noiseSafetyGain)
                noiseSafetyGain = targetNoiseSafetyGain
                    + releaseCoeff * (noiseSafetyGain - targetNoiseSafetyGain);

            for (int channel = 0; channel < channels; ++channel)
            {
                auto* out = buffer.getWritePointer(channel);
                out[sample] *= noiseSafetyGain;
            }
        }
    }

    if (inputRms > noiseFloorRms && outputRms > 1.0e-6f)
    {
        // Loudness matching is one-way safety trim only. Never normalize silence/noise up.
            const auto maxTrim = juce::Decibels::decibelsToGain(-maxLoudnessTrimDb);
            const auto targetTrim = juce::jlimit(maxTrim, 1.0f, inputRms / outputRms);
            // Smooth this at audio-rate instead of per-block jumping. At 32/64 sample
            // host buffers, block-rate trim modulation can sound like bit-depth loss.
            const auto trimCoeff = targetTrim < loudnessSafetyTrim
                ? std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.006f))
                : std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.060f));
            if (targetTrim < 0.999f || loudnessSafetyTrim < 0.999f)
            {
                for (int sample = 0; sample < samples; ++sample)
                {
                    loudnessSafetyTrim = targetTrim + trimCoeff * (loudnessSafetyTrim - targetTrim);
                    for (int channel = 0; channel < channels; ++channel)
                    {
                        auto* out = buffer.getWritePointer(channel);
                        out[sample] *= loudnessSafetyTrim;
                    }
                }
            }
    }

}

float AiFrontend::estimateRmsDb(const juce::AudioBuffer<float>& buffer) const noexcept
{
    double sumSquares = 0.0;
    int count = 0;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* samples = buffer.getReadPointer(channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            sumSquares += static_cast<double> (samples[sample]) * samples[sample];
            ++count;
        }
    }

    const auto rms = std::sqrt(sumSquares / static_cast<double> (juce::jmax(1, count)));
    return static_cast<float> (juce::Decibels::gainToDecibels(rms, -120.0));
}

void AiFrontend::updateV2Hooks(CleanupProfile profile,
                               float inputRms,
                               float estimatedNoiseDb,
                               float voicePresence,
                               float adaptiveThresholdDb,
                               float musicExtremeNoiseAssist,
                               int numSamples) noexcept
{
    const auto blockNoiseDb = juce::Decibels::gainToDecibels(juce::jmax(1.0e-6f, inputRms), -120.0f);
    const auto noiseConfidence = juce::jlimit(0.0f, 1.0f, (blockNoiseDb - estimatedNoiseDb) / 24.0f);
    const auto hookCoeff = 1.0f - std::exp(-static_cast<float>(juce::jmax(1, numSamples))
                                           / juce::jmax(1.0f,
                                                        static_cast<float>(sampleRate) * 0.080f));

    v2Hooks.dryVoiceConfidence += (voicePresence - v2Hooks.dryVoiceConfidence) * hookCoeff;
    v2Hooks.backgroundNoiseConfidence += ((1.0f - voicePresence) * noiseConfidence - v2Hooks.backgroundNoiseConfidence) * hookCoeff;
    v2Hooks.adaptiveNoiseThresholdDb += (adaptiveThresholdDb - v2Hooks.adaptiveNoiseThresholdDb) * hookCoeff;
    v2Hooks.smoothedNoiseFloorDb += (estimatedNoiseDb - v2Hooks.smoothedNoiseFloorDb) * hookCoeff;

    if (profile == CleanupProfile::natural)
    {
        const auto musicExtreme = juce::jlimit(0.0f, 1.0f, musicExtremeNoiseAssist);
        v2Hooks.musicExtremeNoisePotential += (musicExtreme - v2Hooks.musicExtremeNoisePotential) * hookCoeff;
        v2Hooks.musicSmoothCurveAmount += (musicExtreme * (1.0f - voicePresence) - v2Hooks.musicSmoothCurveAmount) * hookCoeff;
        v2Hooks.streamerDenoisePotential += (0.0f - v2Hooks.streamerDenoisePotential) * hookCoeff;
    }
    else
    {
        const auto streamerPotential = juce::jlimit(0.0f, 1.0f, v2Hooks.backgroundNoiseConfidence * 1.15f);
        v2Hooks.streamerDenoisePotential += (streamerPotential - v2Hooks.streamerDenoisePotential) * hookCoeff;
        v2Hooks.musicExtremeNoisePotential += (0.0f - v2Hooks.musicExtremeNoisePotential) * hookCoeff;
        v2Hooks.musicSmoothCurveAmount += (0.0f - v2Hooks.musicSmoothCurveAmount) * hookCoeff;
    }
}

void AiFrontend::processExtremeClickGuard(juce::AudioBuffer<float>& buffer) noexcept
{
    const auto channels = buffer.getNumChannels();
    const auto samples = buffer.getNumSamples();
    if (channels <= 0 || samples <= 2
        || static_cast<int>(extremeClickPrevInput.size()) < channels
        || static_cast<int>(extremeClickGuardGain.size()) < channels)
        return;

    const auto releaseCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0011f));

    for (int channel = 0; channel < channels; ++channel)
    {
        auto* out = buffer.getWritePointer(channel);
        auto previousRaw = extremeClickPrevInput[static_cast<std::size_t>(channel)];
        auto guardGain = extremeClickGuardGain[static_cast<std::size_t>(channel)];

        for (int sample = 0; sample < samples; ++sample)
        {
            const auto x = std::isfinite(out[sample]) ? out[sample] : 0.0f;
            const auto nextRaw = sample + 1 < samples && std::isfinite(out[sample + 1]) ? out[sample + 1] : x;
            const auto local = 0.5f * (previousRaw + nextRaw);
            const auto residual = x - local;
            const auto residualAbs = std::abs(residual);
            const auto neighbourSlope = std::abs(nextRaw - previousRaw);
            const auto neighbourFloor = juce::jmin(std::abs(previousRaw), std::abs(nextRaw));
            const auto localLevel = juce::jmax(0.010f, neighbourFloor * 1.6f);
            const auto threshold = juce::jmax(0.18f, localLevel * 5.8f);
            const auto isolatedSpike = residualAbs > threshold
                && residualAbs > 0.20f
                && residualAbs > neighbourSlope * 0.42f;

            const auto targetGain = isolatedSpike
                ? juce::jlimit(0.0f, 0.90f, (residualAbs - threshold) / juce::jmax(0.16f, threshold * 0.92f))
                : 0.0f;
            guardGain = targetGain > guardGain ? targetGain : guardGain * releaseCoeff;

            const auto corrected = x + (local - x) * guardGain;
            out[sample] = juce::jlimit(-0.98f, 0.98f, corrected);
            previousRaw = out[sample];
        }

        extremeClickPrevInput[static_cast<std::size_t>(channel)] = previousRaw;
        extremeClickGuardGain[static_cast<std::size_t>(channel)] = guardGain;
    }
}
} // namespace supervox::ai
