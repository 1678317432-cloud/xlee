cmake_minimum_required(VERSION 3.22)

project(SuperVox VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SUPER_VOX_ENABLE_AI "Link DeepFilterNet and ONNX Runtime from ThirdParty folders." OFF)

if (APPLE AND NOT DEFINED CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES arm64 CACHE STRING "Build Apple Silicon by default for Logic Pro ARM64." FORCE)
endif()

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
