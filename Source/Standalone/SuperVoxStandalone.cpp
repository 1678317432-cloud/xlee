#if JucePlugin_Build_Standalone

#include <juce_audio_utils/juce_audio_utils.h>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace
{
bool containsDevice(const juce::StringArray& names, const juce::String& requested)
{
    return requested.isEmpty() || names.contains(requested);
}

void discardInvalidAudioSetup(juce::PropertySet& settings)
{
    auto saved = settings.getXmlValue("audioSetup");
    if (saved == nullptr || ! saved->hasTagName("DEVICESETUP"))
        return;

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
        settings.removeValue("audioSetup");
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
        if (settings != nullptr)
        {
            discardInvalidAudioSetup(*settings);
            settings->setValue("shouldMuteInput", false);
        }

        juce::Array<juce::StandalonePluginHolder::PluginInOuts> channelConfiguration;
        if (noAudio)
            channelConfiguration.add({ 0, 0 });

        auto holder = std::make_unique<juce::StandalonePluginHolder>(
            noAudio ? nullptr : settings,
            false,
            juce::String{},
            nullptr,
            channelConfiguration,
            false);
        mainWindow = std::make_unique<juce::StandaloneFilterWindow>(
            getApplicationName(),
            juce::LookAndFeel::getDefaultLookAndFeel().findColour(
                juce::ResizableWindow::backgroundColourId),
            std::move(holder));
        mainWindow->setVisible(true);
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
    std::unique_ptr<juce::StandaloneFilterWindow> mainWindow;
};

JUCE_CREATE_APPLICATION_DEFINE(SuperVoxStandaloneApp)

#endif
