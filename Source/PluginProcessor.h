#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdint>
#include "DSP/SuperVoxAudioEngine.h"
#include "DSP/SmartMicLevel.h"
#include "Parameters/SuperVoxParameters.h"

#ifndef SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
#define SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER 0
#endif

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
#include "Diagnostics/AudioFlightRecorder.h"
#endif

class SuperVoxAudioProcessor final : public juce::AudioProcessor
{
public:
    SuperVoxAudioProcessor();
    ~SuperVoxAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Super Vox"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 30.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getApvts() noexcept { return apvts; }
    void applyCurrentPresetToParameters();
    void switchToMode(int modeIndex);
    struct UserPresetInfo
    {
        juce::String name;
        juce::File file;
        int modeIndex = 0;
    };
    juce::Array<UserPresetInfo> getUserPresetsForMode(int modeIndex) const;
    juce::File getUserPresetDirectoryForMode(int modeIndex) const;
    bool ensureUserPresetFolderForMode(int modeIndex, juce::String& errorMessage) const;
    bool userPresetNameExists(const juce::String& presetName, int modeIndex) const;
    bool saveCurrentUserPreset(const juce::String& presetName,
                               int modeIndex,
                               juce::String& savedName,
                               juce::String& errorMessage,
                               bool allowOverwrite = false);
    bool loadUserPreset(const UserPresetInfo& preset, juce::String& errorMessage);
    juce::String getCurrentUserPresetNameForMode(int modeIndex) const;
    void markCurrentUserPresetSelection(int modeIndex, const juce::String& presetName);
    void markCurrentFactoryPresetSelection(int modeIndex, int factoryIndex);
    juce::File getUserPresetRootDirectory() const;
    float getInputMeterDb() const noexcept { return inputMeterDb.load(std::memory_order_relaxed); }
    float getInputPeakDb() const noexcept { return inputPeakDb.load(std::memory_order_relaxed); }
    float getOutputMeterDb() const noexcept { return outputMeterDb.load(std::memory_order_relaxed); }
    float getOutputPeakDb() const noexcept { return outputPeakDb.load(std::memory_order_relaxed); }
    float getCompGainReductionDb() const noexcept { return compGainReductionDb.load(std::memory_order_relaxed); }
    supervox::dsp::SmartMicLevel::DebugState getSmartMicLevelDebugState() const noexcept { return smartMicLevel.getDebugState(); }
    float getCurrentTempoBpm() const noexcept { return currentTempoBpm.load(std::memory_order_relaxed); }
    bool hasHostTempo() const noexcept { return hostTempoAvailable.load(std::memory_order_relaxed); }
    void setTapTempoBpm(float bpm) noexcept;
    juce::MemoryBlock captureUiCommandState();
    void commitUiCommand(const juce::String& name, const juce::MemoryBlock& before);
    bool undoUiCommand();
    bool redoUiCommand();
    bool canUndoUiCommand() const;
    bool canRedoUiCommand() const;
    void restoreUiCommandState(const juce::MemoryBlock& state);
    bool isPowerEnabled() const noexcept;
    void setPowerEnabled(bool enabled, bool notifyHost);
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    supervox::diagnostics::AudioFlightRecorder& getAudioFlightRecorderForDiagnostics() noexcept
    {
        return audioFlightRecorder;
    }
    void noteDiagnosticEditorState(bool open, std::uint32_t page = 0) noexcept;
    void noteDiagnosticUiPage(std::uint32_t page) noexcept;
    void noteDiagnosticOperation(supervox::diagnostics::AudioFlightRecorder::Operation operation) noexcept;
#endif

private:
    void processAudioChunk(juce::AudioBuffer<float>& buffer,
                           const supervox::dsp::RealtimeState& state,
                           bool powerEnabledForBlock
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
                           , const supervox::diagnostics::AudioFlightRecorder::BlockContext& diagnosticHostContext,
                           std::uint32_t diagnosticChunkOffset,
                           std::uint32_t diagnosticChunkIndex,
                           std::uint32_t diagnosticChunkCount,
                           std::uint64_t diagnosticChunkEntryTick
#endif
                           ) noexcept;
    void applyPresetToParameters(int categoryIndex, int presetIndex);
    void captureModeState(int modeIndex);
    void restoreModeState(int modeIndex);
    void syncModeMemoryFromCurrentState();
    void sanitizePresetSelectionState();
    void setCurrentModePresetSelection(int modeIndex, const juce::String& userPresetName);
    juce::Array<UserPresetInfo> scanUserPresetsForMode(int modeIndex) const;
    void invalidateUserPresetCacheForMode(int modeIndex) const noexcept;
    void applySmoothedTrim(juce::AudioBuffer<float>& buffer,
                           int numChannels,
                           juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>& smoother,
                           float gainDb) noexcept;
    void captureInputMeter(const juce::AudioBuffer<float>& buffer, int inputChannels) noexcept;
    void applyGlobalInputMute(juce::AudioBuffer<float>& buffer, int numChannels, bool muted) noexcept;
    void applyPeakSafety(juce::AudioBuffer<float>& buffer,
                         int numChannels,
                         float threshold,
                         float ceiling) noexcept;
    void applyPowerBypassMix(juce::AudioBuffer<float>& buffer,
                             int outputChannels,
                             int numSamples,
                             bool powerEnabledForBlock) noexcept;
    void captureOutputMeter(const juce::AudioBuffer<float>& buffer,
                            int outputChannels) noexcept;

    std::unique_ptr<juce::AudioParameterBool> hostBypassParameter;
    juce::AudioProcessorValueTreeState apvts;
    juce::UndoManager uiCommandUndoManager;
    supervox::params::ParameterHandles parameterHandles;
    supervox::dsp::SuperVoxAudioEngine audioEngine;
    supervox::dsp::SmartMicLevel smartMicLevel;
    std::atomic<float> inputMeterDb { -90.0f };
    std::atomic<float> inputPeakDb { -90.0f };
    std::atomic<float> outputMeterDb { -90.0f };
    std::atomic<float> outputPeakDb { -90.0f };
    std::atomic<float> compGainReductionDb { 0.0f };
    std::atomic<float> currentTempoBpm { 120.0f };
    std::atomic<float> tapTempoBpm { 120.0f };
    std::atomic<bool> hostTempoAvailable { false };
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> inputGainSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outputGainSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> globalInputMuteSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> powerWetSmoothed;
    juce::AudioBuffer<float> powerDryBuffer;
    std::array<juce::ValueTree, 2> modeWorkingStates;
    std::array<bool, 2> modeWorkingStateValid { false, false };
    mutable std::array<juce::Array<UserPresetInfo>, 2> userPresetCache;
    mutable std::array<bool, 2> userPresetCacheValid { false, false };
    int activeModeIndex = 0;
    enum class InputChannelLock { unknown, leftOnlyMic, rightOnlyMic, trueStereo };
    InputChannelLock inputChannelLock = InputChannelLock::unknown;
    int liveMonoSourceChannel = -1;
    int trueStereoCandidateSamples = 0;
    bool isApplyingModeState = false;
    bool isRestoringUiCommandState = false;

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    class DiagnosticParameterRevisionListener;
    class DiagnosticCaptureExportThread;
    std::atomic<std::uint64_t> diagnosticParameterRevision { 0 };
    std::atomic<std::uint64_t> diagnosticActionRevision { 0 };
    std::atomic<bool> diagnosticEditorOpen { false };
    std::atomic<std::uint32_t> diagnosticUiPage { 0 };
    std::atomic<std::uint32_t> diagnosticEditorGeneration { 0 };
    std::atomic<std::uint64_t> diagnosticUserPresetNameHash { 0 };
    supervox::diagnostics::AudioFlightRecorder audioFlightRecorder;
    std::unique_ptr<DiagnosticParameterRevisionListener> diagnosticParameterRevisionListener;
    std::unique_ptr<DiagnosticCaptureExportThread> diagnosticCaptureExportThread;
    std::uint64_t diagnosticCallbackSequence = 0;
#endif

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SuperVoxAudioProcessor)
};
