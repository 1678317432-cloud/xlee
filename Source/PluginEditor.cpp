#include "PluginEditor.h"

#include "Core/SuperVoxPreset.h"
#include "Parameters/SuperVoxParameters.h"
#include "SuperVoxWebUIData.h"

#include <array>
#include <cmath>
#include <unordered_map>

namespace
{
constexpr int editorWidth = 1180;
constexpr int editorHeight = 664;
constexpr double editorAspectRatio = 16.0 / 9.0;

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

juce::var object(std::initializer_list<std::pair<juce::Identifier, juce::var>> properties)
{
    auto result = std::make_unique<juce::DynamicObject>();
    for (const auto& [name, value] : properties)
        result->setProperty(name, value);
    return juce::var(result.release());
}

juce::var array(std::initializer_list<juce::var> values)
{
    juce::Array<juce::var> result;
    result.ensureStorageAllocated(static_cast<int>(values.size()));
    for (const auto& value : values)
        result.add(value);
    return juce::var(result);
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
      processorRef(p),
      resourceArchive(createResourceArchive())
{
    setOpaque(true);
    setResizable(true, true);
    setResizeLimits(860, 484, 1920, 1080);
    if (auto* constrainer = getConstrainer())
        constrainer->setFixedAspectRatio(editorAspectRatio);
    setSize(editorWidth, editorHeight);

    resourceContractValid = verifyResourceContract();
    if (! resourceContractValid)
    {
        resourceErrorCode = "SV-WEB-RESOURCE-001";
        juce::Logger::writeToLog("Super Vox WebUI resource contract failed: " + resourceErrorCode);
    }

    for (const auto* parameterId : synchronisedParameterIds)
        processorRef.getApvts().addParameterListener(parameterId, this);
}

SuperVoxAudioProcessorEditor::~SuperVoxAudioProcessorEditor()
{
    shuttingDown = true;
    for (const auto* parameterId : synchronisedParameterIds)
        processorRef.getApvts().removeParameterListener(parameterId, this);
    stopTimer();
    endAllGestures();
    browserReady = false;
    if (webView)
    {
        webView->stop();
        webView->setVisible(false);
    }
}

void SuperVoxAudioProcessorEditor::paint(juce::Graphics& g)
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

void SuperVoxAudioProcessorEditor::resized()
{
    if (webView)
        webView->setBounds(getLocalBounds());
}

void SuperVoxAudioProcessorEditor::visibilityChanged()
{
    ensureWebViewLoaded();
}

void SuperVoxAudioProcessorEditor::parentHierarchyChanged()
{
    ensureWebViewLoaded();
}

void SuperVoxAudioProcessorEditor::ensureWebViewLoaded()
{
    if (webViewLoaded || shuttingDown || ! resourceContractValid || ! isShowing())
        return;

    webView = std::make_unique<SuperVoxSinglePageBrowser>(
        createBrowserOptions(),
        [this] (const juce::String& error) { handleBrowserError(error); });
    webViewLoaded = true;
    addAndMakeVisible(*webView);
    webView->setBounds(getLocalBounds());
    webView->goToURL(juce::WebBrowserComponent::getResourceProviderRoot());
    startTimerHz(30);
}

std::unique_ptr<juce::ZipFile> SuperVoxAudioProcessorEditor::createResourceArchive()
{
    auto stream = std::make_unique<juce::MemoryInputStream>(
        SuperVoxWebUIData::SuperVoxWebUI_zip,
        static_cast<std::size_t>(SuperVoxWebUIData::SuperVoxWebUI_zipSize),
        false);
    return std::make_unique<juce::ZipFile>(stream.release(), true);
}

juce::WebBrowserComponent::Options SuperVoxAudioProcessorEditor::createBrowserOptions()
{
    using Options = juce::WebBrowserComponent::Options;
    return Options {}
        .withNativeIntegrationEnabled()
        .withNativeFunction("supervoxReady",
                            [this] (const juce::Array<juce::var>&, NativeCompletion complete)
                            {
                                browserReady = true;
                                parameterStateDirty.exchange(false, std::memory_order_acq_rel);
                                forceStateSync = false;
                                ++uiStateRevision;
                                const auto state = buildUiState();
                                complete(state);
                            })
        .withNativeFunction("supervoxBeginGesture",
                            [this] (const juce::Array<juce::var>& args, NativeCompletion complete)
                            {
                                complete(args.size() == 1 && beginGesture(args[0].toString()));
                            })
        .withNativeFunction("supervoxSetParameter",
                            [this] (const juce::Array<juce::var>& args, NativeCompletion complete)
                            {
                                complete(args.size() == 2
                                    && setParameter(args[0].toString(),
                                                    static_cast<float>(static_cast<double>(args[1]))));
                            })
        .withNativeFunction("supervoxEndGesture",
                            [this] (const juce::Array<juce::var>& args, NativeCompletion complete)
                            {
                                complete(args.size() == 1 && endGesture(args[0].toString()));
                            })
        .withNativeFunction("supervoxSwitchMode",
                            [this] (const juce::Array<juce::var>& args, NativeCompletion complete)
                            {
                                complete(args.size() == 1 && switchMode(static_cast<int>(args[0])));
                            })
        .withNativeFunction("supervoxSelectPreset",
                            [this] (const juce::Array<juce::var>& args, NativeCompletion complete)
                            {
                                const auto startedAt = juce::Time::getMillisecondCounterHiRes();
                                const auto success = args.size() == 1
                                    && selectPreset(args[0].toString());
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

                                parameterStateDirty.exchange(false, std::memory_order_acq_rel);
                                forceStateSync = false;
                                ++uiStateRevision;
                                const auto snapshot = buildPresetUiSnapshot();
                                complete(object({
                                    { "success", true },
                                    { "snapshot", snapshot },
                                    { "presetLoadMs", elapsedMs },
                                    { "bridgeMessageCount", 1 },
                                }));
                            })
        .withNativeFunction("supervoxGetPresetList",
                            [this] (const juce::Array<juce::var>& args, NativeCompletion complete)
                            {
                                const auto modeIndex = args.size() == 1
                                    ? juce::jlimit(0, 1, static_cast<int>(args[0]))
                                    : 0;
                                const auto activeMode = processorRef.getApvts()
                                    .getRawParameterValue(supervox::params::MODE_SELECT);
                                const auto isActiveMode = activeMode != nullptr
                                    && (activeMode->load(std::memory_order_relaxed) >= 0.5f
                                        ? 1 : 0) == modeIndex;
                                complete(getPresetList(modeIndex,
                                                       isActiveMode
                                                           ? currentPresetId(modeIndex)
                                                           : juce::String {}));
                            })
        .withNativeFunction("supervoxAction",
                            [this] (const juce::Array<juce::var>& args, NativeCompletion complete)
                            {
                                complete(args.isEmpty()
                                    ? performAction({}, {})
                                    : performAction(args[0].toString(),
                                                    args.size() > 1 ? args[1] : juce::var {}));
                            })
        .withResourceProvider([this] (const juce::String& url) { return getResource(url); });
}

std::optional<SuperVoxAudioProcessorEditor::Resource>
SuperVoxAudioProcessorEditor::getResource(const juce::String& url)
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

bool SuperVoxAudioProcessorEditor::verifyResourceContract() const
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

void SuperVoxAudioProcessorEditor::handleBrowserError(const juce::String& errorInfo)
{
    if (shuttingDown)
        return;
    resourceErrorCode = "SV-WEB-LOAD-002";
    juce::Logger::writeToLog("Super Vox WebUI load error: " + errorInfo);
    if (webView)
        webView->setVisible(false);
    repaint();
}

juce::var SuperVoxAudioProcessorEditor::getPresetList(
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

juce::String SuperVoxAudioProcessorEditor::currentPresetId(int modeIndex) const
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

juce::var SuperVoxAudioProcessorEditor::buildUiState() const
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

juce::var SuperVoxAudioProcessorEditor::buildPresetUiSnapshot() const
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

juce::var SuperVoxAudioProcessorEditor::buildUi2ParameterSnapshot() const
{
    auto reading = [this] (const char* id)
    {
        auto* parameter = processorRef.getApvts().getParameter(id);
        auto* rawValue = processorRef.getApvts().getRawParameterValue(id);
        const auto plain = rawValue != nullptr
            ? rawValue->load(std::memory_order_relaxed)
            : 0.0f;
        const auto normalised = parameter != nullptr
            ? parameter->convertTo0to1(plain)
            : 0.0f;
        return object({
            { "value", plain },
            { "normalized", normalised },
        });
    };

    auto* modeValue =
        processorRef.getApvts().getRawParameterValue(supervox::params::MODE_SELECT);
    const auto modeIndex = modeValue != nullptr
        && modeValue->load(std::memory_order_relaxed) >= 0.5f ? 1 : 0;

    const auto eq = object({
        { "enabled", reading(supervox::params::EQ_ENABLE) },
        { "smart", reading(supervox::params::EQ_SMART) },
        { "legacyFrequency", reading(supervox::params::EQ_FREQUENCY) },
        { "legacyGain", reading(supervox::params::EQ_GAIN) },
        { "frequencies", array({
            reading(supervox::params::EQ1_FREQ),
            reading(supervox::params::EQ2_FREQ),
            reading(supervox::params::EQ3_FREQ),
            reading(supervox::params::EQ4_FREQ),
            reading(supervox::params::EQ5_FREQ),
        }) },
        { "gains", array({
            reading(supervox::params::EQ1_GAIN),
            reading(supervox::params::EQ2_GAIN),
            reading(supervox::params::EQ3_GAIN),
            reading(supervox::params::EQ4_GAIN),
            reading(supervox::params::EQ5_GAIN),
        }) },
    });
    const auto compressor = object({
        { "enabled", reading(supervox::params::COMP_ENABLE) },
        { "smart", reading(supervox::params::COMP_SMART) },
        { "threshold", reading(supervox::params::COMP_THRESHOLD) },
        { "ratio", reading(supervox::params::COMP_RATIO) },
        { "attack", reading(supervox::params::COMP_ATTACK) },
        { "release", reading(supervox::params::COMP_RELEASE) },
        { "gain", reading(supervox::params::COMP_GAIN) },
    });
    const auto air = object({
        { "enabled", reading(supervox::params::AIR_EXCITER_ENABLE) },
        { "frequency", reading(supervox::params::AIR_FREQ) },
        { "mix", reading(supervox::params::AIR_MIX) },
    });
    const auto smart = object({
        { "eqMix", reading(supervox::params::SMART_EQ_MIX) },
        { "micProfile", reading(supervox::params::SMART_MIC_LEVEL_PROFILE) },
    });
    const auto tape = object({
        { "drive", reading(supervox::params::COLOR_DRIVE) },
    });
    const auto tube = object({
        { "amount", reading(supervox::params::CRUSH_AMOUNT) },
        { "mic", reading(supervox::params::TUBE_MOD1) },
        { "crush", reading(supervox::params::TUBE_MOD2) },
    });
    const auto parallel = object({
        { "compression", reading(supervox::params::PARALLEL_COMP_AMOUNT) },
        { "compressionAttack", reading(supervox::params::PARALLEL_COMP_ATTACK) },
        { "compressionRelease", reading(supervox::params::PARALLEL_COMP_RELEASE) },
        { "width", reading(supervox::params::WIDENER_AMOUNT) },
        { "widthRate", reading(supervox::params::WIDE_RATE) },
        { "space", reading(supervox::params::SPACE_AMOUNT) },
        { "tube", reading(supervox::params::CRUSH_AMOUNT) },
    });
    const auto space = object({
        { "amount", reading(supervox::params::SPACE_AMOUNT) },
        { "routing", reading(supervox::params::SPACE_ROUTING) },
    });
    const auto delay = object({
        { "amount", reading(supervox::params::DELAY_AMOUNT) },
        { "smart", reading(supervox::params::DELAY_SMART) },
        { "bpmSync", reading(supervox::params::DELAY_BPM_SYNC) },
        { "mode", reading(supervox::params::DELAY_MODE) },
        { "leftMs", reading(supervox::params::DELAY_LEFT_MS) },
        { "rightMs", reading(supervox::params::DELAY_RIGHT_MS) },
        { "leftDivision", reading(supervox::params::DELAY_LEFT_DIVISION) },
        { "rightDivision", reading(supervox::params::DELAY_RIGHT_DIVISION) },
        { "feedback", reading(supervox::params::DELAY_FEEDBACK) },
    });
    const auto reverb = object({
        { "mix", reading(supervox::params::REVERB_MIX) },
        { "smart", reading(supervox::params::REVERB_SMART) },
        { "length", reading(supervox::params::REVERB_LENGTH) },
        { "predelay", reading(supervox::params::REVERB_PREDELAY) },
        { "highCut", reading(supervox::params::REVERB_HIGHCUT) },
        { "lowCut", reading(supervox::params::REVERB_LOWCUT) },
        { "dampHigh", reading(supervox::params::REVERB_DAMP_HIGH) },
        { "dampLow", reading(supervox::params::REVERB_DAMP_LOW) },
    });
    const auto routing = object({
        { "order", reading(supervox::params::ROUTING_ORDER) },
        { "modules", array({
            reading(supervox::params::ROUTE_MODULE_0),
            reading(supervox::params::ROUTE_MODULE_1),
            reading(supervox::params::ROUTE_MODULE_2),
            reading(supervox::params::ROUTE_MODULE_3),
            reading(supervox::params::ROUTE_MODULE_4),
        }) },
    });
    const auto output = object({
        { "inputGain", reading(supervox::params::INPUT_GAIN_DB) },
        { "outputGain", reading(supervox::params::OUTPUT_GAIN_DB) },
        { "muted", reading(supervox::params::GLOBAL_INPUT_MUTE) },
    });

    return object({
        { "schemaVersion", 1 },
        { "source", "apvts" },
        { "revision", static_cast<juce::int64>(uiStateRevision) },
        { "mode", modeIndex == 1 ? "music" : "streamer" },
        { "presetId", currentPresetId(modeIndex) },
        { "eq", eq },
        { "compressor", compressor },
        { "air", air },
        { "smart", smart },
        { "tape", tape },
        { "tube", tube },
        { "parallel", parallel },
        { "space", space },
        { "delay", delay },
        { "reverb", reverb },
        { "routing", routing },
        { "output", output },
    });
}

juce::var SuperVoxAudioProcessorEditor::buildMeterState() const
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

void SuperVoxAudioProcessorEditor::sendUiState()
{
    if (! browserReady || shuttingDown || ! resourceErrorCode.isEmpty())
        return;
    ++uiStateRevision;
    const auto state = buildUiState();
    if (webView)
        webView->emitEventIfBrowserIsVisible("supervox-state", state);
}

void SuperVoxAudioProcessorEditor::sendMeters()
{
    if (browserReady && webView && ! shuttingDown && resourceErrorCode.isEmpty())
        webView->emitEventIfBrowserIsVisible("supervox-meters", buildMeterState());
}

void SuperVoxAudioProcessorEditor::timerCallback()
{
    const auto stateChanged = parameterStateDirty.exchange(false, std::memory_order_acq_rel);
    if (forceStateSync || stateChanged)
        sendUiState();
    forceStateSync = false;
    sendMeters();
}

void SuperVoxAudioProcessorEditor::parameterChanged(const juce::String&, float)
{
    parameterStateDirty.store(true, std::memory_order_release);
}

juce::RangedAudioParameter*
SuperVoxAudioProcessorEditor::getExposedParameter(const juce::String& parameterId) const
{
    if (std::find(exposedParameterIds.begin(), exposedParameterIds.end(), parameterId)
        == exposedParameterIds.end())
        return nullptr;
    return processorRef.getApvts().getParameter(parameterId);
}

bool SuperVoxAudioProcessorEditor::beginGesture(const juce::String& parameterId)
{
    auto* parameter = getExposedParameter(parameterId);
    if (parameter == nullptr || activeGestures.contains(parameterId))
        return parameter != nullptr;
    parameter->beginChangeGesture();
    activeGestures.insert(parameterId);
    if (parameterId != supervox::params::LANGUAGE_CN)
        gestureUndoStates[parameterId] = processorRef.captureUiCommandState();
    return true;
}

bool SuperVoxAudioProcessorEditor::setParameter(const juce::String& parameterId,
                                                float normalisedValue)
{
    auto* parameter = getExposedParameter(parameterId);
    if (parameter == nullptr || ! std::isfinite(normalisedValue))
        return false;
    const auto safeValue = juce::jlimit(0.0f, 1.0f, normalisedValue);
    const auto isPlainAmount = parameterId == supervox::params::GO_AMOUNT
                            || parameterId == supervox::params::SPACE_AMOUNT;
    const auto hostValue = isPlainAmount ? parameter->convertTo0to1(safeValue) : safeValue;
    if (std::abs(parameter->getValue() - hostValue) > 0.000001f)
        parameter->setValueNotifyingHost(hostValue);
    forceStateSync = true;
    return true;
}

bool SuperVoxAudioProcessorEditor::endGesture(const juce::String& parameterId)
{
    auto* parameter = getExposedParameter(parameterId);
    if (parameter == nullptr)
        return false;
    if (activeGestures.erase(parameterId) > 0)
    {
        parameter->endChangeGesture();
        if (const auto snapshot = gestureUndoStates.find(parameterId);
            snapshot != gestureUndoStates.end())
        {
            processorRef.commitUiCommand("Change " + parameterId, snapshot->second);
            gestureUndoStates.erase(snapshot);
            forceStateSync = true;
        }
    }
    return true;
}

bool SuperVoxAudioProcessorEditor::switchMode(int modeIndex)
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

bool SuperVoxAudioProcessorEditor::selectPreset(const juce::String& presetId)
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

juce::var SuperVoxAudioProcessorEditor::performAction(const juce::String& action,
                                                      const juce::var& value)
{
    if (action == "diagnostic")
    {
        juce::Logger::writeToLog("Super Vox WebUI diagnostic: " + value.toString());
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
        parameterStateDirty.store(true, std::memory_order_release);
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
        parameterStateDirty.store(true, std::memory_order_release);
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
        parameterStateDirty.store(true, std::memory_order_release);
        return object({
            { "supported", true },
            { "success", success },
            { "canUndo", processorRef.canUndoUiCommand() },
            { "canRedo", processorRef.canRedoUiCommand() },
        });
    }
    return object({ { "supported", false }, { "reason", "unknown_action" } });
}

void SuperVoxAudioProcessorEditor::endAllGestures()
{
    for (const auto& id : activeGestures)
        if (auto* parameter = getExposedParameter(id))
            parameter->endChangeGesture();
    activeGestures.clear();
    gestureUndoStates.clear();
}
