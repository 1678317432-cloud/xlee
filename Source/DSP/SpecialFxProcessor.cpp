#include "SpecialFxProcessor.h"

#include <algorithm>
#include <cmath>

namespace supervox::dsp
{
namespace
{
constexpr double pi = 3.1415926535897932384626433832795;
constexpr float kA4LMinionFormantAmount = 1.0f;
constexpr float kA4LMonsterFormantAmount = 1.0f;
constexpr float kA4LFunhouseRateHz = 1.85f;
constexpr float kA4LFunhouseDepthSemitones = 12.0f;
constexpr float kA4LFunhouseUpwardBias = 6.50f;
constexpr float kA4LPitchFxQualityPolish = 1.0f;
constexpr float kA4LPitchFxFullWetBodyReject = 1.0f;
constexpr float kA4LRobotEnvelopeDepthSpeech = 0.96f;
constexpr float kA4LRobotEnvelopeDepthConsonant = 0.88f;
constexpr float kA4LRobotEnvelopeDepthOther = 0.62f;
constexpr float kA4LRobotSpeechWeight = 6.10f;
constexpr float robotCarrierC4Hz = 261.6256f;

double clampFrequency(double sampleRate, double hz) noexcept
{
    return juce::jlimit(20.0, sampleRate * 0.46, hz);
}

int stateIndexForChannel(int channel) noexcept
{
    return juce::jlimit(0, 1, channel);
}

double quantizeChromatic(double hz) noexcept
{
    if (hz < 60.0 || hz > 800.0)
        return hz;

    const auto midi = std::round(69.0 + 12.0 * std::log2(hz / 440.0));
    return 440.0 * std::pow(2.0, (midi - 69.0) / 12.0);
}

float envelopeFollow(float input, float current, float attackCoeff, float releaseCoeff) noexcept
{
    const auto x = std::abs(input);
    return x + ((x > current) ? attackCoeff : releaseCoeff) * (current - x);
}

float onePoleStep(double sr, double seconds) noexcept
{
    return static_cast<float>(1.0 - std::exp(-1.0 / juce::jmax(1.0, sr * seconds)));
}

core::SpecialFxType sanitiseSpecialFxType(core::SpecialFxType type) noexcept
{
    const auto index = static_cast<int>(type);
    if (index < static_cast<int>(core::SpecialFxType::none)
        || index > static_cast<int>(core::SpecialFxType::funhouse))
        return core::SpecialFxType::none;

    if (type == core::SpecialFxType::electric)
        return core::SpecialFxType::none;

    return type;
}
} // namespace

void SpecialFxProcessor::Biquad::reset() noexcept
{
    z1 = 0.0;
    z2 = 0.0;
}

float SpecialFxProcessor::Biquad::process(float x) noexcept
{
    if (! std::isfinite(x))
        x = 0.0f;

    const auto y = b0 * static_cast<double>(x) + z1;
    z1 = b1 * static_cast<double>(x) - a1 * y + z2;
    z2 = b2 * static_cast<double>(x) - a2 * y;

    if (! std::isfinite(z1))
        z1 = 0.0;
    if (! std::isfinite(z2))
        z2 = 0.0;

    return SpecialFxProcessor::cleanSample(static_cast<float>(y), 2.0f);
}

void SpecialFxProcessor::Biquad::setBypassed() noexcept
{
    b0 = 1.0;
    b1 = 0.0;
    b2 = 0.0;
    a1 = 0.0;
    a2 = 0.0;
}

void SpecialFxProcessor::Biquad::setHighPass(double sr, double hz, double q) noexcept
{
    hz = clampFrequency(sr, hz);
    q = juce::jlimit(0.12, 10.0, q);
    const auto w0 = 2.0 * pi * hz / sr;
    const auto c = std::cos(w0);
    const auto alpha = std::sin(w0) / (2.0 * q);
    const auto a0 = 1.0 + alpha;
    b0 = ((1.0 + c) * 0.5) / a0;
    b1 = -(1.0 + c) / a0;
    b2 = ((1.0 + c) * 0.5) / a0;
    a1 = (-2.0 * c) / a0;
    a2 = (1.0 - alpha) / a0;
}

void SpecialFxProcessor::Biquad::setLowPass(double sr, double hz, double q) noexcept
{
    hz = clampFrequency(sr, hz);
    q = juce::jlimit(0.12, 10.0, q);
    const auto w0 = 2.0 * pi * hz / sr;
    const auto c = std::cos(w0);
    const auto alpha = std::sin(w0) / (2.0 * q);
    const auto a0 = 1.0 + alpha;
    b0 = ((1.0 - c) * 0.5) / a0;
    b1 = (1.0 - c) / a0;
    b2 = ((1.0 - c) * 0.5) / a0;
    a1 = (-2.0 * c) / a0;
    a2 = (1.0 - alpha) / a0;
}

void SpecialFxProcessor::Biquad::setBandPass(double sr, double hz, double q) noexcept
{
    hz = clampFrequency(sr, hz);
    q = juce::jlimit(0.12, 16.0, q);
    const auto w0 = 2.0 * pi * hz / sr;
    const auto alpha = std::sin(w0) / (2.0 * q);
    const auto a0 = 1.0 + alpha;
    b0 = alpha / a0;
    b1 = 0.0;
    b2 = -alpha / a0;
    a1 = (-2.0 * std::cos(w0)) / a0;
    a2 = (1.0 - alpha) / a0;
}

void SpecialFxProcessor::Biquad::setPeak(double sr, double hz, double q, double gainDb) noexcept
{
    hz = clampFrequency(sr, hz);
    q = juce::jlimit(0.12, 16.0, q);
    const auto a = std::pow(10.0, gainDb / 40.0);
    const auto w0 = 2.0 * pi * hz / sr;
    const auto alpha = std::sin(w0) / (2.0 * q);
    const auto c = std::cos(w0);
    const auto a0 = 1.0 + alpha / a;
    b0 = (1.0 + alpha * a) / a0;
    b1 = (-2.0 * c) / a0;
    b2 = (1.0 - alpha * a) / a0;
    a1 = (-2.0 * c) / a0;
    a2 = (1.0 - alpha / a) / a0;
}

void SpecialFxProcessor::ElectricTracker::reset() noexcept
{
    env = 0.0f;
    last = 0.0f;
    filtered = 0.0f;
    rawPitchHz = 165.0f;
    pitchHz = 165.0f;
    targetHz = 165.0f;
    confidence = 0.0f;
    correctionRatio = 1.0f;
    shiftSemitones = 0.0f;
    pitchHistory = {};
    pitchHistoryIndex = 0;
    pitchHistoryCount = 0;
    samplesSinceCrossing = 0;
    phase = 0.0;
}

float SpecialFxProcessor::cleanSample(float x, float limit) noexcept
{
    return std::isfinite(x) ? juce::jlimit(-limit, limit, x) : 0.0f;
}

float SpecialFxProcessor::softClip(float x, float drive, float makeup) noexcept
{
    return cleanSample(std::tanh(cleanSample(x, 2.0f) * drive) * makeup, 1.2f);
}

float SpecialFxProcessor::polyBlep(double t, double dt) noexcept
{
    if (dt <= 0.0)
        return 0.0f;

    if (t < dt)
    {
        const auto u = t / dt;
        return static_cast<float>(u + u - u * u - 1.0);
    }

    if (t > 1.0 - dt)
    {
        const auto u = (t - 1.0) / dt;
        return static_cast<float>(u * u + u + u + 1.0);
    }

    return 0.0f;
}

void SpecialFxProcessor::prepare(const juce::dsp::ProcessSpec& spec)
{
    sampleRate = juce::jmax(1.0, spec.sampleRate);
    maxBlock = static_cast<int> (spec.maximumBlockSize);
    maxChannels = static_cast<int> (spec.numChannels);

    transitionStep = 1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0045f);
    monoScratch.assign(static_cast<std::size_t>(juce::jmax(64, maxBlock)), 0.0f);
    configureFilters();
    configureCleanPitchEngine();
    reset();
}

void SpecialFxProcessor::configureCleanPitchEngine()
{
    const auto scratchSize = juce::jmax(64, maxBlock);
    for (int channel = 0; channel < maxFxChannels; ++channel)
    {
        auto& input = cleanPitchInput[static_cast<std::size_t>(channel)];
        auto& output = cleanPitchOutput[static_cast<std::size_t>(channel)];
        input.assign(static_cast<std::size_t>(scratchSize), 0.0f);
        output.assign(static_cast<std::size_t>(scratchSize), 0.0f);
        cleanPitchInputPtrs[static_cast<std::size_t>(channel)] = input.data();
        cleanPitchOutputPtrs[static_cast<std::size_t>(channel)] = output.data();
    }

    const auto blockSamples = juce::jlimit(768, 2304, static_cast<int>(std::round(sampleRate * 0.034)));
    const auto intervalSamples = juce::jlimit(96, 512, blockSamples / 6);
    cleanPitchEngine.configure(maxFxChannels, blockSamples, intervalSamples, true);
    cleanPitchEngine.setTransposeSemitones(0.0f);
    cleanPitchEngine.setFormantSemitones(0.0f);
    cleanPitchEngine.setFormantBase(180.0f / static_cast<float>(sampleRate));
    cleanPitchEngine.reset();
    cleanPitchEngineType = core::SpecialFxType::none;
    cleanPitchSmoothedSemitones = 0.0f;
}

void SpecialFxProcessor::reset() noexcept
{
    activeType = core::SpecialFxType::none;
    transitionMix = 0.0f;
    resetModeState();
}

void SpecialFxProcessor::resetModeState() noexcept
{
    resetCleanPitchEngine();
    minionBoxEnv = {};
    minionBurrEnv = {};
    minionFullWetBodyEnv = {};
    monsterBoxEnv = {};
    monsterBurrEnv = {};
    monsterFullWetBodyEnv = {};
    funhouseBoxEnv = {};
    funhouseBurrEnv = {};
    funhouseFullWetBodyEnv = {};
    funhouseLfoPhase = {};
    funhouseDriftPhase = {};
    robotEnvelopes = {};
    robotBurrEnv = {};
    robotCarrierPhaseRoot = {};
    robotCarrierPhaseDetune = {};
    robotCarrierPhaseUnisonA = {};
    robotCarrierPhaseUnisonB = {};
    robotCarrierPhaseThird = {};
    robotCarrierPhaseOctave = {};
    robotCarrierPhaseFifth = {};
    robotCarrierPhaseSub = {};
    robotCarrierHeldHz = {};
    noiseState = { 0x12345678u, 0x87654321u };

    for (auto& tracker : electricTrackers)
        tracker.reset();
    for (auto& tracker : minionTrackers)
        tracker.reset();
    for (auto& tracker : monsterTrackers)
        tracker.reset();
    for (auto& tracker : robotTrackers)
        tracker.reset();
    for (auto& tracker : funhouseTrackers)
        tracker.reset();

    auto resetArray = [] (auto& filters) noexcept
    {
        for (auto& filter : filters)
            filter.reset();
    };

    resetArray(telephoneHp);
    resetArray(telephoneLp);
    resetArray(telephoneGuardLp);
    resetArray(telephonePresence);
    resetArray(telephoneBite);
    resetArray(electricShine);
    resetArray(electricPresence);
    resetArray(electricHarshTrim);
    resetArray(electricConsonantHp);
    resetArray(minionHp);
    resetArray(minionPresence);
    resetArray(minionHarshTrim);
    resetArray(minionAirLimit);
    resetArray(minionBoxBand);
    resetArray(minionClarityHp);
    resetArray(minionFormantBody);
    resetArray(minionFormantFocus);
    resetArray(minionFormantSmile);
    resetArray(minionBurrBand);
    resetArray(minionFullWetBodyBand);
    resetArray(monsterHp);
    resetArray(monsterMudTrim);
    resetArray(monsterPresence);
    resetArray(monsterDarkLimit);
    resetArray(monsterBoxBand);
    resetArray(monsterClarityHp);
    resetArray(monsterFormantBody);
    resetArray(monsterFormantChest);
    resetArray(monsterFormantHonkTrim);
    resetArray(monsterBurrBand);
    resetArray(monsterFullWetBodyBand);
    resetArray(funhouseHp);
    resetArray(funhousePresence);
    resetArray(funhouseHarshTrim);
    resetArray(funhouseAirLimit);
    resetArray(funhouseBoxBand);
    resetArray(funhouseClarityHp);
    resetArray(funhouseFormantFocus);
    resetArray(funhouseFormantBody);
    resetArray(funhouseBurrBand);
    resetArray(funhouseFullWetBodyBand);
    resetArray(robotConsonantHp);
    resetArray(robotBurrBand);

    for (auto& channelBands : robotModBands)
        for (auto& band : channelBands)
            band.reset();
    for (auto& channelBands : robotCarrierBands)
        for (auto& band : channelBands)
            band.reset();
}

void SpecialFxProcessor::resetCleanPitchEngine() noexcept
{
    cleanPitchEngine.reset();
    cleanPitchEngineType = core::SpecialFxType::none;
    cleanPitchSmoothedSemitones = 0.0f;
    for (auto& input : cleanPitchInput)
        std::fill(input.begin(), input.end(), 0.0f);
    for (auto& output : cleanPitchOutput)
        std::fill(output.begin(), output.end(), 0.0f);
    std::fill(monoScratch.begin(), monoScratch.end(), 0.0f);
}

void SpecialFxProcessor::configureFilters() noexcept
{
    constexpr std::array<double, robotBandCount> robotCenters {
        160.0, 220.0, 310.0, 430.0, 600.0, 840.0, 1180.0, 1650.0,
        2300.0, 3200.0, 4500.0, 6300.0, 7800.0, 9300.0, 11200.0, 13500.0
    };

    for (int channel = 0; channel < maxFxChannels; ++channel)
    {
        const auto ci = static_cast<std::size_t>(channel);
        telephoneHp[ci].setHighPass(sampleRate, 345.0, 0.72);
        telephoneLp[ci].setLowPass(sampleRate, 3200.0, 0.58);
        telephoneGuardLp[ci].setLowPass(sampleRate, 3380.0, 0.52);
        telephonePresence[ci].setPeak(sampleRate, 1450.0, 1.05, 4.4);
        telephoneBite[ci].setPeak(sampleRate, 2550.0, 0.92, 1.8);

        electricShine[ci].setBandPass(sampleRate, 4550.0, 1.35);
        electricPresence[ci].setPeak(sampleRate, 2600.0, 0.92, 2.2);
        electricHarshTrim[ci].setPeak(sampleRate, 6700.0, 0.78, -1.7);
        electricConsonantHp[ci].setHighPass(sampleRate, 2350.0, 0.72);

        minionHp[ci].setHighPass(sampleRate, 170.0, 0.70);
        minionPresence[ci].setPeak(sampleRate, 2920.0, 0.84, 3.75);
        minionHarshTrim[ci].setPeak(sampleRate, 6200.0, 0.70, -7.1);
        minionAirLimit[ci].setLowPass(sampleRate, 11200.0, 0.62);
        minionBoxBand[ci].setBandPass(sampleRate, 620.0, 0.92);
        minionClarityHp[ci].setHighPass(sampleRate, 1800.0, 0.72);
        minionFormantBody[ci].setBandPass(sampleRate, 560.0, 0.76);
        minionFormantFocus[ci].setBandPass(sampleRate, 2520.0, 0.90);
        minionFormantSmile[ci].setBandPass(sampleRate, 3920.0, 0.86);
        minionBurrBand[ci].setBandPass(sampleRate, 7150.0, 1.06);
        minionFullWetBodyBand[ci].setBandPass(sampleRate, 470.0, 0.62);

        monsterHp[ci].setHighPass(sampleRate, 62.0, 0.70);
        monsterMudTrim[ci].setPeak(sampleRate, 390.0, 0.84, -3.6);
        monsterPresence[ci].setPeak(sampleRate, 1680.0, 0.92, 2.55);
        monsterDarkLimit[ci].setLowPass(sampleRate, 9100.0, 0.68);
        monsterBoxBand[ci].setBandPass(sampleRate, 520.0, 0.90);
        monsterClarityHp[ci].setHighPass(sampleRate, 1550.0, 0.70);
        monsterFormantBody[ci].setBandPass(sampleRate, 470.0, 0.76);
        monsterFormantChest[ci].setBandPass(sampleRate, 760.0, 0.80);
        monsterFormantHonkTrim[ci].setBandPass(sampleRate, 1360.0, 0.88);
        monsterBurrBand[ci].setBandPass(sampleRate, 6400.0, 1.00);
        monsterFullWetBodyBand[ci].setBandPass(sampleRate, 310.0, 0.66);

        funhouseHp[ci].setHighPass(sampleRate, 90.0, 0.70);
        funhousePresence[ci].setPeak(sampleRate, 1900.0, 0.88, 3.0);
        funhouseHarshTrim[ci].setPeak(sampleRate, 6100.0, 0.82, -2.5);
        funhouseAirLimit[ci].setLowPass(sampleRate, 11800.0, 0.64);
        funhouseBoxBand[ci].setBandPass(sampleRate, 560.0, 0.88);
        funhouseClarityHp[ci].setHighPass(sampleRate, 1700.0, 0.72);
        funhouseFormantFocus[ci].setBandPass(sampleRate, 2300.0, 0.86);
        funhouseFormantBody[ci].setBandPass(sampleRate, 760.0, 0.78);
        funhouseBurrBand[ci].setBandPass(sampleRate, 6900.0, 1.00);
        funhouseFullWetBodyBand[ci].setBandPass(sampleRate, 520.0, 0.64);
        robotConsonantHp[ci].setHighPass(sampleRate, 3200.0, 0.70);
        robotBurrBand[ci].setBandPass(sampleRate, 7600.0, 0.96);

        for (int band = 0; band < robotBandCount; ++band)
        {
            const auto bi = static_cast<std::size_t>(band);
            const auto q = band < 2 ? 2.0 : (band < 11 ? 3.0 : 3.8);
            robotModBands[ci][bi].setBandPass(sampleRate, robotCenters[bi], q);
            robotCarrierBands[ci][bi].setBandPass(sampleRate, robotCenters[bi], q);
        }
    }
}

void SpecialFxProcessor::process(juce::AudioBuffer<float>& buffer, core::SpecialFxType type) noexcept
{
    type = sanitiseSpecialFxType(type);

    if (type == core::SpecialFxType::none)
    {
        activeType = core::SpecialFxType::none;
        transitionMix = 0.0f;
        return;
    }

    if (type != activeType)
    {
        activeType = type;
        transitionMix = 0.0f;
    }

    processMonoCentered(buffer, type);
}

void SpecialFxProcessor::processMonoCentered(juce::AudioBuffer<float>& buffer, core::SpecialFxType type) noexcept
{
    const auto totalSamples = buffer.getNumSamples();
    const auto channelCount = buffer.getNumChannels();
    if (totalSamples <= 0 || channelCount <= 0 || monoScratch.empty())
        return;

    const auto capacity = static_cast<int>(monoScratch.size());
    for (int offset = 0; offset < totalSamples; offset += capacity)
    {
        const auto chunk = juce::jmin(capacity, totalSamples - offset);
        auto* mono = monoScratch.data();

        for (int sample = 0; sample < chunk; ++sample)
        {
            auto sum = 0.0f;
            for (int channel = 0; channel < channelCount; ++channel)
                sum += buffer.getSample(channel, offset + sample);
            mono[sample] = cleanSample(sum / static_cast<float>(channelCount), 1.2f);
        }

        float* monoWrite = mono;
        juce::AudioBuffer<float> monoBuffer(&monoWrite, 1, chunk);

        switch (type)
        {
            case core::SpecialFxType::telephone: processTelephone(monoBuffer); break;
            case core::SpecialFxType::robot: processRobot(monoBuffer); break;
            case core::SpecialFxType::electric: processElectric(monoBuffer); break;
            case core::SpecialFxType::monster: processMonster(monoBuffer); break;
            case core::SpecialFxType::minion: processMinion(monoBuffer); break;
            case core::SpecialFxType::funhouse: processFunhouse(monoBuffer); break;
            case core::SpecialFxType::none:
            default: break;
        }

        for (int channel = 0; channel < channelCount; ++channel)
        {
            auto* dest = buffer.getWritePointer(channel) + offset;
            for (int sample = 0; sample < chunk; ++sample)
                dest[sample] = cleanSample(mono[sample], 1.0f);
        }
    }
}

float SpecialFxProcessor::nextTransitionMix() noexcept
{
    transitionMix = juce::jmin(1.0f, transitionMix + transitionStep);
    return transitionMix;
}

float SpecialFxProcessor::updatePitchTracker(ElectricTracker& tracker, float x, bool quantizeToChromatic) noexcept
{
    const auto envAttack = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0016f));
    const auto envRelease = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.052f));
    tracker.env = envelopeFollow(x, tracker.env, envAttack, envRelease);

    const auto lowpassStep = onePoleStep(sampleRate, 0.00028);
    tracker.filtered += (cleanSample(x, 1.0f) - tracker.filtered) * lowpassStep;

    ++tracker.samplesSinceCrossing;
    const auto minSamples = static_cast<int>(sampleRate / 760.0);
    const auto maxSamples = static_cast<int>(sampleRate / 55.0);
    const auto gate = juce::jmax(0.00038f, tracker.env * 0.014f);
    const auto crossed = tracker.last <= 0.0f && tracker.filtered > gate;

    if (crossed)
    {
        const auto samples = tracker.samplesSinceCrossing;
        if (samples >= minSamples && samples <= maxSamples && tracker.env > 0.0032f)
        {
            auto measured = static_cast<float>(sampleRate / static_cast<double>(samples));
            if (tracker.pitchHistoryCount > 0)
            {
                const auto highGuard = quantizeToChromatic ? 1.55f : 1.90f;
                const auto lowGuard = quantizeToChromatic ? 0.62f : 0.54f;
                while (measured > tracker.rawPitchHz * highGuard && measured > 80.0f)
                    measured *= 0.5f;
                while (measured < tracker.rawPitchHz * lowGuard && measured < 380.0f)
                    measured *= 2.0f;
            }
            measured = juce::jlimit(55.0f, 760.0f, measured);
            tracker.pitchHistory[static_cast<std::size_t>(tracker.pitchHistoryIndex)] = measured;
            tracker.pitchHistoryIndex = (tracker.pitchHistoryIndex + 1) % static_cast<int>(tracker.pitchHistory.size());
            tracker.pitchHistoryCount = juce::jmin(static_cast<int>(tracker.pitchHistory.size()), tracker.pitchHistoryCount + 1);

            std::array<float, 5> sorted {};
            for (int i = 0; i < tracker.pitchHistoryCount; ++i)
                sorted[static_cast<std::size_t>(i)] = tracker.pitchHistory[static_cast<std::size_t>(i)];
            std::sort(sorted.begin(), sorted.begin() + tracker.pitchHistoryCount);
            const auto median = sorted[static_cast<std::size_t>(tracker.pitchHistoryCount / 2)];
            const auto stable = 1.0f - juce::jlimit(0.0f, 1.0f, std::abs(std::log2(median / juce::jmax(1.0f, tracker.rawPitchHz))) * 1.9f);
            tracker.rawPitchHz += (median - tracker.rawPitchHz) * (0.18f + 0.18f * stable);
            tracker.targetHz = quantizeToChromatic
                ? static_cast<float>(quantizeChromatic(tracker.rawPitchHz))
                : tracker.rawPitchHz;
            tracker.confidence += (juce::jlimit(0.0f, 1.0f, 0.34f + tracker.env * 7.5f + stable * 0.34f) - tracker.confidence) * 0.24f;
        }
        else
        {
            tracker.confidence += (0.0f - tracker.confidence) * 0.035f;
        }

        tracker.samplesSinceCrossing = 0;
    }
    else
    {
        tracker.samplesSinceCrossing = juce::jmin(tracker.samplesSinceCrossing, static_cast<int>(sampleRate));
        tracker.confidence += (0.0f - tracker.confidence) * (tracker.env > 0.003f ? 0.00018f : 0.0016f);
    }

    tracker.last = tracker.filtered;

    const auto retuneSeconds = quantizeToChromatic ? 0.0026 : 0.0105;
    const auto retune = onePoleStep(sampleRate, retuneSeconds);
    tracker.pitchHz += (tracker.targetHz - tracker.pitchHz) * retune;
    tracker.pitchHz = juce::jlimit(55.0f, 760.0f, tracker.pitchHz);
    tracker.rawPitchHz = juce::jlimit(55.0f, 760.0f, tracker.rawPitchHz);
    tracker.confidence = juce::jlimit(0.0f, 1.0f, tracker.confidence);
    return tracker.pitchHz;
}

float SpecialFxProcessor::adaptiveMonsterSemitones(float pitchHz) const noexcept
{
    pitchHz = juce::jlimit(70.0f, 420.0f, pitchHz);
    if (pitchHz >= 250.0f)
        return -5.9f;
    if (pitchHz >= 185.0f)
        return juce::jmap(pitchHz, 185.0f, 250.0f, -6.7f, -5.9f);
    if (pitchHz >= 135.0f)
        return juce::jmap(pitchHz, 135.0f, 185.0f, -6.4f, -7.4f);
    return juce::jmap(pitchHz, 70.0f, 135.0f, -4.8f, -6.4f);
}

float SpecialFxProcessor::adaptiveMinionSemitones(float pitchHz) const noexcept
{
    pitchHz = juce::jlimit(70.0f, 420.0f, pitchHz);
    if (pitchHz >= 245.0f)
        return 12.20f;
    if (pitchHz >= 190.0f)
        return juce::jmap(pitchHz, 190.0f, 245.0f, 13.20f, 12.20f);
    if (pitchHz >= 130.0f)
        return juce::jmap(pitchHz, 130.0f, 190.0f, 14.15f, 13.20f);
    return juce::jmap(pitchHz, 70.0f, 130.0f, 15.10f, 14.15f);
}

void SpecialFxProcessor::processCleanPitchBlock(juce::AudioBuffer<float>& buffer,
                                                core::SpecialFxType mode,
                                                float semitones,
                                                float formantSemitones,
                                                float formantBaseHz) noexcept
{
    const auto totalSamples = buffer.getNumSamples();
    if (totalSamples <= 0 || cleanPitchInput[0].empty() || cleanPitchOutput[0].empty())
        return;

    if (cleanPitchEngineType != mode)
    {
        cleanPitchEngineType = mode;
        cleanPitchSmoothedSemitones = semitones;
    }

    const auto capacity = static_cast<int>(cleanPitchInput[0].size());
    const auto actualChannels = juce::jlimit(1, maxFxChannels, buffer.getNumChannels());
    const auto glideSeconds = kHsStylePitchQualitySmoothing(mode);

    for (int offset = 0; offset < totalSamples; offset += capacity)
    {
        const auto chunk = juce::jmin(capacity, totalSamples - offset);
        const auto glide = static_cast<float>(1.0 - std::exp(-static_cast<double>(chunk) / juce::jmax(1.0, sampleRate * glideSeconds)));
        cleanPitchSmoothedSemitones += (semitones - cleanPitchSmoothedSemitones) * glide;
        cleanPitchEngine.setTransposeSemitones(cleanPitchSmoothedSemitones, static_cast<float>(11000.0 / sampleRate));
        cleanPitchEngine.setFormantSemitones(formantSemitones, true);
        cleanPitchEngine.setFormantBase(juce::jlimit(70.0f, 320.0f, formantBaseHz) / static_cast<float>(sampleRate));

        for (int channel = 0; channel < maxFxChannels; ++channel)
        {
            auto* input = cleanPitchInput[static_cast<std::size_t>(channel)].data();
            const auto sourceChannel = channel < buffer.getNumChannels() ? channel : 0;
            const auto* source = buffer.getReadPointer(sourceChannel) + offset;
            for (int sample = 0; sample < chunk; ++sample)
                input[sample] = cleanSample(source[sample], 1.2f);
        }

        cleanPitchEngine.process(cleanPitchInputPtrs.data(), chunk, cleanPitchOutputPtrs.data(), chunk);

        for (int channel = 0; channel < actualChannels; ++channel)
        {
            auto* dest = buffer.getWritePointer(channel) + offset;
            const auto* output = cleanPitchOutput[static_cast<std::size_t>(channel)].data();
            for (int sample = 0; sample < chunk; ++sample)
                dest[sample] = cleanSample(output[sample], 1.0f);
        }
    }
}

float SpecialFxProcessor::kHsStylePitchQualitySmoothing(core::SpecialFxType mode) const noexcept
{
    if (mode == core::SpecialFxType::electric)
        return 0.0010f;
    if (mode == core::SpecialFxType::funhouse)
        return 0.032f;
    return 0.012f;
}

float SpecialFxProcessor::applyDynamicBoxControl(int channel,
                                                 float x,
                                                 std::array<Biquad, maxFxChannels>& boxBand,
                                                 std::array<float, maxFxChannels>& boxEnv,
                                                 float threshold,
                                                 float depth) noexcept
{
    const auto index = static_cast<std::size_t>(stateIndexForChannel(channel));
    const auto box = boxBand[index].process(x);
    const auto attack = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0028f));
    const auto release = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.075f));
    auto& env = boxEnv[index];
    env = envelopeFollow(box, env, attack, release);

    const auto local = std::abs(x) + 0.010f;
    const auto dominance = env / (env + local);
    const auto over = juce::jlimit(0.0f, 1.0f, (dominance - threshold) * 5.6f + (env - 0.014f) * 10.0f);
    const auto reduction = depth * over;
    return cleanSample(x - box * reduction, 1.0f);
}

float SpecialFxProcessor::applySpecialFxDeBurr(int channel,
                                               float x,
                                               std::array<Biquad, maxFxChannels>& burrBand,
                                               std::array<float, maxFxChannels>& burrEnv,
                                               float threshold,
                                               float depth) noexcept
{
    const auto index = static_cast<std::size_t>(stateIndexForChannel(channel));
    const auto burr = burrBand[index].process(x);
    const auto attack = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0012f));
    const auto release = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.036f));
    auto& env = burrEnv[index];
    env = envelopeFollow(burr, env, attack, release);

    const auto local = std::abs(x) + 0.012f;
    const auto dominance = env / (env + local);
    const auto over = juce::jlimit(0.0f, 1.0f, (dominance - threshold) * 6.0f + (env - 0.010f) * 7.5f);
    return cleanSample(x - burr * (depth * over), 1.0f);
}

float SpecialFxProcessor::applyPitchFxFullWetBodyReject(int channel,
                                                        float x,
                                                        std::array<Biquad, maxFxChannels>& bodyBand,
                                                        std::array<float, maxFxChannels>& bodyEnv,
                                                        float threshold,
                                                        float depth) noexcept
{
    // no direct dry branch for pitch FX: this only trims centered body-band dominance in the wet signal.
    const auto index = static_cast<std::size_t>(stateIndexForChannel(channel));
    const auto body = bodyBand[index].process(x);
    const auto attack = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0018f));
    const auto release = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.045f));
    auto& env = bodyEnv[index];
    env = envelopeFollow(body, env, attack, release);

    const auto local = std::abs(x) + 0.018f;
    const auto dominance = env / (env + local);
    const auto voiced = juce::jlimit(0.0f, 1.0f, (env - 0.0045f) * 36.0f);
    const auto over = juce::jlimit(0.0f, 1.0f, (dominance - threshold) * 4.8f) * voiced;
    return cleanSample(x - body * (depth * kA4LPitchFxFullWetBodyReject * over), 1.0f);
}

float SpecialFxProcessor::applyPitchFxQualityPolish(int channel,
                                                    float x,
                                                    std::array<Biquad, maxFxChannels>& burrBand,
                                                    std::array<float, maxFxChannels>& burrEnv,
                                                    float threshold,
                                                    float depth) noexcept
{
    const auto cleaned = applySpecialFxDeBurr(channel, x, burrBand, burrEnv, threshold, depth * kA4LPitchFxQualityPolish);
    return cleanSample(x + (cleaned - x) * 0.92f, 1.0f);
}

float SpecialFxProcessor::applyMonsterFormantCharacter(int channel, float x, float monsterFormantDownAmount) noexcept
{
    const auto index = static_cast<std::size_t>(stateIndexForChannel(channel));
    const auto amount = juce::jlimit(0.0f, 1.0f, monsterFormantDownAmount);
    const auto body = monsterFormantBody[index].process(x);
    const auto chest = monsterFormantChest[index].process(x);
    const auto honk = monsterFormantHonkTrim[index].process(x);
    auto y = x + body * (0.27f * amount) + chest * (0.17f * amount) - honk * (0.10f * amount);
    return cleanSample(y, 1.0f);
}

float SpecialFxProcessor::applyMinionFormantCharacter(int channel, float x, float minionFormantUpAmount) noexcept
{
    const auto index = static_cast<std::size_t>(stateIndexForChannel(channel));
    const auto amount = juce::jlimit(0.0f, 1.0f, minionFormantUpAmount);
    const auto body = minionFormantBody[index].process(x);
    const auto focus = minionFormantFocus[index].process(x);
    const auto smile = minionFormantSmile[index].process(x);
    auto y = x * (1.0f - 0.10f * amount)
        - body * (0.36f * amount)
        + focus * (0.79f * amount)
        + smile * (0.58f * amount);
    return cleanSample(y, 1.0f);
}

float SpecialFxProcessor::applyFunhouseFormantPolish(int channel, float x, float amount) noexcept
{
    const auto index = static_cast<std::size_t>(stateIndexForChannel(channel));
    const auto a = juce::jlimit(0.0f, 1.0f, amount);
    const auto focus = funhouseFormantFocus[index].process(x);
    const auto body = funhouseFormantBody[index].process(x);
    auto y = x + focus * (0.10f * a) - body * (0.045f * a);
    return cleanSample(y, 1.0f);
}

float SpecialFxProcessor::robotSpeechBandWeight(int band) const noexcept
{
    if (band < 3)
        return 0.007f;
    if (band < 5)
        return 0.052f;
    if (band < 10)
        return kA4LRobotSpeechWeight;
    if (band < 13)
        return 1.64f;
    return 0.185f;
}

float SpecialFxProcessor::applyRobotClarityVocoder(int channel,
                                                   float sawCarrierBand,
                                                   float robotEnvelope,
                                                   int band,
                                                   float env) noexcept
{
    juce::ignoreUnused(channel);
    const auto speechBand = band >= 5 && band < 11;
    const auto consonantBand = band >= 10 && band < 13;
    const auto robotClarityFloor = speechBand ? env * 0.0042f : (consonantBand ? env * 0.0022f : 0.0f);
    const auto robotEnvelopeDepth = speechBand ? kA4LRobotEnvelopeDepthSpeech
        : (consonantBand ? kA4LRobotEnvelopeDepthConsonant : kA4LRobotEnvelopeDepthOther);
    const auto shapedEnvelope = robotEnvelope * robotEnvelopeDepth + robotClarityFloor;
    return sawCarrierBand * shapedEnvelope * robotSpeechBandWeight(band);
}

void SpecialFxProcessor::processTelephone(juce::AudioBuffer<float>& buffer) noexcept
{
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto mix = nextTransitionMix();
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* samples = buffer.getWritePointer(channel);
            const auto index = static_cast<std::size_t>(stateIndexForChannel(channel));
            const auto dry = cleanSample(samples[sample], 1.2f);
            auto y = telephoneHp[index].process(dry);
            y = telephonePresence[index].process(y);
            y = telephoneBite[index].process(y);
            y = telephoneLp[index].process(y);
            y = telephoneGuardLp[index].process(y);
            const auto grit = softClip(y + 0.10f * y * std::abs(y), 2.35f, 0.70f);
            const auto wet = cleanSample(grit * 1.10f, 1.0f);
            samples[sample] = cleanSample(dry + (wet - dry) * mix, 1.0f);
        }
    }
}

float SpecialFxProcessor::processElectricSample(int channel, float x) noexcept
{
    const auto index = static_cast<std::size_t>(stateIndexForChannel(channel));
    const auto analysisIndex = static_cast<std::size_t>(0);
    const auto targetHz = juce::jlimit(65.0f, 680.0f, electricTrackers[analysisIndex].targetHz);
    auto& phaseTracker = electricTrackers[index];
    const auto dt = static_cast<double>(targetHz) / sampleRate;
    phaseTracker.phase += dt;
    if (phaseTracker.phase >= 1.0)
        phaseTracker.phase -= std::floor(phaseTracker.phase);

    const auto phase = static_cast<float>(phaseTracker.phase);
    const auto anchor = (std::sin(juce::MathConstants<float>::twoPi * phase) * 0.70f
                         + std::sin(juce::MathConstants<float>::twoPi * phase * 2.0f) * 0.19f
                         + std::sin(juce::MathConstants<float>::twoPi * phase * 3.0f) * 0.07f
                         + std::sin(juce::MathConstants<float>::twoPi * phase * 4.0f) * 0.04f)
        * juce::jlimit(0.0f, 0.27f, electricTrackers[analysisIndex].env * 2.5f);
    const auto shine = electricShine[index].process(x);
    const auto consonants = electricConsonantHp[index].process(x);
    auto tunedBody = cleanSample(x * 0.44f + anchor * 2.48f + consonants * 0.040f, 1.0f);
    tunedBody = electricPresence[static_cast<std::size_t>(index)].process(tunedBody);
    tunedBody = electricHarshTrim[static_cast<std::size_t>(index)].process(tunedBody);
    return cleanSample(softClip(tunedBody + shine * 0.050f, 1.30f, 0.92f), 1.0f);
}

float SpecialFxProcessor::analyseHardTuneShift(juce::AudioBuffer<float>& buffer) noexcept
{
    auto& tracker = electricTrackers[0];
    auto weightedShift = 0.0f;
    auto weightSum = 0.0f;

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        auto mono = 0.0f;
        for (int channel = 0; channel < juce::jmin(buffer.getNumChannels(), maxFxChannels); ++channel)
            mono += buffer.getSample(channel, sample);
        mono /= static_cast<float>(juce::jmax(1, juce::jmin(buffer.getNumChannels(), maxFxChannels)));

        updatePitchTracker(tracker, mono, true);
        const auto rawHz = juce::jlimit(65.0f, 680.0f, tracker.rawPitchHz);
        const auto targetHz = juce::jlimit(65.0f, 680.0f, static_cast<float>(quantizeChromatic(rawHz)));
        tracker.targetHz = targetHz;

        if (tracker.confidence > 0.08f && tracker.env > 0.0025f)
        {
            const auto shift = juce::jlimit(-4.0f, 4.0f, static_cast<float>(12.0 * std::log2(targetHz / rawHz)));
            const auto weight = juce::jlimit(0.0f, 1.0f, tracker.confidence * 1.2f);
            weightedShift += shift * weight;
            weightSum += weight;
        }
    }

    const auto targetShift = weightSum > 0.001f ? weightedShift / weightSum : tracker.shiftSemitones;
    tracker.shiftSemitones += (targetShift - tracker.shiftSemitones) * 0.98f;
    return juce::jlimit(-4.0f, 4.0f, tracker.shiftSemitones);
}

void SpecialFxProcessor::processElectric(juce::AudioBuffer<float>& buffer) noexcept
{
    const auto semitones = analyseHardTuneShift(buffer);
    processCleanPitchBlock(buffer, core::SpecialFxType::electric, semitones, 0.0f, electricTrackers[0].rawPitchHz);

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto mix = nextTransitionMix();
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* samples = buffer.getWritePointer(channel);
            const auto dry = cleanSample(samples[sample], 1.2f);
            const auto wet = processElectricSample(channel, dry);
            juce::ignoreUnused(mix);
            samples[sample] = cleanSample(wet, 1.0f);
        }
    }
}

void SpecialFxProcessor::processMinion(juce::AudioBuffer<float>& buffer) noexcept
{
    auto& tracker = minionTrackers[0];
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        auto mono = 0.0f;
        for (int channel = 0; channel < juce::jmin(buffer.getNumChannels(), maxFxChannels); ++channel)
            mono += buffer.getSample(channel, sample);
        mono /= static_cast<float>(juce::jmax(1, juce::jmin(buffer.getNumChannels(), maxFxChannels)));
        updatePitchTracker(tracker, mono, false);
    }

    const auto semitones = adaptiveMinionSemitones(tracker.rawPitchHz);
    processCleanPitchBlock(buffer, core::SpecialFxType::minion, semitones, 0.0f, tracker.rawPitchHz);

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto mix = nextTransitionMix();
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* samples = buffer.getWritePointer(channel);
            const auto index = static_cast<std::size_t>(stateIndexForChannel(channel));
            auto y = cleanSample(samples[sample], 1.0f);
            y = applyMinionFormantCharacter(channel, y, kA4LMinionFormantAmount);
            y = applyPitchFxFullWetBodyReject(channel, y, minionFullWetBodyBand, minionFullWetBodyEnv, 0.17f, 0.38f);
            y = applyDynamicBoxControl(channel, y, minionBoxBand, minionBoxEnv, 0.20f, 0.58f);
            y = minionHp[index].process(y);
            y = minionPresence[index].process(y);
            y = cleanSample(y + minionClarityHp[index].process(y) * 0.52f, 1.0f);
            y = minionHarshTrim[index].process(y);
            y = minionAirLimit[index].process(y);
            y = applyDynamicBoxControl(channel, y, minionBoxBand, minionBoxEnv, 0.20f, 0.34f);
            y = applyPitchFxQualityPolish(channel, y, minionBurrBand, minionBurrEnv, 0.25f, 0.34f);
            const auto wet = cleanSample(softClip(y, 1.03f, 0.98f), 1.0f);
            juce::ignoreUnused(mix);
            samples[sample] = cleanSample(wet, 1.0f);
        }
    }
}

void SpecialFxProcessor::processMonster(juce::AudioBuffer<float>& buffer) noexcept
{
    auto& tracker = monsterTrackers[0];
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        auto mono = 0.0f;
        for (int channel = 0; channel < juce::jmin(buffer.getNumChannels(), maxFxChannels); ++channel)
            mono += buffer.getSample(channel, sample);
        mono /= static_cast<float>(juce::jmax(1, juce::jmin(buffer.getNumChannels(), maxFxChannels)));
        updatePitchTracker(tracker, mono, false);
    }

    const auto semitones = adaptiveMonsterSemitones(tracker.rawPitchHz);
    processCleanPitchBlock(buffer, core::SpecialFxType::monster, semitones, 0.0f, tracker.rawPitchHz);

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto mix = nextTransitionMix();
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* samples = buffer.getWritePointer(channel);
            const auto index = static_cast<std::size_t>(stateIndexForChannel(channel));
            auto y = cleanSample(samples[sample], 1.0f);
            y = applyMonsterFormantCharacter(channel, y, kA4LMonsterFormantAmount);
            y = applyPitchFxFullWetBodyReject(channel, y, monsterFullWetBodyBand, monsterFullWetBodyEnv, 0.27f, 0.08f);
            y = applyDynamicBoxControl(channel, y, monsterBoxBand, monsterBoxEnv, 0.20f, 0.58f);
            y = monsterHp[index].process(y);
            y = monsterMudTrim[index].process(y);
            y = monsterPresence[index].process(y);
            y = monsterDarkLimit[index].process(y);
            y = applyDynamicBoxControl(channel, y, monsterBoxBand, monsterBoxEnv, 0.20f, 0.32f);
            y = applyPitchFxQualityPolish(channel, y, monsterBurrBand, monsterBurrEnv, 0.27f, 0.28f);
            const auto confidenceGrowl = 0.040f + tracker.confidence * 0.030f;
            const auto growl = softClip(y + confidenceGrowl * y * std::abs(y), 1.26f, 0.96f);
            const auto wet = cleanSample(growl * 1.01f, 1.0f);
            juce::ignoreUnused(mix);
            samples[sample] = cleanSample(wet, 1.0f);
        }
    }
}

float SpecialFxProcessor::nextFunhouseSemitones(int sampleCount) noexcept
{
    auto& tracker = funhouseTrackers[0];
    auto& lfo = funhouseLfoPhase[0];
    auto& drift = funhouseDriftPhase[0];
    lfo += kA4LFunhouseRateHz * static_cast<double>(sampleCount) / sampleRate;
    drift += 0.137 * static_cast<double>(sampleCount) / sampleRate;
    if (lfo >= 1.0)
        lfo -= std::floor(lfo);
    if (drift >= 1.0)
        drift -= std::floor(drift);

    const auto mainWave = std::sin(juce::MathConstants<double>::twoPi * lfo);
    const auto secondary = std::sin(juce::MathConstants<double>::twoPi * (lfo * 0.51 + 0.17));
    const auto driftWave = std::sin(juce::MathConstants<double>::twoPi * drift);
    const auto effectiveDepth = kA4LFunhouseDepthSemitones * 0.86;
    const auto upwardReach = mainWave > 0.0 ? mainWave * kA4LFunhouseUpwardBias : mainWave * 0.08;
    const auto targetSemitones = static_cast<float>(mainWave * effectiveDepth
                                                    + secondary * 0.75
                                                    + driftWave * 0.36
                                                    + upwardReach);
    const auto glide = static_cast<float>(1.0 - std::exp(-static_cast<double>(sampleCount) / juce::jmax(1.0, sampleRate * 0.040)));
    tracker.shiftSemitones += (targetSemitones - tracker.shiftSemitones) * glide;
    return tracker.shiftSemitones;
}

void SpecialFxProcessor::processFunhouse(juce::AudioBuffer<float>& buffer) noexcept
{
    const auto semitones = nextFunhouseSemitones(buffer.getNumSamples());
    processCleanPitchBlock(buffer, core::SpecialFxType::funhouse, semitones, 0.0f, 180.0f);

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto mix = nextTransitionMix();
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* samples = buffer.getWritePointer(channel);
            const auto index = static_cast<std::size_t>(stateIndexForChannel(channel));
            auto y = cleanSample(samples[sample], 1.0f);
            y = applyFunhouseFormantPolish(channel, y, 0.58f);
            y = applyPitchFxFullWetBodyReject(channel, y, funhouseFullWetBodyBand, funhouseFullWetBodyEnv, 0.19f, 0.24f);
            y = applyDynamicBoxControl(channel, y, funhouseBoxBand, funhouseBoxEnv, 0.21f, 0.42f);
            y = funhouseHp[index].process(y);
            y = funhousePresence[index].process(y);
            y = funhouseHarshTrim[index].process(y);
            y = funhouseAirLimit[index].process(y);
            y = applyDynamicBoxControl(channel, y, funhouseBoxBand, funhouseBoxEnv, 0.21f, 0.28f);
            y = applyPitchFxQualityPolish(channel, y, funhouseBurrBand, funhouseBurrEnv, 0.27f, 0.24f);
            const auto wet = cleanSample(softClip(y, 1.02f, 0.99f), 1.0f);
            juce::ignoreUnused(mix);
            samples[sample] = cleanSample(wet, 1.0f);
        }
    }
}

float SpecialFxProcessor::nextNoise(int channel) noexcept
{
    const auto index = stateIndexForChannel(channel);
    auto& seed = noiseState[static_cast<std::size_t>(index)];
    seed = seed * 1664525u + 1013904223u;
    return static_cast<float>((static_cast<int>((seed >> 8) & 0xffffu) / 32768.0) - 1.0);
}

float SpecialFxProcessor::processRobotSample(int channel, float x) noexcept
{
    const auto index = stateIndexForChannel(channel);
    auto& tracker = robotTrackers[static_cast<std::size_t>(index)];
    updatePitchTracker(tracker, x, false);

    const auto voiceTilt = juce::jlimit(-0.035f, 0.035f, (tracker.rawPitchHz - 170.0f) / 3600.0f);
    const auto carrierHz = robotCarrierC4Hz * (1.0f + (tracker.confidence > 0.08f ? voiceTilt : 0.0f));
    const auto carrier = polySawCarrier(channel, carrierHz, tracker.env);

    const auto attack = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.004f));
    const auto release = std::exp(-1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.045f));
    auto sum = 0.0f;

    for (int band = 0; band < robotBandCount; ++band)
    {
        const auto voiceModulator = robotModBands[static_cast<std::size_t>(index)][static_cast<std::size_t>(band)].process(x);
        auto& robotEnvelope = robotEnvelopes[static_cast<std::size_t>(index)][static_cast<std::size_t>(band)];
        robotEnvelope = envelopeFollow(voiceModulator, robotEnvelope, attack, release);
        const auto sawCarrierBand = robotCarrierBands[static_cast<std::size_t>(index)][static_cast<std::size_t>(band)].process(carrier);
        sum += applyRobotClarityVocoder(channel, sawCarrierBand, robotEnvelope, band, tracker.env);
    }

    auto vocoded = cleanSample(softClip(sum * 4.50f, 1.03f, 1.00f), 1.0f);
    vocoded = applySpecialFxDeBurr(channel, vocoded, robotBurrBand, robotBurrEnv, 0.27f, 0.20f);
    return cleanSample(vocoded, 1.0f);
}

float SpecialFxProcessor::advanceRobotSawPhase(double& phase, double hz) const noexcept
{
    const auto dt = juce::jlimit(1.0e-6, 0.45, hz / sampleRate);
    phase += dt;
    if (phase >= 1.0)
        phase -= std::floor(phase);

    return static_cast<float>(2.0 * phase - 1.0) - polyBlep(phase, dt);
}

float SpecialFxProcessor::polySawCarrier(int channel, float carrierHz, float env) noexcept
{
    const auto index = stateIndexForChannel(channel);
    const auto ci = static_cast<std::size_t>(index);
    auto& heldHz = robotCarrierHeldHz[ci];
    const auto targetHz = juce::jlimit(190.0f, 335.0f, carrierHz);
    if (heldHz <= 1.0f)
        heldHz = targetHz;

    const auto pitchStep = onePoleStep(sampleRate, env > 0.004f ? 0.010 : 0.065);
    heldHz += (targetHz - heldHz) * pitchStep;
    heldHz = juce::jlimit(190.0f, 335.0f, heldHz);

    const auto root = advanceRobotSawPhase(robotCarrierPhaseRoot[ci], heldHz);
    const auto octave = advanceRobotSawPhase(robotCarrierPhaseOctave[ci], heldHz * 2.0);

    const auto harmonic = root * 0.70f + octave * 0.30f;
    return cleanSample(softClip(harmonic * (0.85f + juce::jlimit(0.0f, 1.0f, env * 3.0f) * 0.15f), 1.12f, 0.90f), 1.0f);
}

void SpecialFxProcessor::processRobot(juce::AudioBuffer<float>& buffer) noexcept
{
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto mix = nextTransitionMix();
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* samples = buffer.getWritePointer(channel);
            const auto dry = cleanSample(samples[sample], 1.2f);
            const auto wet = processRobotSample(channel, dry);
            juce::ignoreUnused(mix);
            samples[sample] = cleanSample(wet, 1.0f);
        }
    }
}
} // namespace supervox::dsp
