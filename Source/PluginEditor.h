#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include "PluginProcessor.h"
#include "UI/HostRuntimeAdapter.h"
#include "UI/SuperVoxUI2BridgeContract.h"

class SuperVoxSinglePageBrowser final : public juce::WebBrowserComponent
{
public:
    using ErrorCallback = std::function<void(const juce::String&)>;

    SuperVoxSinglePageBrowser(const Options& options, ErrorCallback errorCallback);

    bool pageAboutToLoad(const juce::String& newUrl) override;
    bool pageLoadHadNetworkError(const juce::String& errorInfo) override;
    void newWindowAttemptingToLoad(const juce::String& newUrl) override;

private:
    ErrorCallback onError;
};

class SuperVoxAudioProcessorEditor;

class SuperVoxEditorCore final : public juce::Component,
                                 private juce::AudioProcessorValueTreeState::Listener,
                                 private juce::Timer
{
public:
    SuperVoxEditorCore(SuperVoxAudioProcessorEditor&, SuperVoxAudioProcessor&);
    ~SuperVoxEditorCore() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    void parentHierarchyChanged() override;

private:
    using Resource = juce::WebBrowserComponent::Resource;
    using NativeCompletion = juce::WebBrowserComponent::NativeFunctionCompletion;

    static std::unique_ptr<juce::ZipFile> createResourceArchive();
    juce::WebBrowserComponent::Options createBrowserOptions(
        std::uint64_t browserGeneration);
    std::optional<Resource> getResource(const juce::String& url);
    bool verifyResourceContract() const;
    void handleBrowserError(const juce::String& errorInfo);
    void ensureWebViewLoaded();
    void bringNativeResizeHandleToFront();

    juce::var buildUiState() const;
    juce::var buildPresetUiSnapshot() const;
    juce::var buildUi2ParameterSnapshot() const;
    juce::var buildUi2ParameterDeltaBatch(
        const std::array<std::uint64_t, 2>& dirtyMasks);
    juce::var buildTempoState() const;
    juce::var buildMeterState() const;
    juce::var getPresetList(int modeIndex, const juce::String& selectedPresetId) const;
    juce::String currentPresetId(int modeIndex) const;
    void sendUiState();
    void sendUi2ParameterDeltaBatch(const std::array<std::uint64_t, 2>& dirtyMasks);
    void sendTempoStateIfChanged(bool force);
    void sendMeters();
    void timerCallback() override;
    void parameterChanged(const juce::String& parameterId, float newValue) override;

    bool beginGesture(const juce::String& parameterId);
    bool setParameter(
        const juce::String& parameterId,
        float normalisedValue,
        const juce::String& requiredGestureId = {});
    bool endGesture(
        const juce::String& parameterId,
        std::optional<float> finalNormalisedValue = std::nullopt);
    void handleUi1ParameterGestureStream(const juce::var& payload);
    juce::var beginUi2Gesture(const juce::var& payload);
    juce::var setUi2ParameterNormalised(const juce::var& payload);
    void handleUi2ParameterGestureStream(const juce::var& payload);
    juce::var stepUi2Parameter(const juce::var& payload);
    juce::var endUi2Gesture(const juce::var& payload);
    juce::var buildCompletedUi2GestureResult(
        juce::RangedAudioParameter& parameter) const;
    void cacheCompletedUi2GestureResult(
        const juce::String& parameterId,
        const juce::String& gestureId,
        const juce::var& result);
    juce::var setUi2TubeMode(const juce::var& payload);
    juce::var setUi2RoutingPermutation(const juce::var& payload);
    juce::var performUi2DelayTap(const juce::var& payload);
    bool switchMode(int modeIndex);
    bool selectPreset(const juce::String& presetId);
    juce::var performAction(const juce::String& action, const juce::var& value);
    juce::RangedAudioParameter* getExposedParameter(const juce::String& parameterId) const;
    juce::RangedAudioParameter* getUi2WritableParameter(
        const juce::String& parameterId) const;
    void runUi2NativeOnMessageThread(
        NativeCompletion complete,
        std::function<juce::var(SuperVoxEditorCore&)> action);
    void endAllGestures();

    struct ActiveGesture
    {
        juce::String gestureId;
        juce::MemoryBlock undoState;
        supervox::ui2::GestureSequenceGuard sequence;
        supervox::ui2::LatestGestureValueBuffer pendingUi2StreamValue;
        float startPlainValue = 0.0f;
    };

    struct BrowserLifetimeState
    {
        std::atomic<bool> active { false };
        std::atomic<std::uint64_t> generation { 0 };
    };

    static constexpr std::size_t synchronisedParameterCount = 68;

    SuperVoxAudioProcessorEditor& ownerEditor;
    SuperVoxAudioProcessor& processorRef;
    supervox::ui::HostRuntimeAdapter hostRuntimeAdapter;
    std::shared_ptr<BrowserLifetimeState> browserLifetimeState {
        std::make_shared<BrowserLifetimeState>()
    };
    std::unique_ptr<juce::ZipFile> resourceArchive;
    std::unique_ptr<SuperVoxSinglePageBrowser> webView;
    std::map<juce::String, ActiveGesture> activeGestures;
    std::map<juce::String, juce::var> completedUi2GestureResults;
    std::vector<juce::String> completedUi2GestureOrder;
    juce::String diagnosticFeatureSet { "FULL_PRODUCTION" };
    juce::String resourceErrorCode;
    bool resourceContractValid = false;
    bool webViewLoaded = false;
    bool browserReady = false;
    std::atomic<bool> shuttingDown { false };
    bool forceStateSync = true;
    bool commandStateDirty = false;
    std::uint64_t uiStateRevision = 0;
    std::array<std::atomic<float>, synchronisedParameterCount> parameterValueCache {};
    std::array<std::atomic<std::uint64_t>, 2> parameterDirtyMasks {};
    std::atomic<bool> fullSnapshotRequested { true };
    supervox::ui2::TapTempoTracker tapTempoTracker;
    supervox::ui2::GestureSequenceGuard tapTempoSequence;
    std::uint64_t tempoStateRevision = 0;
    float publishedTempoBpm = -1.0f;
    bool publishedHostTempoValid = false;
    bool tempoStateInitialised = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SuperVoxEditorCore)
};

class SuperVoxAudioProcessorEditor final : public juce::AudioProcessorEditor
{
public:
    explicit SuperVoxAudioProcessorEditor(SuperVoxAudioProcessor&);
    ~SuperVoxAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    void parentHierarchyChanged() override;

private:
    friend class SuperVoxEditorCore;

    void bringNativeResizeHandleToFront();
    void resizeFromWebUi(int width, int height);

    SuperVoxEditorCore editorCore;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SuperVoxAudioProcessorEditor)
};
