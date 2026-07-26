#include "RealtimeState.h"

namespace supervox::dsp
{
namespace
{
float load01(std::atomic<float>* value, float fallback) noexcept
{
    return value != nullptr ? juce::jlimit(0.0f, 1.0f, value->load(std::memory_order_relaxed)) : fallback;
}

float loadValue(std::atomic<float>* value, float fallback) noexcept
{
    return value != nullptr ? value->load(std::memory_order_relaxed) : fallback;
}

bool loadBool(std::atomic<float>* value, bool fallback) noexcept
{
    return value != nullptr ? value->load(std::memory_order_relaxed) >= 0.5f : fallback;
}

SmartMicLevel::Profile loadSmartMicProfile(std::atomic<float>* value, SmartMicLevel::Profile fallback) noexcept
{
    if (value == nullptr)
        return fallback;

    const auto index = juce::jlimit(0, 4, static_cast<int>(value->load(std::memory_order_relaxed) + 0.5f));
    return static_cast<SmartMicLevel::Profile>(index);
}

core::SpecialFxType loadSpecialFxType(std::atomic<float>* value, core::SpecialFxType fallback) noexcept
{
    if (value == nullptr)
        return fallback;

    const auto index = static_cast<int>(value->load(std::memory_order_relaxed) + 0.5f);
    return index == static_cast<int>(core::SpecialFxType::telephone) ? core::SpecialFxType::telephone
                                                                     : core::SpecialFxType::none;
}
}

RealtimeState readRealtimeState(const params::ParameterHandles& h) noexcept
{
    RealtimeState s;
    s.goAmount = load01(h.goAmount, s.goAmount);
    s.beastMode = loadBool(h.beastMode, s.beastMode);
    s.languageCn = loadBool(h.languageCn, s.languageCn);
    s.inputGainDb = juce::jlimit(-60.0f, 12.0f, loadValue(h.inputGainDb, s.inputGainDb));
    s.outputGainDb = juce::jlimit(-60.0f, 12.0f, loadValue(h.outputGainDb, s.outputGainDb));
    s.smartMicLevelProfile = loadSmartMicProfile(h.smartMicLevelProfile, s.smartMicLevelProfile);
    s.globalInputMute = loadBool(h.globalInputMute, s.globalInputMute);
    s.specialFxType = loadSpecialFxType(h.specialFxType, s.specialFxType);

    const auto modeIndex = static_cast<int>(loadValue(h.modeSelect, 0.0f) + 0.5f);
    s.mode = modeIndex == 1 ? params::ModeSelect::vocalist : params::ModeSelect::streamer;
    const auto storedPresetIndex = static_cast<int>(loadValue(h.presetSelect, 0.0f) + 0.5f);
    if (s.mode == params::ModeSelect::vocalist)
        s.presetIndex = juce::jlimit(0, 7, storedPresetIndex);
    else
        s.presetIndex = storedPresetIndex >= 0 && storedPresetIndex <= 6 ? storedPresetIndex : 0;
    if (s.mode == params::ModeSelect::vocalist)
        s.aiCleanupProfile = ai::CleanupProfile::natural;
    else if (s.presetIndex == 4)
        s.aiCleanupProfile = ai::CleanupProfile::noiseSafe;
    else if (s.presetIndex == 5)
        s.aiCleanupProfile = ai::CleanupProfile::lowLatency;
    else
        s.aiCleanupProfile = ai::CleanupProfile::streamer;

    const auto routeIndex = static_cast<int>(loadValue(h.routingOrder, 0.0f) + 0.5f);
    s.routingOrder = routeIndex == 1 ? params::RoutingOrder::compEqColor : params::RoutingOrder::eqCompColor;
    std::array<bool, 5> used {};
    for (std::size_t i = 0; i < s.routeOrder.size(); ++i)
    {
        const auto module = juce::jlimit(0, 4, static_cast<int>(loadValue(h.routeModules[i], static_cast<float>(i)) + 0.5f));
        if (! used[static_cast<std::size_t>(module)])
        {
            s.routeOrder[i] = module;
            used[static_cast<std::size_t>(module)] = true;
        }
        else
        {
            for (int fallback = 0; fallback < 5; ++fallback)
            {
                if (! used[static_cast<std::size_t>(fallback)])
                {
                    s.routeOrder[i] = fallback;
                    used[static_cast<std::size_t>(fallback)] = true;
                    break;
                }
            }
        }
    }

    s.eqEnable = loadBool(h.eqEnable, s.eqEnable);
    s.compSmart = loadBool(h.compSmart, s.compSmart);
    s.compEnable = loadBool(h.compEnable, s.compEnable);
    s.compThresholdDb = loadValue(h.compThreshold, s.compThresholdDb);
    s.compRatio = loadValue(h.compRatio, s.compRatio);
    s.compAttackMs = loadValue(h.compAttack, s.compAttackMs);
    s.compReleaseMs = loadValue(h.compRelease, s.compReleaseMs);
    s.compGainDb = loadValue(h.compGain, s.compGainDb);
    s.eqSmart = loadBool(h.eqSmart, s.eqSmart);
    s.eqFrequencyHz = loadValue(h.eqFrequency, s.eqFrequencyHz);
    s.eqGainDb = loadValue(h.eqGain, s.eqGainDb);
    for (std::size_t i = 0; i < s.eqFreqHz.size(); ++i)
    {
        s.eqFreqHz[i] = loadValue(h.eqFreq[i], s.eqFreqHz[i]);
        s.eqGainDbBands[i] = loadValue(h.eqGainBands[i], s.eqGainDbBands[i]);
    }
    s.airExciterEnable = loadBool(h.airExciterEnable, s.airExciterEnable);
    s.airFreqHz = loadValue(h.airFreq, s.airFreqHz);
    s.airMix = load01(h.airMix, s.airMix);
    s.smartEqMix = load01(h.smartEqMix, s.smartEqMix);
    if (s.mode == params::ModeSelect::vocalist && ! s.beastMode)
        s.smartEqMix = juce::jlimit(0.0f, 1.0f, s.smartEqMix * 1.07f);
    s.crushAmount = load01(h.crushAmount, s.crushAmount);
    s.colorDrive = load01(h.colorDrive, s.colorDrive);
    s.parallelCompAmount = load01(h.parallelCompAmount, s.parallelCompAmount);
    s.parallelCompAttackMs = loadValue(h.parallelCompAttack, s.parallelCompAttackMs);
    s.parallelCompReleaseMs = loadValue(h.parallelCompRelease, s.parallelCompReleaseMs);
    s.widenerAmount = load01(h.widenerAmount, s.widenerAmount);
    s.wideRate = loadValue(h.wideRate, s.wideRate);
    s.spaceAmount = load01(h.spaceAmount, s.spaceAmount);
    const auto spaceRoutingIndex = static_cast<int>(loadValue(h.spaceRouting, 0.0f) + 0.5f);
    s.spaceRouting = spaceRoutingIndex == 1 ? params::SpaceRouting::reverbIntoDelay
                                            : params::SpaceRouting::delayIntoReverb;
    s.reverbMix = load01(h.reverbMix, s.reverbMix);
    s.reverbSmart = loadBool(h.reverbSmart, s.reverbSmart);
    s.reverbLengthSec = loadValue(h.reverbLength, s.reverbLengthSec);
    s.reverbPredelayMs = loadValue(h.reverbPredelay, s.reverbPredelayMs);
    s.reverbHighCutHz = loadValue(h.reverbHighCut, s.reverbHighCutHz);
    s.reverbLowCutHz = loadValue(h.reverbLowCut, s.reverbLowCutHz);
    s.reverbDampHighHz = loadValue(h.reverbDampHigh, s.reverbDampHighHz);
    s.reverbDampLowHz = loadValue(h.reverbDampLow, s.reverbDampLowHz);
    s.delayAmount = load01(h.delayAmount, s.delayAmount);
    s.delaySmart = loadBool(h.delaySmart, s.delaySmart);
    s.delayBpmSync = loadBool(h.delayBpmSync, s.delayBpmSync);
    s.delayLeftMs = loadValue(h.delayLeftMs, s.delayLeftMs);
    s.delayRightMs = loadValue(h.delayRightMs, s.delayRightMs);
    s.delayFeedback = loadValue(h.delayFeedback, s.delayFeedback);
    const auto crushTubeMode = loadBool(h.tubeMod2, s.tubeMod2);
    s.tubeMod2 = crushTubeMode;
    s.tubeMod1 = ! crushTubeMode;

    const auto delayIndex = static_cast<int>(loadValue(h.delayMode, 0.0f) + 0.5f);
    s.delayMode = delayIndex == 1 ? params::DelayMode::tapeStereo
        : delayIndex == 2 ? params::DelayMode::mono
        : params::DelayMode::pingPong;

    const auto leftDivision = juce::jlimit(0, 6, static_cast<int>(loadValue(h.delayLeftDivision, 1.0f) + 0.5f));
    const auto rightDivision = juce::jlimit(0, 6, static_cast<int>(loadValue(h.delayRightDivision, 2.0f) + 0.5f));
    s.delayLeftDivision = static_cast<params::DelayDivision>(leftDivision);
    s.delayRightDivision = static_cast<params::DelayDivision>(rightDivision);

    return s;
}
} // namespace supervox::dsp
