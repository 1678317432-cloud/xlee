#include "SuperVoxParameters.h"

#include "Core/SuperVoxPreset.h"

namespace supervox::params
{
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;

    auto amount = juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f, 0.72f);
    auto threshold = juce::NormalisableRange<float>(-48.0f, 0.0f, 0.1f);
    auto ratio = juce::NormalisableRange<float>(1.0f, 12.0f, 0.1f, 0.45f);
    auto attack = juce::NormalisableRange<float>(0.5f, 80.0f, 0.1f, 0.42f);
    auto release = juce::NormalisableRange<float>(20.0f, 800.0f, 1.0f, 0.45f);
    auto freq = juce::NormalisableRange<float>(120.0f, 12000.0f, 1.0f, 0.35f);
    auto airFreq = juce::NormalisableRange<float>(4500.0f, 18000.0f, 1.0f, 0.38f);
    auto eqGainRange = juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f);
    auto delayTime = juce::NormalisableRange<float>(35.0f, 850.0f, 0.1f, 0.42f);
    auto trim = juce::NormalisableRange<float>(-60.0f, 12.0f, 0.1f);

    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { GO_AMOUNT, 1 }, "GO!!!", amount, 0.70f));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { MODE_SELECT, 1 }, "Category", juce::StringArray { "Streamer Mode", "Music Mode" }, 0));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { PRESET_SELECT, 1 },
                                                             "Preset",
                                                             juce::StringArray { "Slot 1", "Slot 2", "Slot 3", "Slot 4",
                                                                                 "Slot 5", "Slot 6", "Slot 7", "Slot 8",
                                                                                 "Slot 9", "Slot 10", "Slot 11", "Slot 12" },
                                                             0));
    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { BEAST_MODE, 1 }, "AI Enhance", false));
    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { LANGUAGE_CN, 1 }, "Language CN", true));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { INPUT_GAIN_DB, 1 }, "IN Gain", trim, 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { OUTPUT_GAIN_DB, 1 }, "OUT Gain", trim, 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { SMART_MIC_LEVEL_PROFILE, 1 },
                                                             "Smart Mic Level",
                                                             juce::StringArray { "Off", "Light", "Moderate", "Noise Safe", "Music Safety" },
                                                             0));
    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { GLOBAL_INPUT_MUTE, 1 }, "Global Input Mute", false));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { SPECIAL_FX_TYPE, 1 },
                                                             "Special FX Type",
                                                             juce::StringArray { "None", "Telephone", "Removed", "Removed", "Removed", "Removed", "Removed" },
                                                             0));

    p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { ROUTING_ORDER, 1 }, "Routing", juce::StringArray { "EQ > Comp", "Comp > EQ" }, 0));
    p.push_back(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { ROUTE_MODULE_0, 1 }, "Route Module 1", 0, 4, 0));
    p.push_back(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { ROUTE_MODULE_1, 1 }, "Route Module 2", 0, 4, 1));
    p.push_back(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { ROUTE_MODULE_2, 1 }, "Route Module 3", 0, 4, 2));
    p.push_back(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { ROUTE_MODULE_3, 1 }, "Route Module 4", 0, 4, 3));
    p.push_back(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { ROUTE_MODULE_4, 1 }, "Route Module 5", 0, 4, 4));
    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { EQ_ENABLE, 1 }, "EQ Enable", true));
    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { COMP_SMART, 1 }, "Comp Smart", true));
    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { COMP_ENABLE, 1 }, "Comp Enable", true));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { COMP_THRESHOLD, 1 }, "Comp Threshold", threshold, -24.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { COMP_RATIO, 1 }, "Comp Ratio", ratio, 6.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { COMP_ATTACK, 1 }, "Comp Attack", attack, 19.7f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { COMP_RELEASE, 1 }, "Comp Release", release, 249.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { COMP_GAIN, 1 }, "Comp Gain", juce::NormalisableRange<float>(0.0f, 16.0f, 0.1f), 7.0f));

    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { EQ_SMART, 1 }, "EQ Smart", true));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { EQ_FREQUENCY, 1 }, "EQ Frequency", freq, 3200.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { EQ_GAIN, 1 }, "EQ Gain", eqGainRange, 3.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { EQ1_FREQ, 1 }, "EQ1 Freq", juce::NormalisableRange<float>(70.0f, 260.0f, 1.0f, 0.45f), 180.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { EQ2_FREQ, 1 }, "EQ2 Freq", juce::NormalisableRange<float>(220.0f, 900.0f, 1.0f, 0.45f), 800.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { EQ3_FREQ, 1 }, "EQ3 Freq", juce::NormalisableRange<float>(650.0f, 2800.0f, 1.0f, 0.45f), 2000.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { EQ4_FREQ, 1 }, "EQ4 Freq", juce::NormalisableRange<float>(1800.0f, 6500.0f, 1.0f, 0.45f), 6000.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { EQ5_FREQ, 1 }, "EQ5 Freq", juce::NormalisableRange<float>(5200.0f, 14000.0f, 1.0f, 0.45f), 12000.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { EQ1_GAIN, 1 }, "EQ1 Gain", eqGainRange, 2.2f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { EQ2_GAIN, 1 }, "EQ2 Gain", eqGainRange, -4.2f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { EQ3_GAIN, 1 }, "EQ3 Gain", eqGainRange, -1.2f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { EQ4_GAIN, 1 }, "EQ4 Gain", eqGainRange, 4.2f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { EQ5_GAIN, 1 }, "EQ5 Gain", eqGainRange, 3.0f));
    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { AIR_EXCITER_ENABLE, 1 }, "Air Exciter", true));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { AIR_FREQ, 1 }, "Air Frequency", airFreq, 11000.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { AIR_MIX, 1 }, "Air Mix", amount, 0.72f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { SMART_EQ_MIX, 1 }, "Smart EQ Mix", amount, 0.70f));

    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { CRUSH_AMOUNT, 1 }, "Tube Amount", amount, 0.50f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { COLOR_DRIVE, 1 }, "Magnetic Tape", amount, 0.58f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { PARALLEL_COMP_AMOUNT, 1 }, "Parallel Comp", amount, 0.50f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { PARALLEL_COMP_ATTACK, 1 }, "Parallel Comp Attack", attack, 19.7f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { PARALLEL_COMP_RELEASE, 1 }, "Parallel Comp Release", release, 249.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { WIDENER_AMOUNT, 1 }, "Stereo Doubler", amount, 0.38f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { WIDE_RATE, 1 }, "Wide Rate", juce::NormalisableRange<float>(0.05f, 4.0f, 0.01f, 0.45f), 0.85f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { SPACE_AMOUNT, 1 }, "Vintage Space", amount, 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { SPACE_ROUTING, 1 }, "Space Routing",
                                                             juce::StringArray { "Delay > Reverb", "Reverb > Delay" }, 0));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { REVERB_MIX, 1 }, "Reverb Mix", amount, 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { REVERB_SMART, 1 }, "Reverb Smart", true));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { REVERB_LENGTH, 1 }, "Reverb Length", juce::NormalisableRange<float>(0.15f, 5.0f, 0.01f), 3.5f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { REVERB_PREDELAY, 1 }, "Pre Delay", juce::NormalisableRange<float>(0.0f, 160.0f, 0.1f), 60.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { REVERB_HIGHCUT, 1 }, "Reverb High Cut", juce::NormalisableRange<float>(2500.0f, 18000.0f, 1.0f, 0.35f), 6000.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { REVERB_LOWCUT, 1 }, "Reverb Low Cut", juce::NormalisableRange<float>(40.0f, 1200.0f, 1.0f, 0.45f), 800.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { REVERB_DAMP_HIGH, 1 }, "Reverb HHz", juce::NormalisableRange<float>(1500.0f, 16000.0f, 1.0f, 0.42f), 3000.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { REVERB_DAMP_LOW, 1 }, "Reverb LHz", juce::NormalisableRange<float>(80.0f, 1200.0f, 1.0f, 0.45f), 900.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { DELAY_AMOUNT, 1 }, "Delay Amount", amount, 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { DELAY_SMART, 1 }, "Delay Smart", true));
    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { DELAY_BPM_SYNC, 1 }, "Delay BPM Sync", false));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { DELAY_MODE, 1 }, "Delay Mode", juce::StringArray { "PingPong", "Tape Stereo", "Mono" }, 0));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { DELAY_LEFT_MS, 1 }, "Delay Left", delayTime, 125.0f));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { DELAY_RIGHT_MS, 1 }, "Delay Right", delayTime, 188.0f));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { DELAY_LEFT_DIVISION, 1 }, "Delay Left Division",
                                                             juce::StringArray { "1/4", "1/8", "1/8D", "1/8T", "1/16", "1/16D", "1/16T" }, 1));
    p.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { DELAY_RIGHT_DIVISION, 1 }, "Delay Right Division",
                                                             juce::StringArray { "1/4", "1/8", "1/8D", "1/8T", "1/16", "1/16D", "1/16T" }, 2));
    p.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { DELAY_FEEDBACK, 1 }, "Delay Feedback", juce::NormalisableRange<float>(0.0f, 0.78f, 0.001f), 0.0f));
    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { TUBE_MOD1, 1 }, "Tube Mod 1", true));
    p.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { TUBE_MOD2, 1 }, "Tube Mod 2", false));

    return { p.begin(), p.end() };
}

ParameterHandles getParameterHandles(juce::AudioProcessorValueTreeState& apvts) noexcept
{
    return {
        apvts.getRawParameterValue(GO_AMOUNT), apvts.getRawParameterValue(MODE_SELECT),
        apvts.getRawParameterValue(PRESET_SELECT), apvts.getRawParameterValue(BEAST_MODE),
        apvts.getRawParameterValue(LANGUAGE_CN),
        apvts.getRawParameterValue(INPUT_GAIN_DB), apvts.getRawParameterValue(OUTPUT_GAIN_DB),
        apvts.getRawParameterValue(SMART_MIC_LEVEL_PROFILE),
        apvts.getRawParameterValue(GLOBAL_INPUT_MUTE),
        apvts.getRawParameterValue(SPECIAL_FX_TYPE),
        apvts.getRawParameterValue(ROUTING_ORDER),
        { apvts.getRawParameterValue(ROUTE_MODULE_0), apvts.getRawParameterValue(ROUTE_MODULE_1),
          apvts.getRawParameterValue(ROUTE_MODULE_2), apvts.getRawParameterValue(ROUTE_MODULE_3),
          apvts.getRawParameterValue(ROUTE_MODULE_4) },
        apvts.getRawParameterValue(EQ_ENABLE),
        apvts.getRawParameterValue(COMP_SMART), apvts.getRawParameterValue(COMP_ENABLE),
        apvts.getRawParameterValue(COMP_THRESHOLD), apvts.getRawParameterValue(COMP_RATIO),
        apvts.getRawParameterValue(COMP_ATTACK), apvts.getRawParameterValue(COMP_RELEASE),
        apvts.getRawParameterValue(COMP_GAIN),
        apvts.getRawParameterValue(EQ_SMART), apvts.getRawParameterValue(EQ_FREQUENCY),
        apvts.getRawParameterValue(EQ_GAIN),
        { apvts.getRawParameterValue(EQ1_FREQ), apvts.getRawParameterValue(EQ2_FREQ),
          apvts.getRawParameterValue(EQ3_FREQ), apvts.getRawParameterValue(EQ4_FREQ),
          apvts.getRawParameterValue(EQ5_FREQ) },
        { apvts.getRawParameterValue(EQ1_GAIN), apvts.getRawParameterValue(EQ2_GAIN),
          apvts.getRawParameterValue(EQ3_GAIN), apvts.getRawParameterValue(EQ4_GAIN),
          apvts.getRawParameterValue(EQ5_GAIN) },
        apvts.getRawParameterValue(AIR_EXCITER_ENABLE), apvts.getRawParameterValue(AIR_FREQ),
        apvts.getRawParameterValue(AIR_MIX), apvts.getRawParameterValue(SMART_EQ_MIX),
        apvts.getRawParameterValue(CRUSH_AMOUNT), apvts.getRawParameterValue(COLOR_DRIVE),
        apvts.getRawParameterValue(PARALLEL_COMP_AMOUNT), apvts.getRawParameterValue(PARALLEL_COMP_ATTACK),
        apvts.getRawParameterValue(PARALLEL_COMP_RELEASE), apvts.getRawParameterValue(WIDENER_AMOUNT),
        apvts.getRawParameterValue(WIDE_RATE), apvts.getRawParameterValue(SPACE_AMOUNT),
        apvts.getRawParameterValue(SPACE_ROUTING),
        apvts.getRawParameterValue(REVERB_MIX), apvts.getRawParameterValue(REVERB_SMART),
        apvts.getRawParameterValue(REVERB_LENGTH), apvts.getRawParameterValue(REVERB_PREDELAY),
        apvts.getRawParameterValue(REVERB_HIGHCUT), apvts.getRawParameterValue(REVERB_LOWCUT),
        apvts.getRawParameterValue(REVERB_DAMP_HIGH), apvts.getRawParameterValue(REVERB_DAMP_LOW),
        apvts.getRawParameterValue(DELAY_AMOUNT), apvts.getRawParameterValue(DELAY_SMART),
        apvts.getRawParameterValue(DELAY_BPM_SYNC), apvts.getRawParameterValue(DELAY_MODE),
        apvts.getRawParameterValue(DELAY_LEFT_MS), apvts.getRawParameterValue(DELAY_RIGHT_MS),
        apvts.getRawParameterValue(DELAY_LEFT_DIVISION), apvts.getRawParameterValue(DELAY_RIGHT_DIVISION),
        apvts.getRawParameterValue(DELAY_FEEDBACK),
        apvts.getRawParameterValue(TUBE_MOD1), apvts.getRawParameterValue(TUBE_MOD2)
    };
}
} // namespace supervox::params
