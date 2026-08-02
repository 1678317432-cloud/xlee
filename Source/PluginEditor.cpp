#include "PluginEditor.h"

#include "Core/SuperVoxPreset.h"
#include "Parameters/SuperVoxParameters.h"
#include "SuperVoxWebUIData.h"

#include <array>
#include <cmath>
#include <unordered_map>

#if JUCE_MAC
 #include <os/log.h>
#endif

#ifndef SUPERVOX_SOURCE_COMMIT
 #define SUPERVOX_SOURCE_COMMIT "unreported"
#endif
#ifndef SUPERVOX_WEBUI_BUILD_ID
 #define SUPERVOX_WEBUI_BUILD_ID "unreported"
#endif
#ifndef SUPERVOX_WEBUI_ARCHIVE_HASH
 #define SUPERVOX_WEBUI_ARCHIVE_HASH "unreported"
#endif
#ifndef SUPERVOX_BUILD_TYPE
 #define SUPERVOX_BUILD_TYPE "unknown"
#endif
#ifndef SUPERVOX_PARAMETER_CONTRACT_VERSION
 #define SUPERVOX_PARAMETER_CONTRACT_VERSION "v2.003-apvts-68"
#endif

namespace
{
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
void noteDiagnosticGestureOperation(SuperVoxAudioProcessor& processor,
                                    const juce::String& parameterId) noexcept
{
    using Operation = supervox::diagnostics::AudioFlightRecorder::Operation;
    if (parameterId == supervox::params::GO_AMOUNT)
        processor.noteDiagnosticOperation(Operation::goGesture);
    else if (parameterId == supervox::params::SPACE_AMOUNT)
        processor.noteDiagnosticOperation(Operation::spaceGesture);
    else if (parameterId.startsWith("DELAY_"))
        processor.noteDiagnosticOperation(Operation::delayChange);
    else if (parameterId == supervox::params::ROUTING_ORDER
             || parameterId.startsWith("ROUTE_MODULE_"))
        processor.noteDiagnosticOperation(Operation::routingChange);
}
#endif

constexpr int editorWidth = 1180;
constexpr int editorHeight = 664;
constexpr int editorMinimumWidth = 860;
constexpr int editorMinimumHeight = 484;
constexpr int editorMaximumWidth = 1920;
constexpr int editorMaximumHeight = 1080;
constexpr double editorAspectRatio = static_cast<double>(editorWidth) / editorHeight;

const std::array<juce::String, 7> exposedParameterIds {{
    supervox::params::GO_AMOUNT,
    supervox::params::BEAST_MODE,
    supervox::params::LANGUAGE_CN,
    supervox::params::INPUT_GAIN_DB,
    supervox::params::OUTPUT_GAIN_DB,
    supervox::params::GLOBAL_INPUT_MUTE,
    supervox::params::SPACE_AMOUNT
}};

const std::array synchronisedParameterIds {
    supervox::params::MODE_SELECT,
    supervox::params::PRESET_SELECT,
    supervox::params::GO_AMOUNT,
    supervox::params::BEAST_MODE,
    supervox::params::LANGUAGE_CN,
    supervox::params::INPUT_GAIN_DB,
    supervox::params::OUTPUT_GAIN_DB,
    supervox::params::GLOBAL_INPUT_MUTE,
    supervox::params::SMART_MIC_LEVEL_PROFILE,
    supervox::params::ROUTING_ORDER,
    supervox::params::ROUTE_MODULE_0,
    supervox::params::ROUTE_MODULE_1,
    supervox::params::ROUTE_MODULE_2,
    supervox::params::ROUTE_MODULE_3,
    supervox::params::ROUTE_MODULE_4,
    supervox::params::EQ_ENABLE,
    supervox::params::EQ_SMART,
    supervox::params::EQ_FREQUENCY,
    supervox::params::EQ_GAIN,
    supervox::params::EQ1_FREQ,
    supervox::params::EQ2_FREQ,
    supervox::params::EQ3_FREQ,
    supervox::params::EQ4_FREQ,
    supervox::params::EQ5_FREQ,
    supervox::params::EQ1_GAIN,
    supervox::params::EQ2_GAIN,
    supervox::params::EQ3_GAIN,
    supervox::params::EQ4_GAIN,
    supervox::params::EQ5_GAIN,
    supervox::params::COMP_ENABLE,
    supervox::params::COMP_SMART,
    supervox::params::COMP_THRESHOLD,
    supervox::params::COMP_RATIO,
    supervox::params::COMP_ATTACK,
    supervox::params::COMP_RELEASE,
    supervox::params::COMP_GAIN,
    supervox::params::AIR_EXCITER_ENABLE,
    supervox::params::AIR_FREQ,
    supervox::params::AIR_MIX,
    supervox::params::SMART_EQ_MIX,
    supervox::params::COLOR_DRIVE,
    supervox::params::CRUSH_AMOUNT,
    supervox::params::TUBE_MOD1,
    supervox::params::TUBE_MOD2,
    supervox::params::PARALLEL_COMP_AMOUNT,
    supervox::params::PARALLEL_COMP_ATTACK,
    supervox::params::PARALLEL_COMP_RELEASE,
    supervox::params::WIDENER_AMOUNT,
    supervox::params::WIDE_RATE,
    supervox::params::SPACE_AMOUNT,
    supervox::params::SPACE_ROUTING,
    supervox::params::DELAY_AMOUNT,
    supervox::params::DELAY_SMART,
    supervox::params::DELAY_BPM_SYNC,
    supervox::params::DELAY_MODE,
    supervox::params::DELAY_LEFT_MS,
    supervox::params::DELAY_RIGHT_MS,
    supervox::params::DELAY_LEFT_DIVISION,
    supervox::params::DELAY_RIGHT_DIVISION,
    supervox::params::DELAY_FEEDBACK,
    supervox::params::REVERB_MIX,
    supervox::params::REVERB_SMART,
    supervox::params::REVERB_LENGTH,
    supervox::params::REVERB_PREDELAY,
    supervox::params::REVERB_HIGHCUT,
    supervox::params::REVERB_LOWCUT,
    supervox::params::REVERB_DAMP_HIGH,
    supervox::params::REVERB_DAMP_LOW
};

static_assert(synchronisedParameterIds.size() == 68);

bool isUi2CompoundOnlyParameter(const juce::String& parameterId)
{
    return parameterId == supervox::params::ROUTING_ORDER
        || parameterId == supervox::params::ROUTE_MODULE_0
        || parameterId == supervox::params::ROUTE_MODULE_1
        || parameterId == supervox::params::ROUTE_MODULE_2
        || parameterId == supervox::params::ROUTE_MODULE_3
        || parameterId == supervox::params::ROUTE_MODULE_4
        || parameterId == supervox::params::TUBE_MOD1
        || parameterId == supervox::params::TUBE_MOD2
        || parameterId == supervox::params::MODE_SELECT
        || parameterId == supervox::params::PRESET_SELECT;
}

bool hasDirtyParameters(const std::array<std::uint64_t, 2>& masks) noexcept
{
    return masks[0] != 0 || masks[1] != 0;
}

void appendRuntimeDiagnostic(const juce::String& message)
{
#if JUCE_MAC
    if (juce::SystemStats::getEnvironmentVariable(
            "SUPERVOX_RUNTIME_DIAGNOSTICS", {}) != "1")
        return;

    os_log_with_type(OS_LOG_DEFAULT,
                     OS_LOG_TYPE_INFO,
                     "Super Vox Runtime Diagnostic: %{public}s",
                     message.toRawUTF8());
#else
    juce::ignoreUnused(message);
#endif
}

juce::var object(std::initializer_list<std::pair<juce::Identifier, juce::var>> properties)
{
    auto result = std::make_unique<juce::DynamicObject>();
    for (const auto& [name, value] : properties)
        result->setProperty(name, value);
    return juce::var(result.release());
}

juce::String nativeParameterText(juce::RangedAudioParameter& parameter)
{
    return parameter.getText(parameter.getValue(), 128);
}

std::vector<std::byte> streamToVector(juce::InputStream& stream)
{
    const auto length = static_cast<std::size_t>(
        juce::jmax<juce::int64>(0, stream.getTotalLength()));
    std::vector<std::byte> result(length);
    stream.setPosition(0);
    if (length > 0)
        stream.read(result.data(), length);
    return result;
}

juce::String mimeTypeFor(const juce::String& filename)
{
    static const std::unordered_map<juce::String, juce::String> types {
        { "html", "text/html" },
        { "css", "text/css" },
        { "js", "text/javascript" },
        { "json", "application/json" },
        { "png", "image/png" },
        { "svg", "image/svg+xml" },
        { "woff2", "font/woff2" },
        { "txt", "text/plain" },
        { "md", "text/markdown" },
    };
    const auto extension = filename.fromLastOccurrenceOf(".", false, false).toLowerCase();
    if (const auto it = types.find(extension); it != types.end())
        return it->second;
    return "application/octet-stream";
}

float normalisedMeter(float db) noexcept
{
    if (! std::isfinite(db))
        return 0.0f;
    return std::pow(juce::jlimit(0.0f, 1.0f, (db + 72.0f) / 72.0f), 1.35f);
}

juce::String userPresetPrefix(int modeIndex)
{
    return "user:" + juce::String(juce::jlimit(0, 1, modeIndex)) + ":";
}
} // namespace

SuperVoxSinglePageBrowser::SuperVoxSinglePageBrowser(const Options& options,
                                                     ErrorCallback errorCallback)
    : WebBrowserComponent(options),
      onError(std::move(errorCallback))
{
}

bool SuperVoxSinglePageBrowser::pageAboutToLoad(const juce::String& newUrl)
{
    return newUrl.startsWith(juce::WebBrowserComponent::getResourceProviderRoot());
}

bool SuperVoxSinglePageBrowser::pageLoadHadNetworkError(const juce::String& errorInfo)
{
    if (onError)
        onError(errorInfo);
    return false;
}

void SuperVoxSinglePageBrowser::newWindowAttemptingToLoad(const juce::String& newUrl)
{
    const auto lower = newUrl.toLowerCase();
    if (lower.startsWith("https://") || lower.startsWith("http://"))
        juce::URL(newUrl).launchInDefaultBrowser();
}

SuperVoxAudioProcessorEditor::SuperVoxAudioProcessorEditor(SuperVoxAudioProcessor& p)
    : AudioProcessorEditor(&p),
      editorCore(*this, p)
{
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    p.noteDiagnosticEditorState(true, 1);
#endif
    setOpaque(true);
    setColour(juce::ResizableWindow::backgroundColourId, juce::Colours::black);
    setResizable(true, true);
    setResizeLimits(editorMinimumWidth,
                    editorMinimumHeight,
                    editorMaximumWidth,
                    editorMaximumHeight);
    if (auto* constrainer = getConstrainer())
        constrainer->setFixedAspectRatio(editorAspectRatio);
    setSize(editorWidth, editorHeight);
    addAndMakeVisible(editorCore);
    editorCore.setBounds(getLocalBounds());
    bringNativeResizeHandleToFront();
}

SuperVoxAudioProcessorEditor::~SuperVoxAudioProcessorEditor()
{
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    if (auto* p = dynamic_cast<SuperVoxAudioProcessor*>(getAudioProcessor()))
        p->noteDiagnosticEditorState(false, 0);
#endif
}

void SuperVoxAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colours::black);
}

void SuperVoxAudioProcessorEditor::resized()
{
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    if (auto* p = dynamic_cast<SuperVoxAudioProcessor*>(getAudioProcessor()))
        p->noteDiagnosticOperation(
            supervox::diagnostics::AudioFlightRecorder::Operation::resize);
#endif
    editorCore.setBounds(getLocalBounds());
    bringNativeResizeHandleToFront();
}

void SuperVoxAudioProcessorEditor::visibilityChanged()
{
    editorCore.visibilityChanged();
}

void SuperVoxAudioProcessorEditor::parentHierarchyChanged()
{
    editorCore.parentHierarchyChanged();
}

void SuperVoxAudioProcessorEditor::bringNativeResizeHandleToFront()
{
    if (resizableCorner == nullptr)
        return;

    resizableCorner->setInterceptsMouseClicks(true, true);
    resizableCorner->toFront(false);
}

void SuperVoxAudioProcessorEditor::resizeFromWebUi(int width, int height)
{
    setBoundsConstrained(
        getBounds().withSize(
            juce::jlimit(editorMinimumWidth, editorMaximumWidth, width),
            juce::jlimit(editorMinimumHeight, editorMaximumHeight, height)));
    bringNativeResizeHandleToFront();
}

SuperVoxEditorCore::SuperVoxEditorCore(SuperVoxAudioProcessorEditor& owner,
                                       SuperVoxAudioProcessor& p)
    : ownerEditor(owner),
      processorRef(p),
      hostRuntimeAdapter(owner),
      resourceArchive(createResourceArchive())
{
    const auto runtimeDiagnostics = juce::SystemStats::getEnvironmentVariable(
        "SUPERVOX_RUNTIME_DIAGNOSTICS", {}) == "1";
    diagnosticFeatureSet = runtimeDiagnostics
        ? juce::SystemStats::getEnvironmentVariable(
            "SUPERVOX_DIAGNOSTIC_FEATURE_SET", "FULL_PRODUCTION").trim().toUpperCase()
        : "FULL_PRODUCTION";
    setOpaque(true);

    resourceContractValid = verifyResourceContract();
    if (! resourceContractValid)
    {
        resourceErrorCode = "SV-WEB-RESOURCE-001";
        juce::Logger::writeToLog("Super Vox WebUI resource contract failed: " + resourceErrorCode);
    }

    for (std::size_t i = 0; i < synchronisedParameterIds.size(); ++i)
    {
        const auto* parameterId = synchronisedParameterIds[i];
        const auto* value = processorRef.getApvts().getRawParameterValue(parameterId);
        parameterValueCache[i].store(
            value != nullptr ? value->load(std::memory_order_relaxed) : 0.0f,
            std::memory_order_relaxed);
        processorRef.getApvts().addParameterListener(parameterId, this);
    }
}

SuperVoxEditorCore::~SuperVoxEditorCore()
{
    shuttingDown.store(true, std::memory_order_release);
    browserLifetimeState->active.store(false, std::memory_order_release);
    browserLifetimeState->generation.fetch_add(1, std::memory_order_acq_rel);
    endAllGestures();
    stopTimer();
    for (const auto* parameterId : synchronisedParameterIds)
        processorRef.getApvts().removeParameterListener(parameterId, this);
    browserReady = false;
    webViewLoaded = false;
    if (webView)
    {
        webView->stop();
        webView->setVisible(false);
        webView.reset();
    }
    resourceArchive.reset();
}

void SuperVoxEditorCore::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colours::black);
    if (resourceContractValid && resourceErrorCode.isEmpty())
        return;

    const auto bounds = getLocalBounds().toFloat().reduced(36.0f);
    g.setColour(juce::Colour::fromRGB(18, 22, 28));
    g.fillRoundedRectangle(bounds, 8.0f);
    g.setColour(juce::Colours::white.withAlpha(0.88f));
    g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    g.drawFittedText("UI resource load failed", bounds.toNearestInt(),
                     juce::Justification::centred, 1);
    g.setColour(juce::Colours::white.withAlpha(0.48f));
    g.setFont(juce::FontOptions(12.0f));
    g.drawFittedText(resourceErrorCode, bounds.toNearestInt().translated(0, 28),
                     juce::Justification::centred, 1);
}

void SuperVoxEditorCore::resized()
{
    hostRuntimeAdapter.refresh();
    if (webView)
    {
        const auto bounds = getLocalBounds();
        webView->setBounds(browserReady
                               ? bounds
                               : bounds.translated(bounds.getWidth(), 0));
        webView->toBack();
    }

    bringNativeResizeHandleToFront();
}

void SuperVoxEditorCore::visibilityChanged()
{
    hostRuntimeAdapter.refresh();
    if (! isShowing())
    {
        stopTimer();
        endAllGestures();
        return;
    }

    if (webViewLoaded)
    {
        startTimerHz(30);
        forceStateSync = true;
        fullSnapshotRequested.store(true, std::memory_order_release);
    }
    ensureWebViewLoaded();
}

void SuperVoxEditorCore::parentHierarchyChanged()
{
    hostRuntimeAdapter.refresh();
    ensureWebViewLoaded();
}

void SuperVoxEditorCore::ensureWebViewLoaded()
{
    if (webViewLoaded
        || shuttingDown.load(std::memory_order_acquire)
        || ! resourceContractValid
        || ! isShowing())
        return;

    hostRuntimeAdapter.refresh();

    const auto generation =
        browserLifetimeState->generation.fetch_add(1, std::memory_order_acq_rel) + 1;
    browserLifetimeState->active.store(true, std::memory_order_release);
    const juce::Component::SafePointer<SuperVoxEditorCore> safeThis(this);
    const std::weak_ptr<BrowserLifetimeState> weakLifetime(browserLifetimeState);
    webView = std::make_unique<SuperVoxSinglePageBrowser>(
        createBrowserOptions(generation),
        [safeThis, weakLifetime, generation] (const juce::String& error)
        {
            const auto lifetime = weakLifetime.lock();
            if (lifetime == nullptr
                || ! lifetime->active.load(std::memory_order_acquire)
                || lifetime->generation.load(std::memory_order_acquire) != generation
                || safeThis == nullptr)
                return;
            safeThis->handleBrowserError(error);
        });
    webViewLoaded = true;
    addAndMakeVisible(*webView);
    webView->toBack();
    bringNativeResizeHandleToFront();
    const auto bounds = getLocalBounds();
    webView->setBounds(bounds.translated(bounds.getWidth(), 0));
    webView->goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
    startTimerHz(30);
}

void SuperVoxEditorCore::bringNativeResizeHandleToFront()
{
    ownerEditor.bringNativeResizeHandleToFront();
}

std::unique_ptr<juce::ZipFile> SuperVoxEditorCore::createResourceArchive()
{
    auto stream = std::make_unique<juce::MemoryInputStream>(
        SuperVoxWebUIData::SuperVoxWebUI_zip,
        static_cast<std::size_t>(SuperVoxWebUIData::SuperVoxWebUI_zipSize),
        false);
    return std::make_unique<juce::ZipFile>(stream.release(), true);
}

juce::WebBrowserComponent::Options SuperVoxEditorCore::createBrowserOptions(
    std::uint64_t browserGeneration)
{
    using Options = juce::WebBrowserComponent::Options;
    const juce::Component::SafePointer<SuperVoxEditorCore> safeThis(this);
    const std::weak_ptr<BrowserLifetimeState> weakLifetime(browserLifetimeState);
    const auto guardedNativeFunction =
        [safeThis, weakLifetime, browserGeneration] (auto nativeCallback)
        {
            return [safeThis,
                    weakLifetime,
                    browserGeneration,
                    callback = std::move(nativeCallback)]
                   (const juce::Array<juce::var>& args,
                    NativeCompletion complete) mutable
            {
                const auto lifetime = weakLifetime.lock();
                if (lifetime == nullptr
                    || ! lifetime->active.load(std::memory_order_acquire)
                    || lifetime->generation.load(std::memory_order_acquire)
                           != browserGeneration
                    || safeThis == nullptr
                    || safeThis->shuttingDown.load(std::memory_order_acquire))
                {
                    complete(false);
                    return;
                }
                callback(*safeThis, args, std::move(complete));
            };
        };
    const auto guardedEventListener =
        [safeThis, weakLifetime, browserGeneration] (auto eventCallback)
        {
            return [safeThis,
                    weakLifetime,
                    browserGeneration,
                    callback = std::move(eventCallback)]
                   (const juce::var& payload) mutable
            {
                const auto lifetime = weakLifetime.lock();
                if (lifetime == nullptr
                    || ! lifetime->active.load(std::memory_order_acquire)
                    || lifetime->generation.load(std::memory_order_acquire)
                           != browserGeneration
                    || safeThis == nullptr
                    || safeThis->shuttingDown.load(std::memory_order_acquire))
                    return;
                callback(*safeThis, payload);
            };
        };

    return Options {}
        .withNativeIntegrationEnabled()
        .withKeepPageLoadedWhenBrowserIsHidden()
        .withInitialisationData("supervoxParameterStreamVersion", 1)
        .withInitialisationData(
            "supervoxRuntimeDiagnostics",
            juce::SystemStats::getEnvironmentVariable(
                "SUPERVOX_RUNTIME_DIAGNOSTICS", {}) == "1")
        .withInitialisationData(
            "supervoxDiagnosticFeatureSet",
            diagnosticFeatureSet.toLowerCase().replaceCharacter('_', '-'))
        .withInitialisationData(
            "supervoxHostRuntimeProfile",
            hostRuntimeAdapter.toInitialisationData())
        .withInitialisationData(
            "supervoxRuntimeHostKind",
            hostRuntimeAdapter.hostKindName())
        .withEventListener("supervoxDiagnosticStream",
                           guardedEventListener(
                           [] (SuperVoxEditorCore&,
                               const juce::var& payload)
                           {
                               if (juce::SystemStats::getEnvironmentVariable(
                                       "SUPERVOX_RUNTIME_DIAGNOSTICS", {}) != "1")
                                   return;
                               const auto message = payload.toString();
                               juce::Logger::writeToLog(
                                   "Super Vox WebUI diagnostic: " + message);
                               appendRuntimeDiagnostic(message);
                           }))
        .withEventListener("ui2ParameterGestureStream",
                           guardedEventListener(
                           [] (SuperVoxEditorCore& editor,
                               const juce::var& payload)
                           {
                               editor.handleUi2ParameterGestureStream(payload);
                           }))
        .withEventListener("ui1ParameterGestureStream",
                           guardedEventListener(
                           [] (SuperVoxEditorCore& editor,
                               const juce::var& payload)
                           {
                               editor.handleUi1ParameterGestureStream(payload);
                           }))
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
        .withEventListener("supervoxUiPageChanged",
                           guardedEventListener(
                           [] (SuperVoxEditorCore& editor,
                               const juce::var& payload)
                           {
                               const auto page = juce::jlimit(0, 2, static_cast<int>(payload));
                               editor.processorRef.noteDiagnosticUiPage(
                                   static_cast<std::uint32_t>(page));
                           }))
#endif
        .withNativeFunction("supervoxReady",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& editor,
                                const juce::Array<juce::var>&,
                                NativeCompletion complete)
                            {
                                editor.browserReady = true;
                                editor.tapTempoSequence = {};
                                for (auto& mask : editor.parameterDirtyMasks)
                                    mask.store(0, std::memory_order_release);
                                editor.fullSnapshotRequested.store(
                                    false, std::memory_order_release);
                                editor.forceStateSync = false;
                                ++editor.uiStateRevision;
                                const auto state = editor.buildUiState();
                                if (editor.webView != nullptr)
                                    editor.webView->setBounds(editor.getLocalBounds());
                                editor.bringNativeResizeHandleToFront();
                                complete(state);
                            }))
        .withNativeFunction("supervoxRuntimeProvenance",
                            [] (const juce::Array<juce::var>&,
                                NativeCompletion complete)
                            {
                                const juce::String archiveHash {
                                    SUPERVOX_WEBUI_ARCHIVE_HASH
                                };
                                complete(object({
                                    { "sourceCommit",
                                      juce::String { SUPERVOX_SOURCE_COMMIT } },
                                    { "webUiBuildId",
                                      juce::String { SUPERVOX_WEBUI_BUILD_ID } },
                                    { "embeddedArchiveHash", archiveHash },
                                    { "embeddedArchiveHashShort",
                                      archiveHash.substring(0, 12) },
                                    { "buildType",
                                      juce::String { SUPERVOX_BUILD_TYPE } },
                                    { "parameterContractVersion",
                                      juce::String {
                                          SUPERVOX_PARAMETER_CONTRACT_VERSION
                                      } },
                                }));
                            })
        .withNativeFunction("supervoxResizeEditor",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& editor,
                                const juce::Array<juce::var>& args,
                                NativeCompletion complete)
                            {
                                constexpr int minWidth = 860;
                                constexpr int minHeight = 484;
                                constexpr int maxWidth = 1920;
                                constexpr int maxHeight = 1080;

                                const auto result = [&] (bool success)
                                {
                                    return object({
                                        { "supported",
                                          editor.hostRuntimeAdapter
                                              .supportsWebInitiatedResize() },
                                        { "success", success },
                                        { "width", editor.ownerEditor.getWidth() },
                                        { "height", editor.ownerEditor.getHeight() },
                                        { "minWidth", minWidth },
                                        { "minHeight", minHeight },
                                        { "maxWidth", maxWidth },
                                        { "maxHeight", maxHeight },
                                    });
                                };

                                if (args.size() != 1 || ! args[0].isObject())
                                {
                                    complete(result(false));
                                    return;
                                }

                                const auto* payload = args[0].getDynamicObject();
                                const auto phase = payload->getProperty("phase").toString();
                                if (! editor.hostRuntimeAdapter
                                         .supportsWebInitiatedResize())
                                {
                                    complete(result(false));
                                    return;
                                }

                                if (phase == "update")
                                {
                                    const auto requestedWidth = static_cast<int>(
                                        std::lround(static_cast<double>(
                                            payload->getProperty("width"))));
                                    const auto requestedHeight = static_cast<int>(
                                        std::lround(static_cast<double>(
                                            payload->getProperty("height"))));
                                    editor.ownerEditor.resizeFromWebUi(
                                        requestedWidth, requestedHeight);
                                    editor.hostRuntimeAdapter.refresh();
                                }
                                else if (phase != "begin" && phase != "end")
                                {
                                    complete(result(false));
                                    return;
                                }

                                complete(result(true));
                            }))
        .withNativeFunction("supervoxBeginGesture",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& editor,
                                const juce::Array<juce::var>& args,
                                NativeCompletion complete)
                            {
                                complete(args.size() == 1
                                    && editor.beginGesture(args[0].toString()));
                            }))
        .withNativeFunction("supervoxSetParameter",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& editor,
                                const juce::Array<juce::var>& args,
                                NativeCompletion complete)
                            {
                                complete((args.size() == 2 || args.size() == 3)
                                    && editor.setParameter(
                                        args[0].toString(),
                                        static_cast<float>(
                                            static_cast<double>(args[1])),
                                        args.size() == 3
                                            ? args[2].toString()
                                            : juce::String {}));
                            }))
        .withNativeFunction("supervoxEndGesture",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& editor,
                                const juce::Array<juce::var>& args,
                                NativeCompletion complete)
                            {
                                if (args.size() < 1 || args.size() > 2)
                                {
                                    complete(false);
                                    return;
                                }
                                const auto finalValue = args.size() == 2
                                    ? std::optional<float> {
                                        static_cast<float>(
                                            static_cast<double>(args[1])) }
                                    : std::nullopt;
                                complete(editor.endGesture(
                                    args[0].toString(), finalValue));
                            }))
        .withNativeFunction("supervoxSwitchMode",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& editor,
                                const juce::Array<juce::var>& args,
                                NativeCompletion complete)
                            {
                                complete(args.size() == 1
                                    && editor.switchMode(static_cast<int>(args[0])));
                            }))
        .withNativeFunction("supervoxSelectPreset",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& editor,
                                const juce::Array<juce::var>& args,
                                NativeCompletion complete)
                            {
                                const auto startedAt = juce::Time::getMillisecondCounterHiRes();
                                const auto success = args.size() == 1
                                    && editor.selectPreset(args[0].toString());
                                const auto elapsedMs =
                                    juce::Time::getMillisecondCounterHiRes() - startedAt;

                                if (! success)
                                {
                                    complete(object({
                                        { "success", false },
                                        { "presetLoadMs", elapsedMs },
                                        { "bridgeMessageCount", 1 },
                                    }));
                                    return;
                                }

                                for (auto& mask : editor.parameterDirtyMasks)
                                    mask.store(0, std::memory_order_release);
                                editor.fullSnapshotRequested.store(
                                    false, std::memory_order_release);
                                editor.forceStateSync = false;
                                ++editor.uiStateRevision;
                                const auto snapshot = editor.buildPresetUiSnapshot();
                                complete(object({
                                    { "success", true },
                                    { "snapshot", snapshot },
                                    { "presetLoadMs", elapsedMs },
                                    { "bridgeMessageCount", 1 },
                                }));
                            }))
        .withNativeFunction("supervoxGetPresetList",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& editor,
                                const juce::Array<juce::var>& args,
                                NativeCompletion complete)
                            {
                                const auto modeIndex = args.size() == 1
                                    ? juce::jlimit(0, 1, static_cast<int>(args[0]))
                                    : 0;
                                const auto activeMode = editor.processorRef.getApvts()
                                    .getRawParameterValue(supervox::params::MODE_SELECT);
                                const auto isActiveMode = activeMode != nullptr
                                    && (activeMode->load(std::memory_order_relaxed) >= 0.5f
                                        ? 1 : 0) == modeIndex;
                                complete(editor.getPresetList(
                                    modeIndex,
                                    isActiveMode
                                        ? editor.currentPresetId(modeIndex)
                                        : juce::String {}));
                            }))
        .withNativeFunction("supervoxAction",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& editor,
                                const juce::Array<juce::var>& args,
                                NativeCompletion complete)
                            {
                                complete(args.isEmpty()
                                    ? editor.performAction({}, {})
                                    : editor.performAction(
                                        args[0].toString(),
                                        args.size() > 1 ? args[1] : juce::var {}));
                            }))
        .withNativeFunction("ui2RequestSnapshot",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& owner,
                                const juce::Array<juce::var>&,
                                NativeCompletion complete)
                            {
                                owner.runUi2NativeOnMessageThread(
                                    std::move(complete),
                                    [] (SuperVoxEditorCore& editor)
                                    {
                                        ++editor.uiStateRevision;
                                        return editor.buildUi2ParameterSnapshot();
                                    });
                            }))
        .withNativeFunction("ui2RequestTempoState",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& owner,
                                const juce::Array<juce::var>&,
                                NativeCompletion complete)
                            {
                                owner.runUi2NativeOnMessageThread(
                                    std::move(complete),
                                    [] (SuperVoxEditorCore& editor)
                                    {
                                        editor.sendTempoStateIfChanged(false);
                                        return editor.buildTempoState();
                                    });
                            }))
        .withNativeFunction("ui2DelayTap",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& owner,
                                const juce::Array<juce::var>& args,
                                NativeCompletion complete)
                            {
                                const auto payload = args.size() == 1
                                    ? args[0] : juce::var {};
                                owner.runUi2NativeOnMessageThread(
                                    std::move(complete),
                                    [payload] (SuperVoxEditorCore& editor)
                                    {
                                        return editor.performUi2DelayTap(payload);
                                    });
                            }))
        .withNativeFunction("ui2BeginGesture",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& owner,
                                const juce::Array<juce::var>& args,
                                NativeCompletion complete)
                            {
                                const auto payload = args.size() == 1
                                    ? args[0] : juce::var {};
                                owner.runUi2NativeOnMessageThread(
                                    std::move(complete),
                                    [payload] (SuperVoxEditorCore& editor)
                                    {
                                        return editor.beginUi2Gesture(payload);
                                    });
                            }))
        .withNativeFunction("ui2SetParameterNormalized",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& owner,
                                const juce::Array<juce::var>& args,
                                NativeCompletion complete)
                            {
                                const auto payload = args.size() == 1
                                    ? args[0] : juce::var {};
                                owner.runUi2NativeOnMessageThread(
                                    std::move(complete),
                                    [payload] (SuperVoxEditorCore& editor)
                                    {
                                        return editor.setUi2ParameterNormalised(payload);
                                    });
                            }))
        .withNativeFunction("ui2StepParameter",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& owner,
                                const juce::Array<juce::var>& args,
                                NativeCompletion complete)
                            {
                                const auto payload = args.size() == 1
                                    ? args[0] : juce::var {};
                                owner.runUi2NativeOnMessageThread(
                                    std::move(complete),
                                    [payload] (SuperVoxEditorCore& editor)
                                    {
                                        return editor.stepUi2Parameter(payload);
                                    });
                            }))
        .withNativeFunction("ui2EndGesture",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& owner,
                                const juce::Array<juce::var>& args,
                                NativeCompletion complete)
                            {
                                const auto payload = args.size() == 1
                                    ? args[0] : juce::var {};
                                owner.runUi2NativeOnMessageThread(
                                    std::move(complete),
                                    [payload] (SuperVoxEditorCore& editor)
                                    {
                                        return editor.endUi2Gesture(payload);
                                    });
                            }))
        .withNativeFunction("ui2SetTubeMode",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& owner,
                                const juce::Array<juce::var>& args,
                                NativeCompletion complete)
                            {
                                const auto payload = args.size() == 1
                                    ? args[0] : juce::var {};
                                owner.runUi2NativeOnMessageThread(
                                    std::move(complete),
                                    [payload] (SuperVoxEditorCore& editor)
                                    {
                                        return editor.setUi2TubeMode(payload);
                                    });
                            }))
        .withNativeFunction("ui2SetRoutingPermutation",
                            guardedNativeFunction(
                            [] (SuperVoxEditorCore& owner,
                                const juce::Array<juce::var>& args,
                                NativeCompletion complete)
                            {
                                const auto payload = args.size() == 1
                                    ? args[0] : juce::var {};
                                owner.runUi2NativeOnMessageThread(
                                    std::move(complete),
                                    [payload] (SuperVoxEditorCore& editor)
                                    {
                                        return editor.setUi2RoutingPermutation(payload);
                                    });
                            }))
        .withResourceProvider(
            [safeThis, weakLifetime, browserGeneration]
            (const juce::String& url) -> std::optional<Resource>
            {
                const auto lifetime = weakLifetime.lock();
                if (lifetime == nullptr
                    || ! lifetime->active.load(std::memory_order_acquire)
                    || lifetime->generation.load(std::memory_order_acquire)
                           != browserGeneration
                    || safeThis == nullptr
                    || safeThis->shuttingDown.load(std::memory_order_acquire))
                    return std::nullopt;
                return safeThis->getResource(url);
            });
}

std::optional<SuperVoxEditorCore::Resource>
SuperVoxEditorCore::getResource(const juce::String& url)
{
    if (! resourceArchive)
        return std::nullopt;

    auto path = url == "/" ? juce::String("index.html")
                           : url.fromFirstOccurrenceOf("/", false, false);
    path = path.upToFirstOccurrenceOf("?", false, false);
    if (path.contains("..") || path.containsChar('\\'))
        return std::nullopt;

    const auto* entry = resourceArchive->getEntry(path);
    if (entry == nullptr)
        return std::nullopt;
    auto stream = std::unique_ptr<juce::InputStream>(resourceArchive->createStreamForEntry(*entry));
    if (! stream)
        return std::nullopt;
    return Resource { streamToVector(*stream), mimeTypeFor(entry->filename) };
}

bool SuperVoxEditorCore::verifyResourceContract() const
{
    if (! resourceArchive || resourceArchive->getEntry("index.html") == nullptr)
        return false;

    bool hasJavascript = false;
    bool hasStylesheet = false;
    for (int i = 0; i < resourceArchive->getNumEntries(); ++i)
    {
        if (const auto* entry = resourceArchive->getEntry(i))
        {
            hasJavascript = hasJavascript || entry->filename.endsWithIgnoreCase(".js");
            hasStylesheet = hasStylesheet || entry->filename.endsWithIgnoreCase(".css");
        }
    }
    return hasJavascript && hasStylesheet;
}

void SuperVoxEditorCore::handleBrowserError(const juce::String& errorInfo)
{
    if (shuttingDown.load(std::memory_order_acquire))
        return;
    resourceErrorCode = "SV-WEB-LOAD-002";
    juce::Logger::writeToLog("Super Vox WebUI load error: " + errorInfo);
    if (webView)
        webView->setVisible(false);
    repaint();
}

juce::var SuperVoxEditorCore::getPresetList(
    int modeIndex,
    const juce::String& selectedPresetId) const
{
    juce::Array<juce::var> presets;
    const auto safeMode = juce::jlimit(0, 1, modeIndex);
    const auto modeName = safeMode == 1 ? juce::String("music") : juce::String("streamer");
    const auto& folder = supervox::core::getFolderByIndex(safeMode);
    for (std::size_t i = 0; i < folder.presetCount; ++i)
    {
        const auto& preset = folder.presets[i];
        if (! preset.visibleInPresetMenu)
            continue;
        presets.add(object({
            { "id", preset.id },
            { "displayNameCn", juce::String(juce::CharPointer_UTF8(preset.displayNameCn)) },
            { "displayNameEn", preset.displayNameEn },
            { "descriptionCn", juce::String(juce::CharPointer_UTF8(preset.descriptionCn)) },
            { "descriptionEn", preset.descriptionEn },
            { "mode", modeName },
            { "category", preset.presetCategory == supervox::core::PresetCategory::specialFx
                                ? "special" : "normal" },
            { "currentSelected", selectedPresetId == preset.id },
            { "source", "factory" },
        }));
    }

    for (const auto& preset : processorRef.getUserPresetsForMode(safeMode))
    {
        presets.add(object({
            { "id", userPresetPrefix(safeMode) + preset.name },
            { "displayNameCn", preset.name },
            { "displayNameEn", preset.name },
            { "descriptionCn", "" },
            { "descriptionEn", "" },
            { "mode", modeName },
            { "category", "user" },
            { "currentSelected", selectedPresetId == userPresetPrefix(safeMode) + preset.name },
            { "source", "user" },
        }));
    }
    return presets;
}

juce::String SuperVoxEditorCore::currentPresetId(int modeIndex) const
{
    const auto safeMode = juce::jlimit(0, 1, modeIndex);
    const auto userName = processorRef.getCurrentUserPresetNameForMode(safeMode);
    if (userName.isNotEmpty())
        return userPresetPrefix(safeMode) + userName;

    const auto& folder = supervox::core::getFolderByIndex(safeMode);
    auto index = 0;
    if (auto* value = processorRef.getApvts().getRawParameterValue(supervox::params::PRESET_SELECT))
        index = static_cast<int>(value->load(std::memory_order_relaxed) + 0.5f);
    index = supervox::core::sanitizePresetIndexForMenu(folder.category, index);
    return folder.presets[static_cast<std::size_t>(index)].id;
}

juce::var SuperVoxEditorCore::buildUiState() const
{
    auto value = [this] (const char* id)
    {
        if (auto* parameter = processorRef.getApvts().getParameter(id))
            return parameter->getValue();
        return 0.0f;
    };
    auto plainValue = [this] (const char* id)
    {
        if (auto* parameter = processorRef.getApvts().getRawParameterValue(id))
            return parameter->load(std::memory_order_relaxed);
        return 0.0f;
    };
    auto defaultValue = [this] (const char* id)
    {
        if (auto* parameter = processorRef.getApvts().getParameter(id))
            return parameter->convertFrom0to1(parameter->getDefaultValue());
        return 0.0f;
    };
    const auto modeIndex = value(supervox::params::MODE_SELECT) >= 0.5f ? 1 : 0;
    const auto selectedPresetId = currentPresetId(modeIndex);
    const auto presets = object({
        { "streamer", getPresetList(0, modeIndex == 0 ? selectedPresetId : juce::String {}) },
        { "music", getPresetList(1, modeIndex == 1 ? selectedPresetId : juce::String {}) },
    });
    const auto parameters = object({
        { "goAmount", plainValue(supervox::params::GO_AMOUNT) },
        { "inputTrim", value(supervox::params::INPUT_GAIN_DB) },
        { "outputTrim", value(supervox::params::OUTPUT_GAIN_DB) },
        { "spaceAmount", plainValue(supervox::params::SPACE_AMOUNT) },
        { "muted", value(supervox::params::GLOBAL_INPUT_MUTE) >= 0.5f },
        { "language", value(supervox::params::LANGUAGE_CN) >= 0.5f ? "cn" : "en" },
        { "processingMode", value(supervox::params::BEAST_MODE) >= 0.5f
                                ? "low-latency" : "ai-enhance" },
    });
    const auto parameterDefaults = object({
        { "goAmount", defaultValue(supervox::params::GO_AMOUNT) },
        { "spaceAmount", defaultValue(supervox::params::SPACE_AMOUNT) },
    });
    return object({
        { "mode", modeIndex == 1 ? "music" : "streamer" },
        { "theme", modeIndex == 1 ? "gold" : "blue" },
        { "selectedPresetId", selectedPresetId },
        { "presets", presets },
        { "parameters", parameters },
        { "parameterDefaults", parameterDefaults },
        { "powerOn", processorRef.isPowerEnabled() },
        { "powerSupported", true },
        { "canUndo", processorRef.canUndoUiCommand() },
        { "canRedo", processorRef.canRedoUiCommand() },
        { "edition", "pro" },
        { "revision", static_cast<juce::int64>(uiStateRevision) },
        { "ui2Snapshot", buildUi2ParameterSnapshot() },
    });
}

juce::var SuperVoxEditorCore::buildPresetUiSnapshot() const
{
    auto value = [this] (const char* id)
    {
        if (auto* parameter = processorRef.getApvts().getParameter(id))
            return parameter->getValue();
        return 0.0f;
    };
    auto plainValue = [this] (const char* id)
    {
        if (auto* parameter = processorRef.getApvts().getRawParameterValue(id))
            return parameter->load(std::memory_order_relaxed);
        return 0.0f;
    };

    const auto modeIndex = value(supervox::params::MODE_SELECT) >= 0.5f ? 1 : 0;
    return object({
        { "presetId", currentPresetId(modeIndex) },
        { "mode", modeIndex == 1 ? "music" : "streamer" },
        { "theme", modeIndex == 1 ? "gold" : "blue" },
        { "goAmount", plainValue(supervox::params::GO_AMOUNT) },
        { "inputTrim", value(supervox::params::INPUT_GAIN_DB) },
        { "outputTrim", value(supervox::params::OUTPUT_GAIN_DB) },
        { "muted", value(supervox::params::GLOBAL_INPUT_MUTE) >= 0.5f },
        { "space", plainValue(supervox::params::SPACE_AMOUNT) },
        { "processingMode", value(supervox::params::BEAST_MODE) >= 0.5f
                                ? "low-latency" : "ai-enhance" },
        { "edition", "pro" },
        { "locale", value(supervox::params::LANGUAGE_CN) >= 0.5f ? "cn" : "en" },
        { "canUndo", processorRef.canUndoUiCommand() },
        { "canRedo", processorRef.canRedoUiCommand() },
        { "revision", static_cast<juce::int64>(uiStateRevision) },
        { "ui2Snapshot", buildUi2ParameterSnapshot() },
    });
}

juce::var SuperVoxEditorCore::buildUi2ParameterSnapshot() const
{
    auto values = std::make_unique<juce::DynamicObject>();
    auto normalisedValues = std::make_unique<juce::DynamicObject>();
    auto texts = std::make_unique<juce::DynamicObject>();
    auto metadata = std::make_unique<juce::DynamicObject>();
    auto choices = std::make_unique<juce::DynamicObject>();

    for (const auto* id : synchronisedParameterIds)
    {
        auto* parameter = processorRef.getApvts().getParameter(id);
        auto* rawValue = processorRef.getApvts().getRawParameterValue(id);
        if (parameter == nullptr || rawValue == nullptr)
            continue;

        const auto plain = rawValue->load(std::memory_order_relaxed);
        const auto normalised = parameter->convertTo0to1(plain);
        const auto identifier = juce::Identifier(id);
        values->setProperty(identifier, plain);
        normalisedValues->setProperty(identifier, normalised);
        texts->setProperty(identifier, parameter->getText(normalised, 128));

        const auto& range = parameter->getNormalisableRange();
        juce::String type = "float";
        if (dynamic_cast<juce::AudioParameterBool*>(parameter) != nullptr)
            type = "boolean";
        else if (dynamic_cast<juce::AudioParameterChoice*>(parameter) != nullptr)
            type = "choice";
        else if (dynamic_cast<juce::AudioParameterInt*>(parameter) != nullptr)
            type = "integer";

        const auto valueStrings = parameter->getAllValueStrings();
        juce::Array<juce::var> choiceValues;
        choiceValues.ensureStorageAllocated(valueStrings.size());
        for (int i = 0; i < valueStrings.size(); ++i)
        {
            const auto choiceNormalised = parameter->convertTo0to1(
                static_cast<float>(i));
            choiceValues.add(object({
                { "value", i },
                { "normalizedValue", choiceNormalised },
                { "label", valueStrings[i] },
            }));
        }
        if (! choiceValues.isEmpty())
            choices->setProperty(identifier, choiceValues);

        metadata->setProperty(identifier, object({
            { "parameterId", id },
            { "name", parameter->getName(128) },
            { "type", type },
            { "min", range.start },
            { "max", range.end },
            { "interval", range.interval },
            { "skew", range.skew },
            { "defaultValue",
                parameter->convertFrom0to1(parameter->getDefaultValue()) },
            { "defaultNormalizedValue", parameter->getDefaultValue() },
            { "unit", parameter->getLabel() },
            { "choiceCount", valueStrings.size() },
            { "automatable", parameter->isAutomatable() },
            { "discrete", parameter->isDiscrete() },
            { "numSteps", parameter->getNumSteps() },
        }));
    }

    auto* modeValue =
        processorRef.getApvts().getRawParameterValue(supervox::params::MODE_SELECT);
    const auto modeIndex = modeValue != nullptr
        && modeValue->load(std::memory_order_relaxed) >= 0.5f ? 1 : 0;
    auto plainValue = [this] (const char* id)
    {
        if (const auto* value = processorRef.getApvts().getRawParameterValue(id))
            return value->load(std::memory_order_relaxed);
        return 0.0f;
    };

    juce::Array<juce::var> routingOrder;
    for (const auto* id : {
             supervox::params::ROUTE_MODULE_0,
             supervox::params::ROUTE_MODULE_1,
             supervox::params::ROUTE_MODULE_2,
             supervox::params::ROUTE_MODULE_3,
             supervox::params::ROUTE_MODULE_4 })
        routingOrder.add(static_cast<int>(plainValue(id) + 0.5f));

    const auto tubeMic = plainValue(supervox::params::TUBE_MOD1) >= 0.5f;
    const auto tubeCrush = plainValue(supervox::params::TUBE_MOD2) >= 0.5f;
    const auto tubeMode = tubeMic == tubeCrush
        ? (tubeMic ? "invalid" : "off")
        : (tubeMic ? "tubeMic" : "tubeCrush");

    return object({
        { "schemaVersion", 2 },
        { "source", "apvts" },
        { "revision", static_cast<juce::int64>(uiStateRevision) },
        { "mode", modeIndex == 1 ? "music" : "streamer" },
        { "presetId", currentPresetId(modeIndex) },
        { "values", juce::var(values.release()) },
        { "normalizedValues", juce::var(normalisedValues.release()) },
        { "texts", juce::var(texts.release()) },
        { "metadata", juce::var(metadata.release()) },
        { "choices", juce::var(choices.release()) },
        { "hostBypassed", ! processorRef.isPowerEnabled() },
        { "canUndo", processorRef.canUndoUiCommand() },
        { "canRedo", processorRef.canRedoUiCommand() },
        { "tubeMode", tubeMode },
        { "routingOrder", routingOrder },
    });
}

juce::var SuperVoxEditorCore::buildTempoState() const
{
    const auto rawBpm = processorRef.getCurrentTempoBpm();
    const auto bpmValid = std::isfinite(rawBpm)
        && rawBpm >= 30.0f
        && rawBpm <= 300.0f;
    const auto hostTempoValid = processorRef.hasHostTempo() && bpmValid;
    const auto bpm = bpmValid ? rawBpm : 120.0f;
    const auto source = hostTempoValid ? "host" : (bpmValid ? "tap" : "fallback");

    return object({
        { "bpm", bpm },
        { "source", source },
        { "hostTempoValid", hostTempoValid },
        { "tapEnabled", true },
        { "revision", static_cast<juce::int64>(tempoStateRevision) },
    });
}

juce::var SuperVoxEditorCore::buildUi2ParameterDeltaBatch(
    const std::array<std::uint64_t, 2>& dirtyMasks)
{
    auto values = std::make_unique<juce::DynamicObject>();
    auto normalisedValues = std::make_unique<juce::DynamicObject>();
    auto texts = std::make_unique<juce::DynamicObject>();

    for (std::size_t i = 0; i < synchronisedParameterIds.size(); ++i)
    {
        const auto bit = std::uint64_t { 1 } << (i % 64);
        if ((dirtyMasks[i / 64] & bit) == 0)
            continue;

        const auto* id = synchronisedParameterIds[i];
        auto* parameter = processorRef.getApvts().getParameter(id);
        if (parameter == nullptr)
            continue;

        const auto plain = parameterValueCache[i].load(std::memory_order_acquire);
        const auto identifier = juce::Identifier(id);
        values->setProperty(identifier, plain);
        const auto normalised = parameter->convertTo0to1(plain);
        normalisedValues->setProperty(identifier, normalised);
        texts->setProperty(identifier, parameter->getText(normalised, 128));
    }

    return object({
        { "revision", static_cast<juce::int64>(uiStateRevision) },
        { "values", juce::var(values.release()) },
        { "normalizedValues", juce::var(normalisedValues.release()) },
        { "texts", juce::var(texts.release()) },
        { "canUndo", processorRef.canUndoUiCommand() },
        { "canRedo", processorRef.canRedoUiCommand() },
    });
}

juce::var SuperVoxEditorCore::buildMeterState() const
{
    const auto inputRmsDb = processorRef.getInputMeterDb();
    const auto inputPeakDb = processorRef.getInputPeakDb();
    const auto outputRmsDb = processorRef.getOutputMeterDb();
    const auto outputPeakDb = processorRef.getOutputPeakDb();
    const auto inputRms = normalisedMeter(inputRmsDb);
    const auto inputPeak = normalisedMeter(inputPeakDb);
    const auto outputRms = normalisedMeter(outputRmsDb);
    const auto outputPeak = normalisedMeter(outputPeakDb);
    return object({
        { "inputRms", inputRms },
        { "inputPeak", inputPeak },
        { "outputRms", outputRms },
        { "outputPeak", outputPeak },
        { "inputRmsDb", inputRmsDb },
        { "inputPeakDb", inputPeakDb },
        { "outputRmsDb", outputRmsDb },
        { "outputPeakDb", outputPeakDb },
        { "audioLevel", juce::jmax(inputRms, outputRms * 0.82f) },
        { "audioPeak", juce::jmax(inputPeak, outputPeak * 0.82f) },
    });
}

void SuperVoxEditorCore::sendUiState()
{
    if (! browserReady
        || shuttingDown.load(std::memory_order_acquire)
        || ! resourceErrorCode.isEmpty())
        return;
    ++uiStateRevision;
    const auto state = buildUiState();
    if (webView)
        webView->emitEventIfBrowserIsVisible("supervox-state", state);
}

void SuperVoxEditorCore::sendUi2ParameterDeltaBatch(
    const std::array<std::uint64_t, 2>& dirtyMasks)
{
    if (! browserReady
        || shuttingDown.load(std::memory_order_acquire)
        || ! resourceErrorCode.isEmpty()
        || ! webView)
        return;

    ++uiStateRevision;
    webView->emitEventIfBrowserIsVisible(
        "ui2ParameterDeltaBatch",
        buildUi2ParameterDeltaBatch(dirtyMasks));
}

void SuperVoxEditorCore::sendTempoStateIfChanged(bool force)
{
    const auto rawBpm = processorRef.getCurrentTempoBpm();
    const auto bpmValid = std::isfinite(rawBpm)
        && rawBpm >= 30.0f
        && rawBpm <= 300.0f;
    const auto bpm = bpmValid ? rawBpm : 120.0f;
    const auto hostTempoValid = processorRef.hasHostTempo() && bpmValid;
    const auto changed = ! tempoStateInitialised
        || std::abs(bpm - publishedTempoBpm) > 0.005f
        || hostTempoValid != publishedHostTempoValid;
    if (! force && ! changed)
        return;

    publishedTempoBpm = bpm;
    publishedHostTempoValid = hostTempoValid;
    tempoStateInitialised = true;
    ++tempoStateRevision;

    if (browserReady
        && webView
        && ! shuttingDown.load(std::memory_order_acquire)
        && resourceErrorCode.isEmpty())
        webView->emitEventIfBrowserIsVisible("ui2TempoState", buildTempoState());
}

void SuperVoxEditorCore::sendMeters()
{
    if (diagnosticFeatureSet == "NO_METERS"
        || diagnosticFeatureSet == "BLACK_SHELL_ONLY")
        return;

    if (browserReady
        && webView
        && ! shuttingDown.load(std::memory_order_acquire)
        && resourceErrorCode.isEmpty())
        webView->emitEventIfBrowserIsVisible("supervox-meters", buildMeterState());
}

void SuperVoxEditorCore::timerCallback()
{
    for (auto& [activeParameterId, gesture] : activeGestures)
    {
        const auto latestValue = gesture.pendingUi2StreamValue.take();
        if (! latestValue.has_value())
            continue;

        if (auto* parameter = getUi2WritableParameter(activeParameterId);
            parameter != nullptr
            && std::abs(parameter->getValue() - *latestValue) > 0.000001f)
            parameter->setValueNotifyingHost(*latestValue);
    }

    std::array<std::uint64_t, 2> dirtyMasks {
        parameterDirtyMasks[0].exchange(0, std::memory_order_acq_rel),
        parameterDirtyMasks[1].exchange(0, std::memory_order_acq_rel),
    };
    for (const auto& [activeParameterId, gesture] : activeGestures)
    {
        for (std::size_t i = 0; i < synchronisedParameterIds.size(); ++i)
        {
            if (activeParameterId != synchronisedParameterIds[i])
                continue;
            dirtyMasks[i / 64] &= ~(
                std::uint64_t { 1 } << (i % 64));
            break;
        }
    }
    const auto fullSnapshot = forceStateSync
        || fullSnapshotRequested.exchange(false, std::memory_order_acq_rel);

    if (fullSnapshot)
        sendUiState();
    else if (hasDirtyParameters(dirtyMasks) || commandStateDirty)
        sendUi2ParameterDeltaBatch(dirtyMasks);

    forceStateSync = false;
    commandStateDirty = false;
    sendTempoStateIfChanged(false);
    sendMeters();
}

void SuperVoxEditorCore::parameterChanged(const juce::String& parameterId,
                                                    float newValue)
{
    for (std::size_t i = 0; i < synchronisedParameterIds.size(); ++i)
    {
        if (parameterId != synchronisedParameterIds[i])
            continue;

        parameterValueCache[i].store(newValue, std::memory_order_release);
        parameterDirtyMasks[i / 64].fetch_or(
            std::uint64_t { 1 } << (i % 64),
            std::memory_order_release);

        if (parameterId == supervox::params::MODE_SELECT
            || parameterId == supervox::params::PRESET_SELECT)
            fullSnapshotRequested.store(true, std::memory_order_release);
        return;
    }
}

juce::RangedAudioParameter*
SuperVoxEditorCore::getExposedParameter(const juce::String& parameterId) const
{
    if (std::find(exposedParameterIds.begin(), exposedParameterIds.end(), parameterId)
        == exposedParameterIds.end())
        return nullptr;
    return processorRef.getApvts().getParameter(parameterId);
}

juce::RangedAudioParameter*
SuperVoxEditorCore::getUi2WritableParameter(
    const juce::String& parameterId) const
{
    if (isUi2CompoundOnlyParameter(parameterId))
        return nullptr;
    if (std::none_of(synchronisedParameterIds.begin(),
                     synchronisedParameterIds.end(),
                     [&parameterId] (const char* id)
                     {
                         return parameterId == id;
                     }))
        return nullptr;
    return processorRef.getApvts().getParameter(parameterId);
}

bool SuperVoxEditorCore::beginGesture(const juce::String& parameterId)
{
    auto* parameter = getExposedParameter(parameterId);
    if (parameter == nullptr)
        return false;

    const auto gestureId = "ui1:" + parameterId;
    if (const auto existing = activeGestures.find(parameterId);
        existing != activeGestures.end())
        return existing->second.gestureId == gestureId;

    parameter->beginChangeGesture();
    ActiveGesture gesture;
    gesture.gestureId = gestureId;
    if (parameterId != supervox::params::LANGUAGE_CN)
        gesture.undoState = processorRef.captureUiCommandState();
    activeGestures.emplace(parameterId, std::move(gesture));
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    noteDiagnosticGestureOperation(processorRef, parameterId);
#endif
    return true;
}

bool SuperVoxEditorCore::setParameter(
    const juce::String& parameterId,
    float normalisedValue,
    const juce::String& requiredGestureId)
{
    auto* parameter = getExposedParameter(parameterId);
    if (parameter == nullptr || ! std::isfinite(normalisedValue))
        return false;
    if (requiredGestureId.isNotEmpty())
    {
        const auto active = activeGestures.find(parameterId);
        if (active == activeGestures.end()
            || active->second.gestureId != requiredGestureId)
            return false;
    }
    const auto safeValue = juce::jlimit(0.0f, 1.0f, normalisedValue);
    const auto isPlainAmount = parameterId == supervox::params::GO_AMOUNT
                            || parameterId == supervox::params::SPACE_AMOUNT;
    const auto hostValue = isPlainAmount ? parameter->convertTo0to1(safeValue) : safeValue;
    if (std::abs(parameter->getValue() - hostValue) > 0.000001f)
        parameter->setValueNotifyingHost(hostValue);
    return true;
}

bool SuperVoxEditorCore::endGesture(
    const juce::String& parameterId,
    std::optional<float> finalNormalisedValue)
{
    auto* parameter = getExposedParameter(parameterId);
    if (parameter == nullptr)
        return false;

    const auto active = activeGestures.find(parameterId);
    if (active == activeGestures.end())
        return true;
    if (active->second.gestureId != "ui1:" + parameterId)
        return false;
    if (finalNormalisedValue.has_value()
        && (! std::isfinite(*finalNormalisedValue)
            || ! setParameter(parameterId, *finalNormalisedValue)))
        return false;

    parameter->endChangeGesture();
    if (active->second.undoState.getSize() > 0)
        processorRef.commitUiCommand("Change " + parameterId,
                                     active->second.undoState);
    activeGestures.erase(active);
    for (std::size_t i = 0; i < synchronisedParameterIds.size(); ++i)
    {
        if (parameterId != synchronisedParameterIds[i])
            continue;
        parameterDirtyMasks[i / 64].fetch_or(
            std::uint64_t { 1 } << (i % 64),
            std::memory_order_release);
        break;
    }
    commandStateDirty = true;
    return true;
}

void SuperVoxEditorCore::handleUi1ParameterGestureStream(
    const juce::var& payload)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    const auto parameterId = payload.getProperty("parameterId", {}).toString();
    const auto normalisedValue =
        static_cast<double>(payload.getProperty("normalizedValue", {}));
    const auto sequenceValue =
        static_cast<double>(payload.getProperty("sequence", {}));
    const auto active = activeGestures.find(parameterId);

    if (active == activeGestures.end()
        || active->second.gestureId != "ui1:" + parameterId
        || ! std::isfinite(normalisedValue)
        || ! std::isfinite(sequenceValue)
        || sequenceValue < 0.0
        || std::floor(sequenceValue) != sequenceValue
        || ! active->second.sequence.accept(
            static_cast<std::uint64_t>(sequenceValue)))
        return;

    juce::ignoreUnused(setParameter(
        parameterId,
        static_cast<float>(normalisedValue)));
}

void SuperVoxEditorCore::runUi2NativeOnMessageThread(
    NativeCompletion complete,
    std::function<juce::var(SuperVoxEditorCore&)> action)
{
    const auto generation =
        browserLifetimeState->generation.load(std::memory_order_acquire);
    const std::weak_ptr<BrowserLifetimeState> weakLifetime(browserLifetimeState);
    const auto isCurrentBrowser =
        [weakLifetime, generation]
        {
            const auto lifetime = weakLifetime.lock();
            return lifetime != nullptr
                && lifetime->active.load(std::memory_order_acquire)
                && lifetime->generation.load(std::memory_order_acquire) == generation;
        };

    if (shuttingDown.load(std::memory_order_acquire) || ! isCurrentBrowser())
        return;

    if (juce::MessageManager::getInstance()->isThisTheMessageThread())
    {
        complete(action(*this));
        return;
    }

    juce::Component::SafePointer<SuperVoxEditorCore> safeThis(this);
    juce::MessageManager::callAsync(
        [safeThis,
         weakLifetime,
         generation,
         completion = std::move(complete),
         task = std::move(action)] () mutable
        {
            const auto lifetime = weakLifetime.lock();
            if (lifetime == nullptr
                || ! lifetime->active.load(std::memory_order_acquire)
                || lifetime->generation.load(std::memory_order_acquire) != generation
                || safeThis == nullptr
                || safeThis->shuttingDown.load(std::memory_order_acquire))
                return;
            completion(task(*safeThis));
        });
}

juce::var SuperVoxEditorCore::beginUi2Gesture(const juce::var& payload)
{
    const auto parameterId = payload.getProperty("parameterId", {}).toString();
    const auto gestureId = payload.getProperty("gestureId", {}).toString();
    auto* parameter = getUi2WritableParameter(parameterId);
    if (parameter == nullptr || gestureId.isEmpty())
        return object({ { "success", false }, { "reason", "invalid_request" } });

    if (const auto existing = activeGestures.find(parameterId);
        existing != activeGestures.end())
        return object({
            { "success", existing->second.gestureId == gestureId },
            { "reason", existing->second.gestureId == gestureId
                            ? "already_active" : "gesture_conflict" },
        });

    parameter->beginChangeGesture();
    ActiveGesture gesture;
    gesture.gestureId = gestureId;
    gesture.undoState = processorRef.captureUiCommandState();
    gesture.startPlainValue = parameter->convertFrom0to1(parameter->getValue());
    activeGestures.emplace(parameterId, std::move(gesture));
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    noteDiagnosticGestureOperation(processorRef, parameterId);
#endif
    return object({ { "success", true } });
}

juce::var SuperVoxEditorCore::setUi2ParameterNormalised(
    const juce::var& payload)
{
    const auto parameterId = payload.getProperty("parameterId", {}).toString();
    const auto gestureId = payload.getProperty("gestureId", {}).toString();
    const auto normalisedValue =
        static_cast<double>(payload.getProperty("normalizedValue", {}));
    const auto sequenceValue =
        static_cast<double>(payload.getProperty("sequence", {}));
    auto* parameter = getUi2WritableParameter(parameterId);
    auto active = activeGestures.find(parameterId);

    if (parameter == nullptr || active == activeGestures.end()
        || active->second.gestureId != gestureId
        || ! std::isfinite(normalisedValue)
        || ! std::isfinite(sequenceValue)
        || sequenceValue < 0.0
        || std::floor(sequenceValue) != sequenceValue
        || ! active->second.sequence.accept(
            static_cast<std::uint64_t>(sequenceValue)))
        return object({ { "success", false }, { "reason", "stale_or_invalid" } });

    const auto safeValue =
        juce::jlimit(0.0f, 1.0f, static_cast<float>(normalisedValue));
    active->second.pendingUi2StreamValue.clear();
    if (std::abs(parameter->getValue() - safeValue) > 0.000001f)
        parameter->setValueNotifyingHost(safeValue);

    return object({
        { "success", true },
        { "normalizedValue", parameter->getValue() },
        { "value", parameter->convertFrom0to1(parameter->getValue()) },
        { "text", nativeParameterText(*parameter) },
    });
}

void SuperVoxEditorCore::handleUi2ParameterGestureStream(
    const juce::var& payload)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    const auto parameterId = payload.getProperty("parameterId", {}).toString();
    const auto gestureId = payload.getProperty("gestureId", {}).toString();
    const auto normalisedValue =
        static_cast<double>(payload.getProperty("normalizedValue", {}));
    const auto sequenceValue =
        static_cast<double>(payload.getProperty("sequence", {}));
    auto* parameter = getUi2WritableParameter(parameterId);
    auto active = activeGestures.find(parameterId);

    if (parameter == nullptr || active == activeGestures.end()
        || active->second.gestureId != gestureId
        || ! std::isfinite(normalisedValue)
        || ! std::isfinite(sequenceValue)
        || sequenceValue < 0.0
        || std::floor(sequenceValue) != sequenceValue
        || ! active->second.sequence.accept(
            static_cast<std::uint64_t>(sequenceValue)))
        return;

    juce::ignoreUnused(parameter);
    juce::ignoreUnused(
        active->second.pendingUi2StreamValue.store(normalisedValue));
}

juce::var SuperVoxEditorCore::stepUi2Parameter(const juce::var& payload)
{
    const auto parameterId = payload.getProperty("parameterId", {}).toString();
    const auto gestureId = payload.getProperty("gestureId", {}).toString();
    const auto stepOffset = static_cast<double>(
        payload.getProperty("stepOffset", {}));
    const auto sequenceValue = static_cast<double>(
        payload.getProperty("sequence", {}));
    auto* parameter = getUi2WritableParameter(parameterId);
    auto active = activeGestures.find(parameterId);

    if (parameter == nullptr || active == activeGestures.end()
        || active->second.gestureId != gestureId
        || ! std::isfinite(stepOffset)
        || std::abs(stepOffset) > 100000000.0
        || ! std::isfinite(sequenceValue)
        || sequenceValue < 0.0
        || std::floor(sequenceValue) != sequenceValue
        || ! active->second.sequence.accept(
            static_cast<std::uint64_t>(sequenceValue)))
        return object({ { "success", false }, { "reason", "stale_or_invalid" } });

    const auto& range = parameter->getNormalisableRange();
    if (! std::isfinite(range.interval) || range.interval <= 0.0f)
        return object({ { "success", false }, { "reason", "no_native_interval" } });

    const auto requestedPlain = active->second.startPlainValue
        + static_cast<float>(stepOffset) * range.interval;
    const auto snappedPlain = range.snapToLegalValue(
        juce::jlimit(range.start, range.end, requestedPlain));
    const auto normalisedValue = parameter->convertTo0to1(snappedPlain);
    active->second.pendingUi2StreamValue.clear();
    if (std::abs(parameter->getValue() - normalisedValue) > 0.000001f)
        parameter->setValueNotifyingHost(normalisedValue);

    return object({
        { "success", true },
        { "normalizedValue", parameter->getValue() },
        { "value", parameter->convertFrom0to1(parameter->getValue()) },
        { "text", nativeParameterText(*parameter) },
    });
}

juce::var SuperVoxEditorCore::endUi2Gesture(const juce::var& payload)
{
    const auto parameterId = payload.getProperty("parameterId", {}).toString();
    const auto gestureId = payload.getProperty("gestureId", {}).toString();
    const auto completedKey = parameterId + "|" + gestureId;
    if (const auto completed = completedUi2GestureResults.find(completedKey);
        completed != completedUi2GestureResults.end())
        return completed->second;
    const auto normalisedValue =
        static_cast<double>(payload.getProperty("normalizedValue", {}));
    const auto sequenceValue =
        static_cast<double>(payload.getProperty("sequence", {}));
    auto* parameter = getUi2WritableParameter(parameterId);
    auto active = activeGestures.find(parameterId);

    if (parameter == nullptr || active == activeGestures.end()
        || active->second.gestureId != gestureId
        || ! std::isfinite(normalisedValue)
        || ! std::isfinite(sequenceValue)
        || sequenceValue < 0.0
        || std::floor(sequenceValue) != sequenceValue
        || ! active->second.sequence.accept(
            static_cast<std::uint64_t>(sequenceValue)))
        return object({ { "success", false }, { "reason", "stale_or_invalid" } });

    const auto safeValue =
        juce::jlimit(0.0f, 1.0f, static_cast<float>(normalisedValue));
    active->second.pendingUi2StreamValue.clear();
    if (std::abs(parameter->getValue() - safeValue) > 0.000001f)
        parameter->setValueNotifyingHost(safeValue);
    parameter->endChangeGesture();

    const auto undoState = active->second.undoState;
    activeGestures.erase(active);
    for (std::size_t i = 0; i < synchronisedParameterIds.size(); ++i)
    {
        if (parameterId != synchronisedParameterIds[i])
            continue;
        parameterDirtyMasks[i / 64].fetch_or(
            std::uint64_t { 1 } << (i % 64),
            std::memory_order_release);
        break;
    }
    processorRef.commitUiCommand("Change " + parameterId, undoState);
    commandStateDirty = true;

    const auto result = buildCompletedUi2GestureResult(*parameter);
    cacheCompletedUi2GestureResult(parameterId, gestureId, result);
    return result;
}

juce::var SuperVoxEditorCore::buildCompletedUi2GestureResult(
    juce::RangedAudioParameter& parameter) const
{
    return object({
        { "success", true },
        { "normalizedValue", parameter.getValue() },
        { "value", parameter.convertFrom0to1(parameter.getValue()) },
        { "text", nativeParameterText(parameter) },
        { "canUndo", processorRef.canUndoUiCommand() },
        { "canRedo", processorRef.canRedoUiCommand() },
        { "revision", static_cast<juce::int64>(uiStateRevision) },
    });
}

void SuperVoxEditorCore::cacheCompletedUi2GestureResult(
    const juce::String& parameterId,
    const juce::String& gestureId,
    const juce::var& result)
{
    constexpr std::size_t cacheLimit = 32;
    const auto key = parameterId + "|" + gestureId;
    if (const auto existing = completedUi2GestureResults.find(key);
        existing != completedUi2GestureResults.end())
    {
        existing->second = result;
        return;
    }
    if (completedUi2GestureOrder.size() >= cacheLimit)
    {
        completedUi2GestureResults.erase(completedUi2GestureOrder.front());
        completedUi2GestureOrder.erase(completedUi2GestureOrder.begin());
    }
    completedUi2GestureOrder.push_back(key);
    completedUi2GestureResults.emplace(key, result);
}

juce::var SuperVoxEditorCore::setUi2TubeMode(const juce::var& payload)
{
    const auto requested = payload.getProperty("mode", {}).toString();
    const auto mode = requested == "tubeMic"
        ? std::optional<supervox::ui2::TubeMode> { supervox::ui2::TubeMode::tubeMic }
        : requested == "tubeCrush"
            ? std::optional<supervox::ui2::TubeMode> {
                supervox::ui2::TubeMode::tubeCrush }
            : std::nullopt;
    if (! mode.has_value())
        return object({ { "success", false }, { "reason", "invalid_mode" } });

    auto* mic = processorRef.getApvts().getParameter(supervox::params::TUBE_MOD1);
    auto* crush = processorRef.getApvts().getParameter(supervox::params::TUBE_MOD2);
    if (mic == nullptr || crush == nullptr)
        return object({ { "success", false }, { "reason", "parameter_missing" } });

    const auto target = supervox::ui2::tubePairForMode(*mode);
    const auto undoState = processorRef.captureUiCommandState();
    const std::array<std::pair<juce::RangedAudioParameter*, bool>, 2> writes {{
        { mic, target.mic },
        { crush, target.crush },
    }};
    for (const auto& [parameter, enabled] : writes)
    {
        const auto targetValue = enabled ? 1.0f : 0.0f;
        if (std::abs(parameter->getValue() - targetValue) <= 0.000001f)
            continue;
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(targetValue);
        parameter->endChangeGesture();
    }

    processorRef.commitUiCommand("Change Tube mode", undoState);
    commandStateDirty = true;
    return object({
        { "success", true },
        { "mode", requested },
        { "canUndo", processorRef.canUndoUiCommand() },
        { "canRedo", processorRef.canRedoUiCommand() },
    });
}

juce::var SuperVoxEditorCore::setUi2RoutingPermutation(
    const juce::var& payload)
{
    auto currentOrder = [this]
    {
        juce::Array<juce::var> result;
        for (const auto* id : {
                 supervox::params::ROUTE_MODULE_0,
                 supervox::params::ROUTE_MODULE_1,
                 supervox::params::ROUTE_MODULE_2,
                 supervox::params::ROUTE_MODULE_3,
                 supervox::params::ROUTE_MODULE_4 })
        {
            const auto* value = processorRef.getApvts().getRawParameterValue(id);
            result.add(value != nullptr
                ? static_cast<int>(value->load(std::memory_order_relaxed) + 0.5f)
                : 0);
        }
        return result;
    };

    const auto orderValue = payload.getProperty("order", {});
    const auto* orderArray = orderValue.getArray();
    if (orderArray == nullptr || orderArray->size() != 5)
        return object({
            { "success", false },
            { "reason", "invalid_permutation" },
            { "order", currentOrder() },
        });

    std::array<double, 5> requested {};
    for (int i = 0; i < orderArray->size(); ++i)
        requested[static_cast<std::size_t>(i)] =
            static_cast<double>(orderArray->getReference(i));
    const auto validated = supervox::ui2::validateRoutingPermutation(requested);
    if (! validated.has_value())
    {
#if JUCE_DEBUG
        juce::Logger::writeToLog("Super Vox UI2 rejected invalid routing permutation");
#endif
        return object({
            { "success", false },
            { "reason", "invalid_permutation" },
            { "order", currentOrder() },
        });
    }

    const std::array<const char*, 5> routeIds {{
        supervox::params::ROUTE_MODULE_0,
        supervox::params::ROUTE_MODULE_1,
        supervox::params::ROUTE_MODULE_2,
        supervox::params::ROUTE_MODULE_3,
        supervox::params::ROUTE_MODULE_4,
    }};
    std::array<juce::RangedAudioParameter*, 5> routeParameters {};
    for (std::size_t i = 0; i < routeIds.size(); ++i)
    {
        routeParameters[i] = processorRef.getApvts().getParameter(routeIds[i]);
        if (routeParameters[i] == nullptr)
            return object({
                { "success", false },
                { "reason", "parameter_missing" },
                { "order", currentOrder() },
            });
    }
    auto* compatibility = processorRef.getApvts().getParameter(
        supervox::params::ROUTING_ORDER);
    if (compatibility == nullptr)
        return object({
            { "success", false },
            { "reason", "parameter_missing" },
            { "order", currentOrder() },
        });

    const auto undoState = processorRef.captureUiCommandState();
    [[maybe_unused]] auto routingChanged = false;
    for (std::size_t i = 0; i < routeIds.size(); ++i)
    {
        auto* parameter = routeParameters[i];
        const auto target = parameter->convertTo0to1(
            static_cast<float>((*validated)[i]));
        if (std::abs(parameter->getValue() - target) <= 0.000001f)
            continue;
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(target);
        parameter->endChangeGesture();
        routingChanged = true;
    }

    const auto compatibilityTarget = compatibility->convertTo0to1(
        static_cast<float>(
            supervox::ui2::compatibilityRoutingOrder(*validated)));
    if (std::abs(compatibility->getValue() - compatibilityTarget) > 0.000001f)
    {
        compatibility->beginChangeGesture();
        compatibility->setValueNotifyingHost(compatibilityTarget);
        compatibility->endChangeGesture();
        routingChanged = true;
    }

    processorRef.commitUiCommand("Change module routing", undoState);
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    if (routingChanged)
        processorRef.noteDiagnosticOperation(
            supervox::diagnostics::AudioFlightRecorder::Operation::routingChange);
#endif
    commandStateDirty = true;
    return object({
        { "success", true },
        { "order", currentOrder() },
        { "canUndo", processorRef.canUndoUiCommand() },
        { "canRedo", processorRef.canRedoUiCommand() },
    });
}

juce::var SuperVoxEditorCore::performUi2DelayTap(const juce::var& payload)
{
    const auto* request = payload.getDynamicObject();
    if (request == nullptr)
        return buildTempoState();

    const auto sequenceValue = static_cast<double>(
        request->getProperty("sequence"));
    if (! std::isfinite(sequenceValue)
        || sequenceValue <= 0.0
        || sequenceValue > 9007199254740991.0
        || std::floor(sequenceValue) != sequenceValue
        || ! tapTempoSequence.accept(
            static_cast<std::uint64_t>(sequenceValue)))
        return buildTempoState();

    if (const auto measuredBpm = tapTempoTracker.tap(
            juce::Time::getMillisecondCounterHiRes()))
        processorRef.setTapTempoBpm(*measuredBpm);
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    else
        processorRef.noteDiagnosticOperation(
            supervox::diagnostics::AudioFlightRecorder::Operation::tapTempo);
#endif

    sendTempoStateIfChanged(true);
    return buildTempoState();
}

bool SuperVoxEditorCore::switchMode(int modeIndex)
{
    const auto undoState = processorRef.captureUiCommandState();
    const auto safeMode = juce::jlimit(0, 1, modeIndex);
    auto* modeParameter = processorRef.getApvts().getParameter(supervox::params::MODE_SELECT);
    auto* languageParameter = processorRef.getApvts().getParameter(supervox::params::LANGUAGE_CN);
    if (modeParameter == nullptr)
        return false;

    const auto language = languageParameter != nullptr ? languageParameter->getValue() : 1.0f;
    modeParameter->beginChangeGesture();
    processorRef.switchToMode(safeMode);
    modeParameter->endChangeGesture();
    if (languageParameter != nullptr
        && std::abs(languageParameter->getValue() - language) > 0.000001f)
        languageParameter->setValueNotifyingHost(language);
    processorRef.commitUiCommand("Switch mode", undoState);
    forceStateSync = true;
    return true;
}

bool SuperVoxEditorCore::selectPreset(const juce::String& presetId)
{
    const auto undoState = processorRef.captureUiCommandState();
    auto* modeValue = processorRef.getApvts().getRawParameterValue(supervox::params::MODE_SELECT);
    auto* presetParameter = processorRef.getApvts().getParameter(supervox::params::PRESET_SELECT);
    if (modeValue == nullptr || presetParameter == nullptr)
        return false;

    const auto modeIndex = modeValue->load(std::memory_order_relaxed) >= 0.5f ? 1 : 0;
    const auto prefix = userPresetPrefix(modeIndex);
    if (presetId.startsWith(prefix))
    {
        const auto requestedName = presetId.substring(prefix.length());
        for (const auto& preset : processorRef.getUserPresetsForMode(modeIndex))
        {
            if (preset.name != requestedName)
                continue;
            auto* language = processorRef.getApvts().getParameter(supervox::params::LANGUAGE_CN);
            const auto languageValue = language != nullptr ? language->getValue() : 1.0f;
            juce::String error;
            if (! processorRef.loadUserPreset(preset, error))
            {
                juce::Logger::writeToLog("Super Vox user preset load failed: " + error);
                return false;
            }
            if (language != nullptr)
                language->setValueNotifyingHost(languageValue);
            processorRef.commitUiCommand("Load preset", undoState);
            return true;
        }
        return false;
    }

    const auto& folder = supervox::core::getFolderByIndex(modeIndex);
    for (std::size_t i = 0; i < folder.presetCount; ++i)
    {
        const auto& preset = folder.presets[i];
        if (! preset.visibleInPresetMenu || presetId != preset.id)
            continue;
        presetParameter->beginChangeGesture();
        presetParameter->setValueNotifyingHost(
            presetParameter->convertTo0to1(static_cast<float>(i)));
        processorRef.applyCurrentPresetToParameters();
        presetParameter->endChangeGesture();
        processorRef.commitUiCommand("Load preset", undoState);
        return true;
    }
    return false;
}

juce::var SuperVoxEditorCore::performAction(const juce::String& action,
                                                      const juce::var& value)
{
    if (action == "diagnostic")
    {
        juce::Logger::writeToLog("Super Vox WebUI diagnostic: " + value.toString());
        appendRuntimeDiagnostic(value.toString());
        return object({ { "supported", true } });
    }
    if (action == "navigate-next")
        return object({ { "supported", false }, { "reason", "ui2_locked" } });
    if (action == "learn-more")
        return object({ { "supported", false }, { "reason", "url_not_configured" } });
    if (action == "open-preset-folder")
    {
        const auto* modeValue = processorRef.getApvts()
            .getRawParameterValue(supervox::params::MODE_SELECT);
        const auto modeIndex = modeValue != nullptr
            && modeValue->load(std::memory_order_relaxed) >= 0.5f ? 1 : 0;
        juce::String error;
        if (! processorRef.ensureUserPresetFolderForMode(modeIndex, error))
            return object({
                { "supported", true },
                { "success", false },
                { "reason", "folder_unavailable" },
                { "message", error },
            });

        processorRef.getUserPresetDirectoryForMode(modeIndex).revealToUser();
        return object({ { "supported", true }, { "success", true } });
    }
    if (action == "save-user-preset")
    {
        const auto name = value.getProperty("name", {}).toString().trim();
        const auto allowOverwrite = static_cast<bool>(
            value.getProperty("allowOverwrite", false));
        const auto* modeValue = processorRef.getApvts()
            .getRawParameterValue(supervox::params::MODE_SELECT);
        const auto modeIndex = modeValue != nullptr
            && modeValue->load(std::memory_order_relaxed) >= 0.5f ? 1 : 0;

        if (name.isEmpty())
            return object({
                { "supported", true },
                { "success", false },
                { "reason", "empty_name" },
            });
        if (! allowOverwrite && processorRef.userPresetNameExists(name, modeIndex))
            return object({
                { "supported", true },
                { "success", false },
                { "reason", "already_exists" },
                { "canOverwrite", true },
            });

        juce::String savedName;
        juce::String error;
        if (! processorRef.saveCurrentUserPreset(
                name, modeIndex, savedName, error, allowOverwrite))
            return object({
                { "supported", true },
                { "success", false },
                { "reason", "save_failed" },
                { "message", error },
            });

        processorRef.markCurrentUserPresetSelection(modeIndex, savedName);
        forceStateSync = true;
        fullSnapshotRequested.store(true, std::memory_order_release);
        return object({
            { "supported", true },
            { "success", true },
            { "savedName", savedName },
            { "presetId", userPresetPrefix(modeIndex) + savedName },
        });
    }
    if (action == "power")
    {
        const auto requestedPower = value.isBool()
            ? static_cast<bool>(value)
            : ! processorRef.isPowerEnabled();
        processorRef.setPowerEnabled(requestedPower, true);
        forceStateSync = true;
        fullSnapshotRequested.store(true, std::memory_order_release);
        return object({
            { "supported", true },
            { "success", true },
            { "powerOn", processorRef.isPowerEnabled() },
        });
    }
    if (action == "undo" || action == "redo")
    {
        endAllGestures();
        const auto success = action == "undo"
            ? processorRef.undoUiCommand()
            : processorRef.redoUiCommand();
        forceStateSync = true;
        fullSnapshotRequested.store(true, std::memory_order_release);
        return object({
            { "supported", true },
            { "success", success },
            { "canUndo", processorRef.canUndoUiCommand() },
            { "canRedo", processorRef.canRedoUiCommand() },
        });
    }
    return object({ { "supported", false }, { "reason", "unknown_action" } });
}

void SuperVoxEditorCore::endAllGestures()
{
    bool endedAnyGesture = false;
    for (auto& [id, gesture] : activeGestures)
    {
        if (auto* parameter = processorRef.getApvts().getParameter(id))
        {
            if (const auto latestValue = gesture.pendingUi2StreamValue.take();
                latestValue.has_value()
                && std::abs(parameter->getValue() - *latestValue) > 0.000001f)
                parameter->setValueNotifyingHost(*latestValue);
            parameter->endChangeGesture();
            if (gesture.undoState.getSize() > 0)
                processorRef.commitUiCommand("Change " + id,
                                             gesture.undoState);
            if (! gesture.gestureId.startsWith("ui1:"))
                cacheCompletedUi2GestureResult(
                    id,
                    gesture.gestureId,
                    buildCompletedUi2GestureResult(*parameter));
            for (std::size_t i = 0; i < synchronisedParameterIds.size(); ++i)
            {
                if (id != synchronisedParameterIds[i])
                    continue;
                parameterDirtyMasks[i / 64].fetch_or(
                    std::uint64_t { 1 } << (i % 64),
                    std::memory_order_release);
                break;
            }
            endedAnyGesture = true;
        }
    }
    activeGestures.clear();
    if (endedAnyGesture)
        commandStateDirty = true;
}
