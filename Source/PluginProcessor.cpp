#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Core/SuperVoxPreset.h"
#include "UI/SuperVoxWebViewMotionShutdown.h"

#include <cmath>
#include <cstring>
#include <vector>

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
#ifndef SUPERVOX_SOURCE_COMMIT
#define SUPERVOX_SOURCE_COMMIT "unreported"
#endif
#ifndef SUPERVOX_WEBUI_ARCHIVE_HASH
#define SUPERVOX_WEBUI_ARCHIVE_HASH "unreported"
#endif
#ifndef SUPERVOX_BUILD_TYPE
#define SUPERVOX_BUILD_TYPE "unknown"
#endif
#endif

namespace
{
class UiCommandSnapshotAction final : public juce::UndoableAction
{
public:
    UiCommandSnapshotAction(SuperVoxAudioProcessor& owner,
                            juce::MemoryBlock beforeState,
                            juce::MemoryBlock afterState)
        : processor(owner),
          before(std::move(beforeState)),
          after(std::move(afterState))
    {
    }

    bool perform() override
    {
        processor.restoreUiCommandState(after);
        return true;
    }

    bool undo() override
    {
        processor.restoreUiCommandState(before);
        return true;
    }

    int getSizeInUnits() override
    {
        return juce::jmax(1, static_cast<int>((before.getSize() + after.getSize()) / 1024));
    }

private:
    SuperVoxAudioProcessor& processor;
    juce::MemoryBlock before;
    juce::MemoryBlock after;
};

bool memoryBlocksMatch(const juce::MemoryBlock& first, const juce::MemoryBlock& second)
{
    return first.getSize() == second.getSize()
        && (first.getSize() == 0
            || std::memcmp(first.getData(), second.getData(), first.getSize()) == 0);
}

void setFloatParameter(juce::AudioProcessorValueTreeState& apvts, const char* parameterId, float plainValue)
{
    if (auto* parameter = apvts.getParameter(parameterId))
    {
        const auto normalised = parameter->convertTo0to1(plainValue);
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, normalised));
        parameter->endChangeGesture();
    }
}

void setBoolParameter(juce::AudioProcessorValueTreeState& apvts, const char* parameterId, bool enabled)
{
    if (auto* parameter = apvts.getParameter(parameterId))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(enabled ? 1.0f : 0.0f);
        parameter->endChangeGesture();
    }
}

bool isDisabledV2SpecialFxType(supervox::core::SpecialFxType type) noexcept
{
    return ! supervox::core::isReleasedV2SpecialFxType(type);
}

const juce::Identifier& currentUserPresetPropertyForMode(int modeIndex)
{
    static const juce::Identifier streamer("A4N_CURRENT_USER_PRESET_STREAMER");
    static const juce::Identifier music("A4N_CURRENT_USER_PRESET_MUSIC");
    return modeIndex == 1 ? music : streamer;
}

const juce::Identifier& hostStateRootType()
{
    static const juce::Identifier type("SUPERVOX_V2002_STATE");
    return type;
}

const juce::Identifier& modeStateType()
{
    static const juce::Identifier type("MODE_STATE");
    return type;
}

    struct GlobalControlSnapshot
    {
        float inputGainDb = 0.0f;
        float outputGainDb = 0.0f;
        bool globalInputMute = false;
    };

float loadCachedParameter(std::atomic<float>* value, float fallback = 0.0f) noexcept
{
    if (value != nullptr)
        return value->load(std::memory_order_relaxed);

    return fallback;
}

    GlobalControlSnapshot captureProtectedGlobalControls(const supervox::params::ParameterHandles& handles) noexcept
    {
        return {
            loadCachedParameter(handles.inputGainDb),
            loadCachedParameter(handles.outputGainDb),
            loadCachedParameter(handles.globalInputMute) >= 0.5f
        };
    }

    void restoreProtectedGlobalControls(juce::AudioProcessorValueTreeState& apvts, const GlobalControlSnapshot& controls)
    {
        setFloatParameter(apvts, supervox::params::INPUT_GAIN_DB, controls.inputGainDb);
        setFloatParameter(apvts, supervox::params::OUTPUT_GAIN_DB, controls.outputGainDb);
        setBoolParameter(apvts, supervox::params::GLOBAL_INPUT_MUTE, controls.globalInputMute);
    }

float gainFromTrimDb(float gainDb) noexcept
{
    if (gainDb <= -59.95f)
        return 0.0f;

    return juce::Decibels::decibelsToGain(juce::jlimit(-60.0f, 12.0f, gainDb));
}

float channelRms(const juce::AudioBuffer<float>& buffer, int channel, int samples) noexcept
{
    if (channel < 0 || channel >= buffer.getNumChannels() || samples <= 0)
        return 0.0f;

    const auto* data = buffer.getReadPointer(channel);
    auto sum = 0.0;
    for (int sample = 0; sample < samples; ++sample)
    {
        const auto x = data[sample];
        sum += static_cast<double> (x) * x;
    }

    return static_cast<float> (std::sqrt(sum / static_cast<double> (samples)));
}

juce::String modeFolderName(int modeIndex)
{
    return modeIndex == 1 ? "Music" : "Streamer";
}

juce::String modeDisplayName(int modeIndex)
{
    return modeIndex == 1 ? "Music" : "Streamer";
}

juce::String sanitisePresetFileName(const juce::String& name)
{
    auto safe = name.trim();
    if (safe.isEmpty())
        safe = "User Preset";

    safe = safe.replaceCharacter('/', '-')
               .replaceCharacter('\\', '-')
               .replaceCharacter(':', '-')
               .replaceCharacter('*', '-')
               .replaceCharacter('?', '-')
               .replaceCharacter('"', '\'')
               .replaceCharacter('<', '(')
               .replaceCharacter('>', ')')
               .replaceCharacter('|', '-');

    return safe.substring(0, 80).trim();
}

juce::String canonicalPresetName(const juce::String& name)
{
    return name.trim()
        .toLowerCase()
        .removeCharacters(" \t\r\n_-");
}

bool isMigratedBuiltInUserPresetName(const juce::String& presetName, int modeIndex)
{
    const auto safeMode = modeIndex == 1 ? 1 : 0;
    const auto canonical = canonicalPresetName(presetName);

    if (safeMode == 1)
        return canonical == "xlee1"
            || canonical == "xlee2"
            || canonical == "xlee3"
            || canonical == "xlee4";

    const auto trimmed = presetName.trim();
    return trimmed == juce::String(juce::CharPointer_UTF8(reinterpret_cast<const char*>(u8"主播1")))
        || trimmed == juce::String(juce::CharPointer_UTF8(reinterpret_cast<const char*>(u8"游戏1")));
}

bool matchesFactoryPresetName(const juce::String& requestedName)
{
    const auto trimmed = requestedName.trim();
    if (trimmed.isEmpty())
        return false;

    for (const auto& folder : supervox::core::kPresetFolders)
    {
        for (std::size_t i = 0; i < folder.presetCount; ++i)
        {
            const auto& preset = folder.presets[i];
            if (trimmed.equalsIgnoreCase(juce::String(preset.displayNameEn))
                || trimmed.equalsIgnoreCase(juce::String(juce::CharPointer_UTF8(preset.displayNameCn))))
                return true;
        }
    }

    return false;
}

std::unique_ptr<juce::XmlElement> findPresetStateXml(const juce::XmlElement& presetXml)
{
    if (auto* state = presetXml.getChildByName("STATE"))
        if (auto* parameters = state->getChildByName("PARAMETERS"))
            return std::make_unique<juce::XmlElement>(*parameters);

    if (auto* parameters = presetXml.getChildByName("PARAMETERS"))
        return std::make_unique<juce::XmlElement>(*parameters);

    return {};
}

void setValueTreeParameter(juce::ValueTree& state, const juce::Identifier& parameterId, float value)
{
    for (int childIndex = 0; childIndex < state.getNumChildren(); ++childIndex)
    {
        auto child = state.getChild(childIndex);
        if (child.hasProperty("id") && child.getProperty("id").toString() == parameterId.toString())
        {
            child.setProperty("value", value, nullptr);
            return;
        }

        setValueTreeParameter(child, parameterId, value);
    }

    if (state.hasProperty(parameterId))
        state.setProperty(parameterId, value, nullptr);
}

}

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
class SuperVoxAudioProcessor::DiagnosticParameterRevisionListener final
{
    class HostBypassEntry;

public:
    DiagnosticParameterRevisionListener(SuperVoxAudioProcessor& owner,
                                        std::atomic<std::uint64_t>& revisionCounter,
                                        supervox::diagnostics::AudioFlightRecorder& recorder)
    {
        for (auto* parameter : owner.getParameters())
        {
            auto* parameterWithId = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameter);
            if (parameterWithId == nullptr)
                continue;

            const auto parameterId = parameterWithId->getParameterID();
            if (owner.apvts.getParameter(parameterId) == nullptr)
                continue;

            entries.push_back(std::make_unique<Entry>(
                owner.apvts, parameterId, revisionCounter, recorder));
        }

        if (owner.hostBypassParameter != nullptr)
            hostBypassEntry = std::make_unique<HostBypassEntry>(
                *owner.hostBypassParameter, revisionCounter, recorder);
    }

private:
    class Entry final : private juce::AudioProcessorValueTreeState::Listener
    {
    public:
        Entry(juce::AudioProcessorValueTreeState& stateToUse,
              juce::String parameterIdToUse,
              std::atomic<std::uint64_t>& revisionCounter,
              supervox::diagnostics::AudioFlightRecorder& recorderToUse)
            : state(stateToUse),
              parameterId(std::move(parameterIdToUse)),
              revision(revisionCounter),
              recorder(recorderToUse),
              parameterIdHash(hashParameterId(parameterId))
        {
            state.addParameterListener(parameterId, this);
        }

        ~Entry() override
        {
            state.removeParameterListener(parameterId, this);
        }

    private:
        static std::uint32_t hashParameterId(const juce::String& id) noexcept
        {
            auto hash = std::uint32_t { 2166136261u };
            const auto* text = id.toRawUTF8();
            while (*text != '\0')
            {
                hash ^= static_cast<std::uint8_t>(*text++);
                hash *= 16777619u;
            }
            return hash;
        }

        void parameterChanged(const juce::String&, float newValue) override
        {
            const auto nextRevision = revision.fetch_add(1, std::memory_order_acq_rel) + 1;
            recorder.noteParameterChange(parameterIdHash, newValue, nextRevision);
        }

        juce::AudioProcessorValueTreeState& state;
        juce::String parameterId;
        std::atomic<std::uint64_t>& revision;
        supervox::diagnostics::AudioFlightRecorder& recorder;
        std::uint32_t parameterIdHash = 0;
    };

    class HostBypassEntry final : private juce::AudioProcessorParameter::Listener
    {
    public:
        HostBypassEntry(juce::AudioProcessorParameter& parameterToUse,
                        std::atomic<std::uint64_t>& revisionCounter,
                        supervox::diagnostics::AudioFlightRecorder& recorderToUse)
            : parameter(parameterToUse),
              revision(revisionCounter),
              recorder(recorderToUse),
              lastValueBits(std::bit_cast<std::uint32_t>(parameter.getValue()))
        {
            parameter.addListener(this);
        }

        ~HostBypassEntry() override
        {
            parameter.removeListener(this);
        }

    private:
        void parameterValueChanged(int, float newValue) override
        {
            const auto valueBits = std::bit_cast<std::uint32_t>(newValue);
            if (lastValueBits.exchange(valueBits, std::memory_order_acq_rel) == valueBits)
                return;

            const auto nextRevision = revision.fetch_add(1, std::memory_order_acq_rel) + 1;
            recorder.noteParameterChange(hostBypassParameterIdHash, newValue, nextRevision);
            recorder.requestTrigger(
                supervox::diagnostics::AudioFlightRecorder::TriggerReason::manual,
                supervox::diagnostics::AudioFlightRecorder::Operation::hostBypassToggle,
                nextRevision);
        }

        void parameterGestureChanged(int, bool) override {}

        static constexpr std::uint32_t hostBypassParameterIdHash = 0xb213678au;
        juce::AudioProcessorParameter& parameter;
        std::atomic<std::uint64_t>& revision;
        supervox::diagnostics::AudioFlightRecorder& recorder;
        std::atomic<std::uint32_t> lastValueBits;
    };

    std::vector<std::unique_ptr<Entry>> entries;
    std::unique_ptr<HostBypassEntry> hostBypassEntry;
};

class SuperVoxAudioProcessor::DiagnosticCaptureExportThread final : private juce::Thread
{
public:
    DiagnosticCaptureExportThread(supervox::diagnostics::AudioFlightRecorder& recorderToUse,
                                  juce::File outputRoot)
        : juce::Thread("SuperVox Audio Flight Recorder Export"),
          recorder(recorderToUse),
          root(std::move(outputRoot))
    {
        startThread(juce::Thread::Priority::low);
    }

    ~DiagnosticCaptureExportThread() override
    {
        recorder.sealPartialCaptureForShutdown();
        signalThreadShouldExit();
        notify();
        stopThread(-1);
    }

private:
    void run() override
    {
        juce::String captureName;
        auto captureExported = false;
        for (;;)
        {
            const auto exiting = threadShouldExit();
            if (recorder.getState() == supervox::diagnostics::AudioFlightRecorder::State::sealed)
            {
                if (captureName.isEmpty())
                {
                    const auto summary = recorder.captureSummary();
                    captureName = juce::String("capture-")
                        + juce::String(juce::Time::currentTimeMillis()) + "-"
                        + juce::String(summary.staticMetadata.instanceId);
                }

                if (! captureExported)
                {
                    captureExported = recorder.exportCapture(root.getChildFile(captureName)).ok;
                    if (! captureExported)
                        captureName.clear();
                }

                if (captureExported && exiting)
                    return;

                if (captureExported && recorder.rearm())
                {
                    captureName.clear();
                    captureExported = false;
                }
                else if (exiting)
                {
                    return;
                }
                else
                {
                    wait(250);
                }
            }
            else
            {
                if (exiting)
                    return;
                captureName.clear();
                captureExported = false;
                wait(20);
            }
        }
    }

    supervox::diagnostics::AudioFlightRecorder& recorder;
    juce::File root;
};
#endif

SuperVoxAudioProcessor::SuperVoxAudioProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      // This ID hashes to VST3's historic 'byps' parameter ID, so exposing the
      // processor-owned bypass does not invalidate existing host bypass lanes.
      hostBypassParameter(std::make_unique<juce::AudioParameterBool>(
          juce::ParameterID { "MCzakz_", 1 }, "Bypass", false)),
      apvts(*this, nullptr, "PARAMETERS", supervox::params::createParameterLayout()),
      parameterHandles(supervox::params::getParameterHandles(apvts))
{
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    diagnosticParameterRevisionListener = std::make_unique<DiagnosticParameterRevisionListener>(
        *this, diagnosticParameterRevision, audioFlightRecorder);
    audioFlightRecorder.attachParameterRevisionSource(&diagnosticParameterRevision);
#endif
    setLatencySamples(0);
    applyPresetToParameters(0, 0);
    syncModeMemoryFromCurrentState();
}

SuperVoxAudioProcessor::~SuperVoxAudioProcessor()
{
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    diagnosticCaptureExportThread.reset();
    diagnosticParameterRevisionListener.reset();
#endif
    supervox::ui::shutdownVisualMotionAssets();
}

void SuperVoxAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    diagnosticCaptureExportThread.reset();
#endif
    const auto safeSampleRate = sampleRate > 1000.0 ? sampleRate : 44100.0;
    const auto safeBlockSize = juce::jlimit(1, supervox::dsp::realtimeSafetyMaximumFrames,
                                            samplesPerBlock);
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = safeSampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32> (safeBlockSize);
    spec.numChannels = static_cast<juce::uint32> (getTotalNumOutputChannels());

    audioEngine.prepare(spec);
    smartMicLevel.prepare(safeSampleRate, safeBlockSize, getTotalNumOutputChannels());
    inputGainSmoothed.reset(safeSampleRate, 0.020);
    outputGainSmoothed.reset(safeSampleRate, 0.020);
    globalInputMuteSmoothed.reset(safeSampleRate, 0.006);
    powerWetSmoothed.reset(safeSampleRate, 0.015);
    const auto inputGainDb = loadCachedParameter(parameterHandles.inputGainDb);
    const auto outputGainDb = loadCachedParameter(parameterHandles.outputGainDb);
    inputGainSmoothed.setCurrentAndTargetValue(gainFromTrimDb(inputGainDb));
    outputGainSmoothed.setCurrentAndTargetValue(gainFromTrimDb(outputGainDb));
    const auto globalMute = loadCachedParameter(parameterHandles.globalInputMute) >= 0.5f;
    globalInputMuteSmoothed.setCurrentAndTargetValue(globalMute ? 0.0f : 1.0f);
    powerWetSmoothed.setCurrentAndTargetValue(isPowerEnabled() ? 1.0f : 0.0f);
    powerDryBuffer.setSize(juce::jmax(1, getTotalNumOutputChannels()),
                           supervox::dsp::realtimeSafetyMaximumFrames,
                           false, false, true);
    inputChannelLock = InputChannelLock::unknown;
    liveMonoSourceChannel = -1;
    trueStereoCandidateSamples = 0;

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    using Recorder = supervox::diagnostics::AudioFlightRecorder;
    diagnosticCallbackSequence = 0;
    Recorder::Configuration recorderConfiguration;
    recorderConfiguration.sampleRate = safeSampleRate;
    recorderConfiguration.preparedMaximumFrames = static_cast<std::uint32_t>(safeBlockSize);
    recorderConfiguration.channels = static_cast<std::uint32_t>(juce::jmax(1, getTotalNumOutputChannels()));
    recorderConfiguration.preRollSeconds = 4.0;
    recorderConfiguration.postRollSeconds = 1.5;

    Recorder::StaticMetadata recorderMetadata;
    Recorder::copyFixedText(recorderMetadata.sourceCommit, SUPERVOX_SOURCE_COMMIT);
    Recorder::copyFixedText(recorderMetadata.webUiArchiveSha256, SUPERVOX_WEBUI_ARCHIVE_HASH);
    Recorder::copyFixedText(recorderMetadata.buildType, SUPERVOX_BUILD_TYPE);
    const auto hostExecutable = juce::File::getSpecialLocation(
        juce::File::currentExecutableFile).getFileName();
    Recorder::copyFixedText(recorderMetadata.hostExecutable,
                            std::string_view(hostExecutable.toRawUTF8()));
    recorderMetadata.instanceId = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(this));
    const auto reproductionSeed = juce::SystemStats::getEnvironmentVariable(
        "SUPERVOX_AUDIO_FLIGHT_RECORDER_SEED", {}).trim();
    recorderMetadata.randomSeedKnown = reproductionSeed.isNotEmpty();
    if (recorderMetadata.randomSeedKnown)
        recorderMetadata.randomSeed = static_cast<std::uint64_t>(reproductionSeed.getLargeIntValue());
    switch (wrapperType)
    {
        case wrapperType_Standalone: recorderMetadata.host = Recorder::HostKind::standalone; break;
        case wrapperType_AudioUnit:
        case wrapperType_AudioUnitv3: recorderMetadata.host = Recorder::HostKind::au; break;
        case wrapperType_VST3:
            recorderMetadata.host = hostExecutable.containsIgnoreCase("obs")
                ? Recorder::HostKind::obsSuperBridge
                : Recorder::HostKind::vst3;
            break;
        case wrapperType_Undefined:
        case wrapperType_VST:
        case wrapperType_AAX:
        case wrapperType_Unity:
        case wrapperType_LV2: recorderMetadata.host = Recorder::HostKind::unknown; break;
    }

    if (audioFlightRecorder.prepare(recorderConfiguration, recorderMetadata))
    {
        const auto exportPath = juce::SystemStats::getEnvironmentVariable(
            "SUPERVOX_AUDIO_FLIGHT_RECORDER_DIR", {}).trim();
        if (exportPath.isNotEmpty())
        {
            juce::File exportRoot(exportPath);
            if (exportRoot.createDirectory().wasOk())
                diagnosticCaptureExportThread = std::make_unique<DiagnosticCaptureExportThread>(
                    audioFlightRecorder, std::move(exportRoot));
        }
    }
#endif
}

void SuperVoxAudioProcessor::releaseResources()
{
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    audioFlightRecorder.sealPartialCaptureForShutdown();
#endif
    audioEngine.reset();
    smartMicLevel.reset();
    inputChannelLock = InputChannelLock::unknown;
    liveMonoSourceChannel = -1;
    trueStereoCandidateSamples = 0;
}

juce::File SuperVoxAudioProcessor::getUserPresetRootDirectory() const
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Super Audio")
        .getChildFile("Super Vox")
        .getChildFile("Presets");
}

juce::File SuperVoxAudioProcessor::getUserPresetDirectoryForMode(int modeIndex) const
{
    const auto safeMode = modeIndex == 1 ? 1 : 0;
    return getUserPresetRootDirectory().getChildFile(modeFolderName(safeMode));
}

bool SuperVoxAudioProcessor::ensureUserPresetFolderForMode(int modeIndex, juce::String& errorMessage) const
{
    const auto directory = getUserPresetDirectoryForMode(modeIndex);
    if (directory.createDirectory())
        return true;

    errorMessage = "Could not create user preset folder.";
    return false;
}

bool SuperVoxAudioProcessor::userPresetNameExists(const juce::String& presetName, int modeIndex) const
{
    const auto safeName = sanitisePresetFileName(presetName);
    if (safeName.isEmpty())
        return false;

    return getUserPresetDirectoryForMode(modeIndex)
        .getChildFile(safeName + ".supervox-preset")
        .existsAsFile();
}

juce::Array<SuperVoxAudioProcessor::UserPresetInfo> SuperVoxAudioProcessor::getUserPresetsForMode(int modeIndex) const
{
    const auto safeMode = modeIndex == 1 ? 1 : 0;
    const auto cacheIndex = static_cast<std::size_t>(safeMode);
    if (userPresetCacheValid[cacheIndex])
        return userPresetCache[cacheIndex];

    userPresetCache[cacheIndex] = scanUserPresetsForMode(safeMode);
    userPresetCacheValid[cacheIndex] = true;
    return userPresetCache[cacheIndex];
}

juce::Array<SuperVoxAudioProcessor::UserPresetInfo> SuperVoxAudioProcessor::scanUserPresetsForMode(int modeIndex) const
{
    juce::Array<UserPresetInfo> presets;
    const auto safeMode = modeIndex == 1 ? 1 : 0;
    const auto directory = getUserPresetDirectoryForMode(safeMode);
    if (! directory.isDirectory())
        return presets;

    juce::Array<juce::File> files;
    directory.findChildFiles(files, juce::File::findFiles, false, "*.supervox-preset");
    files.sort();

    for (const auto& file : files)
    {
        auto xml = juce::XmlDocument::parse(file);
        if (xml == nullptr || ! xml->hasTagName("SuperVoxUserPreset"))
            continue;

        if (xml->getIntAttribute("formatVersion", 0) < 1)
            continue;

        if (xml->getStringAttribute("productName") != "Super Vox")
            continue;

        if (xml->getStringAttribute("mode") != modeDisplayName(safeMode))
            continue;

        if (findPresetStateXml(*xml) == nullptr)
            continue;

        UserPresetInfo info;
        info.name = xml->getStringAttribute("presetName", file.getFileNameWithoutExtension()).trim();
        info.file = file;
        info.modeIndex = safeMode;
        if (info.name.isNotEmpty() && ! isMigratedBuiltInUserPresetName(info.name, safeMode))
            presets.add(info);
    }

    return presets;
}

void SuperVoxAudioProcessor::invalidateUserPresetCacheForMode(int modeIndex) const noexcept
{
    const auto safeMode = modeIndex == 1 ? 1 : 0;
    userPresetCacheValid[static_cast<std::size_t>(safeMode)] = false;
}

bool SuperVoxAudioProcessor::saveCurrentUserPreset(const juce::String& presetName,
                                                   int modeIndex,
                                                   juce::String& savedName,
                                                   juce::String& errorMessage,
                                                   bool allowOverwrite)
{
    const auto safeMode = modeIndex == 1 ? 1 : 0;
    const auto directory = getUserPresetDirectoryForMode(safeMode);
    if (! ensureUserPresetFolderForMode(safeMode, errorMessage))
        return false;

    savedName = sanitisePresetFileName(presetName);
    if (savedName.isEmpty())
    {
        errorMessage = "Preset name is empty.";
        return false;
    }

    if (matchesFactoryPresetName(savedName))
    {
        errorMessage = "Factory preset names are reserved. Please choose a different user preset name.";
        return false;
    }

    const auto file = directory.getChildFile(savedName + ".supervox-preset");
    if (file.existsAsFile() && ! allowOverwrite)
    {
        errorMessage = "A preset with this name already exists.";
        return false;
    }

    auto stateXml = apvts.copyState().createXml();
    if (stateXml == nullptr)
    {
        errorMessage = "Could not capture current plugin state.";
        return false;
    }

    auto presetXml = std::make_unique<juce::XmlElement>("SuperVoxUserPreset");
    presetXml->setAttribute("formatVersion", 1);
    presetXml->setAttribute("productName", "Super Vox");
    presetXml->setAttribute("presetName", savedName);
    presetXml->setAttribute("mode", modeDisplayName(safeMode));
    presetXml->setAttribute("timestamp", juce::Time::getCurrentTime().toISO8601(true));

    auto stateContainer = std::make_unique<juce::XmlElement>("STATE");
    stateContainer->addChildElement(stateXml.release());
    presetXml->addChildElement(stateContainer.release());

    if (! presetXml->writeTo(file))
    {
        errorMessage = "Could not write user preset file.";
        return false;
    }

    invalidateUserPresetCacheForMode(safeMode);
    return true;
}

bool SuperVoxAudioProcessor::loadUserPreset(const UserPresetInfo& preset, juce::String& errorMessage)
{
    auto xml = juce::XmlDocument::parse(preset.file);
    if (xml == nullptr || ! xml->hasTagName("SuperVoxUserPreset"))
    {
        errorMessage = "User preset file is invalid.";
        return false;
    }

    if (xml->getStringAttribute("mode") != modeDisplayName(preset.modeIndex))
    {
        errorMessage = "User preset mode does not match the current mode.";
        return false;
    }

    auto stateXml = findPresetStateXml(*xml);
    if (stateXml == nullptr || ! stateXml->hasTagName(apvts.state.getType()))
    {
        errorMessage = "User preset does not contain a valid parameter state.";
        return false;
    }

    const auto protectedControls = captureProtectedGlobalControls(parameterHandles);
    apvts.replaceState(juce::ValueTree::fromXml(*stateXml));
    sanitizePresetSelectionState();
    restoreProtectedGlobalControls(apvts, protectedControls);
    setCurrentModePresetSelection(preset.modeIndex, preset.name);
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    const auto actionRevision = diagnosticActionRevision.fetch_add(1, std::memory_order_relaxed) + 1;
    audioFlightRecorder.noteOperation(
        supervox::diagnostics::AudioFlightRecorder::Operation::presetChange,
        actionRevision);
#endif
    syncModeMemoryFromCurrentState();
    return true;
}

bool SuperVoxAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainInput = layouts.getMainInputChannelSet();
    const auto& mainOutput = layouts.getMainOutputChannelSet();

    return (mainInput == juce::AudioChannelSet::mono()
            || mainInput == juce::AudioChannelSet::stereo())
        && (mainOutput == juce::AudioChannelSet::mono()
            || mainOutput == juce::AudioChannelSet::stereo())
        && mainOutput.size() >= mainInput.size();
}

void SuperVoxAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    const auto diagnosticCallbackEntryTick = static_cast<std::uint64_t>(
        juce::Time::getHighResolutionTicks());
    const auto diagnosticRevisionBegin = diagnosticParameterRevision.load(std::memory_order_acquire);
#endif

    auto foundHostTempo = false;
    if (auto* playHead = getPlayHead())
    {
        if (const auto position = playHead->getPosition())
        {
            if (const auto bpm = position->getBpm())
            {
                const auto safeBpm = juce::jlimit(30.0, 300.0, *bpm);
                currentTempoBpm.store(static_cast<float>(safeBpm), std::memory_order_relaxed);
                foundHostTempo = true;
            }
        }
    }

    hostTempoAvailable.store(foundHostTempo, std::memory_order_relaxed);
    if (! foundHostTempo)
        currentTempoBpm.store(tapTempoBpm.load(std::memory_order_relaxed), std::memory_order_relaxed);

    auto state = supervox::dsp::readRealtimeState(parameterHandles);
    state.tempoBpm = currentTempoBpm.load(std::memory_order_relaxed);
    const auto powerEnabledForBlock = isPowerEnabled();
    const auto totalFrames = buffer.getNumSamples();
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    supervox::diagnostics::AudioFlightRecorder::BlockContext diagnosticHostContext;
    diagnosticHostContext.callbackSequence = diagnosticCallbackSequence++;
    diagnosticHostContext.callbackEntryTick = diagnosticCallbackEntryTick;
    diagnosticHostContext.hostCallbackEntryTick = diagnosticCallbackEntryTick;
    diagnosticHostContext.callbackThreadId = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(
        juce::Thread::getCurrentThreadId()));
    diagnosticHostContext.obsInstanceId = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(this));
    diagnosticHostContext.actualFrames = static_cast<std::uint32_t>(juce::jmax(0, totalFrames));
    diagnosticHostContext.hostActualFrames = diagnosticHostContext.actualFrames;
    diagnosticHostContext.inputChannels = static_cast<std::uint16_t>(
        juce::jlimit(0, 65535, getTotalNumInputChannels()));
    diagnosticHostContext.outputChannels = static_cast<std::uint16_t>(
        juce::jlimit(0, 65535, getTotalNumOutputChannels()));
    diagnosticHostContext.bufferChannels = static_cast<std::uint16_t>(
        juce::jlimit(0, 65535, buffer.getNumChannels()));
    auto& diagnosticRuntime = diagnosticHostContext.runtime;
    diagnosticRuntime.parameterRevisionBegin = diagnosticRevisionBegin;
    diagnosticRuntime.parameterRevisionEnd = diagnosticRevisionBegin;
    diagnosticRuntime.goAmount = state.goAmount;
    diagnosticRuntime.spaceAmount = state.spaceAmount;
    diagnosticRuntime.delayAmount = state.delayAmount;
    diagnosticRuntime.reverbMix = state.reverbMix;
    diagnosticRuntime.effectiveTempoBpm = state.tempoBpm;
    diagnosticRuntime.hostTempoBpm = foundHostTempo ? state.tempoBpm : 0.0f;
    diagnosticRuntime.tapTempoBpm = tapTempoBpm.load(std::memory_order_relaxed);
    diagnosticRuntime.delayLeftMs = state.delayLeftMs;
    diagnosticRuntime.delayRightMs = state.delayRightMs;
    diagnosticRuntime.delayFeedback = state.delayFeedback;
    diagnosticRuntime.reverbLengthSec = state.reverbLengthSec;
    diagnosticRuntime.reverbPredelayMs = state.reverbPredelayMs;
    diagnosticRuntime.reverbHighCutHz = state.reverbHighCutHz;
    diagnosticRuntime.reverbLowCutHz = state.reverbLowCutHz;
    diagnosticRuntime.reverbDampHighHz = state.reverbDampHighHz;
    diagnosticRuntime.reverbDampLowHz = state.reverbDampLowHz;
    diagnosticRuntime.mode = static_cast<std::uint32_t>(state.mode);
    diagnosticRuntime.presetIndex = static_cast<std::uint32_t>(juce::jmax(0, state.presetIndex));
    diagnosticRuntime.userPresetNameHash = diagnosticUserPresetNameHash.load(std::memory_order_acquire);
    diagnosticRuntime.userPresetActive = diagnosticRuntime.userPresetNameHash != 0;
    if (diagnosticRuntime.userPresetActive)
    {
        supervox::diagnostics::AudioFlightRecorder::copyFixedText(
            diagnosticRuntime.presetId, "user-preset");
    }
    else
    {
        const auto diagnosticPresetCategory = supervox::core::categoryFromIndex(
            static_cast<int>(state.mode));
        const auto diagnosticPresetIndex = supervox::core::sanitizePresetIndexForMenu(
            diagnosticPresetCategory, state.presetIndex);
        const auto& diagnosticPreset = supervox::core::getPreset(
            diagnosticPresetCategory, diagnosticPresetIndex);
        supervox::diagnostics::AudioFlightRecorder::copyFixedText(
            diagnosticRuntime.presetId, diagnosticPreset.id);
    }
    diagnosticRuntime.tubeMode = (state.tubeMod1 ? 1u : 0u) | (state.tubeMod2 ? 2u : 0u);
    diagnosticRuntime.routing = static_cast<std::uint32_t>(state.spaceRouting);
    diagnosticRuntime.routingOrder = static_cast<std::uint32_t>(state.routingOrder);
    for (std::size_t routeIndex = 0; routeIndex < state.routeOrder.size(); ++routeIndex)
        diagnosticRuntime.routeOrder[routeIndex] = static_cast<std::uint32_t>(
            juce::jmax(0, state.routeOrder[routeIndex]));
    diagnosticRuntime.delayMode = static_cast<std::uint32_t>(state.delayMode);
    diagnosticRuntime.delayLeftDivision = static_cast<std::uint32_t>(state.delayLeftDivision);
    diagnosticRuntime.delayRightDivision = static_cast<std::uint32_t>(state.delayRightDivision);
    diagnosticRuntime.aiCleanupProfile = static_cast<std::uint32_t>(state.aiCleanupProfile);
    diagnosticRuntime.editorGeneration = diagnosticEditorGeneration.load(std::memory_order_relaxed);
    diagnosticRuntime.uiPage = diagnosticUiPage.load(std::memory_order_relaxed);
    diagnosticRuntime.powerOn = powerEnabledForBlock;
    diagnosticRuntime.hostBypassed = ! diagnosticRuntime.powerOn;
    diagnosticRuntime.aiEnhanceParameter = state.beastMode;
    diagnosticRuntime.aiProcessingActive = ! state.beastMode;
    diagnosticRuntime.delayBpmSync = state.delayBpmSync;
    diagnosticRuntime.hostTempoAvailable = foundHostTempo;
    diagnosticRuntime.editorOpen = diagnosticEditorOpen.load(std::memory_order_relaxed);
    diagnosticRuntime.nonRealtimeRender = isNonRealtime();
#endif
    if (totalFrames <= supervox::dsp::realtimeSafetyMaximumFrames)
    {
        processAudioChunk(buffer, state, powerEnabledForBlock
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
                          , diagnosticHostContext, 0, 0, 1, diagnosticCallbackEntryTick
#endif
                          );
        return;
    }

    // A host's prepareToPlay block size is only a hint. If an actual callback
    // exceeds every fixed-capacity realtime work buffer, process the complete
    // callback as external-memory views. SuperVox supports at most stereo, so
    // JUCE stores these view pointers inline and performs no heap allocation.
    const auto declaredChannels = juce::jmax(getTotalNumInputChannels(),
                                             getTotalNumOutputChannels());
    const auto processingChannels = juce::jmin(buffer.getNumChannels(), declaredChannels);
    if (processingChannels <= 0)
        return;

    std::array<float*, 32> channelPointers {};
    jassert(processingChannels < static_cast<int> (channelPointers.size()));
    for (int channel = 0; channel < processingChannels; ++channel)
        channelPointers[static_cast<std::size_t> (channel)] = buffer.getWritePointer(channel);

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    const auto chunkCount = static_cast<std::uint32_t>(
        totalFrames / supervox::dsp::realtimeSafetyMaximumFrames
        + (totalFrames % supervox::dsp::realtimeSafetyMaximumFrames != 0 ? 1 : 0));
#endif
    for (int startFrame = 0; startFrame < totalFrames;
         startFrame += supervox::dsp::realtimeSafetyMaximumFrames)
    {
        const auto chunkFrames = juce::jmin(supervox::dsp::realtimeSafetyMaximumFrames,
                                            totalFrames - startFrame);
        juce::AudioBuffer<float> chunk(channelPointers.data(), processingChannels,
                                       startFrame, chunkFrames);
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
        const auto chunkEntryTick = startFrame == 0
            ? diagnosticCallbackEntryTick
            : static_cast<std::uint64_t>(juce::Time::getHighResolutionTicks());
        const auto chunkIndex = static_cast<std::uint32_t>(
            startFrame / supervox::dsp::realtimeSafetyMaximumFrames);
#endif
        processAudioChunk(chunk, state, powerEnabledForBlock
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
                          , diagnosticHostContext, static_cast<std::uint32_t>(startFrame),
                          chunkIndex, chunkCount, chunkEntryTick
#endif
                          );
    }
}

void SuperVoxAudioProcessor::processAudioChunk(
    juce::AudioBuffer<float>& buffer,
    const supervox::dsp::RealtimeState& state,
    bool powerEnabledForBlock
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    , const supervox::diagnostics::AudioFlightRecorder::BlockContext& diagnosticHostContext,
    std::uint32_t diagnosticChunkOffset,
    std::uint32_t diagnosticChunkIndex,
    std::uint32_t diagnosticChunkCount,
    std::uint64_t diagnosticChunkEntryTick
#endif
    ) noexcept
{
    const auto inputChannels = getTotalNumInputChannels();
    const auto outputChannels = getTotalNumOutputChannels();
    const auto bufferChannels = buffer.getNumChannels();
    const auto numSamples = buffer.getNumSamples();
    const auto needsDryReference = ! powerEnabledForBlock
        || powerWetSmoothed.getCurrentValue() < 0.9999f;
    const auto canCaptureDry = needsDryReference
        && powerDryBuffer.getNumChannels() >= outputChannels
        && powerDryBuffer.getNumSamples() >= numSamples;
    if (canCaptureDry)
    {
        const auto sourceChannels = juce::jmax(1, juce::jmin(inputChannels, bufferChannels));
        for (int channel = 0; channel < juce::jmin(outputChannels, bufferChannels); ++channel)
        {
            const auto sourceChannel = juce::jmin(channel, sourceChannels - 1);
            powerDryBuffer.copyFrom(channel, 0, buffer, sourceChannel, 0, numSamples);
        }
    }
    const auto globalInputMute = state.globalInputMute;

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    auto recorderContext = diagnosticHostContext;
    recorderContext.callbackEntryTick = diagnosticChunkEntryTick;
    recorderContext.actualFrames = static_cast<std::uint32_t>(juce::jmax(0, numSamples));
    recorderContext.chunkOffsetFrames = diagnosticChunkOffset;
    recorderContext.chunkIndex = diagnosticChunkIndex;
    recorderContext.chunkCount = diagnosticChunkCount;
    recorderContext.bufferChannels = static_cast<std::uint16_t>(juce::jlimit(0, 65535, bufferChannels));
    audioFlightRecorder.beginBlock(buffer, recorderContext);
#endif

    captureInputMeter(buffer, inputChannels);
    applyGlobalInputMute(buffer, juce::jmin(inputChannels, bufferChannels), globalInputMute);

    if (inputChannels == 1 && outputChannels >= 2 && bufferChannels >= 2)
    {
        // In a mono-input/stereo-output layout only channel 0 is host-owned
        // input. JUCE explicitly leaves output-only channels undefined on entry,
        // so channel 1 must never participate in source detection.
        buffer.copyFrom(1, 0, buffer, 0, 0, numSamples);
        inputChannelLock = InputChannelLock::leftOnlyMic;
        liveMonoSourceChannel = 0;
        trueStereoCandidateSamples = 0;

        for (auto channel = 2; channel < juce::jmin(outputChannels, bufferChannels); ++channel)
            buffer.clear(channel, 0, numSamples);
    }
    else if (inputChannels >= 2 && outputChannels >= 2 && bufferChannels >= 2)
    {
        const auto leftRms = channelRms(buffer, 0, numSamples);
        const auto rightRms = channelRms(buffer, 1, numSamples);
        const auto leftDb = juce::Decibels::gainToDecibels(leftRms, -120.0f);
        const auto rightDb = juce::Decibels::gainToDecibels(rightRms, -120.0f);
        constexpr auto quietMicSideDb = -58.0f;
        constexpr auto oneSidedDeltaDb = 12.0f;
        constexpr auto trueStereoRestoreSeconds = 0.35f;
        auto detectedMonoSourceChannel = -1;
        const auto bothRealContent = leftDb > quietMicSideDb
            && rightDb > quietMicSideDb
            && std::abs(leftDb - rightDb) < 9.0f;
        const auto likelyTrueStereo = bothRealContent
            && inputChannelLock != InputChannelLock::leftOnlyMic
            && inputChannelLock != InputChannelLock::rightOnlyMic;

        if (leftDb > quietMicSideDb && rightDb < quietMicSideDb && (leftDb - rightDb) >= oneSidedDeltaDb)
        {
            // Stereo host input with a mic physically plugged into input 1 only.
            // Centre the mic before DSP, but leave true stereo material untouched.
            detectedMonoSourceChannel = 0;
        }
        else if (rightDb > quietMicSideDb && leftDb < quietMicSideDb && (rightDb - leftDb) >= oneSidedDeltaDb)
        {
            // Stereo host input with a mic physically plugged into input 2 only.
            // This fixes Logic stereo tracks where input 1 is silent and input 2
            // otherwise appears as a right-only dry vocal.
            detectedMonoSourceChannel = 1;
        }

        if (detectedMonoSourceChannel >= 0)
        {
            inputChannelLock = detectedMonoSourceChannel == 0 ? InputChannelLock::leftOnlyMic : InputChannelLock::rightOnlyMic;
            liveMonoSourceChannel = detectedMonoSourceChannel;
            trueStereoCandidateSamples = 0;
        }
        else if (inputChannelLock == InputChannelLock::leftOnlyMic || inputChannelLock == InputChannelLock::rightOnlyMic)
        {
            if (bothRealContent)
                trueStereoCandidateSamples += numSamples;
            else
                trueStereoCandidateSamples = 0;

            if (bothRealContent && trueStereoCandidateSamples >= static_cast<int> (trueStereoRestoreSeconds * getSampleRate()))
            {
                inputChannelLock = InputChannelLock::trueStereo;
                liveMonoSourceChannel = -1;
                trueStereoCandidateSamples = 0;
            }
            else
            {
                detectedMonoSourceChannel = inputChannelLock == InputChannelLock::leftOnlyMic ? 0 : 1;
                liveMonoSourceChannel = detectedMonoSourceChannel;
            }
        }
        else if (likelyTrueStereo)
        {
            inputChannelLock = InputChannelLock::trueStereo;
            liveMonoSourceChannel = -1;
            trueStereoCandidateSamples = 0;
        }
        else
        {
            inputChannelLock = InputChannelLock::unknown;
            liveMonoSourceChannel = -1;
            trueStereoCandidateSamples = 0;
        }

        if (detectedMonoSourceChannel == 0)
        {
            buffer.copyFrom(1, 0, buffer, 0, 0, numSamples);
        }
        else if (detectedMonoSourceChannel == 1)
        {
            buffer.copyFrom(0, 0, buffer, 1, 0, numSamples);
        }

        for (auto channel = inputChannels; channel < juce::jmin(outputChannels, bufferChannels); ++channel)
            buffer.clear(channel, 0, numSamples);
    }
    else
    {
        for (auto channel = inputChannels; channel < juce::jmin(outputChannels, bufferChannels); ++channel)
            buffer.clear(channel, 0, numSamples);
    }

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    if (liveMonoSourceChannel >= 0)
    {
        const auto sourceMask = 1u << static_cast<std::uint32_t>(liveMonoSourceChannel);
        for (int channel = 0; channel < juce::jmin(outputChannels, bufferChannels); ++channel)
        {
            audioFlightRecorder.setAllStageChannelHostSourceMask(
                static_cast<std::uint32_t>(channel), sourceMask);
        }
    }
#endif

    applySmoothedTrim(buffer, outputChannels, inputGainSmoothed, state.inputGainDb);
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    audioFlightRecorder.recordStage(
        supervox::diagnostics::AudioFlightRecorder::Stage::postNormalizeInputGain,
        buffer, numSamples, outputChannels);
#endif
    smartMicLevel.process(buffer, outputChannels, state.smartMicLevelProfile);
    applyPeakSafety(buffer, outputChannels, 0.94f, 0.995f);
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    audioFlightRecorder.recordStage(
        supervox::diagnostics::AudioFlightRecorder::Stage::postSmartMicLevel,
        buffer, numSamples, outputChannels);
    audioEngine.process(buffer, state, &audioFlightRecorder);
#else
    audioEngine.process(buffer, state);
#endif
    compGainReductionDb.store(audioEngine.getLastCompGainReductionDb(), std::memory_order_relaxed);
    applySmoothedTrim(buffer, outputChannels, outputGainSmoothed, state.outputGainDb);
    applyPeakSafety(buffer, outputChannels, 0.92f, 0.995f);

    if (globalInputMute && globalInputMuteSmoothed.getCurrentValue() <= 1.0e-6f)
    {
        for (int channel = 0; channel < juce::jmin(outputChannels, bufferChannels); ++channel)
            buffer.clear(channel, 0, numSamples);
    }

    if (canCaptureDry)
        applyPowerBypassMix(buffer, outputChannels, numSamples, powerEnabledForBlock);
    else
        powerWetSmoothed.setCurrentAndTargetValue(powerEnabledForBlock ? 1.0f : 0.0f);

    captureOutputMeter(buffer, outputChannels);
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    audioFlightRecorder.endBlock(buffer, outputChannels);
#endif
}

juce::AudioProcessorParameter* SuperVoxAudioProcessor::getBypassParameter() const
{
    return hostBypassParameter.get();
}

bool SuperVoxAudioProcessor::isPowerEnabled() const noexcept
{
    return hostBypassParameter == nullptr || hostBypassParameter->get() < 0.5f;
}

void SuperVoxAudioProcessor::setPowerEnabled(bool enabled, bool notifyHost)
{
    if (hostBypassParameter == nullptr)
        return;

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    if (isPowerEnabled() != enabled)
    {
        const auto actionRevision = diagnosticActionRevision.fetch_add(1, std::memory_order_relaxed) + 1;
        audioFlightRecorder.requestTrigger(
            supervox::diagnostics::AudioFlightRecorder::TriggerReason::manual,
            supervox::diagnostics::AudioFlightRecorder::Operation::powerToggle,
            actionRevision);
    }
#endif
    const auto bypassValue = enabled ? 0.0f : 1.0f;
    if (notifyHost)
    {
        hostBypassParameter->beginChangeGesture();
        hostBypassParameter->setValueNotifyingHost(bypassValue);
        hostBypassParameter->endChangeGesture();
        return;
    }

    *hostBypassParameter = ! enabled;
}

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
void SuperVoxAudioProcessor::noteDiagnosticEditorState(bool open, std::uint32_t page) noexcept
{
    diagnosticEditorOpen.store(open, std::memory_order_relaxed);
    diagnosticUiPage.store(page, std::memory_order_relaxed);
    diagnosticEditorGeneration.fetch_add(1, std::memory_order_relaxed);
    const auto actionRevision = diagnosticActionRevision.fetch_add(1, std::memory_order_relaxed) + 1;
    audioFlightRecorder.noteOperation(
        open ? supervox::diagnostics::AudioFlightRecorder::Operation::editorOpen
             : supervox::diagnostics::AudioFlightRecorder::Operation::editorClose,
        actionRevision);
}

void SuperVoxAudioProcessor::noteDiagnosticUiPage(std::uint32_t page) noexcept
{
    const auto safePage = juce::jlimit<std::uint32_t>(0, 2, page);
    if (diagnosticUiPage.exchange(safePage, std::memory_order_acq_rel) == safePage)
        return;

    const auto actionRevision = diagnosticActionRevision.fetch_add(1, std::memory_order_relaxed) + 1;
    audioFlightRecorder.noteOperation(
        supervox::diagnostics::AudioFlightRecorder::Operation::navigation,
        actionRevision);
}

void SuperVoxAudioProcessor::noteDiagnosticOperation(
    supervox::diagnostics::AudioFlightRecorder::Operation operation) noexcept
{
    const auto actionRevision = diagnosticActionRevision.fetch_add(1, std::memory_order_relaxed) + 1;
    audioFlightRecorder.noteOperation(operation, actionRevision);
}
#endif

void SuperVoxAudioProcessor::applyPowerBypassMix(juce::AudioBuffer<float>& buffer,
                                                  int outputChannels,
                                                  int numSamples,
                                                  bool powerEnabledForBlock) noexcept
{
    const auto channels = juce::jlimit(0, buffer.getNumChannels(), outputChannels);
    powerWetSmoothed.setTargetValue(powerEnabledForBlock ? 1.0f : 0.0f);

    std::array<float*, 64> outputPointers {};
    std::array<const float*, 64> dryPointers {};
    const auto pointerChannels = juce::jmin(channels, static_cast<int>(outputPointers.size()));
    for (int channel = 0; channel < pointerChannels; ++channel)
    {
        outputPointers[static_cast<std::size_t>(channel)] = buffer.getWritePointer(channel);
        dryPointers[static_cast<std::size_t>(channel)] = powerDryBuffer.getReadPointer(channel);
    }

    for (int sample = 0; sample < numSamples; ++sample)
    {
        const auto wet = powerWetSmoothed.getNextValue();
        const auto dry = 1.0f - wet;
        for (int channel = 0; channel < pointerChannels; ++channel)
        {
            auto* output = outputPointers[static_cast<std::size_t>(channel)];
            const auto* dryInput = dryPointers[static_cast<std::size_t>(channel)];
            output[sample] = output[sample] * wet + dryInput[sample] * dry;
        }
    }
}

void SuperVoxAudioProcessor::captureOutputMeter(const juce::AudioBuffer<float>& buffer,
                                                 int outputChannels) noexcept
{
    auto peak = 0.0f;
    auto rmsSum = 0.0;
    auto sampleCount = 0;
    const auto meterChannels = juce::jlimit(0, buffer.getNumChannels(), outputChannels);
    for (int channel = 0; channel < meterChannels; ++channel)
    {
        const auto* samples = buffer.getReadPointer(channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const auto x = std::isfinite(samples[sample]) ? samples[sample] : 0.0f;
            peak = juce::jmax(peak, std::abs(x));
            rmsSum += static_cast<double> (x) * x;
            ++sampleCount;
        }
    }

    const auto outputRms = std::sqrt(rmsSum / static_cast<double> (juce::jmax(1, sampleCount)));
    outputMeterDb.store(static_cast<float> (juce::Decibels::gainToDecibels(outputRms, -90.0)), std::memory_order_relaxed);
    outputPeakDb.store(static_cast<float> (juce::Decibels::gainToDecibels(peak, -90.0f)), std::memory_order_relaxed);
}

void SuperVoxAudioProcessor::applyPeakSafety(juce::AudioBuffer<float>& buffer,
                                             int numChannels,
                                             float threshold,
                                             float ceiling) noexcept
{
    const auto samples = buffer.getNumSamples();
    const auto channels = juce::jlimit(0, buffer.getNumChannels(), numChannels);
    threshold = juce::jlimit(0.5f, 0.99f, threshold);
    ceiling = juce::jlimit(threshold + 0.001f, 1.0f, ceiling);
    const auto range = ceiling - threshold;

    for (int channel = 0; channel < channels; ++channel)
    {
        auto* data = buffer.getWritePointer(channel);
        for (int sample = 0; sample < samples; ++sample)
        {
            const auto x = std::isfinite(data[sample]) ? data[sample] : 0.0f;
            const auto magnitude = std::abs(x);
            if (magnitude <= threshold)
            {
                data[sample] = x;
                continue;
            }

            const auto normalised = (magnitude - threshold) / range;
            const auto shaped = threshold + range * std::tanh(normalised);
            data[sample] = std::copysign(juce::jmin(ceiling, shaped), x);
        }
    }
}

void SuperVoxAudioProcessor::applySmoothedTrim(juce::AudioBuffer<float>& buffer,
                                               int numChannels,
                                               juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>& smoother,
                                               float gainDb) noexcept
{
    const auto samples = buffer.getNumSamples();
    const auto channels = juce::jlimit(0, buffer.getNumChannels(), numChannels);
    if (samples <= 0 || channels <= 0)
        return;

    const auto targetGain = gainFromTrimDb(gainDb);
    if (targetGain == 0.0f && smoother.getCurrentValue() <= 1.0e-6f)
    {
        smoother.setCurrentAndTargetValue(0.0f);
        for (int channel = 0; channel < channels; ++channel)
            buffer.clear(channel, 0, samples);
        return;
    }

    smoother.setTargetValue(targetGain);
    for (int sample = 0; sample < samples; ++sample)
    {
        const auto gain = smoother.getNextValue();
        for (int channel = 0; channel < channels; ++channel)
        {
            auto* data = buffer.getWritePointer(channel);
            data[sample] *= gain;
        }
    }
}

void SuperVoxAudioProcessor::captureInputMeter(const juce::AudioBuffer<float>& buffer, int inputChannels) noexcept
{
    auto peak = 0.0f;
    auto rmsSum = 0.0;
    auto sampleCount = 0;
    const auto channels = juce::jlimit(0, buffer.getNumChannels(), inputChannels);

    for (int channel = 0; channel < channels; ++channel)
    {
        const auto* samples = buffer.getReadPointer(channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const auto x = std::isfinite(samples[sample]) ? samples[sample] : 0.0f;
            peak = juce::jmax(peak, std::abs(x));
            rmsSum += static_cast<double> (x) * x;
            ++sampleCount;
        }
    }

    const auto rms = std::sqrt(rmsSum / static_cast<double> (juce::jmax(1, sampleCount)));
    inputMeterDb.store(static_cast<float> (juce::Decibels::gainToDecibels(rms, -90.0)), std::memory_order_relaxed);
    inputPeakDb.store(static_cast<float> (juce::Decibels::gainToDecibels(peak, -90.0f)), std::memory_order_relaxed);
}

void SuperVoxAudioProcessor::applyGlobalInputMute(juce::AudioBuffer<float>& buffer, int numChannels, bool muted) noexcept
{
    const auto samples = buffer.getNumSamples();
    const auto channels = juce::jlimit(0, buffer.getNumChannels(), numChannels);
    if (samples <= 0 || channels <= 0)
        return;

    const auto targetGain = muted ? 0.0f : 1.0f;
    if (targetGain == 0.0f && globalInputMuteSmoothed.getCurrentValue() <= 1.0e-6f)
    {
        globalInputMuteSmoothed.setCurrentAndTargetValue(0.0f);
        for (int channel = 0; channel < channels; ++channel)
            buffer.clear(channel, 0, samples);
        return;
    }

    globalInputMuteSmoothed.setTargetValue(targetGain);
    for (int sample = 0; sample < samples; ++sample)
    {
        const auto gain = globalInputMuteSmoothed.getNextValue();
        for (int channel = 0; channel < channels; ++channel)
        {
            auto* data = buffer.getWritePointer(channel);
            data[sample] *= gain;
        }
    }
}

void SuperVoxAudioProcessor::setTapTempoBpm(float bpm) noexcept
{
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    const auto actionRevision = diagnosticActionRevision.fetch_add(1, std::memory_order_relaxed) + 1;
    audioFlightRecorder.noteOperation(
        supervox::diagnostics::AudioFlightRecorder::Operation::tapTempo,
        actionRevision);
#endif
    const auto safeBpm = juce::jlimit(30.0f, 300.0f, bpm);
    tapTempoBpm.store(safeBpm, std::memory_order_relaxed);
    if (! hostTempoAvailable.load(std::memory_order_relaxed))
        currentTempoBpm.store(safeBpm, std::memory_order_relaxed);
}

juce::MemoryBlock SuperVoxAudioProcessor::captureUiCommandState()
{
    juce::MemoryBlock state;
    getStateInformation(state);
    return state;
}

void SuperVoxAudioProcessor::commitUiCommand(const juce::String& name,
                                             const juce::MemoryBlock& before)
{
    const auto after = captureUiCommandState();
    if (memoryBlocksMatch(before, after))
        return;

    uiCommandUndoManager.beginNewTransaction(name);
    uiCommandUndoManager.perform(
        new UiCommandSnapshotAction(*this, before, after),
        name);
}

bool SuperVoxAudioProcessor::undoUiCommand()
{
    return uiCommandUndoManager.undo();
}

bool SuperVoxAudioProcessor::redoUiCommand()
{
    return uiCommandUndoManager.redo();
}

bool SuperVoxAudioProcessor::canUndoUiCommand() const
{
    return uiCommandUndoManager.canUndo();
}

bool SuperVoxAudioProcessor::canRedoUiCommand() const
{
    return uiCommandUndoManager.canRedo();
}

void SuperVoxAudioProcessor::restoreUiCommandState(const juce::MemoryBlock& state)
{
    const juce::ScopedValueSetter<bool> restoring(isRestoringUiCommandState, true);
    setStateInformation(state.getData(), static_cast<int>(state.getSize()));
}

void SuperVoxAudioProcessor::applyCurrentPresetToParameters()
{
    sanitizePresetSelectionState();
    const auto category = static_cast<int>(loadCachedParameter(parameterHandles.modeSelect) + 0.5f);
    const auto preset = static_cast<int>(loadCachedParameter(parameterHandles.presetSelect) + 0.5f);
    applyPresetToParameters(category, preset);
    sanitizePresetSelectionState();
    syncModeMemoryFromCurrentState();
}

void SuperVoxAudioProcessor::switchToMode(int modeIndex)
{
    const auto targetMode = modeIndex == 1 ? 1 : 0;
    if (targetMode == activeModeIndex)
        return;

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    const auto actionRevision = diagnosticActionRevision.fetch_add(1, std::memory_order_relaxed) + 1;
    audioFlightRecorder.noteOperation(
        supervox::diagnostics::AudioFlightRecorder::Operation::modeChange,
        actionRevision);
#endif

    sanitizePresetSelectionState();
    captureModeState(activeModeIndex);
    restoreModeState(targetMode);
}

void SuperVoxAudioProcessor::applyPresetToParameters(int categoryIndex, int presetIndex)
{
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    const auto actionRevision = diagnosticActionRevision.fetch_add(1, std::memory_order_relaxed) + 1;
    audioFlightRecorder.noteOperation(
        supervox::diagnostics::AudioFlightRecorder::Operation::presetChange,
        actionRevision);
#endif
    const auto category = supervox::core::categoryFromIndex(categoryIndex);
    const auto safePresetIndex = supervox::core::sanitizePresetIndexForMenu(category, presetIndex);
    if (safePresetIndex != presetIndex)
        setFloatParameter(apvts, supervox::params::PRESET_SELECT, static_cast<float>(safePresetIndex));

    const auto& preset = supervox::core::getPreset(category, safePresetIndex);
    const auto& s = preset.parameters;
    const auto effectiveSpecialFxType = isDisabledV2SpecialFxType(preset.specialFxType)
        ? supervox::core::SpecialFxType::none
        : preset.specialFxType;
    markCurrentFactoryPresetSelection(categoryIndex, safePresetIndex);

    setFloatParameter(apvts, supervox::params::GO_AMOUNT, s.goAmount);
    // IN/OUT trim are global calibration controls, not preset-scoped sound design.
    setBoolParameter(apvts, supervox::params::BEAST_MODE, s.beastMode);
    setFloatParameter(apvts, supervox::params::SMART_MIC_LEVEL_PROFILE, static_cast<float>(s.smartMicLevelProfile));
    setFloatParameter(apvts, supervox::params::SPECIAL_FX_TYPE, static_cast<float>(effectiveSpecialFxType));

    setBoolParameter(apvts, supervox::params::EQ_ENABLE, s.eqEnable);
    setBoolParameter(apvts, supervox::params::EQ_SMART, s.eqSmart);
    const std::array<const char*, 5> eqFreqIds {{
        supervox::params::EQ1_FREQ, supervox::params::EQ2_FREQ, supervox::params::EQ3_FREQ,
        supervox::params::EQ4_FREQ, supervox::params::EQ5_FREQ
    }};
    const std::array<const char*, 5> eqGainIds {{
        supervox::params::EQ1_GAIN, supervox::params::EQ2_GAIN, supervox::params::EQ3_GAIN,
        supervox::params::EQ4_GAIN, supervox::params::EQ5_GAIN
    }};
    for (std::size_t i = 0; i < eqFreqIds.size(); ++i)
    {
        setFloatParameter(apvts, eqFreqIds[i], s.eqFrequencyHz[i]);
        setFloatParameter(apvts, eqGainIds[i], s.eqGainDb[i]);
    }
    setFloatParameter(apvts, supervox::params::EQ_FREQUENCY, s.eqFocusFrequencyHz);
    setFloatParameter(apvts, supervox::params::EQ_GAIN, s.eqFocusGainDb);

    setBoolParameter(apvts, supervox::params::COMP_ENABLE, s.compEnable);
    setBoolParameter(apvts, supervox::params::COMP_SMART, s.compSmart);
    setFloatParameter(apvts, supervox::params::COMP_THRESHOLD, s.compThresholdDb);
    setFloatParameter(apvts, supervox::params::COMP_RATIO, s.compRatio);
    setFloatParameter(apvts, supervox::params::COMP_ATTACK, s.compAttackMs);
    setFloatParameter(apvts, supervox::params::COMP_RELEASE, s.compReleaseMs);
    setFloatParameter(apvts, supervox::params::COMP_GAIN, s.compGainDb);

    setBoolParameter(apvts, supervox::params::AIR_EXCITER_ENABLE, s.airEnable);
    setFloatParameter(apvts, supervox::params::AIR_FREQ, s.airFrequencyHz);
    setFloatParameter(apvts, supervox::params::AIR_MIX, s.airMix);
    setFloatParameter(apvts, supervox::params::SMART_EQ_MIX, s.smartEqMix);
    setFloatParameter(apvts, supervox::params::COLOR_DRIVE, s.tapeAmount);

    setFloatParameter(apvts, supervox::params::CRUSH_AMOUNT, s.tubeAmount);
    setBoolParameter(apvts, supervox::params::TUBE_MOD1, ! s.tubeCrushMode);
    setBoolParameter(apvts, supervox::params::TUBE_MOD2, s.tubeCrushMode);
    setFloatParameter(apvts, supervox::params::PARALLEL_COMP_AMOUNT, s.parallelCompAmount);
    setFloatParameter(apvts, supervox::params::PARALLEL_COMP_ATTACK, s.parallelCompAttackMs);
    setFloatParameter(apvts, supervox::params::PARALLEL_COMP_RELEASE, s.parallelCompReleaseMs);
    setFloatParameter(apvts, supervox::params::WIDENER_AMOUNT, s.wideAmount);
    setFloatParameter(apvts, supervox::params::WIDE_RATE, s.wideRateHz);

    setFloatParameter(apvts, supervox::params::SPACE_AMOUNT, s.spaceAmount);
    setFloatParameter(apvts, supervox::params::SPACE_ROUTING, static_cast<float>(s.spaceRouting));
    setBoolParameter(apvts, supervox::params::REVERB_SMART, s.reverbSmart);
    setFloatParameter(apvts, supervox::params::REVERB_MIX, s.reverbMix);
    setFloatParameter(apvts, supervox::params::REVERB_LENGTH, s.reverbLengthSec);
    setFloatParameter(apvts, supervox::params::REVERB_PREDELAY, s.reverbPredelayMs);
    setFloatParameter(apvts, supervox::params::REVERB_HIGHCUT, s.reverbHighCutHz);
    setFloatParameter(apvts, supervox::params::REVERB_LOWCUT, s.reverbLowCutHz);
    setFloatParameter(apvts, supervox::params::REVERB_DAMP_HIGH, s.reverbDampHighHz);
    setFloatParameter(apvts, supervox::params::REVERB_DAMP_LOW, s.reverbDampLowHz);

    setBoolParameter(apvts, supervox::params::DELAY_SMART, s.delaySmart);
    setBoolParameter(apvts, supervox::params::DELAY_BPM_SYNC, s.delayBpmSync);
    setFloatParameter(apvts, supervox::params::DELAY_MODE, static_cast<float>(s.delayMode));
    setFloatParameter(apvts, supervox::params::DELAY_LEFT_MS, s.delayLeftMs);
    setFloatParameter(apvts, supervox::params::DELAY_RIGHT_MS, s.delayRightMs);
    setFloatParameter(apvts, supervox::params::DELAY_LEFT_DIVISION, static_cast<float>(s.delayLeftDivision));
    setFloatParameter(apvts, supervox::params::DELAY_RIGHT_DIVISION, static_cast<float>(s.delayRightDivision));
    setFloatParameter(apvts, supervox::params::DELAY_FEEDBACK, s.delayFeedback);
    setFloatParameter(apvts, supervox::params::DELAY_AMOUNT, s.delayMix);

    const std::array<const char*, 5> routeIds {{
        supervox::params::ROUTE_MODULE_0, supervox::params::ROUTE_MODULE_1,
        supervox::params::ROUTE_MODULE_2, supervox::params::ROUTE_MODULE_3,
        supervox::params::ROUTE_MODULE_4
    }};
    for (std::size_t i = 0; i < routeIds.size(); ++i)
        setFloatParameter(apvts, routeIds[i], static_cast<float>(s.routeOrder[i]));
    setFloatParameter(apvts, supervox::params::ROUTING_ORDER, static_cast<float>(s.routingOrder));
}

void SuperVoxAudioProcessor::captureModeState(int modeIndex)
{
    const auto safeMode = modeIndex == 1 ? 1 : 0;
    auto state = apvts.copyState();
    setValueTreeParameter(state, supervox::params::MODE_SELECT, static_cast<float>(safeMode));
    modeWorkingStates[static_cast<std::size_t>(safeMode)] = state;
    modeWorkingStateValid[static_cast<std::size_t>(safeMode)] = true;
}

void SuperVoxAudioProcessor::restoreModeState(int modeIndex)
{
    const auto safeMode = modeIndex == 1 ? 1 : 0;
    const auto protectedControls = captureProtectedGlobalControls(parameterHandles);
    isApplyingModeState = true;

    if (modeWorkingStateValid[static_cast<std::size_t>(safeMode)]
        && modeWorkingStates[static_cast<std::size_t>(safeMode)].isValid())
    {
        apvts.replaceState(modeWorkingStates[static_cast<std::size_t>(safeMode)].createCopy());
    }
    else
    {
        setFloatParameter(apvts, supervox::params::MODE_SELECT, static_cast<float>(safeMode));
        setFloatParameter(apvts, supervox::params::PRESET_SELECT, 0.0f);
        applyPresetToParameters(safeMode, 0);
    }

    sanitizePresetSelectionState();
    restoreProtectedGlobalControls(apvts, protectedControls);
    activeModeIndex = safeMode;
    captureModeState(safeMode);
    isApplyingModeState = false;
}

void SuperVoxAudioProcessor::syncModeMemoryFromCurrentState()
{
    if (isApplyingModeState)
        return;

    sanitizePresetSelectionState();
    const auto currentMode = static_cast<int>(loadCachedParameter(parameterHandles.modeSelect) + 0.5f);
    activeModeIndex = currentMode == 1 ? 1 : 0;
    captureModeState(activeModeIndex);
}

void SuperVoxAudioProcessor::sanitizePresetSelectionState()
{
    const auto modeIndex = static_cast<int>(loadCachedParameter(parameterHandles.modeSelect) + 0.5f);
    const auto category = supervox::core::categoryFromIndex(modeIndex);
    const auto presetIndex = static_cast<int>(loadCachedParameter(parameterHandles.presetSelect) + 0.5f);
    const auto safePresetIndex = supervox::core::sanitizePresetIndexForMenu(category, presetIndex);

    if (safePresetIndex != presetIndex)
    {
        setFloatParameter(apvts, supervox::params::PRESET_SELECT, static_cast<float>(safePresetIndex));
        markCurrentFactoryPresetSelection(modeIndex, safePresetIndex);
    }

    const auto specialFxType = static_cast<int>(loadCachedParameter(parameterHandles.specialFxType) + 0.5f);
    if (isDisabledV2SpecialFxType(static_cast<supervox::core::SpecialFxType>(specialFxType)))
    {
        setFloatParameter(apvts,
                          supervox::params::SPECIAL_FX_TYPE,
                          static_cast<float>(supervox::core::SpecialFxType::none));
        markCurrentFactoryPresetSelection(modeIndex, safePresetIndex);
    }
}

void SuperVoxAudioProcessor::setCurrentModePresetSelection(int modeIndex, const juce::String& userPresetName)
{
    const auto safeMode = modeIndex == 1 ? 1 : 0;
    const auto trimmedName = userPresetName.trim();
    apvts.state.setProperty(currentUserPresetPropertyForMode(safeMode), trimmedName, nullptr);
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    auto hash = std::uint64_t { 0 };
    if (trimmedName.isNotEmpty())
    {
        hash = 14695981039346656037ULL;
        const auto* text = trimmedName.toRawUTF8();
        while (*text != '\0')
        {
            hash ^= static_cast<std::uint8_t>(*text++);
            hash *= 1099511628211ULL;
        }
    }
    diagnosticUserPresetNameHash.store(hash, std::memory_order_release);
#endif
}

juce::String SuperVoxAudioProcessor::getCurrentUserPresetNameForMode(int modeIndex) const
{
    const auto safeMode = modeIndex == 1 ? 1 : 0;
    return apvts.state.getProperty(currentUserPresetPropertyForMode(safeMode)).toString().trim();
}

void SuperVoxAudioProcessor::markCurrentUserPresetSelection(int modeIndex, const juce::String& presetName)
{
    setCurrentModePresetSelection(modeIndex, presetName);
    syncModeMemoryFromCurrentState();
}

void SuperVoxAudioProcessor::markCurrentFactoryPresetSelection(int modeIndex, int)
{
    setCurrentModePresetSelection(modeIndex, {});
}

juce::AudioProcessorEditor* SuperVoxAudioProcessor::createEditor()
{
    return new SuperVoxAudioProcessorEditor(*this);
}

void SuperVoxAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    captureModeState(activeModeIndex);

    juce::ValueTree hostState(hostStateRootType());
    hostState.setProperty("formatVersion", 2, nullptr);
    hostState.setProperty("activeMode", activeModeIndex, nullptr);
    hostState.setProperty("hostBypassed", ! isPowerEnabled(), nullptr);
    hostState.addChild(apvts.copyState(), -1, nullptr);
    for (int modeIndex = 0; modeIndex < static_cast<int>(modeWorkingStates.size()); ++modeIndex)
    {
        if (! modeWorkingStateValid[static_cast<std::size_t>(modeIndex)]
            || ! modeWorkingStates[static_cast<std::size_t>(modeIndex)].isValid())
            continue;

        juce::ValueTree modeState(modeStateType());
        modeState.setProperty("index", modeIndex, nullptr);
        modeState.addChild(modeWorkingStates[static_cast<std::size_t>(modeIndex)].createCopy(), -1, nullptr);
        hostState.addChild(modeState, -1, nullptr);
    }

    if (auto xml = hostState.createXml())
        copyXmlToBinary(*xml, destData);
}

void SuperVoxAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (! isRestoringUiCommandState)
        uiCommandUndoManager.clearUndoHistory();

    if (data == nullptr || sizeInBytes <= 0)
        return;

    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (xml == nullptr)
        return;

    if (xml->hasTagName(apvts.state.getType()))
    {
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
        sanitizePresetSelectionState();
        syncModeMemoryFromCurrentState();
        return;
    }

    if (! xml->hasTagName(hostStateRootType()))
        return;

    const auto hostState = juce::ValueTree::fromXml(*xml);
    if (! hostState.isValid())
        return;

    if (hostState.hasProperty("hostBypassed"))
        setPowerEnabled(! static_cast<bool>(hostState.getProperty("hostBypassed")), false);

    juce::ValueTree activeState;
    modeWorkingStateValid = { false, false };
    for (int childIndex = 0; childIndex < hostState.getNumChildren(); ++childIndex)
    {
        const auto child = hostState.getChild(childIndex);
        if (child.hasType(apvts.state.getType()))
        {
            activeState = child;
            continue;
        }

        if (! child.hasType(modeStateType()) || child.getNumChildren() <= 0)
            continue;

        const auto modeIndex = juce::jlimit(0, 1, static_cast<int>(child.getProperty("index", 0)));
        const auto parameterState = child.getChild(0);
        if (! parameterState.hasType(apvts.state.getType()))
            continue;

        modeWorkingStates[static_cast<std::size_t>(modeIndex)] = parameterState.createCopy();
        modeWorkingStateValid[static_cast<std::size_t>(modeIndex)] = true;
    }

    if (! activeState.isValid())
        return;

    isApplyingModeState = true;
    apvts.replaceState(activeState.createCopy());
    sanitizePresetSelectionState();
    const auto restoredMode = parameterHandles.modeSelect != nullptr
        ? static_cast<int>(parameterHandles.modeSelect->load(std::memory_order_relaxed) + 0.5f)
        : static_cast<int>(hostState.getProperty("activeMode", 0));
    activeModeIndex = restoredMode == 1 ? 1 : 0;
    captureModeState(activeModeIndex);
    isApplyingModeState = false;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SuperVoxAudioProcessor();
}
