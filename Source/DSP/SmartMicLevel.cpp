#include "SmartMicLevel.h"

#include <cmath>

namespace supervox::dsp
{
void SmartMicLevel::prepare(double sampleRate, int, int numChannels)
{
    currentSampleRate = sampleRate > 1000.0 ? sampleRate : 48000.0;
    preparedChannels = juce::jmax(1, numChannels);
    reset();
}

void SmartMicLevel::reset() noexcept
{
    currentGainDb = 0.0f;
    targetGainDb = 0.0f;
    noiseFloorDb = -90.0f;
    sustainedLoudSeconds = 0.0f;
    analysisSeconds = 0.0f;
    silenceSeconds = 0.0f;
    speechRmsAverageDb = -120.0f;
    candidateGainDb = 0.0f;
    stableCandidateSeconds = 0.0f;
    calibrated = false;
    clippingSuspected = false;
    previousProfile = Profile::off;
    debugState = {};
    debugState.speechRmsDb = -120.0f;
    debugState.inputPeakDb = -120.0f;
    debugState.noiseFloorDb = noiseFloorDb;
}

void SmartMicLevel::process(juce::AudioBuffer<float>& buffer, int numChannels, Profile profile) noexcept
{
    const auto samples = buffer.getNumSamples();
    const auto channels = juce::jlimit(0, juce::jmin(preparedChannels, buffer.getNumChannels()), numChannels);
    if (samples <= 0 || channels <= 0)
    {
        debugState.appliedGainDb = currentGainDb;
        debugState.targetGainDb = targetGainDb;
        debugState.analysisSeconds = analysisSeconds;
        debugState.silenceSeconds = silenceSeconds;
        debugState.calibrated = calibrated;
        return;
    }

    if (profile == Profile::off)
    {
        const auto previousGainDb = currentGainDb;
        targetGainDb = 0.0f;
        const auto coeff = coefficientForSeconds(0.015f, currentSampleRate, samples);
        currentGainDb = coeff * currentGainDb;
        const auto startGain = dbToGain(previousGainDb);
        const auto endGain = dbToGain(currentGainDb);
        for (int channel = 0; channel < channels; ++channel)
            buffer.applyGainRamp(channel, 0, samples, startGain, endGain);

        sustainedLoudSeconds = 0.0f;
        analysisSeconds = 0.0f;
        silenceSeconds = 0.0f;
        speechRmsAverageDb = -120.0f;
        candidateGainDb = 0.0f;
        stableCandidateSeconds = 0.0f;
        calibrated = false;
        previousProfile = Profile::off;
        if (std::abs(currentGainDb) < 0.0001f)
            currentGainDb = 0.0f;

        debugState = {};
        debugState.appliedGainDb = currentGainDb;
        debugState.targetGainDb = 0.0f;
        debugState.speechRmsDb = -120.0f;
        debugState.inputPeakDb = -120.0f;
        debugState.noiseFloorDb = noiseFloorDb;
        return;
    }

    if (profile != previousProfile)
    {
        targetGainDb = juce::jlimit(-settingsFor(profile).maxCutDb, settingsFor(profile).maxBoostDb, targetGainDb);
        analysisSeconds = 0.0f;
        silenceSeconds = 0.0f;
        speechRmsAverageDb = -120.0f;
        candidateGainDb = targetGainDb;
        stableCandidateSeconds = 0.0f;
        calibrated = false;
        previousProfile = profile;
    }

    double sum = 0.0;
    auto peak = 0.0f;
    auto count = 0;
    for (int channel = 0; channel < channels; ++channel)
    {
        const auto* data = buffer.getReadPointer(channel);
        for (int sample = 0; sample < samples; ++sample)
        {
            const auto x = std::isfinite(data[sample]) ? data[sample] : 0.0f;
            peak = juce::jmax(peak, std::abs(x));
            sum += static_cast<double>(x) * x;
            ++count;
        }
    }

    const auto rms = static_cast<float>(std::sqrt(sum / static_cast<double>(juce::jmax(1, count))));
    const auto rmsDb = gainToDb(rms);
    const auto peakDb = gainToDb(peak);
    const auto settings = settingsFor(profile);
    const auto blockSeconds = static_cast<float>(samples / currentSampleRate);

    const auto crestDb = peakDb - rmsDb;
    const auto likelySpeech = rmsDb >= settings.speechMinRmsDb
        && rmsDb >= noiseFloorDb + settings.speechGateAboveNoiseDb
        && (crestDb >= 5.0f || peakDb > -18.0f);

    if (! likelySpeech && peakDb < -24.0f)
    {
        const auto noiseCoeff = coefficientForSeconds(12.0f, currentSampleRate, samples);
        noiseFloorDb += (1.0f - noiseCoeff) * (rmsDb - noiseFloorDb);
    }

    clippingSuspected = clippingSuspected || peak > 0.995f;

    auto desiredFromRms = [&settings] (float levelDb) noexcept
    {
        auto desiredDb = 0.0f;
        if (settings.allowUpwardCorrection && levelDb < settings.targetLowDb)
            desiredDb = juce::jmin(settings.maxBoostDb, settings.targetLowDb - levelDb);
        else if (levelDb > settings.targetHighDb)
            desiredDb = juce::jmax(-settings.maxCutDb, settings.targetHighDb - levelDb);
        return juce::jlimit(-settings.maxCutDb, settings.maxBoostDb, desiredDb);
    };

    if (likelySpeech)
    {
        silenceSeconds = 0.0f;
        analysisSeconds += blockSeconds;

        const auto averageCoeff = coefficientForSeconds(1.35f, currentSampleRate, samples);
        if (speechRmsAverageDb < -100.0f)
            speechRmsAverageDb = rmsDb;
        else
            speechRmsAverageDb = averageCoeff * speechRmsAverageDb + (1.0f - averageCoeff) * rmsDb;

        const auto noiseAllowsBoost = noiseFloorDb <= settings.noiseBoostCeilingDb;
        auto desiredDb = desiredFromRms(speechRmsAverageDb);
        if (! noiseAllowsBoost && desiredDb > 0.0f)
            desiredDb = 0.0f;

        const auto tooLoudSustained = rmsDb > -18.0f || peakDb > -6.0f;
        if (tooLoudSustained)
            sustainedLoudSeconds += blockSeconds;
        else
            sustainedLoudSeconds = juce::jmax(0.0f, sustainedLoudSeconds - blockSeconds * 0.35f);

        if (! calibrated)
        {
            targetGainDb = 0.0f;
            if (analysisSeconds >= settings.initialAnalysisSeconds)
            {
                if (desiredDb < 0.0f && sustainedLoudSeconds < settings.sustainedLoudHoldSeconds)
                    desiredDb = 0.0f;
                targetGainDb = desiredDb;
                candidateGainDb = desiredDb;
                stableCandidateSeconds = 0.0f;
                calibrated = true;
            }
        }
        else if (std::abs(desiredDb - targetGainDb) >= settings.levelChangeDb)
        {
            if (std::abs(desiredDb - candidateGainDb) >= 1.0f)
            {
                candidateGainDb = desiredDb;
                stableCandidateSeconds = 0.0f;
            }
            else
            {
                stableCandidateSeconds += blockSeconds;
            }

            if (stableCandidateSeconds >= settings.recalibrationHoldSeconds)
            {
                if (candidateGainDb < targetGainDb)
                {
                    if (sustainedLoudSeconds >= settings.sustainedLoudHoldSeconds)
                        targetGainDb = candidateGainDb;
                }
                else
                {
                    targetGainDb = candidateGainDb;
                }
                stableCandidateSeconds = 0.0f;
            }
        }
        else
        {
            stableCandidateSeconds = juce::jmax(0.0f, stableCandidateSeconds - blockSeconds);
            candidateGainDb = targetGainDb;
        }

        if (tooLoudSustained && sustainedLoudSeconds >= settings.sustainedLoudHoldSeconds)
        {
            const auto safetyCut = desiredFromRms(rmsDb);
            if (safetyCut < targetGainDb)
                targetGainDb = safetyCut;
        }
    }
    else
    {
        sustainedLoudSeconds = juce::jmax(0.0f, sustainedLoudSeconds - blockSeconds);
        stableCandidateSeconds = 0.0f;
        if (peakDb < -54.0f)
            silenceSeconds += blockSeconds;
        else
            silenceSeconds = juce::jmax(0.0f, silenceSeconds - blockSeconds * 0.5f);

        if (silenceSeconds >= settings.silenceStaleSeconds)
        {
            targetGainDb = 0.0f;
            calibrated = false;
            analysisSeconds = 0.0f;
            speechRmsAverageDb = -120.0f;
            candidateGainDb = 0.0f;
        }
    }

    targetGainDb = juce::jlimit(-settings.maxCutDb, settings.maxBoostDb, targetGainDb);
    const auto previousGainDb = currentGainDb;
    const auto seconds = targetGainDb > currentGainDb ? settings.upwardSeconds : settings.downwardSeconds;
    const auto coeff = coefficientForSeconds(seconds, currentSampleRate, samples);
    currentGainDb = coeff * currentGainDb + (1.0f - coeff) * targetGainDb;

    const auto startGain = dbToGain(previousGainDb);
    const auto endGain = dbToGain(currentGainDb);
    for (int channel = 0; channel < channels; ++channel)
        buffer.applyGainRamp(channel, 0, samples, startGain, endGain);

    debugState.appliedGainDb = currentGainDb;
    debugState.targetGainDb = targetGainDb;
    debugState.speechRmsDb = rmsDb;
    debugState.inputPeakDb = peakDb;
    debugState.noiseFloorDb = noiseFloorDb;
    debugState.sustainedLoudSeconds = sustainedLoudSeconds;
    debugState.analysisSeconds = analysisSeconds;
    debugState.silenceSeconds = silenceSeconds;
    debugState.speechActive = likelySpeech;
    debugState.calibrated = calibrated;
    debugState.clippingSuspected = clippingSuspected;
}

SmartMicLevel::ProfileSettings SmartMicLevel::settingsFor(Profile profile) noexcept
{
    ProfileSettings s;
    switch (profile)
    {
        case Profile::light:
            s.maxBoostDb = 3.0f;
            s.maxCutDb = 4.0f;
            s.upwardSeconds = 10.0f;
            s.downwardSeconds = 11.0f;
            s.noiseBoostCeilingDb = -62.0f;
            s.initialAnalysisSeconds = 2.4f;
            s.recalibrationHoldSeconds = 7.0f;
            s.levelChangeDb = 5.5f;
            break;
        case Profile::moderate:
            s.maxBoostDb = 6.0f;
            s.maxCutDb = 7.0f;
            s.upwardSeconds = 8.0f;
            s.downwardSeconds = 10.0f;
            s.noiseBoostCeilingDb = -58.0f;
            s.initialAnalysisSeconds = 3.0f;
            s.recalibrationHoldSeconds = 6.0f;
            s.levelChangeDb = 5.0f;
            break;
        case Profile::conservative:
            s.maxBoostDb = 3.5f;
            s.maxCutDb = 7.0f;
            s.upwardSeconds = 10.0f;
            s.downwardSeconds = 12.0f;
            s.noiseBoostCeilingDb = -64.0f;
            s.speechGateAboveNoiseDb = 14.0f;
            s.initialAnalysisSeconds = 3.4f;
            s.recalibrationHoldSeconds = 8.0f;
            s.levelChangeDb = 6.0f;
            break;
        case Profile::musicSafety:
            s.maxBoostDb = 0.0f;
            s.maxCutDb = 1.5f;
            s.upwardSeconds = 18.0f;
            s.downwardSeconds = 20.0f;
            s.sustainedLoudHoldSeconds = 7.0f;
            s.speechMinRmsDb = -50.0f;
            s.noiseBoostCeilingDb = -120.0f;
            s.initialAnalysisSeconds = 4.0f;
            s.recalibrationHoldSeconds = 10.0f;
            s.levelChangeDb = 7.0f;
            s.allowUpwardCorrection = false;
            break;
        case Profile::off:
        default:
            s.maxBoostDb = 0.0f;
            s.maxCutDb = 0.0f;
            break;
    }
    return s;
}

float SmartMicLevel::dbToGain(float db) noexcept
{
    return juce::Decibels::decibelsToGain(db);
}

float SmartMicLevel::gainToDb(float gain, float minusInfinityDb) noexcept
{
    return juce::Decibels::gainToDecibels(juce::jmax(0.0f, gain), minusInfinityDb);
}

float SmartMicLevel::coefficientForSeconds(float seconds, double sampleRate, int samples) noexcept
{
    const auto safeSeconds = juce::jmax(0.001f, seconds);
    const auto safeRate = sampleRate > 1000.0 ? sampleRate : 48000.0;
    return std::exp(-static_cast<float>(samples / (safeSeconds * safeRate)));
}
} // namespace supervox::dsp
