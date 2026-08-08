cmake_minimum_required(VERSION 3.22)

project(SuperVox VERSION 2.0.3 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(SUPER_VOX_ENABLE_AI "Link DeepFilterNet and ONNX Runtime from ThirdParty folders." OFF)
option(SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
       "Enable the diagnostic realtime-safe audio flight recorder." OFF)

if (APPLE AND NOT DEFINED CMAKE_OSX_ARCHITECTURES)
    # VST3 hosts can run under either native Apple Silicon or Rosetta x86_64.
    # Ship one universal plugin so the default build remains loadable in both.
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build universal macOS plugin binaries by default." FORCE)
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
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Tools
)

target_sources(SuperVox_Standalone
    PRIVATE
        Source/Standalone/SuperVoxStandalone.cpp
)

target_compile_definitions(SuperVox_Standalone
    PRIVATE
        JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
)

target_sources(SuperVox
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/UI/SuperVoxWebViewMotionShutdown.cpp
        Source/Parameters/SuperVoxParameters.cpp
        Source/AI/AiFrontend.cpp
        Source/DSP/SmartMicLevel.cpp
        Source/DSP/SuperDSPBase.cpp
        Source/DSP/SpecialFxProcessor.cpp
        Source/DSP/SuperVoxAudioEngine.cpp
        Source/DSP/RealtimeState.cpp
)

set(SUPER_VOX_WEBUI_DIST "${CMAKE_CURRENT_SOURCE_DIR}/WebUI/dist")
set(SUPER_VOX_WEBUI_VERIFY_SCRIPT
    "${CMAKE_CURRENT_SOURCE_DIR}/Tools/verify_webui_bundle.py")
find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
if(NOT EXISTS "${SUPER_VOX_WEBUI_DIST}/index.html")
    message(FATAL_ERROR "WebUI production build is missing. Run pnpm --dir WebUI build before configuring.")
endif()
if(NOT EXISTS "${SUPER_VOX_WEBUI_DIST}/runtime-provenance.json")
    message(FATAL_ERROR "WebUI runtime provenance is missing. Re-run the WebUI production build.")
endif()

# The WebUI archive is created at configure time. Track every production asset
# so a normal `cmake --build` cannot silently keep an older embedded frontend
# after `pnpm build` updates dist.
file(GLOB_RECURSE SUPER_VOX_WEBUI_DIST_FILES CONFIGURE_DEPENDS
    LIST_DIRECTORIES false
    "${SUPER_VOX_WEBUI_DIST}/*")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${SUPER_VOX_WEBUI_DIST_FILES}
    "${SUPER_VOX_WEBUI_VERIFY_SCRIPT}"
    "${CMAKE_CURRENT_SOURCE_DIR}/WebUI/THIRD_PARTY_LICENSES.md"
    "${CMAKE_CURRENT_SOURCE_DIR}/WebUI/COMPONENTS_USED.md")

set(SUPER_VOX_SOURCE_COMMIT "unreported")
find_package(Git QUIET)
if(GIT_FOUND)
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
        OUTPUT_VARIABLE SUPER_VOX_SOURCE_COMMIT
        OUTPUT_STRIP_TRAILING_WHITESPACE
        ERROR_QUIET
    )
endif()
if(SUPER_VOX_SOURCE_COMMIT STREQUAL "")
    set(SUPER_VOX_SOURCE_COMMIT "unreported")
endif()

file(READ "${SUPER_VOX_WEBUI_DIST}/runtime-provenance.json"
     SUPER_VOX_WEBUI_PROVENANCE_JSON)
string(JSON SUPER_VOX_WEBUI_BUILD_ID
       GET "${SUPER_VOX_WEBUI_PROVENANCE_JSON}" webUiBuildId)
string(JSON SUPER_VOX_PARAMETER_CONTRACT_VERSION
       GET "${SUPER_VOX_WEBUI_PROVENANCE_JSON}" parameterContractVersion)

set(SUPER_VOX_WEBUI_STAGE "${CMAKE_CURRENT_BINARY_DIR}/supervox_webui_stage")
set(SUPER_VOX_WEBUI_ARCHIVE "${CMAKE_CURRENT_BINARY_DIR}/SuperVoxWebUI.zip")
file(REMOVE_RECURSE "${SUPER_VOX_WEBUI_STAGE}")
file(MAKE_DIRECTORY "${SUPER_VOX_WEBUI_STAGE}/licenses")
file(COPY "${SUPER_VOX_WEBUI_DIST}/" DESTINATION "${SUPER_VOX_WEBUI_STAGE}")
configure_file(WebUI/THIRD_PARTY_LICENSES.md
               "${SUPER_VOX_WEBUI_STAGE}/licenses/THIRD_PARTY_LICENSES.md"
               COPYONLY)
configure_file(WebUI/COMPONENTS_USED.md
               "${SUPER_VOX_WEBUI_STAGE}/licenses/COMPONENTS_USED.md"
               COPYONLY)
execute_process(
    COMMAND "${CMAKE_COMMAND}" -E tar cf "${SUPER_VOX_WEBUI_ARCHIVE}" --format=zip .
    WORKING_DIRECTORY "${SUPER_VOX_WEBUI_STAGE}"
    RESULT_VARIABLE SUPER_VOX_WEBUI_ARCHIVE_RESULT
)
if(NOT SUPER_VOX_WEBUI_ARCHIVE_RESULT EQUAL 0)
    message(FATAL_ERROR "Failed to create the embedded SuperVox WebUI archive.")
endif()
file(SHA256 "${SUPER_VOX_WEBUI_ARCHIVE}" SUPER_VOX_WEBUI_ARCHIVE_HASH)

execute_process(
    COMMAND "${Python3_EXECUTABLE}" "${SUPER_VOX_WEBUI_VERIFY_SCRIPT}"
            --source-root "${CMAKE_CURRENT_SOURCE_DIR}"
            --dist "${SUPER_VOX_WEBUI_DIST}"
            --archive "${SUPER_VOX_WEBUI_ARCHIVE}"
            --archive-sha256 "${SUPER_VOX_WEBUI_ARCHIVE_HASH}"
    RESULT_VARIABLE SUPER_VOX_WEBUI_VERIFY_RESULT
    OUTPUT_VARIABLE SUPER_VOX_WEBUI_VERIFY_OUTPUT
    ERROR_VARIABLE SUPER_VOX_WEBUI_VERIFY_ERROR
)
if(NOT SUPER_VOX_WEBUI_VERIFY_RESULT EQUAL 0)
    message(FATAL_ERROR
        "Production WebUI verification failed before embedding:\n"
        "${SUPER_VOX_WEBUI_VERIFY_OUTPUT}${SUPER_VOX_WEBUI_VERIFY_ERROR}")
endif()
string(STRIP "${SUPER_VOX_WEBUI_VERIFY_OUTPUT}"
       SUPER_VOX_WEBUI_VERIFY_OUTPUT)
message(STATUS "Verified production WebUI:\n${SUPER_VOX_WEBUI_VERIFY_OUTPUT}")

juce_add_binary_data(SuperVoxWebUiData
    NAMESPACE SuperVoxWebUIData
    HEADER_NAME SuperVoxWebUIData.h
    SOURCES "${SUPER_VOX_WEBUI_ARCHIVE}"
)

add_custom_target(SuperVoxWebUiPreflight
    COMMAND "${Python3_EXECUTABLE}" "${SUPER_VOX_WEBUI_VERIFY_SCRIPT}"
            --source-root "${CMAKE_CURRENT_SOURCE_DIR}"
            --dist "${SUPER_VOX_WEBUI_DIST}"
            --archive "${SUPER_VOX_WEBUI_ARCHIVE}"
            --archive-sha256 "${SUPER_VOX_WEBUI_ARCHIVE_HASH}"
    COMMENT "Fail-closed verification of production WebUI provenance and archive"
    VERBATIM
)
add_dependencies(SuperVoxWebUiData SuperVoxWebUiPreflight)

file(GLOB_RECURSE SUPER_VOX_UI01_GENERATED_ASSETS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/UI/Generated/*.png")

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
        ${SUPER_VOX_UI01_GENERATED_ASSETS}
)

target_sources(SuperVoxUiAssets PRIVATE
    Source/UI/SuperVoxAssetSkin.cpp
)

target_include_directories(SuperVoxUiAssets PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/juce_binarydata_SuperVoxUiAssets/JuceLibraryCode"
)

target_link_libraries(SuperVoxUiAssets PUBLIC
    juce::juce_gui_extra
)

add_executable(SuperVoxUIAssetIntegrityProbe
    Tools/ui_asset_integrity_probe.cpp
)

target_include_directories(SuperVoxUIAssetIntegrityProbe PRIVATE
    Source
)

target_compile_definitions(SuperVoxUIAssetIntegrityProbe PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxUIAssetIntegrityProbe PRIVATE
    SuperVoxUiAssets
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags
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
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER=$<BOOL:${SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER}>
    PRIVATE
        SUPERVOX_SOURCE_COMMIT="${SUPER_VOX_SOURCE_COMMIT}"
        SUPERVOX_WEBUI_BUILD_ID="${SUPER_VOX_WEBUI_BUILD_ID}"
        SUPERVOX_WEBUI_ARCHIVE_HASH="${SUPER_VOX_WEBUI_ARCHIVE_HASH}"
        SUPERVOX_BUILD_TYPE="$<CONFIG>"
        SUPERVOX_PARAMETER_CONTRACT_VERSION="${SUPER_VOX_PARAMETER_CONTRACT_VERSION}"
)

target_link_libraries(SuperVox
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_gui_extra
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

if(APPLE)
    add_custom_target(SuperVoxHumanAcceptanceCandidate
        COMMAND "${Python3_EXECUTABLE}" "${SUPER_VOX_WEBUI_VERIFY_SCRIPT}"
                --source-root "${CMAKE_CURRENT_SOURCE_DIR}"
                --dist "${SUPER_VOX_WEBUI_DIST}"
                --archive "${SUPER_VOX_WEBUI_ARCHIVE}"
                --archive-sha256 "${SUPER_VOX_WEBUI_ARCHIVE_HASH}"
                --binary "au=$<TARGET_FILE:SuperVox_AU>"
                --binary "vst3=$<TARGET_FILE:SuperVox_VST3>"
                --binary "standalone=$<TARGET_FILE:SuperVox_Standalone>"
        DEPENDS SuperVox_AU SuperVox_VST3 SuperVox_Standalone
        COMMENT "Verify one production WebUI archive in AU, VST3, and Standalone"
        USES_TERMINAL
        VERBATIM
    )
endif()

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

add_executable(SuperVoxV2002AiFrontendRecoveryProbe
    Tools/v2_002_ai_frontend_recovery_probe.cpp
    Source/AI/AiFrontend.cpp
)

target_include_directories(SuperVoxV2002AiFrontendRecoveryProbe PRIVATE Source)
target_compile_definitions(SuperVoxV2002AiFrontendRecoveryProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)
target_link_libraries(SuperVoxV2002AiFrontendRecoveryProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2002MusicOnsetLowNoiseVetoProbe
    Tools/v2_002_music_onset_low_noise_veto_probe.cpp
    Source/AI/AiFrontend.cpp
)

target_include_directories(SuperVoxV2002MusicOnsetLowNoiseVetoProbe PRIVATE Source)
target_compile_definitions(SuperVoxV2002MusicOnsetLowNoiseVetoProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)
target_link_libraries(SuperVoxV2002MusicOnsetLowNoiseVetoProbe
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
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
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
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxLowBufferRealtimeStressProbe
    PRIVATE
        SuperVoxWebUiData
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
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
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
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A2CAiAutoMuteProbe
    PRIVATE
        SuperVoxWebUiData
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
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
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
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A2EMusicDeEssMuteUiProbe
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2FrontDeEsserMicroTuneProbe
    Tools/v2_front_deesser_micro_tune_probe.cpp
    Source/DSP/SuperDSPBase.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2FrontDeEsserMicroTuneProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2FrontDeEsserMicroTuneProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2FrontDeEsserMicroTuneProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2002Revision3ListeningOptimizationProbe
    Tools/v2_002_revision3_listening_optimization_probe.cpp
    Source/DSP/SuperDSPBase.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2002Revision3ListeningOptimizationProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2002Revision3ListeningOptimizationProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2002Revision3ListeningOptimizationProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2002Revision4ListeningOptimizationProbe
    Tools/v2_002_revision4_listening_optimization_probe.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SuperDSPBase.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2002Revision4ListeningOptimizationProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2002Revision4ListeningOptimizationProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2002Revision4ListeningOptimizationProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2002Revision5AiAirProbe
    Tools/v2_002_revision5_ai_air_probe.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SuperDSPBase.cpp
    Source/DSP/SpecialFxProcessor.cpp
)

target_include_directories(SuperVoxV2002Revision5AiAirProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2002Revision5AiAirProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2002Revision5AiAirProbe
    PRIVATE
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
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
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
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxChannelRoutingProbe
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxRightOnlyInputMusicNoiseProbe
    Tools/right_only_input_music_noise_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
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
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxRightOnlyInputMusicNoiseProbe
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxOneSidedMicHoldProbe
    Tools/one_sided_mic_hold_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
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
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxOneSidedMicHoldProbe
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxUserPresetProbe
    Tools/user_preset_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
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
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxUserPresetProbe
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxUI1PresetValueProbe
    Tools/ui1_preset_value_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
    Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxUI1PresetValueProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxUI1PresetValueProbe
    PRIVATE
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxUI1PresetValueProbe
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxPowerUndoRedoBridgeProbe
    Tools/power_undo_redo_bridge_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
    Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxPowerUndoRedoBridgeProbe PRIVATE Source)
target_compile_definitions(SuperVoxPowerUndoRedoBridgeProbe
    PRIVATE
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
        SUPERVOX_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)
target_link_libraries(SuperVoxPowerUndoRedoBridgeProbe
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxUI2Stage3BridgeContractProbe
    Tools/ui2_stage3_bridge_contract_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
    Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxUI2Stage3BridgeContractProbe PRIVATE Source)
target_compile_definitions(SuperVoxUI2Stage3BridgeContractProbe
    PRIVATE
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
        SUPERVOX_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)
target_link_libraries(SuperVoxUI2Stage3BridgeContractProbe
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxZeroLagPresetProbe
    Tools/zero_lag_preset_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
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
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxZeroLagPresetProbe
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxSmartMicLevelProbe
    Tools/smart_mic_level_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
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
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxSmartMicLevelProbe
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxV2002DspRevisionProbe
    Tools/v2_002_dsp_revision_probe.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
    Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxV2002DspRevisionProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2002DspRevisionProbe
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2002DspRevisionProbe
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxModeStateMemoryProbe
    Tools/mode_state_memory_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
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
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxModeStateMemoryProbe
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxLiveReadyDryOpenProbe
    Tools/live_ready_dry_open_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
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
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxLiveReadyDryOpenProbe
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_dsp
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
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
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
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2A1ArchitectureProbe
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

























add_executable(SuperVoxTelephoneOnlySpecialFxProbe
    Tools/v2_telephone_only_special_fx_probe.cpp
)

target_compile_definitions(SuperVoxTelephoneOnlySpecialFxProbe
    PRIVATE
        SUPERVOX_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
)


add_executable(SuperVoxV2003CommercialHardeningProbe
    Tools/v2_003_commercial_hardening_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
    Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxV2003CommercialHardeningProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxV2003CommercialHardeningProbe
    PRIVATE
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxV2003CommercialHardeningProbe
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxUI01LifecycleStressProbe
    Tools/ui01_lifecycle_stress_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
    Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxUI01LifecycleStressProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxUI01LifecycleStressProbe
    PRIVATE
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxUI01LifecycleStressProbe
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

add_executable(SuperVoxAudioIntegrityFlightRecorderProbe EXCLUDE_FROM_ALL
    Tools/audio_integrity_flight_recorder_probe.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/SuperVoxWebViewMotionShutdown.cpp
    Source/Parameters/SuperVoxParameters.cpp
    Source/AI/AiFrontend.cpp
    Source/DSP/SmartMicLevel.cpp
    Source/DSP/SuperDSPBase.cpp
    Source/DSP/SpecialFxProcessor.cpp
    Source/DSP/SuperVoxAudioEngine.cpp
    Source/DSP/RealtimeState.cpp
)

target_include_directories(SuperVoxAudioIntegrityFlightRecorderProbe
    PRIVATE
        Source
)

target_compile_definitions(SuperVoxAudioIntegrityFlightRecorderProbe
    PRIVATE
        SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER=1
        SUPERVOX_SOURCE_COMMIT="${SUPER_VOX_SOURCE_COMMIT}"
        SUPERVOX_WEBUI_BUILD_ID="${SUPER_VOX_WEBUI_BUILD_ID}"
        SUPERVOX_WEBUI_ARCHIVE_HASH="${SUPER_VOX_WEBUI_ARCHIVE_HASH}"
        SUPERVOX_BUILD_TYPE="$<CONFIG>"
        SUPERVOX_PARAMETER_CONTRACT_VERSION="${SUPER_VOX_PARAMETER_CONTRACT_VERSION}"
        JUCE_WEB_BROWSER=1
        JUCE_USE_CURL=0
)

target_link_libraries(SuperVoxAudioIntegrityFlightRecorderProbe
    PRIVATE
        SuperVoxWebUiData
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
