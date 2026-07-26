#pragma once

#include <array>
#include "AI/AiFrontend.h"
#include "Core/SpecialFxTypes.h"
#include "DSP/SmartMicLevel.h"
#include "Parameters/SuperVoxParameters.h"

namespace supervox::dsp
{
struct RealtimeState
{
    float goAmount = 0.65f;
    bool beastMode = false;
    bool languageCn = false;
    float inputGainDb = 0.0f;
    float outputGainDb = 0.0f;
    SmartMicLevel::Profile smartMicLevelProfile = SmartMicLevel::Profile::off;
    bool globalInputMute = false;
    core::SpecialFxType specialFxType = core::SpecialFxType::none;
    params::ModeSelect mode = params::ModeSelect::streamer;
    int presetIndex = 0;
    ai::CleanupProfile aiCleanupProfile = ai::CleanupProfile::streamer;
    float aiResidualNoiseConfidence = 0.0f;
    params::RoutingOrder routingOrder = params::RoutingOrder::eqCompColor;
    std::array<int, 5> routeOrder { 0, 1, 2, 3, 4 };
    bool eqEnable = true;
    bool compEnable = true;
    bool compSmart = true;
    float compThresholdDb = -24.0f;
    float compRatio = 6.0f;
    float compAttackMs = 19.7f;
    float compReleaseMs = 249.0f;
    float compGainDb = 7.0f;
    bool eqSmart = true;
    float eqFrequencyHz = 3200.0f;
    float eqGainDb = 3.0f;
    std::array<float, 5> eqFreqHz { 180.0f, 800.0f, 2000.0f, 6000.0f, 12000.0f };
    std::array<float, 5> eqGainDbBands { 2.2f, -4.2f, -1.2f, 4.2f, 3.0f };
    bool airExciterEnable = true;
    float airFreqHz = 11000.0f;
    float airMix = 0.72f;
    float smartEqMix = 0.70f;
    float crushAmount = 0.50f;
    float colorDrive = 0.58f;
    float parallelCompAmount = 0.50f;
    float parallelCompAttackMs = 19.7f;
    float parallelCompReleaseMs = 249.0f;
    float widenerAmount = 0.35f;
    float wideRate = 0.85f;
    float spaceAmount = 0.20f;
    params::SpaceRouting spaceRouting = params::SpaceRouting::delayIntoReverb;
    float reverbMix = 1.0f;
    bool reverbSmart = true;
    float reverbLengthSec = 3.5f;
    float reverbPredelayMs = 60.0f;
    float reverbHighCutHz = 6000.0f;
    float reverbLowCutHz = 800.0f;
    float reverbDampHighHz = 3000.0f;
    float reverbDampLowHz = 900.0f;
    float delayAmount = 0.18f;
    bool delaySmart = true;
    bool delayBpmSync = false;
    params::DelayMode delayMode = params::DelayMode::pingPong;
    float delayLeftMs = 125.0f;
    float delayRightMs = 188.0f;
    params::DelayDivision delayLeftDivision = params::DelayDivision::eighth;
    params::DelayDivision delayRightDivision = params::DelayDivision::eighthDotted;
    float tempoBpm = 120.0f;
    float delayFeedback = 0.30f;
    bool tubeMod1 = true;
    bool tubeMod2 = false;
};

RealtimeState readRealtimeState(const params::ParameterHandles& handles) noexcept;
} // namespace supervox::dsp
