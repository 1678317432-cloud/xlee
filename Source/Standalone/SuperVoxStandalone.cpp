#if JucePlugin_Build_Standalone

#include <juce_audio_utils/juce_audio_utils.h>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace
{
enum class SavedAudioSetupStatus
{
    valid,
    missing,
    invalid
};

bool containsDevice(const juce::StringArray& names, const juce::String& requested)
{
    return requested.isEmpty() || names.contains(requested);
}

SavedAudioSetupStatus validateSavedAudioSetup(juce::PropertySet& settings)
{
    auto saved = settings.getXmlValue("audioSetup");
    if (saved == nullptr || ! saved->hasTagName("DEVICESETUP"))
        return SavedAudioSetupStatus::missing;

    juce::AudioDeviceManager scanner;
    juce::OwnedArray<juce::AudioIODeviceType> types;
    scanner.createAudioDeviceTypes(types);

    juce::StringArray inputNames;
    juce::StringArray outputNames;
    for (auto* type : types)
    {
        type->scanForDevices();
        inputNames.addArray(type->getDeviceNames(true));
        outputNames.addArray(type->getDeviceNames(false));
    }

    const auto inputName = saved->getStringAttribute("audioInputDeviceName");
    const auto outputName = saved->getStringAttribute("audioOutputDeviceName");
    const auto inputMask = saved->getStringAttribute("audioDeviceInChans");
    const auto outputMask = saved->getStringAttribute("audioDeviceOutChans");
    const auto valid = containsDevice(inputNames, inputName)
        && containsDevice(outputNames, outputName)
        && inputMask.isNotEmpty()
        && outputMask.isNotEmpty()
        && inputMask != "0"
        && outputMask != "0";

    if (! valid)
    {
        settings.removeValue("audioSetup");
        return SavedAudioSetupStatus::invalid;
    }

    return SavedAudioSetupStatus::valid;
}

juce::String describeAudioDevice(juce::StandalonePluginHolder& holder)
{
    auto* device = holder.deviceManager.getCurrentAudioDevice();
    if (device == nullptr)
        return "device=none";

    return "device=" + device->getName()
        + " sampleRate=" + juce::String(device->getCurrentSampleRate(), 1)
        + " buffer=" + juce::String(device->getCurrentBufferSizeSamples())
        + " inputMask=" + device->getActiveInputChannels().toString(2)
        + " outputMask=" + device->getActiveOutputChannels().toString(2)
        + " playerConnected="
        + juce::String(holder.player.getCurrentProcessor() == holder.processor.get() ? "true" : "false");
}
}

class SuperVoxStandaloneApp final : public juce::JUCEApplication
{
public:
    SuperVoxStandaloneApp()
    {
        juce::PropertiesFile::Options options;
        options.applicationName = juce::CharPointer_UTF8(JucePlugin_Name);
        options.filenameSuffix = ".settings";
        options.osxLibrarySubFolder = "Application Support";
        appProperties.setStorageParameters(options);
    }

    const juce::String getApplicationName() override
    {
        return juce::CharPointer_UTF8(JucePlugin_Name);
    }

    const juce::String getApplicationVersion() override
    {
        return JucePlugin_VersionString;
    }

    bool moreThanOneInstanceAllowed() override { return true; }
    void anotherInstanceStarted(const juce::String&) override {}

    void initialise(const juce::String& commandLine) override
    {
        const auto arguments = juce::StringArray::fromTokens(commandLine, true);
        const auto noAudio = arguments.contains("--no-audio");
        auto* settings = noAudio ? nullptr : appProperties.getUserSettings();
        auto savedSetupStatus = SavedAudioSetupStatus::missing;
        if (settings != nullptr)
        {
            savedSetupStatus = validateSavedAudioSetup(*settings);
            if (savedSetupStatus == SavedAudioSetupStatus::valid)
                settings->setValue("shouldMuteInput", false);
        }

        juce::Array<juce::StandalonePluginHolder::PluginInOuts> channelConfiguration;
        if (noAudio)
            channelConfiguration.add({ 0, 0 });
        else if (savedSetupStatus != SavedAudioSetupStatus::valid)
            channelConfiguration.add({ 0, 0 });

        auto holder = std::make_unique<juce::StandalonePluginHolder>(
            noAudio ? nullptr : settings,
            false,
            juce::String{},
            nullptr,
            channelConfiguration,
            false);
        auto* holderForDiagnostics = holder.get();
        mainWindow = std::make_unique<juce::StandaloneFilterWindow>(
            getApplicationName(),
            juce::Colours::black,
            std::move(holder));
        mainWindow->setOpaque(true);
        // Native window bounds are the only Standalone resize authority. The
        // JUCE decorator constrainer translates these bounds to the editor in
        // the same resize call, and the editor immediately updates its WebView.
        mainWindow->setResizable(true, false);
        mainWindow->setVisible(true);

        juce::Logger::writeToLog("SuperVox Standalone audioMode="
                                 + juce::String(noAudio ? "no-audio-test" : "normal")
                                 + " " + describeAudioDevice(*holderForDiagnostics));

        if (noAudio)
            return;

        if (auto* device = holderForDiagnostics->deviceManager.getCurrentAudioDevice();
            device == nullptr || device->getActiveOutputChannels().isZero())
        {
            const auto options = juce::MessageBoxOptions::makeOptionsOk(
                juce::AlertWindow::WarningIcon,
                "Super Vox Audio Device",
                "Super Vox could not open an audio output device. Open Options and select a valid output device.");
            audioStatusMessage = juce::AlertWindow::showScopedAsync(options, nullptr);
        }
        else if (savedSetupStatus != SavedAudioSetupStatus::valid)
        {
            const auto options = juce::MessageBoxOptions::makeOptionsOk(
                juce::AlertWindow::InfoIcon,
                "Super Vox Input Safety",
                "The saved external audio setup was missing or unavailable. Audio remains disabled so Super Vox does not automatically enable MacBook input or output. Use Options to select your external audio device.");
            audioStatusMessage = juce::AlertWindow::showScopedAsync(options, nullptr);
        }
    }

    void shutdown() override
    {
        mainWindow = nullptr;
        appProperties.saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        if (mainWindow != nullptr && mainWindow->pluginHolder != nullptr)
            mainWindow->pluginHolder->savePluginState();

        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
        {
            juce::Timer::callAfterDelay(100, []
            {
                if (auto* app = juce::JUCEApplicationBase::getInstance())
                    app->systemRequestedQuit();
            });
            return;
        }

        quit();
    }

private:
    juce::ApplicationProperties appProperties;
    juce::ScopedMessageBox audioStatusMessage;
    std::unique_ptr<juce::StandaloneFilterWindow> mainWindow;
};

JUCE_CREATE_APPLICATION_DEFINE(SuperVoxStandaloneApp)

#endif
