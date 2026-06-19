#include "DSP/SmartMicLevel.h"
#include "PluginProcessor.h"
#include "Parameters/SuperVoxParameters.h"
#include "Core/SuperVoxPreset.h"

#include <cmath>
#include <iomanip>
#include <iostream>
#include <string>

namespace
{
constexpr double sampleRate = 48000.0;
constexpr int channels = 2;
constexpr int blockSize = 128;
constexpr double pi = 3.1415926535897932384626433832795;

using Profile = supervox::dsp::SmartMicLevel::Profile;

float dbToGain(float db)
{
    return juce::Decibels::decibelsToGain(db);
}

float gainToDb(float gain)
{
    return juce::Decibels::gainToDecibels(gain, -240.0f);
}

void setParameter(juce::AudioProcessorValueTreeState& apvts, const char* id, float value)
{
    if (auto* parameter = apvts.getParameter(id))
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

void setBool(juce::AudioProcessorValueTreeState& apvts, const char* id, bool value)
{
    if (auto* parameter = apvts.getParameter(id))
        parameter->setValueNotifyingHost(value ? 1.0f : 0.0f);
}

struct ProbeResult
{
    float gainAt2s = 0.0f;
    float gainAt3s = 0.0f;
    float gainAt5s = 0.0f;
    float gainAt9s = 0.0f;
    float gainAt12s = 0.0f;
    float gainAt14s = 0.0f;
    float gainAt18s = 0.0f;
    float minGainDb = 0.0f;
    float maxGainDb = 0.0f;
    float maxGainFirst3s = -100.0f;
    float minGainFirst3s = 100.0f;
    bool clipping = false;
    float finalTargetDb = 0.0f;
    float finalSpeechRmsDb = -120.0f;
    float finalPeakDb = -120.0f;
    float finalSustainedLoudSeconds = 0.0f;
    float finalAnalysisSeconds = 0.0f;
    float finalSilenceSeconds = 0.0f;
    bool finalSpeechActive = false;
    bool finalCalibrated = false;
};

float pseudoVoice(float t, float rmsDb)
{
    const auto env = 0.58f + 0.28f * std::sin(2.0f * static_cast<float>(pi) * 1.7f * t);
    const auto tone = 0.68f * std::sin(2.0f * static_cast<float>(pi) * 155.0f * t)
        + 0.32f * std::sin(2.0f * static_cast<float>(pi) * 310.0f * t + 0.2f)
        + 0.12f * std::sin(2.0f * static_cast<float>(pi) * 2280.0f * t + 0.8f);
    return dbToGain(rmsDb) * env * tone;
}

float sampleForScenario(const std::string& scenario, float t)
{
    if (scenario == "quiet_speech")
        return pseudoVoice(t, -34.0f);
    if (scenario == "normal_speech")
        return pseudoVoice(t, -21.0f);
    if (scenario == "short_shout")
        return t >= 2.0f && t < 4.0f ? pseudoVoice(t, -3.0f) : pseudoVoice(t, -22.0f);
    if (scenario == "sustained_loud")
        return t >= 1.0f ? pseudoVoice(t, -3.0f) : pseudoVoice(t, -22.0f);
    if (scenario == "room_noise")
        return dbToGain(-62.0f) * (std::sin(2.0f * static_cast<float>(pi) * 91.0f * t)
            + 0.45f * std::sin(2.0f * static_cast<float>(pi) * 977.0f * t + 0.3f));
    if (scenario == "expressive_music")
    {
        const auto slow = 0.5f + 0.5f * std::sin(2.0f * static_cast<float>(pi) * 0.18f * t - 0.9f);
        return pseudoVoice(t, -34.0f + 22.0f * slow);
    }
    if (scenario == "quiet_singing")
        return pseudoVoice(t, -36.0f);
    if (scenario == "loud_singing")
        return pseudoVoice(t, -3.0f);
    if (scenario == "speech_silence_speech")
    {
        if (t < 4.5f || t >= 15.0f)
            return pseudoVoice(t, -34.0f);
        return 0.0f;
    }

    return 0.0f;
}

ProbeResult runSmartMicScenario(Profile profile, const std::string& scenario, int seconds = 10)
{
    supervox::dsp::SmartMicLevel smart;
    smart.prepare(sampleRate, blockSize, channels);
    juce::AudioBuffer<float> block(channels, blockSize);

    ProbeResult result;
    result.minGainDb = 100.0f;
    result.maxGainDb = -100.0f;
    for (int pos = 0; pos < static_cast<int>(sampleRate * seconds); pos += blockSize)
    {
        block.clear();
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto t = static_cast<float>((pos + sample) / sampleRate);
            const auto value = sampleForScenario(scenario, t);
            block.setSample(0, sample, value);
            block.setSample(1, sample, value);
        }
        smart.process(block, channels, profile);
        const auto debug = smart.getDebugState();
        result.minGainDb = std::min(result.minGainDb, debug.appliedGainDb);
        result.maxGainDb = std::max(result.maxGainDb, debug.appliedGainDb);
        result.clipping = result.clipping || debug.clippingSuspected;
        result.finalTargetDb = debug.targetGainDb;
        result.finalSpeechRmsDb = debug.speechRmsDb;
        result.finalPeakDb = debug.inputPeakDb;
        result.finalSustainedLoudSeconds = debug.sustainedLoudSeconds;
        result.finalAnalysisSeconds = debug.analysisSeconds;
        result.finalSilenceSeconds = debug.silenceSeconds;
        result.finalSpeechActive = debug.speechActive;
        result.finalCalibrated = debug.calibrated;
        const auto time = static_cast<float>((pos + blockSize) / sampleRate);
        if (time <= 3.01f)
        {
            result.maxGainFirst3s = std::max(result.maxGainFirst3s, debug.appliedGainDb);
            result.minGainFirst3s = std::min(result.minGainFirst3s, debug.appliedGainDb);
        }
        if (time <= 2.01f)
            result.gainAt2s = debug.appliedGainDb;
        if (time <= 3.01f)
            result.gainAt3s = debug.appliedGainDb;
        if (time <= 5.01f)
            result.gainAt5s = debug.appliedGainDb;
        if (time <= 9.01f)
            result.gainAt9s = debug.appliedGainDb;
        if (time <= 12.01f)
            result.gainAt12s = debug.appliedGainDb;
        if (time <= 14.01f)
            result.gainAt14s = debug.appliedGainDb;
        if (time <= 18.01f)
            result.gainAt18s = debug.appliedGainDb;
    }

    return result;
}

float renderOneSidedProcessorDiff(bool rightOnly)
{
    SuperVoxAudioProcessor processor;
    processor.setBusesLayout(juce::AudioProcessor::BusesLayout {
        { juce::AudioChannelSet::stereo() },
        { juce::AudioChannelSet::stereo() }
    });
    processor.prepareToPlay(sampleRate, blockSize);

    auto& apvts = processor.getApvts();
    setParameter(apvts, supervox::params::GO_AMOUNT, 0.0f);
    setParameter(apvts, supervox::params::INPUT_GAIN_DB, 0.0f);
    setParameter(apvts, supervox::params::OUTPUT_GAIN_DB, 0.0f);
    setParameter(apvts, supervox::params::SMART_MIC_LEVEL_PROFILE, 2.0f);
    setBool(apvts, supervox::params::BEAST_MODE, true);
    setBool(apvts, supervox::params::EQ_ENABLE, false);
    setBool(apvts, supervox::params::COMP_ENABLE, false);
    setBool(apvts, supervox::params::AIR_EXCITER_ENABLE, false);
    setParameter(apvts, supervox::params::SMART_EQ_MIX, 0.0f);
    setParameter(apvts, supervox::params::COLOR_DRIVE, 0.0f);
    setParameter(apvts, supervox::params::CRUSH_AMOUNT, 0.0f);
    setParameter(apvts, supervox::params::PARALLEL_COMP_AMOUNT, 0.0f);
    setParameter(apvts, supervox::params::WIDENER_AMOUNT, 0.0f);
    setParameter(apvts, supervox::params::SPACE_AMOUNT, 0.0f);
    setParameter(apvts, supervox::params::DELAY_AMOUNT, 0.0f);

    juce::MidiBuffer midi;
    juce::AudioBuffer<float> block(channels, blockSize);
    double sum[2] {};
    for (int pos = 0; pos < static_cast<int>(sampleRate * 3.0); pos += blockSize)
    {
        block.clear();
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto t = static_cast<float>((pos + sample) / sampleRate);
            const auto value = pseudoVoice(t, -26.0f);
            block.setSample(rightOnly ? 1 : 0, sample, value);
        }
        processor.processBlock(block, midi);
        for (int sample = 0; sample < blockSize; ++sample)
        {
            sum[0] += static_cast<double>(block.getSample(0, sample)) * block.getSample(0, sample);
            sum[1] += static_cast<double>(block.getSample(1, sample)) * block.getSample(1, sample);
        }
    }

    const auto left = std::sqrt(sum[0] / (sampleRate * 3.0));
    const auto right = std::sqrt(sum[1] / (sampleRate * 3.0));
    return gainToDb(static_cast<float>(left)) - gainToDb(static_cast<float>(right));
}

void printResult(const std::string& name, const ProbeResult& r)
{
    std::cout << std::fixed << std::setprecision(3)
              << name
              << " gain2s=" << r.gainAt2s
              << " gain3s=" << r.gainAt3s
              << " gain5s=" << r.gainAt5s
              << " gain9s=" << r.gainAt9s
              << " gain12s=" << r.gainAt12s
              << " gain14s=" << r.gainAt14s
              << " gain18s=" << r.gainAt18s
              << " min=" << r.minGainDb
              << " max=" << r.maxGainDb
              << " first3sMin=" << r.minGainFirst3s
              << " first3sMax=" << r.maxGainFirst3s
              << " target=" << r.finalTargetDb
              << " rms=" << r.finalSpeechRmsDb
              << " peak=" << r.finalPeakDb
              << " loudSeconds=" << r.finalSustainedLoudSeconds
              << " analysisSeconds=" << r.finalAnalysisSeconds
              << " silenceSeconds=" << r.finalSilenceSeconds
              << " speech=" << (r.finalSpeechActive ? 1 : 0)
              << " calibrated=" << (r.finalCalibrated ? 1 : 0)
              << " clipping=" << (r.clipping ? 1 : 0)
              << "\n";
}
} // namespace

int main()
{
    const auto streamerQuiet = runSmartMicScenario(Profile::moderate, "quiet_speech");
    const auto streamerShortShout = runSmartMicScenario(Profile::moderate, "short_shout");
    const auto streamerSustained = runSmartMicScenario(Profile::moderate, "sustained_loud");
    const auto streamerNoise = runSmartMicScenario(Profile::moderate, "room_noise");
    const auto noiseSafeNoise = runSmartMicScenario(Profile::conservative, "room_noise");
    const auto zeroLagQuiet = runSmartMicScenario(Profile::light, "quiet_speech");
    const auto musicQuiet = runSmartMicScenario(Profile::musicSafety, "quiet_singing");
    const auto musicLoud = runSmartMicScenario(Profile::musicSafety, "loud_singing");
    const auto musicExpressive = runSmartMicScenario(Profile::musicSafety, "expressive_music");
    const auto silenceReset = runSmartMicScenario(Profile::moderate, "speech_silence_speech", 20);

    const auto leftOnlyDiff = renderOneSidedProcessorDiff(false);
    const auto rightOnlyDiff = renderOneSidedProcessorDiff(true);

    printResult("streamer_quiet_speech", streamerQuiet);
    printResult("streamer_short_shout_under_5s", streamerShortShout);
    printResult("streamer_sustained_loud_over_5s", streamerSustained);
    printResult("streamer_room_noise", streamerNoise);
    printResult("noise_safe_room_noise", noiseSafeNoise);
    printResult("zero_lag_light_quiet", zeroLagQuiet);
    printResult("music_quiet_singing", musicQuiet);
    printResult("music_loud_singing", musicLoud);
    printResult("music_expressive_dynamic", musicExpressive);
    printResult("startup_silence_reset_recalibration", silenceReset);
    std::cout << std::fixed << std::setprecision(4)
              << "one_sided_left_diff_db=" << leftOnlyDiff << "\n"
              << "one_sided_right_diff_db=" << rightOnlyDiff << "\n";

    const auto pass = std::abs(streamerQuiet.gainAt2s) < 0.15f
        && streamerQuiet.maxGainFirst3s < 0.2f
        && streamerQuiet.gainAt9s > 0.3f
        && streamerQuiet.gainAt9s < 3.2f
        && streamerQuiet.finalCalibrated
        && std::abs(streamerShortShout.gainAt2s) < 0.15f
        && streamerShortShout.minGainFirst3s > -0.15f
        && streamerShortShout.minGainDb > -0.6f
        && streamerSustained.finalTargetDb < -0.5f
        && streamerSustained.gainAt9s < streamerSustained.gainAt5s - 0.5f
        && streamerNoise.maxGainDb < 0.5f
        && noiseSafeNoise.maxGainDb < 0.5f
        && std::abs(zeroLagQuiet.gainAt2s) < 0.15f
        && zeroLagQuiet.gainAt9s > 0.2f
        && zeroLagQuiet.gainAt9s < 3.2f
        && musicQuiet.maxGainDb < 0.2f
        && musicLoud.gainAt5s > -0.2f
        && musicLoud.gainAt9s > -0.8f
        && (musicExpressive.maxGainDb - musicExpressive.minGainDb) < 0.8f
        && std::abs(silenceReset.gainAt12s) < 0.8f
        && std::abs(silenceReset.gainAt14s) < 0.8f
        && silenceReset.gainAt18s < 1.5f
        && std::abs(leftOnlyDiff) < 0.1f
        && std::abs(rightOnlyDiff) < 0.1f;

    std::cout << "smart_mic_level_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
