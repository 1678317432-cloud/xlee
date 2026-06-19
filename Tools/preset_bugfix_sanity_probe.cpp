#include "Core/SuperVoxPreset.h"

#include <juce_core/juce_core.h>

#include <array>
#include <cmath>
#include <iostream>

namespace
{
bool close(float a, float b, float tolerance = 0.002f)
{
    return std::abs(a - b) <= tolerance;
}

bool presetMatches(const supervox::core::SuperVoxPreset& preset,
                   const char* id,
                   float go,
                   float space,
                   float tape,
                   float tube,
                   bool tubeCrush = false)
{
    return juce::String(preset.id) == id
        && close(preset.parameters.goAmount, go)
        && close(preset.parameters.spaceAmount, space)
        && close(preset.parameters.tapeAmount, tape)
        && close(preset.parameters.tubeAmount, tube)
        && preset.parameters.tubeCrushMode == tubeCrush
        && preset.parameters.spaceRouting == 0
        && preset.parameters.smartMicLevelProfile == 0;
}

bool nameMatches(const char* actual, const char* expected)
{
    return juce::String(actual) == juce::String(expected);
}
} // namespace

int main()
{
    const auto& presets = supervox::core::kMusicPresets;
    bool allMusicDelayIntoReverb = true;
    for (const auto& preset : presets)
        allMusicDelayIntoReverb = allMusicDelayIntoReverb && preset.parameters.spaceRouting == 0;

    const auto hit = presetMatches(presets[0], "music_hit_vocal", 0.851f, 0.103f, 0.699f, 0.217f);
    const auto viral = presetMatches(presets[1], "music_viral_pop", 0.85f, 0.089f, 0.758f, 0.177f);
    const auto closeEmotion = presetMatches(presets[3], "music_close_emotion", 0.939f, 0.061f, 0.949f, 0.904f, true);
    const auto rap = presetMatches(presets[4], "music_rap_forward", 0.88f, 0.130f, 0.909f, 0.660f);
    const auto hype = presetMatches(presets[5], "music_hype_shout", 0.78f, 0.051f, 0.775f, 0.718f);
    const auto vintage = presetMatches(presets[7], "music_vintage_glue", 0.68f, 0.127f, 0.920f, 0.824f);
    const auto wideSeparate = juce::String(presets[6].id) == "music_wide_anthem"
        && close(presets[6].parameters.spaceAmount, 0.147f)
        && presets[6].parameters.spaceRouting == 0;
    const auto liveReadyDry = close(supervox::core::kStreamerPresets[0].parameters.spaceAmount, 0.0f)
        && close(supervox::core::kStreamerPresets[0].parameters.reverbMix, 0.0f)
        && close(supervox::core::kStreamerPresets[0].parameters.delayMix, 0.0f);
    const auto radioBodyThicker = supervox::core::kStreamerPresets[2].parameters.eqGainDb[0] > 4.5f
        && supervox::core::kStreamerPresets[2].parameters.eqGainDb[2] < -1.5f
        && supervox::core::kStreamerPresets[2].parameters.smartEqMix >= 0.52f;
    const auto pureVoiceAir = supervox::core::kStreamerPresets[1].parameters.airMix >= 0.28f
        && supervox::core::kStreamerPresets[1].parameters.airFrequencyHz >= 12800.0f;
    auto streamerNo2kBoost = true;
    auto streamerDsControl = true;
    for (const auto& preset : supervox::core::kStreamerPresets)
    {
        streamerNo2kBoost = streamerNo2kBoost && preset.parameters.eqGainDb[2] <= 0.001f;
        streamerDsControl = streamerDsControl && preset.parameters.smartEqMix >= 0.42f;
    }

    static const std::array<const char*, 8> expectedMusicNames {{
        reinterpret_cast<const char*>(u8"热单主唱"),
        reinterpret_cast<const char*>(u8"明媚甜嗓"),
        reinterpret_cast<const char*>(u8"透亮空气"),
        reinterpret_cast<const char*>(u8"贴脸主唱"),
        reinterpret_cast<const char*>(u8"硬核说唱"),
        reinterpret_cast<const char*>(u8"炸场喊麦"),
        reinterpret_cast<const char*>(u8"舞台主唱"),
        reinterpret_cast<const char*>(u8"复古胶感")
    }};
    static const std::array<const char*, 6> expectedStreamerNames {{
        reinterpret_cast<const char*>(u8"开播即用"),
        reinterpret_cast<const char*>(u8"原声主播"),
        reinterpret_cast<const char*>(u8"电台主播"),
        reinterpret_cast<const char*>(u8"亮声穿透"),
        reinterpret_cast<const char*>(u8"干净直播"),
        reinterpret_cast<const char*>(u8"开黑低延迟")
    }};

    auto finalMusicNames = true;
    for (std::size_t i = 0; i < expectedMusicNames.size(); ++i)
        finalMusicNames = finalMusicNames && nameMatches(supervox::core::kMusicPresets[i].displayNameCn, expectedMusicNames[i]);

    auto finalStreamerNames = true;
    for (std::size_t i = 0; i < expectedStreamerNames.size(); ++i)
        finalStreamerNames = finalStreamerNames && nameMatches(supervox::core::kStreamerPresets[i].displayNameCn, expectedStreamerNames[i]);

    std::cout << "all_music_delay_into_reverb=" << allMusicDelayIntoReverb << "\n";
    std::cout << "xlee1_to_hit_vocal_builtin=" << hit << "\n";
    std::cout << "viral_pop_snapshot_unchanged=" << viral << "\n";
    std::cout << "xlee3_to_rap_forward_builtin=" << rap << "\n";
    std::cout << "xlee_preset_5_to_vintage_glue=" << vintage << "\n";
    std::cout << "xlee_preset_6_to_close_emotion=" << closeEmotion << "\n";
    std::cout << "xlee_preset_7_to_hype_shout=" << hype << "\n";
    std::cout << "wide_anthem_separate_snapshot=" << wideSeparate << "\n";
    std::cout << "live_ready_dry_space_delay_reverb=" << liveReadyDry << "\n";
    std::cout << "radio_body_thicker_less_2k=" << radioBodyThicker << "\n";
    std::cout << "pure_voice_more_air=" << pureVoiceAir << "\n";
    std::cout << "streamer_no_2k_boost=" << streamerNo2kBoost << "\n";
    std::cout << "streamer_3k_10k_ds_control=" << streamerDsControl << "\n";
    std::cout << "final_music_cn_names=" << finalMusicNames << "\n";
    std::cout << "final_streamer_cn_names=" << finalStreamerNames << "\n";

    const auto pass = allMusicDelayIntoReverb
        && hit && closeEmotion && viral && rap && hype && vintage && wideSeparate
        && liveReadyDry && radioBodyThicker && pureVoiceAir && streamerNo2kBoost && streamerDsControl
        && finalMusicNames && finalStreamerNames;
    std::cout << "preset_bugfix_sanity_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
