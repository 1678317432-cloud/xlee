#include "AiFrontend.h"

#include <algorithm>
#include <cmath>

namespace supervox::ai
{
namespace RNNoise
{
void process(juce::AudioBuffer<float>& buffer) noexcept
{
    juce::ignoreUnused(buffer);
}
}

namespace LoudnessControl
{
void processAGC(juce::AudioBuffer<float>& buffer) noexcept
{
    juce::ignoreUnused(buffer);
}
}

void AiFrontend::prepare(double newSampleRate, int maximumBlockSize, int maximumChannels)
{
    sampleRate = newSampleRate;
    maxChannels = maximumChannels;
    chunkSizeSamples = juce::jmax(1, static_cast<int> (sampleRate * 0.010));

    const auto fifoSamples = juce::jmax(chunkSizeSamples * 4, maximumBlockSize * 2);
    fifo.setTotalSize(fifoSamples);
    fifoBuffer.setSize(maxChannels, fifoSamples);
    chunkBuffer.setSize(maxChannels, chunkSizeSamples);
    dryAirBuffer.setSize(maxChannels, juce::jmax(1, maximumBlockSize));
    lookaheadPower.assign(static_cast<std::size_t>(juce::jmax(1, maximumBlockSize)), 0.0f);
    lookaheadMotion.assign(static_cast<std::size_t>(juce::jmax(1, maximumBlockSize)), 0.0f);
    lookaheadPrefix.assign(static_cast<std::size_t>(juce::jmax(2, maximumBlockSize + 1)), 0.0f);
    lookaheadMotionPrefix.assign(static_cast<std::size_t>(juce::jmax(2, maximumBlockSize + 1)), 0.0f);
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
    fifo.reset();
    fifoBuffer.clear();
    chunkBuffer.clear();
    dryAirBuffer.clear();
    std::fill(lookaheadPower.begin(), lookaheadPower.end(), 0.0f);
    std::fill(lookaheadMotion.begin(), lookaheadMotion.end(), 0.0f);
    std::fill(lookaheadPrefix.begin(), lookaheadPrefix.end(), 0.0f);
    std::fill(lookaheadMotionPrefix.begin(), lookaheadMotionPrefix.end(), 0.0f);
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
    autoDenoiseAmount = 0.0f;
    loudnessSafetyTrim = 1.0f;
    musicNoiseAssistAmount = 0.0f;
    musicExtremeNoiseAssistAmount = 0.0f;
    musicSpectralCleanupAmount = 0.0f;
    adaptiveHighCutHz = 20000.0f;
    adaptiveHighCutNoiseAmount = 0.0f;
    v2Hooks = {};
    expanderHoldSamples = 0;
    tailPreserveSamples = 0;
    speechGateOpen = false;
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

    RNNoise::process(buffer);
    LoudnessControl::processAGC(buffer);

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
                return ProfileSettings { 0.28f, 0.58f, -50.0f, -32.0f, 8.0f, 0.00016f, 0.0200f, 0.14f, 0.54f, 0.460f, 0.320f, 0.260f, 0.050f, 0.050f, 0.240f, 0.0f };
            case CleanupProfile::streamer:
                return ProfileSettings { 0.22f, 0.30f, -52.0f, -34.0f, 9.0f, 0.00014f, 0.0160f, 0.24f, 0.68f, 0.560f, 0.360f, 0.340f, 0.150f, 0.060f, 0.320f, 0.0f };
            case CleanupProfile::lowLatency:
                return ProfileSettings { 0.18f, 0.34f, -53.0f, -36.0f, 10.0f, 0.00014f, 0.0120f, 0.40f, 0.78f, 0.500f, 0.360f, 0.300f, 0.040f, 0.040f, 0.220f, 0.0f };
            case CleanupProfile::natural:
            default:
                return ProfileSettings { 0.15f, 0.24f, -58.0f, -42.0f, 12.0f, 0.00012f, 0.0080f, 0.94f, 0.97f, 0.360f, 0.360f, 0.105f, 0.045f, 0.180f, 0.205f, 2.5f };
        }
    }();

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
    static constexpr auto nonSpeechFloor = 0.025f;

    const auto desiredLookaheadSamples = static_cast<int>(sampleRate * 0.016);
    const auto lookaheadSamples = juce::jlimit(1, samples, desiredLookaheadSamples);
    const auto shortHostBlock = samples < desiredLookaheadSamples;
    const auto holdSamples = static_cast<int>(sampleRate * 0.160);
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

    double inputSquares = 0.0;
    int count = 0;
    double essSquares = 0.0;
    double fullBandSquares = 0.0;
    for (int channel = 0; channel < channels; ++channel)
    {
        const auto* input = buffer.getReadPointer(channel);
        auto previous = 0.0f;
        for (int sample = 0; sample < samples; ++sample)
        {
            const auto x = std::isfinite(input[sample]) ? input[sample] : 0.0f;
            const auto delta = x - previous;
            previous = x;
            inputSquares += static_cast<double>(x) * x;
            fullBandSquares += static_cast<double>(x) * x;
            essSquares += static_cast<double>(delta) * delta;
            ++count;
        }
    }

    const auto inputRms = static_cast<float>(std::sqrt(inputSquares / static_cast<double>(juce::jmax(1, count))));
    // Streamer profiles need to learn a one-sided mic's room floor quickly
    // before speech opens the detector. Seed only from clearly low-level blocks
    // inside the profile's allowed noise range; vocal blocks are above this and
    // are not treated as room tone.
    if (inputRms > settings.noiseFloorMinRms && inputRms < settings.noiseFloorMaxRms)
    {
        const auto seedCoeff = profile == CleanupProfile::natural ? 0.020f : 0.080f;
        estimatedNoiseFloor += (inputRms - estimatedNoiseFloor) * seedCoeff;
    }

    const auto estimatedNoiseDb = juce::Decibels::gainToDecibels(juce::jmax(settings.noiseFloorMinRms, estimatedNoiseFloor), -120.0f);
    if (profile == CleanupProfile::natural)
    {
        const auto blockNoiseCandidateDb = inputRms < 0.060f
            ? juce::Decibels::gainToDecibels(juce::jmax(settings.noiseFloorMinRms, inputRms), -120.0f)
            : estimatedNoiseDb;
        const auto noisyRoomEvidenceDb = juce::jmax(estimatedNoiseDb, blockNoiseCandidateDb);
        const auto noisyRoomTarget = juce::jlimit(0.0f, 1.0f, (noisyRoomEvidenceDb - -52.0f) / 10.0f);
        const auto assistTimeSeconds = noisyRoomTarget > musicNoiseAssistAmount ? 2.5f : 7.0f;
        const auto assistSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                     / juce::jmax(1.0f, static_cast<float>(sampleRate) * assistTimeSeconds));
        musicNoiseAssistAmount += (noisyRoomTarget - musicNoiseAssistAmount) * assistSmoothing;

        const auto extremeBlockNoiseCandidateDb = inputRms < 0.140f
            ? juce::Decibels::gainToDecibels(juce::jmax(settings.noiseFloorMinRms, inputRms), -120.0f)
            : estimatedNoiseDb;
        const auto extremeNoiseEvidenceDb = juce::jmax(noisyRoomEvidenceDb, extremeBlockNoiseCandidateDb);
        const auto poorSnrEvidence = inputRms < 0.140f ? 1.0f : 0.0f;
        const auto extremeNoiseTarget = juce::jlimit(0.0f,
                                                     1.0f,
                                                     (extremeNoiseEvidenceDb - -43.0f) / 7.0f) * poorSnrEvidence;
        const auto extremeTimeSeconds = extremeNoiseTarget > musicExtremeNoiseAssistAmount ? 5.5f : 13.0f;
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
    const auto broadNoiseDb = inputRms < 0.030f
        ? juce::Decibels::gainToDecibels(juce::jmax(settings.noiseFloorMinRms, inputRms), -120.0f)
        : estimatedNoiseDb;
    const auto rawHighCutNoise = juce::jlimit(0.0f, 1.0f, (broadNoiseDb - -64.0f) / 18.0f);
    const auto streamerLowNoiseHighCutGuard = profile == CleanupProfile::streamer
        ? juce::jlimit(0.0f, 1.0f, (-58.0f - broadNoiseDb) / 12.0f)
        : 0.0f;
    const auto profileHighCutBias = profile == CleanupProfile::natural ? 0.18f * musicExtremeNoiseAssistCore
        : profile == CleanupProfile::streamer ? 1.05f * (1.0f - streamerLowNoiseHighCutGuard * 0.35f)
        : profile == CleanupProfile::noiseSafe ? 1.18f
        : 0.95f;
    const auto targetHighCutNoise = juce::jlimit(0.0f, 1.0f, rawHighCutNoise * profileHighCutBias);
    const auto highCutTimeSeconds = targetHighCutNoise > adaptiveHighCutNoiseAmount ? 1.25f : 8.0f;
    const auto highCutSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                 / juce::jmax(1.0f, static_cast<float>(sampleRate) * highCutTimeSeconds));
    adaptiveHighCutNoiseAmount += (targetHighCutNoise - adaptiveHighCutNoiseAmount) * highCutSmoothing;
    const auto targetHighCutHz = profile == CleanupProfile::natural
        ? 20000.0f - adaptiveHighCutNoiseAmount * 700.0f
        : 20000.0f - adaptiveHighCutNoiseAmount * 4000.0f;
    const auto cutoffSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                                / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.90f));
    adaptiveHighCutHz += (juce::jlimit(profile == CleanupProfile::natural ? 19300.0f : 16000.0f,
                                       20000.0f,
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
    const auto adaptiveOpenRmsForBlock = juce::jlimit(settings.noiseFloorMinRms * 2.0f,
                                                     settings.noiseFloorMaxRms,
                                                     juce::jmax(adaptiveThresholdRms, estimatedNoiseFloor * 2.2f + inputRms * 0.025f));
    const auto voicePresence = juce::jlimit(0.0f, 1.0f, (inputRms - estimatedNoiseFloor) / juce::jmax(settings.noiseFloorMinRms * 4.0f,
                                                                                                      adaptiveOpenRmsForBlock - estimatedNoiseFloor));
    updateV2Hooks(profile, inputRms, estimatedNoiseDb, voicePresence, adaptiveThresholdDb, musicExtremeNoiseAssist);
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
    const auto targetAutoDenoise = profile == CleanupProfile::natural
        ? musicAutoTarget
        : (profile == CleanupProfile::lowLatency ? streamerAutoTarget * 0.62f : streamerAutoTarget);
    const auto autoRiseSeconds = profile == CleanupProfile::natural ? 1.80f : 0.260f;
    const auto autoFallSeconds = profile == CleanupProfile::natural
        ? (voicePresence > 0.34f ? 0.62f : 2.20f)
        : 0.32f;
    const auto autoTimeSeconds = targetAutoDenoise > autoDenoiseAmount ? autoRiseSeconds : autoFallSeconds;
    const auto autoSmoothing = 1.0f - std::exp(-static_cast<float>(samples)
                                               / juce::jmax(1.0f, static_cast<float>(sampleRate) * autoTimeSeconds));
    autoDenoiseAmount += (targetAutoDenoise - autoDenoiseAmount) * autoSmoothing;
    const auto essRms = std::sqrt(essSquares / static_cast<double>(juce::jmax(1, count)));
    const auto fullBandRms = std::sqrt(fullBandSquares / static_cast<double>(juce::jmax(1, count)));
    const auto essRatio = static_cast<float>(essRms / juce::jmax(1.0e-6, fullBandRms));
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

    if (adaptiveHighCutHz < 19950.0f && ! adaptiveHighCutZ1.empty() && ! adaptiveHighCutZ2.empty())
    {
        const auto cutoff = juce::jlimit(profile == CleanupProfile::natural ? 19300.0f : 16000.0f,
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
                const auto wet = z2;
                const auto blend = juce::jlimit(0.0f, 1.0f, (20000.0f - adaptiveHighCutHz) / 4000.0f);
                out[sample] = x + (wet - x) * blend;
            }

            adaptiveHighCutZ1[static_cast<std::size_t>(channel)] = z1;
            adaptiveHighCutZ2[static_cast<std::size_t>(channel)] = z2;
        }
    }

    if (profile == CleanupProfile::natural
        && (musicNoiseAssist > 0.08f || musicExtremeNoiseAssistCore > 0.01f)
        && static_cast<int>(musicSpectralLowZ.size()) >= channels
        && static_cast<int>(musicSpectralHighZ.size()) >= channels
        && static_cast<int>(musicSpectralNoiseLowZ.size()) >= channels
        && static_cast<int>(musicSpectralNoiseHighZ.size()) >= channels
        && static_cast<int>(musicSpectralLowGainZ.size()) >= channels
        && static_cast<int>(musicSpectralMidGainZ.size()) >= channels
        && static_cast<int>(musicSpectralHighGainZ.size()) >= channels)
    {
        const auto targetSpectralCleanup = juce::jlimit(0.0f,
                                                        1.0f,
                                                        (musicNoiseAssist - 0.08f) / 0.70f
                                                            + musicExtremeNoiseAssistCore * 0.52f);
        const auto spectralTimeSeconds = targetSpectralCleanup > musicSpectralCleanupAmount ? 0.220f : 0.520f;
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
        const auto blockSpeechProtection = inputRms > adaptiveOpenRmsForBlock * 1.20f
            ? juce::jlimit(0.0f, 0.94f, voicePresence * 0.94f) * (1.0f - musicExtremeNoiseAssistCore * 0.25f)
            : 0.0f;
        const auto blockTailProtection = tailPreserveSamples > 0 && inputRms > estimatedNoiseFloor * 2.4f
            ? juce::jlimit(0.0f, 0.82f, 0.52f + musicNoiseAssist * 0.20f)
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
            const auto spectralGainRestoreCoeff = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * settings.spectralRestoreSeconds));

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
                const auto localNoise = juce::jmax(estimatedNoiseFloor + (noiseLowZ + noiseHighZ) * 0.42f,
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
                const auto tailLike = localSnr > 1.05f && sampleEnergy > estimatedNoiseFloor * 1.45f;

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
        if (! speechGateOpen && expanderHoldSamples <= 0)
            estimatedNoiseFloor += (juce::jlimit(settings.noiseFloorMinRms, settings.noiseFloorMaxRms, detector) - estimatedNoiseFloor) * noiseCoeff;
        // Streamer profiles adapt the detector threshold to the measured room
        // floor. -32 dBFS is only an upper safety limit for noisy rooms, never a
        // fixed default. Music/Natural stays much more conservative.
        const auto levelBias = juce::jlimit(0.0f, 0.0140f, inputRms * 0.060f);
        const auto localNoiseDb = juce::Decibels::gainToDecibels(juce::jmax(settings.noiseFloorMinRms, estimatedNoiseFloor), -120.0f);
        const auto localHighNoiseLiftDb = settings.highNoiseThresholdLiftDb > 0.0f
            ? juce::jlimit(0.0f,
                           settings.highNoiseThresholdLiftDb + 1.4f,
                           musicNoiseAssist * settings.highNoiseThresholdLiftDb + musicExtremeNoiseAssistCore * 1.4f)
            : 0.0f;
        const auto localThresholdDb = juce::jlimit(settings.minThresholdDb,
                                                  settings.maxThresholdDb,
                                                  localNoiseDb + settings.thresholdOffsetDb + localHighNoiseLiftDb);
        const auto adaptiveOpenThreshold = juce::Decibels::decibelsToGain(localThresholdDb);
        const auto openThreshold = juce::jlimit(settings.noiseFloorMinRms * 2.0f,
                                               settings.noiseFloorMaxRms,
                                               juce::jmax(adaptiveOpenThreshold, estimatedNoiseFloor * 1.85f + levelBias));
        const auto closeThreshold = juce::jlimit(settings.noiseFloorMinRms * 1.4f,
                                                settings.noiseFloorMaxRms * 0.65f,
                                                juce::jmax(adaptiveOpenThreshold * 0.56f, estimatedNoiseFloor * 1.18f + levelBias * 0.16f));
        const auto motionThreshold = juce::jlimit(0.000018f, 0.000180f, estimatedNoiseFloor * 0.070f);
        const auto relativeMotion = motionEnvelope / juce::jmax(0.00008f, shortSpeechEnvelope);
        const auto aboveNoise = shortSpeechEnvelope > estimatedNoiseFloor * 1.18f || longSpeechEnvelope > estimatedNoiseFloor * 1.10f;
        const auto speechMotion = aboveNoise && (motionEnvelope > motionThreshold || relativeMotion > 0.024f);

        const auto strongSpeechLevel = shortSpeechEnvelope > openThreshold * 1.60f;
        const auto clearSpeechMotion = speechMotion && shortSpeechEnvelope > closeThreshold * 1.05f;
        const auto naturalNoiseAssistActive = profile == CleanupProfile::natural && musicNoiseAssist > 0.20f;

        if (speechGateOpen)
        {
            if (shortSpeechEnvelope < closeThreshold && longSpeechEnvelope < closeThreshold * 1.20f)
                speechGateOpen = false;
        }
        else if (strongSpeechLevel
                 || (! naturalNoiseAssistActive
                     && shortSpeechEnvelope > closeThreshold
                     && longSpeechEnvelope > openThreshold * 0.58f)
                 || (shortSpeechEnvelope > openThreshold * (naturalNoiseAssistActive ? 0.72f : 0.42f) && clearSpeechMotion))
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

        if (confidentSpeech)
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
        const auto heldSpeechTail = (expanderHoldSamples > 0 || speechDecay)
            && longSpeechEnvelope > closeThreshold * 1.02f;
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
            && essRatio > 0.22f
            && inputRms > estimatedNoiseFloor * 1.18f
            && inputRms < (0.030f + musicExtremeNoiseAssist * 0.030f);
        const auto transientCandidate = blockTransientProtection > (profile == CleanupProfile::natural ? 0.24f : 0.18f)
            && inputRms > estimatedNoiseFloor * (profile == CleanupProfile::natural ? 1.22f : 1.08f);
        const auto transientLikeContent = transientCandidate
            && (activeSpeech
                || clearSpeechMotion
                || strongSpeechLevel
                || lowLevelBreathLikeContent
                || voicePresence > (profile == CleanupProfile::natural ? 0.46f : 0.32f));
        const auto confirmedMusicNoiseGap = profile == CleanupProfile::natural
            && (autoDenoiseAmount > 0.035f || musicExtremeNoiseAssistCore > 0.10f)
            && inputRms < (0.040f + musicExtremeNoiseAssistCore * 0.080f)
            && ! heldSpeechTail
            && ! lowLevelBreathLikeContent
            && ! transientLikeContent
            && ! strongSpeechLevel;
        const auto lowLevelMusicNoise = profile == CleanupProfile::natural
            && musicNoiseAssist > 0.20f
            && inputRms < (0.020f + musicExtremeNoiseAssist * 0.040f)
            && ! heldSpeechTail
            && ! lowLevelBreathLikeContent
            && ! transientLikeContent
            && ! strongSpeechLevel
            && ! activeSpeech
            && ! clearSpeechMotion
            && voicePresence < 0.35f;
        const auto extremeSteadyNoise = profile == CleanupProfile::natural
            && musicExtremeNoiseAssist > 0.30f
            && inputRms < (0.042f + musicExtremeNoiseAssistCore * 0.110f)
            && ! heldSpeechTail
            && ! lowLevelBreathLikeContent
            && ! transientLikeContent
            && ! strongSpeechLevel
            && ! activeSpeech
            && ! clearSpeechMotion
            && voicePresence < 0.32f;
        const auto autoNoiseTakingOver = profile != CleanupProfile::natural
            && autoDenoiseAmount > 0.42f
            && ! activeSpeech
            && ! clearSpeechMotion
            && ! strongSpeechLevel
            && shortSpeechEnvelope < openThreshold * 0.78f;
        const auto heldTailProtectedForCleanup = heldSpeechTail && ! autoNoiseTakingOver;
        const auto protectedMusicContent = ((confidentSpeech || activeSpeech || clearSpeechMotion || strongSpeechLevel)
                && ! lowLevelMusicNoise
                && ! extremeSteadyNoise
                && ! confirmedMusicNoiseGap)
            || heldTailProtectedForCleanup
            || lowLevelBreathLikeContent
            || transientLikeContent;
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
        const auto cleanupTarget = protectedMusicContent
            ? 1.0f
            : (sustainedSilence || lowLevelMusicNoise || extremeSteadyNoise || confirmedMusicNoiseGap
                ? assistedNoiseFloor
                : juce::jmax(assistedUncertainFloor,
                             assistedNoiseFloor + (settings.uncertainNoiseGain - settings.sustainedNoiseGain) * cleanupPresence));
        const auto cleanupRestoreSeconds = profile == CleanupProfile::natural && protectedMusicContent
            ? 0.026f
            : (transientLikeContent
            ? (profile == CleanupProfile::natural
                ? juce::jmax(0.020f, settings.cleanupRestoreSeconds * 0.28f)
                : juce::jmax(0.008f, settings.cleanupRestoreSeconds * 0.18f))
            : (confidentSpeech
                ? juce::jmax(0.028f, settings.cleanupRestoreSeconds * 0.76f)
                : settings.cleanupRestoreSeconds));
        const auto cleanupAttackCoeff = cleanupTarget > cleanupGain
            ? std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * cleanupRestoreSeconds))
            : cleanupReleaseCoeff;
        cleanupGain = cleanupTarget + cleanupAttackCoeff * (cleanupGain - cleanupTarget);
        const auto scopedExpanderGain = cleanupGain;

        for (int channel = 0; channel < channels; ++channel)
        {
            auto* out = buffer.getWritePointer(channel);
            out[sample] = juce::jlimit(-0.98f, 0.98f, out[sample] * scopedExpanderGain);
            outputSquares += static_cast<double>(out[sample]) * out[sample];
        }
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

    return;

#if 0
    const auto channels = juce::jmin(buffer.getNumChannels(), fifoBuffer.getNumChannels());
    const auto samples = buffer.getNumSamples();
    int start1 = 0;
    int size1 = 0;
    int start2 = 0;
    int size2 = 0;

    fifo.prepareToWrite(samples, start1, size1, start2, size2);
    for (int channel = 0; channel < channels; ++channel)
    {
        fifoBuffer.copyFrom(channel, start1, buffer, channel, 0, size1);
        if (size2 > 0)
            fifoBuffer.copyFrom(channel, start2, buffer, channel, size1, size2);
    }
    fifo.finishedWrite(size1 + size2);

    int outputOffset = 0;
    while (fifo.getNumReady() >= chunkSizeSamples)
    {
        fifo.prepareToRead(chunkSizeSamples, start1, size1, start2, size2);
        for (int channel = 0; channel < channels; ++channel)
        {
            chunkBuffer.copyFrom(channel, 0, fifoBuffer, channel, start1, size1);
            if (size2 > 0)
                chunkBuffer.copyFrom(channel, size1, fifoBuffer, channel, start2, size2);
        }

        RNNoise::process(chunkBuffer);
        LoudnessControl::processAGC(chunkBuffer);

        const auto writable = juce::jmin(chunkSizeSamples, samples - outputOffset);
        if (writable > 0)
        {
            for (int channel = 0; channel < channels; ++channel)
                buffer.copyFrom(channel, outputOffset, chunkBuffer, channel, 0, writable);
            outputOffset += writable;
        }

        fifo.finishedRead(size1 + size2);
    }
#endif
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
                               float musicExtremeNoiseAssist) noexcept
{
    const auto blockNoiseDb = juce::Decibels::gainToDecibels(juce::jmax(1.0e-6f, inputRms), -120.0f);
    const auto noiseConfidence = juce::jlimit(0.0f, 1.0f, (blockNoiseDb - estimatedNoiseDb) / 24.0f);
    const auto hookCoeff = 1.0f - std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.080f));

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
