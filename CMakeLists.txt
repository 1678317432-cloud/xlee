cmake_minimum_required(VERSION 3.22)

project(SuperVox VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SUPER_VOX_ENABLE_AI "Link DeepFilterNet and ONNX Runtime from ThirdParty folders." OFF)

if (APPLE AND NOT DEFINED CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES arm64 CACHE STRING "Build Apple Silicon by default for Logic Pro ARM64." FORCE)
endif()

include_directories(SYSTEM BEFORE "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/signalsmith-stretch")

# Option A: pass -DJUCE_DIR=/path/to/JUCE from the command line.
# Option B: add JUCE as a submodule at External/JUCE.
if (DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
elseif (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/External/JUCE/CMakeLists.txt")
    add_subdirectory(External/JUCE)
else()
    message(FATAL_ERROR "JUCE not found. Configure with -DJUCE_DIR=/absolute/path/to/JUCE or add JUCE at External/JUCE.")
endif()

set(SUPER_VOX_FORMATS Standalone VST3)
if (APPLE)
    list(APPEND SUPER_VOX_FORMATS AU)
endif()

juce_add_plugin(SuperVox
    COMPANY_NAME "Super Audio"
    BUNDLE_ID "com.superaudio.supervox"
    PLUGIN_MANUFACTURER_CODE SuAu
    PLUGIN_CODE SVox
    FORMATS ${SUPER_VOX_FORMATS}
    PRODUCT_NAME "Super Vox"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Super Vox needs microphone access to process your live voice in Standalone mode."
    COPY_PLUGIN_AFTER_BUILD TRUE
    VST3_CATEGORIES Fx Tools
)

target_sources(SuperVox
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/UI/SuperVoxChrome.cpp
        Source/UI/SuperVoxVisualScene.cpp
        Source/Parameters/SuperVoxParameters.cpp
        Source/AI/AiFrontend.cpp
        Source/DSP/SmartMicLevel.cpp
        Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
        Source/DSP/SuperVoxAudioEngine.cpp
        Source/DSP/RealtimeState.cpp
)

juce_add_binary_data(SuperVoxUiAssets
    SOURCES
        Resources/UI/Phase3/Blue/go_orb_blue.png
        Resources/UI/Phase3/Blue/layer2_glass_blue.png
        Resources/UI/Phase3/Blue/orb_sparkle_blue.png
        Resources/UI/Phase3/Blue/particle_field_blue.png
        Resources/UI/Phase3/Blue/scene_flow_band_blue.png
        Resources/UI/Phase3/Blue/scene_flow_core_blue.png
        Resources/UI/Phase3/Blue/scene_energy_blue.png
        Resources/UI/Phase3/Blue/top_glass_clean_blue.png
        Resources/UI/Phase3/Blue/wave_blue.png
        Resources/UI/Phase3/Blue/wave_lines_clean_blue.png
        Resources/UI/Phase3/Gold/go_orb_gold.png
        Resources/UI/Phase3/Gold/layer2_glass_gold.png
        Resources/UI/Phase3/Gold/orb_sparkle_gold.png
        Resources/UI/Phase3/Gold/particle_field_gold.png
        Resources/UI/Phase3/Gold/scene_flow_band_gold.png
        Resources/UI/Phase3/Gold/scene_flow_core_gold.png
        Resources/UI/Phase3/Gold/scene_energy_gold.png
        Resources/UI/Phase3/Gold/top_glass_clean_gold.png
        Resources/UI/Phase3/Gold/wave_gold.png
        Resources/UI/Phase3/Gold/wave_lines_clean_gold.png
        Resources/UI/MaterialAssets/Knobs/knob_center_blue.png
        Resources/UI/MaterialAssets/Knobs/knob_center_gold.png
        Resources/UI/MaterialAssets/Knobs/knob_ring_highlight_blue.png
        Resources/UI/MaterialAssets/Knobs/knob_ring_highlight_gold.png
        Resources/UI/MaterialAssets/Knobs/ui2_output_knob_highlight.png
)

target_include_directories(SuperVox
    PRIVATE
        Source
)

if (SUPER_VOX_ENABLE_AI)
    target_include_directories(SuperVox
        PRIVATE
            ThirdParty/deepfilternet/include
            ThirdParty/onnxruntime/include
    )

    target_link_directories(SuperVox
        PRIVATE
            ThirdParty/deepfilternet/lib
            ThirdParty/onnxruntime/lib
    )

    target_link_libraries(SuperVox
        PRIVATE
            deepfilternet
            onnxruntime
    )

    target_compile_definitions(SuperVox
        PRIVATE
            SUPER_VOX_ENABLE_AI=1
    )
endif()

target_compile_definitions(SuperVox
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(SuperVox
    PRIVATE
        SuperVoxUiAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxDspProbe
    Tools/dsp_blackbox_probe.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxDspProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxDspProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxDspProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxLowBufferProbe
    Tools/low_buffer_probe.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxLowBufferProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxLowBufferProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxLowBufferProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxLowBufferRealtimeStressProbe
    Tools/low_buffer_realtime_stress_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxChrome.cpp
    Source/UI/SuperVoxVisualScene.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxLowBufferRealtimeStressProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxLowBufferRealtimeStressProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxLowBufferRealtimeStressProbe
    PRIVATE
        SuperVoxUiAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxRealtimeBitcrushArtifactProbe
    Tools/realtime_bitcrush_artifact_probe.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxRealtimeBitcrushArtifactProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxRealtimeBitcrushArtifactProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxRealtimeBitcrushArtifactProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxModuleListeningRenders
    Tools/module_listening_renders.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxModuleListeningRenders
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxModuleListeningRenders
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxModuleListeningRenders
    PRIVATE
        juce::juce_audio_formats
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxFactoryPresetRenders
    Tools/factory_preset_renders.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxFactoryPresetRenders
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxFactoryPresetRenders
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxFactoryPresetRenders
    PRIVATE
        juce::juce_audio_formats
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxSpaceTailAiProbe
    Tools/space_tail_ai_probe.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxSpaceTailAiProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxSpaceTailAiProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxSpaceTailAiProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxStreamerAiNoiseProfileProbe
    Tools/streamer_ai_noise_profile_probe.cpp
    Source/AI/AiFrontend.cpp
)

target_include_directories(SuperVoxStreamerAiNoiseProfileProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxStreamerAiNoiseProfileProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxStreamerAiNoiseProfileProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxMusicNoiseAssistProbe
    Tools/music_noise_assist_probe.cpp
    Source/AI/AiFrontend.cpp
)

target_include_directories(SuperVoxMusicNoiseAssistProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxMusicNoiseAssistProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxMusicNoiseAssistProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxMusicExtremeNoiseAssistProbe
    Tools/music_extreme_noise_assist_probe.cpp
    Source/AI/AiFrontend.cpp
)

target_include_directories(SuperVoxMusicExtremeNoiseAssistProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxMusicExtremeNoiseAssistProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxMusicExtremeNoiseAssistProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxMusicNoiseEffectivenessProbe
    Tools/music_noise_effectiveness_probe.cpp
    Source/AI/AiFrontend.cpp
)

target_include_directories(SuperVoxMusicNoiseEffectivenessProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxMusicNoiseEffectivenessProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxMusicNoiseEffectivenessProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxMusicDenoiseEffectivenessProbe
    Tools/music_denoise_effectiveness_probe.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxMusicDenoiseEffectivenessProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxMusicDenoiseEffectivenessProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxMusicDenoiseEffectivenessProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A2AiDenoiseProbe
    Tools/v2_a2_ai_denoise_probe.cpp
    Source/AI/AiFrontend.cpp
)

target_include_directories(SuperVoxV2A2AiDenoiseProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A2AiDenoiseProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A2AiDenoiseProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A2BBlackboxRenderer
    Tools/v2_a2b_ai_blackbox_render.cpp
    Source/AI/AiFrontend.cpp
)

target_include_directories(SuperVoxV2A2BBlackboxRenderer
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A2BBlackboxRenderer
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A2BBlackboxRenderer
    PRIVATE
        juce::juce_audio_formats
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A2CAiAutoMuteProbe
    Tools/v2_a2c_ai_auto_mute_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxChrome.cpp
    Source/UI/SuperVoxVisualScene.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxV2A2CAiAutoMuteProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A2CAiAutoMuteProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A2CAiAutoMuteProbe
    PRIVATE
        SuperVoxUiAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A2DMusicAiProbe
    Tools/v2_a2d_music_ai_probe.cpp
    Source/AI/AiFrontend.cpp
)

target_include_directories(SuperVoxV2A2DMusicAiProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A2DMusicAiProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A2DMusicAiProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A2EMusicDeEssMuteUiProbe
    Tools/v2_a2e_music_deess_mute_ui_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxChrome.cpp
    Source/UI/SuperVoxVisualScene.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxV2A2EMusicDeEssMuteUiProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A2EMusicDeEssMuteUiProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A2EMusicDeEssMuteUiProbe
    PRIVATE
        SuperVoxUiAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A2FAirBlackboxDeEssProbe
    Tools/v2_a2f_air_blackbox_deess_probe.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A2FAirBlackboxDeEssProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A2FAirBlackboxDeEssProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A2FAirBlackboxDeEssProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A2F2AirClickProbe
    Tools/v2_a2f2_air_click_probe.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A2F2AirClickProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A2F2AirClickProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A2F2AirClickProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A2F2AirClickListeningRenderer
    Tools/v2_a2f2_air_click_listening_render.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A2F2AirClickListeningRenderer
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A2F2AirClickListeningRenderer
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A2F2AirClickListeningRenderer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A2FAirListeningRenderer
    Tools/v2_a2f_air_listening_render.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A2FAirListeningRenderer
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A2FAirListeningRenderer
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A2FAirListeningRenderer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A3EqCompTapeProbe
    Tools/v2_a3_eq_comp_tape_probe.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A3EqCompTapeProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A3EqCompTapeProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A3EqCompTapeProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A3EqCompTapeListeningRenderer
    Tools/v2_a3_eq_comp_tape_listening_render.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A3EqCompTapeListeningRenderer
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A3EqCompTapeListeningRenderer
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A3EqCompTapeListeningRenderer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxAdaptiveHighCutProbe
    Tools/adaptive_high_cut_probe.cpp
    Source/AI/AiFrontend.cpp
)

target_include_directories(SuperVoxAdaptiveHighCutProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxAdaptiveHighCutProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxAdaptiveHighCutProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxChannelRoutingProbe
    Tools/channel_routing_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxChrome.cpp
    Source/UI/SuperVoxVisualScene.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxChannelRoutingProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxChannelRoutingProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxChannelRoutingProbe
    PRIVATE
        SuperVoxUiAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxRightOnlyInputMusicNoiseProbe
    Tools/right_only_input_music_noise_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxChrome.cpp
    Source/UI/SuperVoxVisualScene.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxRightOnlyInputMusicNoiseProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxRightOnlyInputMusicNoiseProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxRightOnlyInputMusicNoiseProbe
    PRIVATE
        SuperVoxUiAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxOneSidedMicHoldProbe
    Tools/one_sided_mic_hold_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxChrome.cpp
    Source/UI/SuperVoxVisualScene.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxOneSidedMicHoldProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxOneSidedMicHoldProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxOneSidedMicHoldProbe
    PRIVATE
        SuperVoxUiAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxUserPresetProbe
    Tools/user_preset_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxChrome.cpp
    Source/UI/SuperVoxVisualScene.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxUserPresetProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxUserPresetProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxUserPresetProbe
    PRIVATE
        SuperVoxUiAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxZeroLagPresetProbe
    Tools/zero_lag_preset_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxChrome.cpp
    Source/UI/SuperVoxVisualScene.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxZeroLagPresetProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxZeroLagPresetProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxZeroLagPresetProbe
    PRIVATE
        SuperVoxUiAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxSmartMicLevelProbe
    Tools/smart_mic_level_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxChrome.cpp
    Source/UI/SuperVoxVisualScene.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxSmartMicLevelProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxSmartMicLevelProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxSmartMicLevelProbe
    PRIVATE
        SuperVoxUiAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxModeStateMemoryProbe
    Tools/mode_state_memory_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxChrome.cpp
    Source/UI/SuperVoxVisualScene.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxModeStateMemoryProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxModeStateMemoryProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxModeStateMemoryProbe
    PRIVATE
        SuperVoxUiAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxLiveReadyDryOpenProbe
    Tools/live_ready_dry_open_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxChrome.cpp
    Source/UI/SuperVoxVisualScene.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxLiveReadyDryOpenProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxLiveReadyDryOpenProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxLiveReadyDryOpenProbe
    PRIVATE
        SuperVoxUiAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxPresetBugfixSanityProbe
    Tools/preset_bugfix_sanity_probe.cpp
)

target_include_directories(SuperVoxPresetBugfixSanityProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxPresetBugfixSanityProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxPresetBugfixSanityProbe
    PRIVATE
        juce::juce_core
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxWetTailGainProbe
    Tools/wet_tail_gain_probe.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxWetTailGainProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxWetTailGainProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxWetTailGainProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxDryReferencedAutoGainProbe
    Tools/dry_referenced_auto_gain_probe.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxDryReferencedAutoGainProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxDryReferencedAutoGainProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxDryReferencedAutoGainProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A1ArchitectureProbe
    Tools/v2_a1_architecture_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxChrome.cpp
    Source/UI/SuperVoxVisualScene.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxV2A1ArchitectureProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A1ArchitectureProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A1ArchitectureProbe
    PRIVATE
        SuperVoxUiAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4SpecialFxProbe
    Tools/v2_a4_special_fx_probe.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4SpecialFxProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4SpecialFxProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4SpecialFxProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4SpecialFxListeningRenderer
    Tools/v2_a4_special_fx_listening_render.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4SpecialFxListeningRenderer
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4SpecialFxListeningRenderer
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4SpecialFxListeningRenderer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4BSpecialFxRetuneProbe
    Tools/v2_a4b_special_fx_retune_probe.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4BSpecialFxRetuneProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4BSpecialFxRetuneProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4BSpecialFxRetuneProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4BSpecialFxRetuneListeningRenderer
    Tools/v2_a4b_special_fx_retune_listening_render.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4BSpecialFxRetuneListeningRenderer
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4BSpecialFxRetuneListeningRenderer
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4BSpecialFxRetuneListeningRenderer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4CSpecialFxHardCorrectionProbe
    Tools/v2_a4c_special_fx_hard_correction_probe.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4CSpecialFxHardCorrectionProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4CSpecialFxHardCorrectionProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4CSpecialFxHardCorrectionProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4CSpecialFxHardCorrectionListeningRenderer
    Tools/v2_a4c_special_fx_hard_correction_listening_render.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4CSpecialFxHardCorrectionListeningRenderer
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4CSpecialFxHardCorrectionListeningRenderer
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4CSpecialFxHardCorrectionListeningRenderer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4C2LogicAuStabilityProbe
    Tools/v2_a4c2_logic_au_stability_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxChrome.cpp
    Source/UI/SuperVoxVisualScene.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
    Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxV2A4C2LogicAuStabilityProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4C2LogicAuStabilityProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4C2LogicAuStabilityProbe
    PRIVATE
        SuperVoxUiAssets
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4DSpecialFxAlgorithmUiProbe
    Tools/v2_a4d_special_fx_algorithm_ui_probe.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4DSpecialFxAlgorithmUiProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4DSpecialFxAlgorithmUiProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4DSpecialFxAlgorithmUiProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4DSpecialFxAlgorithmUiListeningRenderer
    Tools/v2_a4d_special_fx_algorithm_ui_listening_render.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4DSpecialFxAlgorithmUiListeningRenderer
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4DSpecialFxAlgorithmUiListeningRenderer
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4DSpecialFxAlgorithmUiListeningRenderer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4ESpecialFxAlgorithmRebuildProbe
    Tools/v2_a4e_special_fx_algorithm_rebuild_probe.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4ESpecialFxAlgorithmRebuildProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4ESpecialFxAlgorithmRebuildProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4ESpecialFxAlgorithmRebuildProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4ESpecialFxOpenSourceRebuildListeningRenderer
    Tools/v2_a4e_special_fx_open_source_rebuild_listening_render.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4ESpecialFxOpenSourceRebuildListeningRenderer
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4ESpecialFxOpenSourceRebuildListeningRenderer
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4ESpecialFxOpenSourceRebuildListeningRenderer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4FSpecialFxBlackboxRebuildProbe
    Tools/v2_a4f_special_fx_blackbox_rebuild_probe.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4FSpecialFxBlackboxRebuildProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4FSpecialFxBlackboxRebuildProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4FSpecialFxBlackboxRebuildProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4FSpecialFxBlackboxRebuildListeningRenderer
    Tools/v2_a4f_special_fx_blackbox_rebuild_listening_render.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4FSpecialFxBlackboxRebuildListeningRenderer
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4FSpecialFxBlackboxRebuildListeningRenderer
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4FSpecialFxBlackboxRebuildListeningRenderer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4GPitchRobotUiProbe
    Tools/v2_a4g_pitch_robot_ui_probe.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4GPitchRobotUiProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4GPitchRobotUiProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4GPitchRobotUiProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4GPitchRobotUiListeningRenderer
    Tools/v2_a4g_pitch_robot_ui_listening_render.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4GPitchRobotUiListeningRenderer
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4GPitchRobotUiListeningRenderer
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4GPitchRobotUiListeningRenderer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4HPresetMappingV1RestoreProbe
    Tools/v2_a4h_preset_mapping_v1_restore_probe.cpp
)

add_executable(SuperVoxV2A4IRobotPitchClickMuteProbe
    Tools/v2_a4i_robot_pitch_click_mute_probe.cpp
    Source/DSP/SpecialFxProcessor.cpp
    Source/AI/AiFrontend.cpp
)

target_include_directories(SuperVoxV2A4IRobotPitchClickMuteProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4IRobotPitchClickMuteProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4IRobotPitchClickMuteProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4IRobotPitchClickMuteListeningRenderer
    Tools/v2_a4i_robot_pitch_click_mute_listening_render.cpp
    Source/DSP/SpecialFxProcessor.cpp
    Source/AI/AiFrontend.cpp
)

target_include_directories(SuperVoxV2A4IRobotPitchClickMuteListeningRenderer
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4IRobotPitchClickMuteListeningRenderer
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4IRobotPitchClickMuteListeningRenderer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4JFormantRobotQualityProbe
    Tools/v2_a4j_formant_robot_quality_probe.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4JFormantRobotQualityProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4JFormantRobotQualityProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4JFormantRobotQualityProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4JFormantRobotQualityListeningRenderer
    Tools/v2_a4j_formant_robot_quality_listening_render.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4JFormantRobotQualityListeningRenderer
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4JFormantRobotQualityListeningRenderer
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4JFormantRobotQualityListeningRenderer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4KFormantRobotRefinementProbe
    Tools/v2_a4k_formant_robot_refinement_probe.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4KFormantRobotRefinementProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4KFormantRobotRefinementProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4KFormantRobotRefinementProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4KFormantRobotRefinementListeningRenderer
    Tools/v2_a4k_formant_robot_refinement_listening_render.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4KFormantRobotRefinementListeningRenderer
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4KFormantRobotRefinementListeningRenderer
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4KFormantRobotRefinementListeningRenderer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4LLogicCrashPitchFullWetRobotProbe
    Tools/v2_a4l_logic_crash_pitch_fullwet_robot_probe.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4LLogicCrashPitchFullWetRobotProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4LLogicCrashPitchFullWetRobotProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4LLogicCrashPitchFullWetRobotProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4LLogicCrashPitchFullWetRobotListeningRenderer
    Tools/v2_a4l_logic_crash_pitch_fullwet_robot_listening_render.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4LLogicCrashPitchFullWetRobotListeningRenderer
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4LLogicCrashPitchFullWetRobotListeningRenderer
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4LLogicCrashPitchFullWetRobotListeningRenderer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4MPresetV1RestoreNoCrashProbe
    Tools/v2_a4m_preset_v1_restore_no_crash_probe.cpp
)

add_executable(SuperVoxV2A4MRemoveRobotSpecialModesProbe
    Tools/v2_a4m_remove_robot_special_modes_probe.cpp
)

add_executable(SuperVoxV2A4NFactoryPresetSnapshotReplaceProbe
    Tools/v2_a4n_factory_preset_snapshot_replace_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxChrome.cpp
    Source/UI/SuperVoxVisualScene.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
    Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxV2A4NFactoryPresetSnapshotReplaceProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4NFactoryPresetSnapshotReplaceProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4NFactoryPresetSnapshotReplaceProbe
    PRIVATE
        SuperVoxUiAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4OFinalStabilityFastOpenProbe
    Tools/v2_a4o_final_stability_fast_open_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxChrome.cpp
    Source/UI/SuperVoxVisualScene.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
    Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxV2A4OFinalStabilityFastOpenProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4OFinalStabilityFastOpenProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4OFinalStabilityFastOpenProbe
    PRIVATE
        SuperVoxUiAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2A4MFinalSpecialModesListeningRenderer
    Tools/v2_a4m_final_special_modes_listening_render.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2A4MFinalSpecialModesListeningRenderer
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2A4MFinalSpecialModesListeningRenderer
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A4MFinalSpecialModesListeningRenderer
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
