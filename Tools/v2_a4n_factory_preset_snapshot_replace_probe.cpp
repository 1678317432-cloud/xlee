#include "Core/SuperVoxPreset.h"
#include "PluginProcessor.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <optional>
#include <regex>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace
{
struct Check
{
    const char* name = "";
    bool pass = false;
    std::string detail;
};

struct Mapping
{
    supervox::core::Category category {};
    const char* factoryId = "";
    const char* sourceName = "";
    const char* finalCn = "";
    supervox::core::SpecialFxType expectedFx = supervox::core::SpecialFxType::none;
};

struct AudioCompareResult
{
    bool pass = false;
    double maxRmsDelta = 0.0;
    double maxSpectralDelta = 0.0;
};

std::string readFile(const std::filesystem::path& path)
{
    std::ifstream file(path);
    if (! file.good())
        return {};

    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

bool contains(std::string_view text, std::string_view needle)
{
    return text.find(needle) != std::string_view::npos;
}

void add(std::vector<Check>& checks, const char* name, bool pass, std::string detail)
{
    checks.push_back({ name, pass, std::move(detail) });
}

std::filesystem::path sourcePathFor(const Mapping& mapping)
{
    std::filesystem::path root("/Users/warsx/Library/Super Audio/Super Vox/Presets");
    root /= mapping.category == supervox::core::Category::Music ? "Music" : "Streamer";
    root /= std::string(mapping.sourceName) + ".supervox-preset";
    return root;
}

std::map<std::string, double> parseParams(const std::string& xml)
{
    std::map<std::string, double> params;
    static const std::regex paramRegex(R"xml(<PARAM\s+id="([^"]+)"(?:\s+value="([^"]*)")?\s*/>)xml");

    for (auto it = std::sregex_iterator(xml.begin(), xml.end(), paramRegex);
         it != std::sregex_iterator();
         ++it)
    {
        const auto id = (*it)[1].str();
        const auto value = (*it)[2].str();
        if (! value.empty())
            params[id] = std::stod(value);
    }

    return params;
}

std::optional<double> getParam(const std::map<std::string, double>& params, const char* id)
{
    const auto found = params.find(id);
    if (found == params.end())
        return {};

    return found->second;
}

float asFloat(const std::map<std::string, double>& params, const char* id)
{
    return static_cast<float>(getParam(params, id).value_or(0.0));
}

bool asBool(const std::map<std::string, double>& params, const char* id)
{
    return asFloat(params, id) >= 0.5f;
}

int asInt(const std::map<std::string, double>& params, const char* id)
{
    return static_cast<int>(std::lround(asFloat(params, id)));
}

bool hasAllRequiredSnapshotParams(const std::map<std::string, double>& params)
{
    static constexpr const char* required[] {
        "GO_AMOUNT", "BEAST_MODE", "SMART_MIC_LEVEL_PROFILE",
        "EQ_ENABLE", "EQ_SMART", "EQ1_FREQ", "EQ2_FREQ", "EQ3_FREQ", "EQ4_FREQ", "EQ5_FREQ",
        "EQ1_GAIN", "EQ2_GAIN", "EQ3_GAIN", "EQ4_GAIN", "EQ5_GAIN", "EQ_FREQUENCY", "EQ_GAIN",
        "COMP_ENABLE", "COMP_SMART", "COMP_THRESHOLD", "COMP_RATIO", "COMP_ATTACK", "COMP_RELEASE", "COMP_GAIN",
        "AIR_EXCITER_ENABLE", "AIR_FREQ", "AIR_MIX", "SMART_EQ_MIX", "COLOR_DRIVE",
        "CRUSH_AMOUNT", "TUBE_MOD1", "TUBE_MOD2", "PARALLEL_COMP_AMOUNT", "PARALLEL_COMP_ATTACK",
        "PARALLEL_COMP_RELEASE", "WIDENER_AMOUNT", "WIDE_RATE", "SPACE_AMOUNT", "SPACE_ROUTING",
        "REVERB_SMART", "REVERB_MIX", "REVERB_LENGTH", "REVERB_PREDELAY", "REVERB_HIGHCUT",
        "REVERB_LOWCUT", "REVERB_DAMP_HIGH", "REVERB_DAMP_LOW", "DELAY_SMART", "DELAY_BPM_SYNC",
        "DELAY_MODE", "DELAY_LEFT_MS", "DELAY_RIGHT_MS", "DELAY_LEFT_DIVISION", "DELAY_RIGHT_DIVISION",
        "DELAY_FEEDBACK", "DELAY_AMOUNT", "ROUTE_MODULE_0", "ROUTE_MODULE_1", "ROUTE_MODULE_2",
        "ROUTE_MODULE_3", "ROUTE_MODULE_4", "ROUTING_ORDER", "SPECIAL_FX_TYPE"
    };

    for (auto* id : required)
        if (! getParam(params, id).has_value())
            return false;

    return true;
}

supervox::core::AdvancedParameterSnapshot snapshotFromParams(const std::map<std::string, double>& params)
{
    supervox::core::AdvancedParameterSnapshot s;

    s.goAmount = asFloat(params, "GO_AMOUNT");
    s.inputGainDb = 0.0f;
    s.outputGainDb = 0.0f;
    s.beastMode = asBool(params, "BEAST_MODE");
    s.smartMicLevelProfile = asInt(params, "SMART_MIC_LEVEL_PROFILE");

    s.eqEnable = asBool(params, "EQ_ENABLE");
    s.eqSmart = asBool(params, "EQ_SMART");
    s.eqFrequencyHz = {{ asFloat(params, "EQ1_FREQ"), asFloat(params, "EQ2_FREQ"), asFloat(params, "EQ3_FREQ"),
                         asFloat(params, "EQ4_FREQ"), asFloat(params, "EQ5_FREQ") }};
    s.eqGainDb = {{ asFloat(params, "EQ1_GAIN"), asFloat(params, "EQ2_GAIN"), asFloat(params, "EQ3_GAIN"),
                    asFloat(params, "EQ4_GAIN"), asFloat(params, "EQ5_GAIN") }};
    s.eqFocusFrequencyHz = asFloat(params, "EQ_FREQUENCY");
    s.eqFocusGainDb = asFloat(params, "EQ_GAIN");

    s.compEnable = asBool(params, "COMP_ENABLE");
    s.compSmart = asBool(params, "COMP_SMART");
    s.compThresholdDb = asFloat(params, "COMP_THRESHOLD");
    s.compRatio = asFloat(params, "COMP_RATIO");
    s.compAttackMs = asFloat(params, "COMP_ATTACK");
    s.compReleaseMs = asFloat(params, "COMP_RELEASE");
    s.compGainDb = asFloat(params, "COMP_GAIN");

    s.airEnable = asBool(params, "AIR_EXCITER_ENABLE");
    s.airFrequencyHz = asFloat(params, "AIR_FREQ");
    s.airMix = asFloat(params, "AIR_MIX");
    s.smartEqMix = asFloat(params, "SMART_EQ_MIX");
    s.tapeAmount = asFloat(params, "COLOR_DRIVE");

    s.tubeAmount = asFloat(params, "CRUSH_AMOUNT");
    s.tubeCrushMode = asBool(params, "TUBE_MOD2");
    s.parallelCompAmount = asFloat(params, "PARALLEL_COMP_AMOUNT");
    s.parallelCompAttackMs = asFloat(params, "PARALLEL_COMP_ATTACK");
    s.parallelCompReleaseMs = asFloat(params, "PARALLEL_COMP_RELEASE");
    s.wideAmount = asFloat(params, "WIDENER_AMOUNT");
    s.wideRateHz = asFloat(params, "WIDE_RATE");

    s.spaceAmount = asFloat(params, "SPACE_AMOUNT");
    s.spaceRouting = asInt(params, "SPACE_ROUTING");
    s.reverbSmart = asBool(params, "REVERB_SMART");
    s.reverbMix = asFloat(params, "REVERB_MIX");
    s.reverbLengthSec = asFloat(params, "REVERB_LENGTH");
    s.reverbPredelayMs = asFloat(params, "REVERB_PREDELAY");
    s.reverbHighCutHz = asFloat(params, "REVERB_HIGHCUT");
    s.reverbLowCutHz = asFloat(params, "REVERB_LOWCUT");
    s.reverbDampHighHz = asFloat(params, "REVERB_DAMP_HIGH");
    s.reverbDampLowHz = asFloat(params, "REVERB_DAMP_LOW");

    s.delaySmart = asBool(params, "DELAY_SMART");
    s.delayBpmSync = asBool(params, "DELAY_BPM_SYNC");
    s.delayMode = asInt(params, "DELAY_MODE");
    s.delayLeftMs = asFloat(params, "DELAY_LEFT_MS");
    s.delayRightMs = asFloat(params, "DELAY_RIGHT_MS");
    s.delayLeftDivision = asInt(params, "DELAY_LEFT_DIVISION");
    s.delayRightDivision = asInt(params, "DELAY_RIGHT_DIVISION");
    s.delayFeedback = asFloat(params, "DELAY_FEEDBACK");
    s.delayMix = asFloat(params, "DELAY_AMOUNT");

    s.routeOrder = {{ asInt(params, "ROUTE_MODULE_0"), asInt(params, "ROUTE_MODULE_1"), asInt(params, "ROUTE_MODULE_2"),
                      asInt(params, "ROUTE_MODULE_3"), asInt(params, "ROUTE_MODULE_4") }};
    s.routingOrder = asInt(params, "ROUTING_ORDER");
    return s;
}

const supervox::core::SuperVoxPreset* findFactoryPreset(const Mapping& mapping)
{
    const auto& folder = supervox::core::getFolder(mapping.category);
    for (std::size_t i = 0; i < folder.presetCount; ++i)
        if (std::string_view(folder.presets[i].id) == mapping.factoryId)
            return &folder.presets[i];

    return nullptr;
}

int factoryIndexFor(const Mapping& mapping)
{
    const auto& folder = supervox::core::getFolder(mapping.category);
    for (std::size_t i = 0; i < folder.presetCount; ++i)
        if (std::string_view(folder.presets[i].id) == mapping.factoryId)
            return static_cast<int>(i);

    return -1;
}

template <typename Value>
bool same(Value a, Value b)
{
    return a == b;
}

bool same(float a, float b)
{
    return std::abs(a - b) <= 0.0025f;
}

template <typename Array>
bool sameArray(const Array& a, const Array& b)
{
    for (std::size_t i = 0; i < a.size(); ++i)
        if (! same(a[i], b[i]))
            return false;

    return true;
}

bool snapshotsMatch(const supervox::core::AdvancedParameterSnapshot& a,
                    const supervox::core::AdvancedParameterSnapshot& b)
{
    return same(a.goAmount, b.goAmount)
        && same(a.inputGainDb, 0.0f)
        && same(a.outputGainDb, 0.0f)
        && same(b.inputGainDb, 0.0f)
        && same(b.outputGainDb, 0.0f)
        && same(a.beastMode, b.beastMode)
        && same(a.smartMicLevelProfile, b.smartMicLevelProfile)
        && same(a.eqEnable, b.eqEnable)
        && same(a.eqSmart, b.eqSmart)
        && sameArray(a.eqFrequencyHz, b.eqFrequencyHz)
        && sameArray(a.eqGainDb, b.eqGainDb)
        && same(a.eqFocusFrequencyHz, b.eqFocusFrequencyHz)
        && same(a.eqFocusGainDb, b.eqFocusGainDb)
        && same(a.compEnable, b.compEnable)
        && same(a.compSmart, b.compSmart)
        && same(a.compThresholdDb, b.compThresholdDb)
        && same(a.compRatio, b.compRatio)
        && same(a.compAttackMs, b.compAttackMs)
        && same(a.compReleaseMs, b.compReleaseMs)
        && same(a.compGainDb, b.compGainDb)
        && same(a.airEnable, b.airEnable)
        && same(a.airFrequencyHz, b.airFrequencyHz)
        && same(a.airMix, b.airMix)
        && same(a.smartEqMix, b.smartEqMix)
        && same(a.tapeAmount, b.tapeAmount)
        && same(a.tubeAmount, b.tubeAmount)
        && same(a.tubeCrushMode, b.tubeCrushMode)
        && same(a.parallelCompAmount, b.parallelCompAmount)
        && same(a.parallelCompAttackMs, b.parallelCompAttackMs)
        && same(a.parallelCompReleaseMs, b.parallelCompReleaseMs)
        && same(a.wideAmount, b.wideAmount)
        && same(a.wideRateHz, b.wideRateHz)
        && same(a.spaceAmount, b.spaceAmount)
        && same(a.spaceRouting, b.spaceRouting)
        && same(a.reverbSmart, b.reverbSmart)
        && same(a.reverbMix, b.reverbMix)
        && same(a.reverbLengthSec, b.reverbLengthSec)
        && same(a.reverbPredelayMs, b.reverbPredelayMs)
        && same(a.reverbHighCutHz, b.reverbHighCutHz)
        && same(a.reverbLowCutHz, b.reverbLowCutHz)
        && same(a.reverbDampHighHz, b.reverbDampHighHz)
        && same(a.reverbDampLowHz, b.reverbDampLowHz)
        && same(a.delaySmart, b.delaySmart)
        && same(a.delayBpmSync, b.delayBpmSync)
        && same(a.delayMode, b.delayMode)
        && same(a.delayLeftMs, b.delayLeftMs)
        && same(a.delayRightMs, b.delayRightMs)
        && same(a.delayLeftDivision, b.delayLeftDivision)
        && same(a.delayRightDivision, b.delayRightDivision)
        && same(a.delayFeedback, b.delayFeedback)
        && same(a.delayMix, b.delayMix)
        && sameArray(a.routeOrder, b.routeOrder)
        && same(a.routingOrder, b.routingOrder);
}

void setPlainParameter(juce::AudioProcessorValueTreeState& apvts, const char* id, float value)
{
    if (auto* parameter = apvts.getParameter(id))
        parameter->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, parameter->convertTo0to1(value)));
}

juce::AudioBuffer<float> makeProbeInput()
{
    constexpr auto sampleRate = 48000.0;
    constexpr auto samples = 4096;
    juce::AudioBuffer<float> buffer(2, samples);
    for (int sample = 0; sample < samples; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto env = 0.35 + 0.65 * std::sin(juce::MathConstants<double>::pi * static_cast<double>(sample) / samples);
        const auto voice = 0.12 * std::sin(2.0 * juce::MathConstants<double>::pi * 155.0 * t)
            + 0.07 * std::sin(2.0 * juce::MathConstants<double>::pi * 620.0 * t)
            + 0.035 * std::sin(2.0 * juce::MathConstants<double>::pi * 2700.0 * t)
            + 0.018 * std::sin(2.0 * juce::MathConstants<double>::pi * (7000.0 + 900.0 * t) * t);
        const auto x = static_cast<float>(voice * env);
        buffer.setSample(0, sample, x);
        buffer.setSample(1, sample, x);
    }

    return buffer;
}

juce::AudioBuffer<float> renderUserPreset(const Mapping& mapping)
{
    SuperVoxAudioProcessor processor;
    processor.prepareToPlay(48000.0, 512);

    SuperVoxAudioProcessor::UserPresetInfo info;
    info.name = mapping.sourceName;
    info.file = juce::File(sourcePathFor(mapping).string());
    info.modeIndex = mapping.category == supervox::core::Category::Music ? 1 : 0;
    juce::String error;
    if (! processor.loadUserPreset(info, error))
        return {};

    auto buffer = makeProbeInput();
    juce::MidiBuffer midi;
    processor.processBlock(buffer, midi);
    return buffer;
}

juce::AudioBuffer<float> renderFactoryPreset(const Mapping& mapping)
{
    SuperVoxAudioProcessor processor;
    processor.prepareToPlay(48000.0, 512);

    const auto modeIndex = mapping.category == supervox::core::Category::Music ? 1 : 0;
    const auto presetIndex = factoryIndexFor(mapping);
    setPlainParameter(processor.getApvts(), supervox::params::MODE_SELECT, static_cast<float>(modeIndex));
    setPlainParameter(processor.getApvts(), supervox::params::PRESET_SELECT, static_cast<float>(presetIndex));
    processor.applyCurrentPresetToParameters();

    auto buffer = makeProbeInput();
    juce::MidiBuffer midi;
    processor.processBlock(buffer, midi);
    return buffer;
}

double rmsDelta(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    if (a.getNumChannels() != b.getNumChannels() || a.getNumSamples() != b.getNumSamples())
        return 1.0;

    auto sum = 0.0;
    auto count = 0;
    for (int channel = 0; channel < a.getNumChannels(); ++channel)
    {
        for (int sample = 0; sample < a.getNumSamples(); ++sample)
        {
            const auto d = static_cast<double>(a.getSample(channel, sample) - b.getSample(channel, sample));
            sum += d * d;
            ++count;
        }
    }

    return std::sqrt(sum / static_cast<double>(std::max(1, count)));
}

double bandEnergy(const juce::AudioBuffer<float>& buffer, double lowHz, double highHz)
{
    constexpr auto sampleRate = 48000.0;
    const auto samples = buffer.getNumSamples();
    auto energy = 0.0;
    auto bins = 0;
    for (int bin = 1; bin <= 160; ++bin)
    {
        const auto hz = static_cast<double>(bin) * sampleRate / static_cast<double>(samples);
        if (hz < lowHz || hz > highHz)
            continue;

        auto real = 0.0;
        auto imag = 0.0;
        for (int sample = 0; sample < samples; ++sample)
        {
            const auto phase = -2.0 * juce::MathConstants<double>::pi * static_cast<double>(bin * sample) / static_cast<double>(samples);
            const auto x = static_cast<double>(buffer.getSample(0, sample));
            real += x * std::cos(phase);
            imag += x * std::sin(phase);
        }
        energy += real * real + imag * imag;
        ++bins;
    }

    return energy / static_cast<double>(std::max(1, bins));
}

double spectralDelta(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    constexpr double eps = 1.0e-12;
    const double bands[][2] {
        { 80.0, 250.0 },
        { 250.0, 900.0 },
        { 900.0, 3000.0 },
        { 3000.0, 8000.0 },
        { 8000.0, 16000.0 }
    };

    auto maxDelta = 0.0;
    for (const auto& band : bands)
    {
        const auto ea = bandEnergy(a, band[0], band[1]);
        const auto eb = bandEnergy(b, band[0], band[1]);
        maxDelta = std::max(maxDelta, std::abs(10.0 * std::log10((ea + eps) / (eb + eps))));
    }

    return maxDelta;
}

AudioCompareResult compareFactoryAndUserAudio(const std::vector<Mapping>& mappings)
{
    AudioCompareResult result;
    result.pass = true;
    for (const auto& mapping : mappings)
    {
        const auto user = renderUserPreset(mapping);
        const auto factory = renderFactoryPreset(mapping);
        const auto rms = rmsDelta(user, factory);
        const auto spectral = spectralDelta(user, factory);
        result.maxRmsDelta = std::max(result.maxRmsDelta, rms);
        result.maxSpectralDelta = std::max(result.maxSpectralDelta, spectral);
        result.pass = result.pass && rms <= 1.0e-5 && spectral <= 0.02;
    }

    return result;
}
} // namespace

int main()
{
    const std::vector<Mapping> mappings {
        { supervox::core::Category::Streamer, "streamer_live_ready", "开播", "开播即用" },
        { supervox::core::Category::Streamer, "streamer_pure_voice", "原声", "原声主播" },
        { supervox::core::Category::Streamer, "streamer_radio_body", "电台", "电台直播" },
        { supervox::core::Category::Streamer, "streamer_bright_cut", "亮声", "亮声穿透" },
        { supervox::core::Category::Streamer, "streamer_noise_safe", "干净", "干净直播" },
        { supervox::core::Category::Streamer, "streamer_zero_lag_game", "开黑", "开黑低延迟" },
        { supervox::core::Category::Streamer, "streamer_fx_monster", "怪兽", "怪兽音", supervox::core::SpecialFxType::monster },
        { supervox::core::Category::Streamer, "streamer_fx_funhouse", "哈哈", "哈哈镜", supervox::core::SpecialFxType::funhouse },
        { supervox::core::Category::Music, "music_hit_vocal", "热单", "热单主播" },
        { supervox::core::Category::Music, "music_viral_pop", "甜嗓", "明媚甜嗓" },
        { supervox::core::Category::Music, "music_sweet_air", "空气", "透亮空气" },
        { supervox::core::Category::Music, "music_close_emotion", "贴脸", "贴脸主唱" },
        { supervox::core::Category::Music, "music_rap_forward", "说唱", "硬核说唱" },
        { supervox::core::Category::Music, "music_hype_shout", "喊麦", "炸场喊麦" },
        { supervox::core::Category::Music, "music_wide_anthem", "大空间", "舞台主唱" },
        { supervox::core::Category::Music, "music_vintage_glue", "复古", "复古胶水" }
    };

    const auto presetSource = readFile("Source/Core/SuperVoxPreset.h");
    const auto processorSource = readFile("Source/PluginProcessor.cpp");
    const auto processorHeader = readFile("Source/PluginProcessor.h");
    const auto editorSource = readFile("Source/PluginEditor.cpp");
    const auto editorHeader = readFile("Source/PluginEditor.h");
    const auto specialFx = readFile("Source/DSP/SpecialFxProcessor.cpp") + readFile("Source/DSP/SpecialFxProcessor.h");
    const auto audioCompare = compareFactoryAndUserAudio(mappings);

    std::vector<Check> checks;

    auto sourcesFound = true;
    auto paramsComplete = true;
    auto mappingsResolved = true;
    auto namesFinal = true;
    auto snapshotsReplaced = true;
    auto specialFxPreserved = true;

    for (const auto& mapping : mappings)
    {
        const auto sourcePath = sourcePathFor(mapping);
        const auto xml = readFile(sourcePath);
        sourcesFound = sourcesFound && ! xml.empty() && contains(xml, "<SuperVoxUserPreset");
        const auto params = parseParams(xml);
        paramsComplete = paramsComplete && hasAllRequiredSnapshotParams(params);

        const auto* factory = findFactoryPreset(mapping);
        mappingsResolved = mappingsResolved && factory != nullptr;
        if (factory == nullptr || ! hasAllRequiredSnapshotParams(params))
        {
            snapshotsReplaced = false;
            namesFinal = false;
            specialFxPreserved = false;
            continue;
        }

        const auto expected = snapshotFromParams(params);
        snapshotsReplaced = snapshotsReplaced && snapshotsMatch(expected, factory->parameters);
        namesFinal = namesFinal && std::string_view(factory->displayNameCn) == mapping.finalCn;
        specialFxPreserved = specialFxPreserved
            && factory->specialFxType == mapping.expectedFx
            && same(asFloat(params, "SPECIAL_FX_TYPE"), static_cast<float>(mapping.expectedFx));
    }

    add(checks,
        "user_preset_sources_enumerated_pass",
        sourcesFound,
        "All 16 provided user preset files are present under ~/Library/Super Audio/Super Vox/Presets.");

    add(checks,
        "mapping_table_resolved_pass",
        mappingsResolved,
        "Every A4-N source preset maps to an existing factory preset id.");

    add(checks,
        "all_required_user_sources_found_pass",
        sourcesFound && paramsComplete,
        "Each source preset has a complete APVTS parameter snapshot.");

    add(checks,
        "factory_snapshots_replaced_pass",
        snapshotsReplaced,
        "Factory AdvancedParameterSnapshot values match the user-tuned source snapshots.");

    add(checks,
        "factory_matches_user_snapshot_pass",
        snapshotsReplaced && specialFxPreserved,
        "Factory snapshots and SpecialFxType match the selected user preset sources.");

    add(checks,
        "factory_matches_user_render_pass",
        audioCompare.pass,
        "Factory-vs-user render A/B max RMS delta="
            + std::to_string(audioCompare.maxRmsDelta)
            + ", max spectral delta dB="
            + std::to_string(audioCompare.maxSpectralDelta) + ".");

    add(checks,
        "no_display_name_only_change_pass",
        snapshotsReplaced && ! contains(presetSource, "A4N_RENAME_ONLY"),
        "A4-N must replace parameter snapshots, not only display names.");

    add(checks,
        "streamer_factory_names_final_pass",
        namesFinal
            && contains(presetSource, "u8\"电台直播\"")
            && contains(presetSource, "u8\"亮声穿透\"")
            && contains(presetSource, "u8\"开播即用\"")
            && contains(presetSource, "u8\"干净直播\""),
        "Streamer factory names use the requested final names.");

    add(checks,
        "music_factory_names_final_pass",
        namesFinal
            && contains(presetSource, "u8\"热单主播\"")
            && contains(presetSource, "u8\"复古胶水\"")
            && contains(presetSource, "u8\"炸场喊麦\"")
            && contains(presetSource, "u8\"舞台主唱\""),
        "Music factory names use the requested final names.");

    add(checks,
        "factory_preset_display_restore_pass",
        contains(processorSource + processorHeader + editorSource, "markCurrentFactoryPresetSelection")
            && contains(editorSource, "getCurrentUserPresetNameForMode"),
        "Factory preset display is restored from processor state after editor reopen.");

    add(checks,
        "user_preset_display_restore_pass",
        contains(processorSource + processorHeader + editorSource, "markCurrentUserPresetSelection")
            && contains(editorSource, "getCurrentUserPresetNameForMode"),
        "User preset display name is persisted outside the editor instance.");

    add(checks,
        "project_state_display_restore_pass",
        contains(processorSource, "A4N_CURRENT_USER_PRESET_STREAMER")
            && contains(processorSource, "A4N_CURRENT_USER_PRESET_MUSIC")
            && contains(processorSource, "apvts.state.setProperty"),
        "Project state carries the current user preset display marker.");

    add(checks,
        "mode_switch_display_restore_pass",
        contains(editorSource, "selectedUserPresetNameByMode")
            && contains(processorSource, "getCurrentUserPresetNameForMode")
            && contains(processorSource, "setCurrentModePresetSelection"),
        "Mode switch restores mode-correct remembered factory/user preset display.");

    add(checks,
        "hidden_electric_robot_fallback_display_pass",
        contains(processorSource, "isHiddenV2SpecialFxType")
            && contains(processorSource, "markCurrentFactoryPresetSelection")
            && contains(processorSource, "sanitizePresetSelectionState"),
        "Hidden Robot/Electric fallback also resets display to a safe visible factory preset.");

    add(checks,
        "preset_dropdown_opens_pass",
        contains(editorSource, "presetSelector.addItem(getPresetDisplayText(preset), itemId);")
            && ! contains(editorSource + editorHeader, "getRootMenu()")
            && ! contains(editorSource + editorHeader, "setPopupItemText")
            && ! contains(editorSource + editorHeader, "showPopup() override"),
        "Preset dropdown remains native ComboBox based.");

    add(checks,
        "real_factory_index_mapping_pass",
        contains(editorSource, "const auto itemId = static_cast<int>(i) + 1;")
            && contains(editorSource, "const auto factoryIndex = selectedId - 1;")
            && contains(processorSource, "sanitizePresetIndexForMenu(category, presetIndex)"),
        "Visible factory rows still map to true factory indices.");

    add(checks,
        "user_preset_id_separated_pass",
        contains(editorSource, "constexpr int userPresetItemIdBase = 20000;")
            && contains(editorSource, "const auto userIndex = selectedId - userPresetItemIdBase")
            && ! contains(editorSource, "PRESET_SELECT, static_cast<float>(userIndex)"),
        "User preset IDs are still separated from factory PRESET_SELECT indices.");

    add(checks,
        "in_out_independence_pass",
        ! contains(processorSource, "supervox::params::INPUT_GAIN_DB, s.inputGainDb")
            && ! contains(processorSource, "supervox::params::OUTPUT_GAIN_DB, s.outputGainDb"),
        "Factory preset replacement does not bake user IN/OUT trim into preset apply.");

    add(checks,
        "global_mute_independence_pass",
        ! contains(processorSource, "supervox::params::GLOBAL_INPUT_MUTE, s.")
            && ! contains(presetSource, "globalInputMute"),
        "Factory preset replacement does not bake user global mute state.");

    add(checks,
        "no_dsp_algorithm_changed_pass",
        ! contains(specialFx, "A4N")
            && ! contains(specialFx, "factory preset"),
        "A4-N does not alter SpecialFxProcessor or DSP algorithms.");

    add(checks,
        "logic_stability_pass",
        ! contains(editorSource + editorHeader, "getRootMenu()")
            && ! contains(editorSource + editorHeader, "PopupMenu::MenuItemIterator")
            && ! contains(editorSource + editorHeader, "menu.showMenuAsync(options,"),
        "A4-N does not reintroduce unsafe popup mutation.");

    auto allPass = true;
    for (const auto& check : checks)
    {
        std::cout << check.name << '=' << (check.pass ? "PASS" : "FAIL")
                  << " | " << check.detail << '\n';
        allPass = allPass && check.pass;
    }

    std::cout << "SuperVoxV2A4NFactoryPresetSnapshotReplaceProbe="
              << (allPass ? "PASS" : "FAIL") << '\n';
    return allPass ? 0 : 1;
}
