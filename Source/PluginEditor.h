#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include <atomic>
#include <cstdint>
#include <map>
#include <memory>
#include <set>

#include "PluginProcessor.h"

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

class SuperVoxAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                           private juce::AudioProcessorValueTreeState::Listener,
                                           private juce::Timer
{
public:
    explicit SuperVoxAudioProcessorEditor(SuperVoxAudioProcessor&);
    ~SuperVoxAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    void parentHierarchyChanged() override;

private:
    using Resource = juce::WebBrowserComponent::Resource;
    using NativeCompletion = juce::WebBrowserComponent::NativeFunctionCompletion;

    static std::unique_ptr<juce::ZipFile> createResourceArchive();
    juce::WebBrowserComponent::Options createBrowserOptions();
    std::optional<Resource> getResource(const juce::String& url);
    bool verifyResourceContract() const;
    void handleBrowserError(const juce::String& errorInfo);
    void ensureWebViewLoaded();

    juce::var buildUiState() const;
    juce::var buildPresetUiSnapshot() const;
    juce::var buildUi2ParameterSnapshot() const;
    juce::var buildMeterState() const;
    juce::var getPresetList(int modeIndex, const juce::String& selectedPresetId) const;
    juce::String currentPresetId(int modeIndex) const;
    void sendUiState();
    void sendMeters();
    void timerCallback() override;
    void parameterChanged(const juce::String& parameterId, float newValue) override;

    bool beginGesture(const juce::String& parameterId);
    bool setParameter(const juce::String& parameterId, float normalisedValue);
    bool endGesture(const juce::String& parameterId);
    bool switchMode(int modeIndex);
    bool selectPreset(const juce::String& presetId);
    juce::var performAction(const juce::String& action, const juce::var& value);
    juce::RangedAudioParameter* getExposedParameter(const juce::String& parameterId) const;
    void endAllGestures();

    SuperVoxAudioProcessor& processorRef;
    std::unique_ptr<juce::ZipFile> resourceArchive;
    std::unique_ptr<SuperVoxSinglePageBrowser> webView;
    std::set<juce::String> activeGestures;
    std::map<juce::String, juce::MemoryBlock> gestureUndoStates;
    juce::String resourceErrorCode;
    bool resourceContractValid = false;
    bool webViewLoaded = false;
    bool browserReady = false;
    bool shuttingDown = false;
    bool forceStateSync = true;
    std::uint64_t uiStateRevision = 0;
    std::atomic<bool> parameterStateDirty { true };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SuperVoxAudioProcessorEditor)
};
