#pragma once

#include <array>
#include <atomic>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Core/SpecialFxTypes.h"

namespace supervox::params
{
inline constexpr auto GO_AMOUNT = "GO_AMOUNT";
inline constexpr auto MODE_SELECT = "MODE_SELECT";
inline constexpr auto PRESET_SELECT = "PRESET_SELECT";
inline constexpr auto BEAST_MODE = "BEAST_MODE";
inline constexpr auto LANGUAGE_CN = "LANGUAGE_CN";
inline constexpr auto INPUT_GAIN_DB = "INPUT_GAIN_DB";
inline constexpr auto OUTPUT_GAIN_DB = "OUTPUT_GAIN_DB";
inline constexpr auto SMART_MIC_LEVEL_PROFILE = "SMART_MIC_LEVEL_PROFILE";
inline constexpr auto GLOBAL_INPUT_MUTE = "GLOBAL_INPUT_MUTE";
inline constexpr auto SPECIAL_FX_TYPE = "SPECIAL_FX_TYPE";

inline constexpr auto ROUTING_ORDER = "ROUTING_ORDER";
inline constexpr auto ROUTE_MODULE_0 = "ROUTE_MODULE_0";
inline constexpr auto ROUTE_MODULE_1 = "ROUTE_MODULE_1";
inline constexpr auto ROUTE_MODULE_2 = "ROUTE_MODULE_2";
inline constexpr auto ROUTE_MODULE_3 = "ROUTE_MODULE_3";
inline constexpr auto ROUTE_MODULE_4 = "ROUTE_MODULE_4";
inline constexpr auto EQ_ENABLE = "EQ_ENABLE";
inline constexpr auto COMP_SMART = "COMP_SMART";
inline constexpr auto COMP_ENABLE = "COMP_ENABLE";
inline constexpr auto COMP_THRESHOLD = "COMP_THRESHOLD";
inline constexpr auto COMP_RATIO = "COMP_RATIO";
inline constexpr auto COMP_ATTACK = "COMP_ATTACK";
inline constexpr auto COMP_RELEASE = "COMP_RELEASE";
inline constexpr auto COMP_GAIN = "COMP_GAIN";

inline constexpr auto EQ_SMART = "EQ_SMART";
inline constexpr auto EQ_FREQUENCY = "EQ_FREQUENCY";
inline constexpr auto EQ_GAIN = "EQ_GAIN";
inline constexpr auto EQ1_FREQ = "EQ1_FREQ";
inline constexpr auto EQ2_FREQ = "EQ2_FREQ";
inline constexpr auto EQ3_FREQ = "EQ3_FREQ";
inline constexpr auto EQ4_FREQ = "EQ4_FREQ";
inline constexpr auto EQ5_FREQ = "EQ5_FREQ";
inline constexpr auto EQ1_GAIN = "EQ1_GAIN";
inline constexpr auto EQ2_GAIN = "EQ2_GAIN";
inline constexpr auto EQ3_GAIN = "EQ3_GAIN";
inline constexpr auto EQ4_GAIN = "EQ4_GAIN";
inline constexpr auto EQ5_GAIN = "EQ5_GAIN";
inline constexpr auto AIR_EXCITER_ENABLE = "AIR_EXCITER_ENABLE";
inline constexpr auto AIR_FREQ = "AIR_FREQ";
inline constexpr auto AIR_MIX = "AIR_MIX";
inline constexpr auto SMART_EQ_MIX = "SMART_EQ_MIX";

inline constexpr auto CRUSH_AMOUNT = "CRUSH_AMOUNT";
inline constexpr auto COLOR_DRIVE = "COLOR_DRIVE";
inline constexpr auto PARALLEL_COMP_AMOUNT = "PARALLEL_COMP_AMOUNT";
inline constexpr auto PARALLEL_COMP_ATTACK = "PARALLEL_COMP_ATTACK";
inline constexpr auto PARALLEL_COMP_RELEASE = "PARALLEL_COMP_RELEASE";
inline constexpr auto WIDENER_AMOUNT = "WIDENER_AMOUNT";
inline constexpr auto WIDE_RATE = "WIDE_RATE";
inline constexpr auto SPACE_AMOUNT = "SPACE_AMOUNT";
inline constexpr auto SPACE_ROUTING = "SPACE_ROUTING";
inline constexpr auto REVERB_MIX = "REVERB_MIX";
inline constexpr auto REVERB_SMART = "REVERB_SMART";
inline constexpr auto REVERB_LENGTH = "REVERB_LENGTH";
inline constexpr auto REVERB_PREDELAY = "REVERB_PREDELAY";
inline constexpr auto REVERB_HIGHCUT = "REVERB_HIGHCUT";
inline constexpr auto REVERB_LOWCUT = "REVERB_LOWCUT";
inline constexpr auto REVERB_DAMP_HIGH = "REVERB_DAMP_HIGH";
inline constexpr auto REVERB_DAMP_LOW = "REVERB_DAMP_LOW";
inline constexpr auto DELAY_AMOUNT = "DELAY_AMOUNT";
inline constexpr auto DELAY_SMART = "DELAY_SMART";
inline constexpr auto DELAY_BPM_SYNC = "DELAY_BPM_SYNC";
inline constexpr auto DELAY_MODE = "DELAY_MODE";
inline constexpr auto DELAY_LEFT_MS = "DELAY_LEFT_MS";
inline constexpr auto DELAY_RIGHT_MS = "DELAY_RIGHT_MS";
inline constexpr auto DELAY_LEFT_DIVISION = "DELAY_LEFT_DIVISION";
inline constexpr auto DELAY_RIGHT_DIVISION = "DELAY_RIGHT_DIVISION";
inline constexpr auto DELAY_FEEDBACK = "DELAY_FEEDBACK";
inline constexpr auto TUBE_MOD1 = "TUBE_MOD1";
inline constexpr auto TUBE_MOD2 = "TUBE_MOD2";

enum class ModeSelect { streamer = 0, vocalist = 1 };
enum class SmartMicLevelProfile { off = 0, light = 1, moderate = 2, conservative = 3, musicSafety = 4 };
enum class RoutingOrder { eqCompColor = 0, compEqColor = 1 };
enum class DelayMode { pingPong = 0, tapeStereo = 1, mono = 2 };
enum class DelayDivision { quarter = 0, eighth = 1, eighthDotted = 2, eighthTriplet = 3, sixteenth = 4, sixteenthDotted = 5, sixteenthTriplet = 6 };
enum class SpaceRouting { delayIntoReverb = 0, reverbIntoDelay = 1 };

struct ParameterHandles
{
    std::atomic<float>* goAmount = nullptr;
    std::atomic<float>* modeSelect = nullptr;
    std::atomic<float>* presetSelect = nullptr;
    std::atomic<float>* beastMode = nullptr;
    std::atomic<float>* languageCn = nullptr;
    std::atomic<float>* inputGainDb = nullptr;
    std::atomic<float>* outputGainDb = nullptr;
    std::atomic<float>* smartMicLevelProfile = nullptr;
    std::atomic<float>* globalInputMute = nullptr;
    std::atomic<float>* specialFxType = nullptr;
    std::atomic<float>* routingOrder = nullptr;
    std::array<std::atomic<float>*, 5> routeModules {};
    std::atomic<float>* eqEnable = nullptr;
    std::atomic<float>* compSmart = nullptr;
    std::atomic<float>* compEnable = nullptr;
    std::atomic<float>* compThreshold = nullptr;
    std::atomic<float>* compRatio = nullptr;
    std::atomic<float>* compAttack = nullptr;
    std::atomic<float>* compRelease = nullptr;
    std::atomic<float>* compGain = nullptr;
    std::atomic<float>* eqSmart = nullptr;
    std::atomic<float>* eqFrequency = nullptr;
    std::atomic<float>* eqGain = nullptr;
    std::array<std::atomic<float>*, 5> eqFreq {};
    std::array<std::atomic<float>*, 5> eqGainBands {};
    std::atomic<float>* airExciterEnable = nullptr;
    std::atomic<float>* airFreq = nullptr;
    std::atomic<float>* airMix = nullptr;
    std::atomic<float>* smartEqMix = nullptr;
    std::atomic<float>* crushAmount = nullptr;
    std::atomic<float>* colorDrive = nullptr;
    std::atomic<float>* parallelCompAmount = nullptr;
    std::atomic<float>* parallelCompAttack = nullptr;
    std::atomic<float>* parallelCompRelease = nullptr;
    std::atomic<float>* widenerAmount = nullptr;
    std::atomic<float>* wideRate = nullptr;
    std::atomic<float>* spaceAmount = nullptr;
    std::atomic<float>* spaceRouting = nullptr;
    std::atomic<float>* reverbMix = nullptr;
    std::atomic<float>* reverbSmart = nullptr;
    std::atomic<float>* reverbLength = nullptr;
    std::atomic<float>* reverbPredelay = nullptr;
    std::atomic<float>* reverbHighCut = nullptr;
    std::atomic<float>* reverbLowCut = nullptr;
    std::atomic<float>* reverbDampHigh = nullptr;
    std::atomic<float>* reverbDampLow = nullptr;
    std::atomic<float>* delayAmount = nullptr;
    std::atomic<float>* delaySmart = nullptr;
    std::atomic<float>* delayBpmSync = nullptr;
    std::atomic<float>* delayMode = nullptr;
    std::atomic<float>* delayLeftMs = nullptr;
    std::atomic<float>* delayRightMs = nullptr;
    std::atomic<float>* delayLeftDivision = nullptr;
    std::atomic<float>* delayRightDivision = nullptr;
    std::atomic<float>* delayFeedback = nullptr;
    std::atomic<float>* tubeMod1 = nullptr;
    std::atomic<float>* tubeMod2 = nullptr;
};

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
ParameterHandles getParameterHandles(juce::AudioProcessorValueTreeState& apvts) noexcept;
} // namespace supervox::params
