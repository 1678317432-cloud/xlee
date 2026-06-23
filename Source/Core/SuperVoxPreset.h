#pragma once

#include <array>
#include <cstddef>
#include "Core/SpecialFxTypes.h"

namespace supervox::core
{
enum class Category { Streamer = 0, Music = 1 };
enum class SuperVoxPersona { StreamerAuthority, VocalistSilkAir };

struct AdvancedParameterSnapshot
{
    float goAmount = 0.72f;
    float inputGainDb = 0.0f;
    float outputGainDb = 0.0f;
    bool beastMode = false;
    int smartMicLevelProfile = 0;

    bool eqEnable = true;
    bool eqSmart = true;
    std::array<float, 5> eqFrequencyHz {{ 180.0f, 800.0f, 2000.0f, 6000.0f, 12000.0f }};
    std::array<float, 5> eqGainDb {{ 2.0f, -4.2f, -1.2f, 0.8f, 2.4f }};
    float eqFocusFrequencyHz = 3200.0f;
    float eqFocusGainDb = 3.0f;

    bool compEnable = true;
    bool compSmart = true;
    float compThresholdDb = -30.0f;
    float compRatio = 2.0f;
    float compAttackMs = 19.7f;
    float compReleaseMs = 249.0f;
    float compGainDb = 6.0f;

    bool airEnable = true;
    float airFrequencyHz = 11000.0f;
    float airMix = 0.64f;
    float smartEqMix = 0.70f;
    float tapeAmount = 0.56f;

    float tubeAmount = 0.50f;
    bool tubeCrushMode = false;
    float parallelCompAmount = 0.50f;
    float parallelCompAttackMs = 19.7f;
    float parallelCompReleaseMs = 249.0f;
    float wideAmount = 0.38f;
    float wideRateHz = 0.85f;

    float spaceAmount = 0.20f;
    int spaceRouting = 0;
    bool reverbSmart = true;
    float reverbMix = 1.0f;
    float reverbLengthSec = 3.5f;
    float reverbPredelayMs = 60.0f;
    float reverbHighCutHz = 6000.0f;
    float reverbLowCutHz = 800.0f;
    float reverbDampHighHz = 3000.0f;
    float reverbDampLowHz = 900.0f;

    bool delaySmart = true;
    bool delayBpmSync = false;
    int delayMode = 0;
    float delayLeftMs = 125.0f;
    float delayRightMs = 188.0f;
    int delayLeftDivision = 1;
    int delayRightDivision = 2;
    float delayFeedback = 0.30f;
    float delayMix = 0.18f;

    std::array<int, 5> routeOrder {{ 0, 1, 2, 3, 4 }};
    int routingOrder = 0;
};

struct SuperVoxPreset
{
    Category category;
    const char* id;
    const char* displayNameCn;
    const char* displayNameEn;
    const char* descriptionCn;
    const char* descriptionEn;
    const char* suitabilityCn;
    const char* suitabilityEn;
    SuperVoxPersona persona;
    bool aiSuperModeAllowed;
    bool lowLatencyCompatible;
    AdvancedParameterSnapshot parameters;
    PresetCategory presetCategory = PresetCategory::normal;
    SpecialFxType specialFxType = SpecialFxType::none;
    PresetUiColorHint uiColorHint = PresetUiColorHint::normal;
    bool visibleInPresetMenu = true;
};

struct PresetFolder
{
    Category category;
    const char* id;
    const char* displayNameCn;
    const char* displayNameEn;
    const SuperVoxPreset* presets;
    std::size_t presetCount;
};

inline AdvancedParameterSnapshot makeStreamerSnapshot(int variation) noexcept
{
    AdvancedParameterSnapshot s;
    s.smartMicLevelProfile = 2;
    s.goAmount = 0.70f;
    s.eqFrequencyHz = {{ 155.0f, 620.0f, 2200.0f, 4700.0f, 11200.0f }};
    s.eqGainDb = {{ 1.2f, -4.4f, -0.2f, 0.5f, 1.6f }};
    s.eqFocusFrequencyHz = 3600.0f;
    s.eqFocusGainDb = 2.4f;
    s.compThresholdDb = -27.5f;
    s.compRatio = 3.4f;
    s.compAttackMs = 14.0f;
    s.compReleaseMs = 185.0f;
    s.compGainDb = 4.8f;
    s.airFrequencyHz = 11200.0f;
    s.airMix = 0.52f;
    s.smartEqMix = 0.78f;
    s.tapeAmount = 0.46f;
    s.tubeAmount = 0.42f;
    s.parallelCompAmount = 0.46f;
    s.wideAmount = 0.16f;
    s.wideRateHz = 0.58f;
    s.spaceAmount = 0.0f;
    s.reverbMix = 0.0f;
    s.reverbLengthSec = 0.95f;
    s.reverbPredelayMs = 22.0f;
    s.reverbHighCutHz = 5600.0f;
    s.reverbLowCutHz = 820.0f;
    s.delayMix = 0.0f;
    s.delayLeftMs = 118.0f;
    s.delayRightMs = 176.0f;
    s.delayFeedback = 0.0f;

    switch (variation)
    {
        case 1: // Gaming Focus
            s.beastMode = true;
            s.smartMicLevelProfile = 1;
            s.goAmount = 0.72f;
            s.eqSmart = true;
            s.eqFrequencyHz = {{ 115.0f, 520.0f, 2400.0f, 5000.0f, 11200.0f }};
            s.eqGainDb = {{ -0.4f, -5.4f, 0.0f, 0.1f, 5.0f }};
            s.compThresholdDb = -26.6f;
            s.compRatio = 5.2f;
            s.compAttackMs = 8.0f;
            s.compReleaseMs = 118.0f;
            s.compGainDb = 3.8f;
            s.airFrequencyHz = 14607.0f;
            s.airMix = 0.678f;
            s.smartEqMix = 1.0f;
            s.tapeAmount = 0.22f;
            s.tubeAmount = 0.16f;
            s.parallelCompAmount = 0.607f;
            s.parallelCompAttackMs = 2.6f;
            s.parallelCompReleaseMs = 504.0f;
            s.wideAmount = 0.076f;
            s.wideRateHz = 0.58f;
            s.spaceAmount = 0.015f;
            s.reverbSmart = false;
            s.reverbMix = 0.22f;
            s.reverbLengthSec = 0.38f;
            s.reverbPredelayMs = 8.0f;
            s.delaySmart = false;
            s.delayMix = 0.0f;
            s.delayLeftMs = 72.0f;
            s.delayRightMs = 96.0f;
            s.delayFeedback = 0.0f;
            s.routeOrder = {{ 0, 1, 2, 3, 4 }};
            break;

        case 2: // Live Seller
            s.goAmount = 0.82f;
            s.eqFrequencyHz = {{ 190.0f, 740.0f, 2100.0f, 4600.0f, 11800.0f }};
            s.eqGainDb = {{ 2.2f, -4.5f, -0.1f, 0.7f, 2.6f }};
            s.compThresholdDb = -34.0f;
            s.compRatio = 4.6f;
            s.compAttackMs = 12.0f;
            s.compReleaseMs = 150.0f;
            s.compGainDb = 6.8f;
            s.airMix = 0.66f;
            s.smartEqMix = 0.82f;
            s.tapeAmount = 0.58f;
            s.tubeAmount = 0.42f;
            s.parallelCompAmount = 0.66f;
            s.wideAmount = 0.24f;
            s.spaceAmount = 0.10f;
            s.reverbLengthSec = 1.25f;
            s.delayMix = 0.07f;
            s.routeOrder = {{ 1, 0, 2, 3, 4 }};
            s.routingOrder = 1;
            break;

        case 3: // Podcast Warm
            s.goAmount = 0.66f;
            s.eqSmart = true;
            s.eqFrequencyHz = {{ 230.0f, 520.0f, 1350.0f, 3000.0f, 9753.0f }};
            s.eqGainDb = {{ 4.8f, -1.8f, -1.8f, -1.0f, 0.8f }};
            s.compSmart = true;
            s.compThresholdDb = -27.0f;
            s.compRatio = 3.8f;
            s.compAttackMs = 32.0f;
            s.compReleaseMs = 330.0f;
            s.compGainDb = 4.8f;
            s.airFrequencyHz = 9527.0f;
            s.airMix = 0.28f;
            s.smartEqMix = 0.787f;
            s.tapeAmount = 0.837f;
            s.tubeAmount = 0.749f;
            s.parallelCompAmount = 0.667f;
            s.parallelCompAttackMs = 3.1f;
            s.parallelCompReleaseMs = 293.0f;
            s.wideAmount = 0.045f;
            s.wideRateHz = 0.55f;
            s.spaceAmount = 0.045f;
            s.reverbMix = 0.38f;
            s.reverbLengthSec = 0.95f;
            s.reverbPredelayMs = 18.0f;
            s.delayMix = 0.015f;
            s.routeOrder = {{ 0, 1, 2, 3, 4 }};
            break;

        case 4:
            s.goAmount = 0.62f;
            s.eqFrequencyHz = {{ 120.0f, 500.0f, 2500.0f, 4700.0f, 12000.0f }};
            s.eqGainDb = {{ 0.0f, -5.0f, -0.2f, 0.4f, 2.0f }};
            s.compThresholdDb = -28.0f;
            s.compRatio = 3.6f;
            s.compAttackMs = 12.0f;
            s.compReleaseMs = 145.0f;
            s.compGainDb = 4.4f;
            s.airFrequencyHz = 12600.0f;
            s.airMix = 0.56f;
            s.smartEqMix = 0.84f;
            s.tapeAmount = 0.30f;
            s.tubeAmount = 0.26f;
            s.parallelCompAmount = 0.49f;
            s.wideAmount = 0.08f;
            s.wideRateHz = 0.42f;
            s.spaceAmount = 0.035f;
            s.reverbMix = 0.30f;
            s.reverbLengthSec = 0.55f;
            s.reverbPredelayMs = 12.0f;
            s.reverbHighCutHz = 6200.0f;
            s.delaySmart = false;
            s.delayBpmSync = false;
            s.delayMix = 0.0f;
            s.delayFeedback = 0.0f;
            s.routeOrder = {{ 0, 1, 2, 3, 4 }};
            break;

        case 5: // News Clear
            s.smartMicLevelProfile = 3;
            s.goAmount = 0.74f;
            s.eqFrequencyHz = {{ 110.0f, 620.0f, 2450.0f, 5800.0f, 10200.0f }};
            s.eqGainDb = {{ -0.6f, -5.2f, -0.5f, -0.3f, 1.2f }};
            s.compThresholdDb = -26.0f;
            s.compRatio = 3.8f;
            s.compAttackMs = 14.0f;
            s.compReleaseMs = 135.0f;
            s.compGainDb = 4.0f;
            s.airFrequencyHz = 9800.0f;
            s.airMix = 0.36f;
            s.smartEqMix = 0.88f;
            s.tapeAmount = 0.20f;
            s.tubeAmount = 0.12f;
            s.parallelCompAmount = 0.45f;
            s.wideAmount = 0.02f;
            s.spaceAmount = 0.015f;
            s.reverbSmart = false;
            s.reverbMix = 0.20f;
            s.reverbLengthSec = 0.35f;
            s.delaySmart = false;
            s.delayMix = 0.0f;
            s.delayFeedback = 0.0f;
            s.routeOrder = {{ 0, 1, 2, 3, 4 }};
            break;

        case 6: // Pure Voice
            s.smartMicLevelProfile = 1;
            s.goAmount = 0.36f;
            s.eqSmart = true;
            s.eqFrequencyHz = {{ 150.0f, 640.0f, 1900.0f, 4200.0f, 11200.0f }};
            s.eqGainDb = {{ 0.6f, -1.8f, -0.8f, 0.1f, 1.1f }};
            s.eqFocusFrequencyHz = 3000.0f;
            s.eqFocusGainDb = 1.1f;
            s.compSmart = true;
            s.compThresholdDb = -24.0f;
            s.compRatio = 1.8f;
            s.compAttackMs = 28.0f;
            s.compReleaseMs = 320.0f;
            s.compGainDb = 2.2f;
            s.airFrequencyHz = 12800.0f;
            s.airMix = 0.28f;
            s.smartEqMix = 0.42f;
            s.tapeAmount = 0.18f;
            s.tubeAmount = 0.12f;
            s.parallelCompAmount = 0.16f;
            s.wideAmount = 0.04f;
            s.wideRateHz = 0.45f;
            s.spaceAmount = 0.015f;
            s.reverbSmart = false;
            s.reverbMix = 0.22f;
            s.reverbLengthSec = 0.45f;
            s.reverbPredelayMs = 10.0f;
            s.delaySmart = false;
            s.delayMix = 0.0f;
            s.delayFeedback = 0.0f;
            s.routeOrder = {{ 0, 1, 2, 3, 4 }};
            break;

        default: // Authority
            break;
    }

    return s;
}

inline AdvancedParameterSnapshot makeMusicSnapshot(int variation) noexcept
{
    AdvancedParameterSnapshot s;
    s.smartMicLevelProfile = 0;
    s.goAmount = 0.78f;
    s.eqFrequencyHz = {{ 160.0f, 680.0f, 2200.0f, 5200.0f, 13500.0f }};
    s.eqGainDb = {{ 0.8f, -3.6f, 0.2f, 0.4f, 4.6f }};
    s.eqFocusFrequencyHz = 4200.0f;
    s.eqFocusGainDb = 2.6f;
    s.compThresholdDb = -33.0f;
    s.compRatio = 2.8f;
    s.compAttackMs = 18.0f;
    s.compReleaseMs = 210.0f;
    s.compGainDb = 6.2f;
    s.airFrequencyHz = 14500.0f;
    s.airMix = 0.82f;
    s.smartEqMix = 0.72f;
    s.tapeAmount = 0.66f;
    s.tubeAmount = 0.54f;
    s.parallelCompAmount = 0.56f;
    s.wideAmount = 0.48f;
    s.wideRateHz = 0.78f;
    s.spaceAmount = 0.14f;
    s.spaceRouting = 0;
    s.reverbLengthSec = 3.0f;
    s.reverbPredelayMs = 58.0f;
    s.reverbHighCutHz = 7600.0f;
    s.reverbLowCutHz = 800.0f;
    s.reverbDampHighHz = 3000.0f;
    s.reverbDampLowHz = 900.0f;
    s.delayMix = 0.16f;
    s.delayLeftMs = 125.0f;
    s.delayRightMs = 188.0f;
    s.delayFeedback = 0.30f;

    switch (variation)
    {
        case 0: // xlee preset 1 -> Hit Vocal
            s.goAmount = 0.851f;
            s.eqFrequencyHz = {{ 70.0f, 340.0f, 1900.0f, 6151.0f, 11090.0f }};
            s.eqGainDb = {{ 2.5f, -3.8f, -0.8f, 8.1f, 12.0f }};
            s.eqFocusFrequencyHz = 3900.0f;
            s.eqFocusGainDb = 2.4f;
            s.compThresholdDb = -26.5f;
            s.compRatio = 4.7f;
            s.compAttackMs = 12.5f;
            s.compReleaseMs = 191.0f;
            s.compGainDb = 5.8f;
            s.airFrequencyHz = 13332.0f;
            s.airMix = 1.0f;
            s.smartEqMix = 0.175f;
            s.tapeAmount = 0.699f;
            s.tubeAmount = 0.217f;
            s.parallelCompAmount = 0.273f;
            s.parallelCompAttackMs = 12.0f;
            s.parallelCompReleaseMs = 310.0f;
            s.wideAmount = 0.059f;
            s.wideRateHz = 0.90f;
            s.spaceAmount = 0.103f;
            s.spaceRouting = 0;
            s.reverbLengthSec = 3.08f;
            s.reverbPredelayMs = 105.9f;
            s.reverbHighCutHz = 6000.0f;
            s.reverbLowCutHz = 800.0f;
            s.reverbDampHighHz = 3000.0f;
            s.reverbDampLowHz = 688.0f;
            s.delayBpmSync = true;
            s.delayMode = 1;
            s.delayLeftDivision = 1;
            s.delayRightDivision = 1;
            s.delayFeedback = 0.30f;
            s.delayMix = 0.266f;
            s.routeOrder = {{ 0, 1, 2, 3, 4 }};
            s.routingOrder = 0;
            break;

        case 1:
            s.goAmount = 0.70f;
            s.eqSmart = false;
            s.eqFrequencyHz = {{ 135.0f, 520.0f, 1800.0f, 6209.0f, 14000.0f }};
            s.eqGainDb = {{ 0.4f, -3.0f, -0.4f, 7.3f, 12.0f }};
            s.compSmart = false;
            s.compThresholdDb = -27.0f;
            s.compRatio = 2.2f;
            s.compAttackMs = 30.0f;
            s.compReleaseMs = 320.0f;
            s.compGainDb = 6.3f;
            s.airFrequencyHz = 18000.0f;
            s.airMix = 1.0f;
            s.smartEqMix = 0.302f;
            s.tapeAmount = 0.094f;
            s.tubeAmount = 0.597f;
            s.parallelCompAmount = 0.352f;
            s.parallelCompAttackMs = 53.7f;
            s.parallelCompReleaseMs = 344.0f;
            s.wideAmount = 0.158f;
            s.wideRateHz = 0.38f;
            s.spaceAmount = 0.11f;
            s.reverbLengthSec = 2.4f;
            s.reverbPredelayMs = 42.0f;
            s.reverbHighCutHz = 9000.0f;
            s.delaySmart = false;
            s.delayMode = 2;
            s.delayLeftMs = 92.0f;
            s.delayRightMs = 92.0f;
            s.delayFeedback = 0.14f;
            s.delayMix = 0.08f;
            s.routeOrder = {{ 0, 1, 2, 3, 4 }};
            break;

        case 2: // Silk Funk
            s.goAmount = 0.78f;
            s.eqFrequencyHz = {{ 200.0f, 760.0f, 2200.0f, 5000.0f, 12600.0f }};
            s.eqGainDb = {{ 1.8f, -2.8f, 0.8f, 0.4f, 3.2f }};
            s.compThresholdDb = -28.0f;
            s.compRatio = 3.2f;
            s.compAttackMs = 16.0f;
            s.compReleaseMs = 145.0f;
            s.compGainDb = 5.0f;
            s.airFrequencyHz = 12400.0f;
            s.airMix = 0.64f;
            s.smartEqMix = 0.64f;
            s.tapeAmount = 0.78f;
            s.tubeAmount = 0.60f;
            s.parallelCompAmount = 0.62f;
            s.wideAmount = 0.50f;
            s.wideRateHz = 1.20f;
            s.spaceAmount = 0.12f;
            s.reverbLengthSec = 2.8f;
            s.delayBpmSync = true;
            s.delayMode = 1;
            s.delayLeftDivision = 4;
            s.delayRightDivision = 5;
            s.delayFeedback = 0.36f;
            s.delayMix = 0.24f;
            s.routeOrder = {{ 1, 0, 2, 3, 4 }};
            s.routingOrder = 1;
            break;

        case 3: // Neon R&B
            s.goAmount = 0.939f;
            s.eqFrequencyHz = {{ 120.0f, 540.0f, 2050.0f, 5686.0f, 14000.0f }};
            s.eqGainDb = {{ -0.4f, -2.8f, -2.7f, 3.5f, 5.0f }};
            s.eqFocusFrequencyHz = 4200.0f;
            s.eqFocusGainDb = 2.6f;
            s.compThresholdDb = -26.5f;
            s.compRatio = 5.0f;
            s.compAttackMs = 36.0f;
            s.compReleaseMs = 380.0f;
            s.compGainDb = 5.2f;
            s.airFrequencyHz = 10388.0f;
            s.airMix = 0.947f;
            s.smartEqMix = 0.311f;
            s.tapeAmount = 0.949f;
            s.tubeAmount = 0.904f;
            s.tubeCrushMode = true;
            s.parallelCompAmount = 0.760f;
            s.parallelCompAttackMs = 2.7f;
            s.parallelCompReleaseMs = 329.0f;
            s.wideAmount = 0.82f;
            s.wideRateHz = 0.52f;
            s.spaceAmount = 0.061f;
            s.spaceRouting = 0;
            s.reverbLengthSec = 4.1f;
            s.reverbPredelayMs = 82.0f;
            s.reverbHighCutHz = 8200.0f;
            s.reverbLowCutHz = 620.0f;
            s.reverbDampHighHz = 3000.0f;
            s.reverbDampLowHz = 900.0f;
            s.delayBpmSync = true;
            s.delayMode = 0;
            s.delayLeftDivision = 0;
            s.delayRightDivision = 2;
            s.delayFeedback = 0.46f;
            s.delayMix = 0.08f;
            s.routeOrder = {{ 0, 1, 2, 3, 4 }};
            break;

        case 4: // Pop Diamond
            s.goAmount = 0.85f;
            s.eqFrequencyHz = {{ 190.0f, 620.0f, 1650.0f, 6386.0f, 14000.0f }};
            s.eqGainDb = {{ 1.6f, -3.6f, -1.2f, 4.0f, 7.2f }};
            s.eqFocusFrequencyHz = 3900.0f;
            s.eqFocusGainDb = 2.4f;
            s.compThresholdDb = -26.5f;
            s.compRatio = 2.6f;
            s.compAttackMs = 30.0f;
            s.compReleaseMs = 310.0f;
            s.compGainDb = 6.4f;
            s.airFrequencyHz = 11710.0f;
            s.airMix = 0.975f;
            s.smartEqMix = 0.333f;
            s.tapeAmount = 0.758f;
            s.tubeAmount = 0.177f;
            s.parallelCompAmount = 0.420f;
            s.parallelCompAttackMs = 19.7f;
            s.parallelCompReleaseMs = 249.0f;
            s.wideAmount = 0.62f;
            s.wideRateHz = 0.68f;
            s.spaceAmount = 0.089f;
            s.spaceRouting = 0;
            s.reverbLengthSec = 4.1f;
            s.reverbPredelayMs = 72.0f;
            s.reverbHighCutHz = 7200.0f;
            s.reverbLowCutHz = 800.0f;
            s.reverbDampHighHz = 3000.0f;
            s.reverbDampLowHz = 900.0f;
            s.delayBpmSync = true;
            s.delayMode = 0;
            s.delayLeftDivision = 1;
            s.delayRightDivision = 2;
            s.delayFeedback = 0.42f;
            s.delayMix = 0.30f;
            s.routeOrder = {{ 0, 1, 2, 3, 4 }};
            s.routingOrder = 0;
            break;

        case 5: // Stadium Air
            s.goAmount = 0.78f;
            s.eqFrequencyHz = {{ 70.0f, 540.0f, 2050.0f, 5000.0f, 14000.0f }};
            s.eqGainDb = {{ 3.3f, -2.8f, 0.2f, 0.4f, 5.0f }};
            s.compThresholdDb = -25.5f;
            s.compRatio = 8.0f;
            s.compAttackMs = 4.3f;
            s.compReleaseMs = 380.0f;
            s.compGainDb = 5.2f;
            s.airFrequencyHz = 16200.0f;
            s.airMix = 0.88f;
            s.smartEqMix = 0.751f;
            s.tapeAmount = 0.775f;
            s.tubeAmount = 0.718f;
            s.parallelCompAmount = 0.756f;
            s.parallelCompAttackMs = 22.9f;
            s.parallelCompReleaseMs = 78.0f;
            s.wideAmount = 0.82f;
            s.wideRateHz = 0.52f;
            s.spaceAmount = 0.051f;
            s.reverbLengthSec = 4.1f;
            s.reverbPredelayMs = 82.0f;
            s.reverbHighCutHz = 8200.0f;
            s.reverbLowCutHz = 620.0f;
            s.delayBpmSync = true;
            s.delayLeftDivision = 0;
            s.delayRightDivision = 2;
            s.delayFeedback = 0.46f;
            s.delayMix = 0.08f;
            s.routeOrder = {{ 0, 1, 2, 3, 4 }};
            break;

        case 6: // Rap Front
            s.goAmount = 0.88f;
            s.eqSmart = true;
            s.eqFrequencyHz = {{ 107.0f, 760.0f, 2800.0f, 6267.0f, 11200.0f }};
            s.eqGainDb = {{ 2.0f, -5.2f, 2.4f, 4.5f, 12.0f }};
            s.compSmart = false;
            s.compThresholdDb = -26.8f;
            s.compRatio = 6.0f;
            s.compAttackMs = 5.0f;
            s.compReleaseMs = 92.0f;
            s.compGainDb = 8.0f;
            s.airFrequencyHz = 11200.0f;
            s.airMix = 0.89f;
            s.smartEqMix = 0.734f;
            s.tapeAmount = 0.909f;
            s.tubeAmount = 0.66f;
            s.tubeCrushMode = false;
            s.parallelCompAmount = 0.82f;
            s.parallelCompAttackMs = 2.4f;
            s.parallelCompReleaseMs = 350.0f;
            s.wideAmount = 0.526f;
            s.wideRateHz = 0.50f;
            s.spaceAmount = 0.130f;
            s.spaceRouting = 0;
            s.reverbSmart = true;
            s.reverbMix = 1.0f;
            s.reverbLengthSec = 1.13f;
            s.reverbPredelayMs = 32.2f;
            s.reverbHighCutHz = 6206.0f;
            s.reverbLowCutHz = 800.0f;
            s.delaySmart = true;
            s.delayMode = 1;
            s.delayLeftMs = 78.0f;
            s.delayRightMs = 164.7f;
            s.delayLeftDivision = 4;
            s.delayRightDivision = 4;
            s.delayFeedback = 0.12f;
            s.delayMix = 0.088f;
            s.routeOrder = {{ 1, 0, 2, 3, 4 }};
            s.routingOrder = 1;
            break;

        case 7: // Vintage Soul
            s.goAmount = 0.68f;
            s.eqSmart = false;
            s.eqFrequencyHz = {{ 260.0f, 620.0f, 1350.0f, 3200.0f, 8600.0f }};
            s.eqGainDb = {{ 4.2f, -2.2f, -1.6f, -0.5f, 4.0f }};
            s.compSmart = false;
            s.compThresholdDb = -27.0f;
            s.compRatio = 2.0f;
            s.compAttackMs = 38.0f;
            s.compReleaseMs = 430.0f;
            s.compGainDb = 5.8f;
            s.airFrequencyHz = 11515.0f;
            s.airMix = 0.59f;
            s.smartEqMix = 0.778f;
            s.tapeAmount = 0.92f;
            s.tubeAmount = 0.824f;
            s.parallelCompAmount = 0.42f;
            s.parallelCompAttackMs = 1.0f;
            s.parallelCompReleaseMs = 421.0f;
            s.wideAmount = 0.30f;
            s.wideRateHz = 0.28f;
            s.spaceAmount = 0.127f;
            s.spaceRouting = 0;
            s.reverbLengthSec = 2.2f;
            s.reverbPredelayMs = 38.0f;
            s.reverbHighCutHz = 5200.0f;
            s.reverbLowCutHz = 920.0f;
            s.delaySmart = false;
            s.delayMode = 1;
            s.delayLeftMs = 142.0f;
            s.delayRightMs = 214.0f;
            s.delayFeedback = 0.24f;
            s.delayMix = 0.14f;
            s.routeOrder = {{ 4, 0, 1, 2, 3 }};
            break;

        case 8: // Wide Anthem
            s.goAmount = 0.78f;
            s.eqFrequencyHz = {{ 120.0f, 540.0f, 2050.0f, 5762.0f, 14000.0f }};
            s.eqGainDb = {{ -0.4f, -2.8f, 0.2f, 2.0f, 5.0f }};
            s.compThresholdDb = -26.5f;
            s.compRatio = 2.4f;
            s.compAttackMs = 36.0f;
            s.compReleaseMs = 380.0f;
            s.compGainDb = 5.2f;
            s.airFrequencyHz = 16200.0f;
            s.airMix = 0.88f;
            s.smartEqMix = 0.74f;
            s.tapeAmount = 0.54f;
            s.tubeAmount = 0.42f;
            s.parallelCompAmount = 0.38f;
            s.wideAmount = 0.74f;
            s.wideRateHz = 0.52f;
            s.spaceAmount = 0.147f;
            s.spaceRouting = 0;
            s.reverbLengthSec = 4.1f;
            s.reverbPredelayMs = 82.0f;
            s.reverbHighCutHz = 8200.0f;
            s.reverbLowCutHz = 620.0f;
            s.delayBpmSync = true;
            s.delayLeftDivision = 0;
            s.delayRightDivision = 1;
            s.delayFeedback = 0.435f;
            s.delayMix = 0.30f;
            s.routeOrder = {{ 0, 1, 2, 3, 4 }};
            break;

        default: // Short n' Sweet
            break;
    }

    s.spaceRouting = 0;
    return s;
}

#include "Core/SuperVoxA4NUserSnapshots.h"

inline const std::array<SuperVoxPreset, 12> kStreamerPresets {{
    { Category::Streamer, "streamer_live_ready", reinterpret_cast<const char*>(u8"开播即用"), "Live Ready",
      reinterpret_cast<const char*>(u8"直播连麦，插麦即用"), "Go live with one click",
      reinterpret_cast<const char*>(u8"通用"), "All",
      SuperVoxPersona::StreamerAuthority, true, true, makeA4NStreamerLiveReadySnapshot() },
    { Category::Streamer, "streamer_pure_voice", reinterpret_cast<const char*>(u8"原声主播"), "Pure Voice",
      reinterpret_cast<const char*>(u8"保留原声，轻微美化"), "Natural voice, lightly polished",
      reinterpret_cast<const char*>(u8"通用"), "All",
      SuperVoxPersona::StreamerAuthority, true, true, makeA4NStreamerPureVoiceSnapshot() },
    { Category::Streamer, "streamer_radio_body", reinterpret_cast<const char*>(u8"电台直播"), "Streamer 1",
      reinterpret_cast<const char*>(u8"更厚更近，电台质感"), "Thicker, closer broadcast tone",
      reinterpret_cast<const char*>(u8"男声"), "Male",
      SuperVoxPersona::StreamerAuthority, true, true, makeA4NStreamerRadioLiveSnapshot() },
    { Category::Streamer, "streamer_bright_cut", reinterpret_cast<const char*>(u8"亮声穿透"), "Bright Cut",
      reinterpret_cast<const char*>(u8"声音更亮，更清楚"), "Clearer voice with more presence",
      reinterpret_cast<const char*>(u8"通用"), "All",
      SuperVoxPersona::StreamerAuthority, true, true, makeA4NStreamerBrightCutSnapshot() },
    { Category::Streamer, "streamer_noise_safe", reinterpret_cast<const char*>(u8"干净直播"), "Noise Safe",
      reinterpret_cast<const char*>(u8"降低杂音，不吞字"), "Cleaner sound without cutting words",
      reinterpret_cast<const char*>(u8"通用"), "All",
      SuperVoxPersona::StreamerAuthority, true, true, makeA4NStreamerNoiseSafeSnapshot() },
    { Category::Streamer, "streamer_zero_lag_game", reinterpret_cast<const char*>(u8"开黑低延迟"), "Game 1",
      reinterpret_cast<const char*>(u8"游戏连麦，低延迟稳定"), "Low-latency voice for gaming",
      reinterpret_cast<const char*>(u8"通用"), "All",
      SuperVoxPersona::StreamerAuthority, true, true, makeA4NStreamerZeroLagGameSnapshot() },
    { Category::Streamer, "streamer_fx_telephone", reinterpret_cast<const char*>(u8"电话音"), "Telephone",
      reinterpret_cast<const char*>(u8"老电话窄带质感，适合整活、复古通话、直播效果。"), "Classic narrow-band telephone tone for retro calls and live FX.",
      reinterpret_cast<const char*>(u8"特殊"), "Special",
      SuperVoxPersona::StreamerAuthority, true, true, makeStreamerSnapshot(0),
      PresetCategory::specialFx, SpecialFxType::telephone, PresetUiColorHint::red },
    { Category::Streamer, "streamer_fx_robot", reinterpret_cast<const char*>(u8"机器人"), "Robot",
      reinterpret_cast<const char*>(u8"Talkbox / Vocoder 风格机器人声，用你的声音调制电子载体。"), "Talkbox/vocoder-style robot voice shaped by your own vocal tone.",
      reinterpret_cast<const char*>(u8"特殊"), "Special",
      SuperVoxPersona::StreamerAuthority, true, true, makeStreamerSnapshot(0),
      PresetCategory::specialFx, SpecialFxType::robot, PresetUiColorHint::red, false },
    { Category::Streamer, "streamer_fx_electric", reinterpret_cast<const char*>(u8"电音"), "Electric",
      reinterpret_cast<const char*>(u8"Auto-Tune 风格电音人声，适合说唱、唱歌和直播整活。"), "Auto-Tune-style electric vocal for rap, singing, and live FX.",
      reinterpret_cast<const char*>(u8"特殊"), "Special",
      SuperVoxPersona::StreamerAuthority, true, true, makeStreamerSnapshot(0),
      PresetCategory::specialFx, SpecialFxType::electric, PresetUiColorHint::red, false },
    { Category::Streamer, "streamer_fx_monster", reinterpret_cast<const char*>(u8"怪兽音"), "Monster",
      reinterpret_cast<const char*>(u8"低沉、变形、清晰的怪兽声，保持字头和内容可懂。"), "Deep transformed monster voice while keeping speech clear.",
      reinterpret_cast<const char*>(u8"特殊"), "Special",
      SuperVoxPersona::StreamerAuthority, true, true, makeA4NStreamerMonsterSnapshot(),
      PresetCategory::specialFx, SpecialFxType::monster, PresetUiColorHint::red },
    { Category::Streamer, "streamer_fx_minion", reinterpret_cast<const char*>(u8"小黄人"), "Minion",
      reinterpret_cast<const char*>(u8"上扬、搞怪、清晰的高音角色声，保持内容可懂。"), "Up-shifted cartoon voice while keeping speech clear.",
      reinterpret_cast<const char*>(u8"特殊"), "Special",
      SuperVoxPersona::StreamerAuthority, true, true, makeStreamerSnapshot(0),
      PresetCategory::specialFx, SpecialFxType::minion, PresetUiColorHint::red },
    { Category::Streamer, "streamer_fx_funhouse", reinterpret_cast<const char*>(u8"哈哈镜"), "Funhouse",
      reinterpret_cast<const char*>(u8"像哈哈镜一样上下摆动音高，丝滑但夸张的变形人声。"), "Smooth funhouse pitch-warp voice with obvious up/down movement.",
      reinterpret_cast<const char*>(u8"特殊"), "Special",
      SuperVoxPersona::StreamerAuthority, true, true, makeA4NStreamerFunhouseSnapshot(),
      PresetCategory::specialFx, SpecialFxType::funhouse, PresetUiColorHint::red }
}};

inline const std::array<SuperVoxPreset, 8> kMusicPresets {{
    { Category::Music, "music_hit_vocal", reinterpret_cast<const char*>(u8"热单主播"), "Hit Vocal",
      reinterpret_cast<const char*>(u8"流行翻唱，成品感强"), "Polished pop vocal, ready fast",
      reinterpret_cast<const char*>(u8"通用"), "All",
      SuperVoxPersona::VocalistSilkAir, true, true, makeA4NMusicHitVocalSnapshot() },
    { Category::Music, "music_viral_pop", reinterpret_cast<const char*>(u8"明媚甜嗓"), "Viral Pop",
      reinterpret_cast<const char*>(u8"更甜更抓耳，网感更足"), "Sweet, catchy viral vocal",
      reinterpret_cast<const char*>(u8"女声"), "Female",
      SuperVoxPersona::VocalistSilkAir, true, true, makeA4NMusicViralPopSnapshot() },
    { Category::Music, "music_sweet_air", reinterpret_cast<const char*>(u8"透亮空气"), "Sweet Air",
      reinterpret_cast<const char*>(u8"高频更甜，更通透"), "Sweeter top end, more air",
      reinterpret_cast<const char*>(u8"女声"), "Female",
      SuperVoxPersona::VocalistSilkAir, true, true, makeA4NMusicSweetAirSnapshot() },
    { Category::Music, "music_close_emotion", reinterpret_cast<const char*>(u8"贴脸主唱"), "Close Emotion",
      reinterpret_cast<const char*>(u8"更近更细腻，情绪感强"), "Intimate vocal with more emotion",
      reinterpret_cast<const char*>(u8"通用"), "All",
      SuperVoxPersona::VocalistSilkAir, true, true, makeA4NMusicCloseEmotionSnapshot() },
    { Category::Music, "music_rap_forward", reinterpret_cast<const char*>(u8"硬核说唱"), "Rap Forward",
      reinterpret_cast<const char*>(u8"人声靠前，更有冲击"), "Forward vocal with more impact",
      reinterpret_cast<const char*>(u8"男声"), "Male",
      SuperVoxPersona::VocalistSilkAir, true, true, makeA4NMusicRapForwardSnapshot() },
    { Category::Music, "music_hype_shout", reinterpret_cast<const char*>(u8"炸场喊麦"), "Hype Shout",
      reinterpret_cast<const char*>(u8"直播热场，气势更足"), "Big energy for live hype",
      reinterpret_cast<const char*>(u8"男声"), "Male",
      SuperVoxPersona::VocalistSilkAir, true, true, makeA4NMusicHypeShoutSnapshot() },
    { Category::Music, "music_wide_anthem", reinterpret_cast<const char*>(u8"舞台主唱"), "Wide Anthem",
      reinterpret_cast<const char*>(u8"空间更宽，氛围更大"), "Wide space and bigger atmosphere",
      reinterpret_cast<const char*>(u8"女声"), "Female",
      SuperVoxPersona::VocalistSilkAir, true, true, makeA4NMusicWideAnthemSnapshot() },
    { Category::Music, "music_vintage_glue", reinterpret_cast<const char*>(u8"复古胶水"), "Vintage Glue",
      reinterpret_cast<const char*>(u8"更厚更稳，模拟质感"), "Thicker tone with analog glue",
      reinterpret_cast<const char*>(u8"通用"), "All",
      SuperVoxPersona::VocalistSilkAir, true, true, makeA4NMusicVintageGlueSnapshot() }
}};

inline const std::array<PresetFolder, 2> kPresetFolders {{
    { Category::Streamer, "streamer", reinterpret_cast<const char*>(u8"主播模式"), "Streamer Mode",
      kStreamerPresets.data(), kStreamerPresets.size() },
    { Category::Music, "music", reinterpret_cast<const char*>(u8"音乐模式"), "Music Mode",
      kMusicPresets.data(), kMusicPresets.size() }
}};

inline Category categoryFromIndex(int index) noexcept
{
    return index == 1 ? Category::Music : Category::Streamer;
}

inline int indexFromCategory(Category category) noexcept
{
    return category == Category::Music ? 1 : 0;
}

inline const PresetFolder& getFolder(Category category) noexcept
{
    return kPresetFolders[static_cast<std::size_t>(indexFromCategory(category))];
}

inline const PresetFolder& getFolderByIndex(int index) noexcept
{
    return getFolder(categoryFromIndex(index));
}

inline int clampPresetIndex(Category category, int childIndex) noexcept
{
    const auto& folder = getFolder(category);
    if (folder.presetCount == 0)
        return 0;

    const auto maxIndex = static_cast<int>(folder.presetCount) - 1;
    return childIndex < 0 ? 0 : (childIndex > maxIndex ? maxIndex : childIndex);
}

inline bool isPresetVisibleInMenu(Category category, int childIndex) noexcept
{
    const auto& folder = getFolder(category);
    if (childIndex < 0 || childIndex >= static_cast<int>(folder.presetCount))
        return false;

    return folder.presets[static_cast<std::size_t>(childIndex)].visibleInPresetMenu;
}

inline int firstVisiblePresetIndex(Category category) noexcept
{
    const auto& folder = getFolder(category);
    for (std::size_t i = 0; i < folder.presetCount; ++i)
        if (folder.presets[i].visibleInPresetMenu)
            return static_cast<int>(i);

    return clampPresetIndex(category, 0);
}

inline int sanitizePresetIndexForMenu(Category category, int childIndex) noexcept
{
    const auto clampedIndex = clampPresetIndex(category, childIndex);
    return isPresetVisibleInMenu(category, clampedIndex)
        ? clampedIndex
        : firstVisiblePresetIndex(category);
}

inline const SuperVoxPreset& getPreset(Category category, int childIndex) noexcept
{
    const auto& folder = getFolder(category);
    return folder.presets[static_cast<std::size_t>(clampPresetIndex(category, childIndex))];
}
} // namespace supervox::core
