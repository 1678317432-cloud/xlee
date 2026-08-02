#include "PluginProcessor.h"
#include "Core/SuperVoxPreset.h"
#include "Parameters/SuperVoxParameters.h"
#include "UI/SuperVoxUI2BridgeContract.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace
{
using ParameterArray = std::array<const char*, 39>;

constexpr ParameterArray knobIds {{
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
    supervox::params::COMP_THRESHOLD,
    supervox::params::COMP_RATIO,
    supervox::params::COMP_ATTACK,
    supervox::params::COMP_RELEASE,
    supervox::params::COMP_GAIN,
    supervox::params::AIR_FREQ,
    supervox::params::AIR_MIX,
    supervox::params::SMART_EQ_MIX,
    supervox::params::COLOR_DRIVE,
    supervox::params::PARALLEL_COMP_AMOUNT,
    supervox::params::WIDENER_AMOUNT,
    supervox::params::SPACE_AMOUNT,
    supervox::params::CRUSH_AMOUNT,
    supervox::params::DELAY_AMOUNT,
    supervox::params::DELAY_LEFT_MS,
    supervox::params::DELAY_RIGHT_MS,
    supervox::params::DELAY_FEEDBACK,
    supervox::params::REVERB_MIX,
    supervox::params::REVERB_PREDELAY,
    supervox::params::REVERB_LENGTH,
    supervox::params::REVERB_HIGHCUT,
    supervox::params::REVERB_LOWCUT,
    supervox::params::REVERB_DAMP_HIGH,
    supervox::params::REVERB_DAMP_LOW,
    supervox::params::WIDE_RATE,
    supervox::params::PARALLEL_COMP_ATTACK,
    supervox::params::PARALLEL_COMP_RELEASE,
    supervox::params::INPUT_GAIN_DB,
    supervox::params::OUTPUT_GAIN_DB,
}};

constexpr std::array<const char*, 8> toggleIds {{
    supervox::params::EQ_ENABLE,
    supervox::params::EQ_SMART,
    supervox::params::COMP_ENABLE,
    supervox::params::COMP_SMART,
    supervox::params::AIR_EXCITER_ENABLE,
    supervox::params::DELAY_SMART,
    supervox::params::DELAY_BPM_SYNC,
    supervox::params::REVERB_SMART,
}};

constexpr std::array<const char*, 4> choiceIds {{
    supervox::params::SPACE_ROUTING,
    supervox::params::DELAY_MODE,
    supervox::params::DELAY_LEFT_DIVISION,
    supervox::params::DELAY_RIGHT_DIVISION,
}};

constexpr std::array<const char*, 2> tubeIds {{
    supervox::params::TUBE_MOD1,
    supervox::params::TUBE_MOD2,
}};

constexpr std::array<const char*, 5> routeIds {{
    supervox::params::ROUTE_MODULE_0,
    supervox::params::ROUTE_MODULE_1,
    supervox::params::ROUTE_MODULE_2,
    supervox::params::ROUTE_MODULE_3,
    supervox::params::ROUTE_MODULE_4,
}};

static_assert(knobIds.size() == 39);
static_assert(toggleIds.size() + choiceIds.size() + tubeIds.size()
              + routeIds.size() + knobIds.size() == 58);

constexpr auto expectedParameterContractFnv1a64 =
    "dd075eaf77922cab";

std::string readSource(const char* relativePath)
{
    std::ifstream input(std::string(SUPERVOX_SOURCE_DIR) + "/" + relativePath);
    std::ostringstream contents;
    contents << input.rdbuf();
    return contents.str();
}

template <typename Container, typename Function>
void forEachId(const Container& ids, Function&& function)
{
    for (const auto* id : ids)
        function(id);
}

std::vector<const char*> auditedIds()
{
    std::vector<const char*> result;
    result.reserve(58);
    const auto append = [&result] (const auto& ids)
    {
        result.insert(result.end(), ids.begin(), ids.end());
    };
    append(knobIds);
    append(toggleIds);
    append(choiceIds);
    append(tubeIds);
    append(routeIds);
    return result;
}

float plainValue(const juce::AudioProcessorValueTreeState& apvts,
                 const char* parameterId)
{
    if (const auto* value = apvts.getRawParameterValue(parameterId))
        return value->load(std::memory_order_relaxed);
    return std::numeric_limits<float>::quiet_NaN();
}

bool close(float actual, float expected, float tolerance)
{
    return std::isfinite(actual)
        && std::isfinite(expected)
        && std::abs(actual - expected) <= tolerance;
}

float toleranceFor(const juce::RangedAudioParameter& parameter)
{
    const auto interval = parameter.getNormalisableRange().interval;
    return juce::jmax(0.00001f, interval > 0.0f ? interval * 0.02f : 0.00001f);
}

bool setPlainValue(juce::AudioProcessorValueTreeState& apvts,
                   const char* parameterId,
                   float requested)
{
    auto* parameter = apvts.getParameter(parameterId);
    if (parameter == nullptr)
        return false;
    const auto& range = parameter->getNormalisableRange();
    const auto plain = range.snapToLegalValue(
        juce::jlimit(range.start, range.end, requested));
    parameter->setValueNotifyingHost(parameter->convertTo0to1(plain));
    return close(plainValue(apvts, parameterId), plain, toleranceFor(*parameter));
}

std::string parameterType(const juce::RangedAudioParameter& parameter)
{
    if (dynamic_cast<const juce::AudioParameterBool*>(&parameter) != nullptr)
        return "boolean";
    if (dynamic_cast<const juce::AudioParameterChoice*>(&parameter) != nullptr)
        return "choice";
    if (dynamic_cast<const juce::AudioParameterInt*>(&parameter) != nullptr)
        return "integer";
    if (dynamic_cast<const juce::AudioParameterFloat*>(&parameter) != nullptr)
        return "float";
    return "unknown";
}

std::string buildCanonicalContract(
    juce::AudioProcessorValueTreeState& apvts,
    const std::vector<const char*>& ids)
{
    std::ostringstream stream;
    stream << std::fixed << std::setprecision(9);
    for (const auto* id : ids)
    {
        auto* parameter = apvts.getParameter(id);
        if (parameter == nullptr)
        {
            stream << id << "|missing\n";
            continue;
        }

        const auto& range = parameter->getNormalisableRange();
        stream << id
               << '|' << parameterType(*parameter)
               << '|' << range.start
               << '|' << range.end
               << '|' << range.interval
               << '|' << range.skew
               << '|' << parameter->getDefaultValue()
               << '|' << parameter->convertFrom0to1(parameter->getDefaultValue())
               << '|' << parameter->isAutomatable()
               << '|' << parameter->isDiscrete()
               << '|' << parameter->getNumSteps()
               << '|' << parameter->getName(128).toStdString()
               << '|' << parameter->getLabel().toStdString();
        for (const auto& choice : parameter->getAllValueStrings())
            stream << '|' << choice.toStdString();
        stream << '\n';
    }
    return stream.str();
}

std::string fnv1a64(const std::string& text)
{
    std::uint64_t hash = 14695981039346656037ull;
    for (const auto byte : text)
    {
        hash ^= static_cast<std::uint8_t>(byte);
        hash *= 1099511628211ull;
    }
    std::ostringstream stream;
    stream << std::hex << std::setfill('0') << std::setw(16) << hash;
    return stream.str();
}

bool verifyParameterTypes(juce::AudioProcessorValueTreeState& apvts)
{
    auto pass = true;
    forEachId(knobIds, [&] (const char* id)
    {
        pass = pass
            && dynamic_cast<juce::AudioParameterFloat*>(
                apvts.getParameter(id)) != nullptr;
    });
    forEachId(toggleIds, [&] (const char* id)
    {
        pass = pass
            && dynamic_cast<juce::AudioParameterBool*>(
                apvts.getParameter(id)) != nullptr;
    });
    forEachId(choiceIds, [&] (const char* id)
    {
        pass = pass
            && dynamic_cast<juce::AudioParameterChoice*>(
                apvts.getParameter(id)) != nullptr;
    });
    forEachId(tubeIds, [&] (const char* id)
    {
        pass = pass
            && dynamic_cast<juce::AudioParameterBool*>(
                apvts.getParameter(id)) != nullptr;
    });
    forEachId(routeIds, [&] (const char* id)
    {
        pass = pass
            && dynamic_cast<juce::AudioParameterInt*>(
                apvts.getParameter(id)) != nullptr;
    });
    return pass;
}

bool verifyNormalisation(juce::AudioProcessorValueTreeState& apvts)
{
    auto pass = true;
    std::uint32_t randomState = 0x52f00d31u;
    for (const auto* id : knobIds)
    {
        auto* parameter = apvts.getParameter(id);
        if (parameter == nullptr)
        {
            pass = false;
            continue;
        }

        const auto& range = parameter->getNormalisableRange();
        randomState = randomState * 1664525u + 1013904223u;
        const auto randomFraction =
            static_cast<float>(randomState & 0x00ffffffu)
            / static_cast<float>(0x01000000u);
        const std::array<float, 7> fractions {{
            0.0f,
            parameter->getDefaultValue(),
            1.0f,
            0.25f,
            0.50f,
            0.75f,
            randomFraction,
        }};

        for (std::size_t i = 0; i < fractions.size(); ++i)
        {
            const auto requested = i == 1
                ? parameter->convertFrom0to1(parameter->getDefaultValue())
                : range.start + (range.end - range.start) * fractions[i];
            const auto expected = range.snapToLegalValue(
                juce::jlimit(range.start, range.end, requested));
            const auto normalised = parameter->convertTo0to1(expected);
            const auto roundTrip = parameter->convertFrom0to1(normalised);
            const auto tolerance = toleranceFor(*parameter);
            const auto text = parameter->getText(normalised, 128);
            parameter->setValueNotifyingHost(normalised);
            const auto processorValue = plainValue(apvts, id);
            pass = pass
                && std::isfinite(normalised)
                && normalised >= 0.0f
                && normalised <= 1.0f
                && close(roundTrip, expected, tolerance)
                && close(processorValue, expected, tolerance)
                && text.isNotEmpty();
        }
        parameter->setValueNotifyingHost(parameter->getDefaultValue());
    }
    return pass;
}

bool verifyPresetSnapshot(juce::AudioProcessorValueTreeState& apvts,
                          const supervox::core::AdvancedParameterSnapshot& s,
                          float inputGain,
                          float outputGain)
{
    const auto match = [&] (const char* id, float expected)
    {
        const auto* parameter = apvts.getParameter(id);
        return parameter != nullptr
            && close(plainValue(apvts, id), expected, toleranceFor(*parameter));
    };

    auto pass = match(supervox::params::INPUT_GAIN_DB, inputGain)
        && match(supervox::params::OUTPUT_GAIN_DB, outputGain)
        && match(supervox::params::EQ_ENABLE, s.eqEnable ? 1.0f : 0.0f)
        && match(supervox::params::EQ_SMART, s.eqSmart ? 1.0f : 0.0f)
        && match(supervox::params::COMP_ENABLE, s.compEnable ? 1.0f : 0.0f)
        && match(supervox::params::COMP_SMART, s.compSmart ? 1.0f : 0.0f)
        && match(supervox::params::AIR_EXCITER_ENABLE, s.airEnable ? 1.0f : 0.0f)
        && match(supervox::params::DELAY_SMART, s.delaySmart ? 1.0f : 0.0f)
        && match(supervox::params::DELAY_BPM_SYNC, s.delayBpmSync ? 1.0f : 0.0f)
        && match(supervox::params::REVERB_SMART, s.reverbSmart ? 1.0f : 0.0f)
        && match(supervox::params::SPACE_ROUTING,
                 static_cast<float>(s.spaceRouting))
        && match(supervox::params::DELAY_MODE,
                 static_cast<float>(s.delayMode))
        && match(supervox::params::DELAY_LEFT_DIVISION,
                 static_cast<float>(s.delayLeftDivision))
        && match(supervox::params::DELAY_RIGHT_DIVISION,
                 static_cast<float>(s.delayRightDivision))
        && match(supervox::params::TUBE_MOD1, s.tubeCrushMode ? 0.0f : 1.0f)
        && match(supervox::params::TUBE_MOD2, s.tubeCrushMode ? 1.0f : 0.0f);

    const std::array<float, 39> expectedKnobs {{
        s.eqFrequencyHz[0],
        s.eqFrequencyHz[1],
        s.eqFrequencyHz[2],
        s.eqFrequencyHz[3],
        s.eqFrequencyHz[4],
        s.eqGainDb[0],
        s.eqGainDb[1],
        s.eqGainDb[2],
        s.eqGainDb[3],
        s.eqGainDb[4],
        s.compThresholdDb,
        s.compRatio,
        s.compAttackMs,
        s.compReleaseMs,
        s.compGainDb,
        s.airFrequencyHz,
        s.airMix,
        s.smartEqMix,
        s.tapeAmount,
        s.parallelCompAmount,
        s.wideAmount,
        s.spaceAmount,
        s.tubeAmount,
        s.delayMix,
        s.delayLeftMs,
        s.delayRightMs,
        s.delayFeedback,
        s.reverbMix,
        s.reverbPredelayMs,
        s.reverbLengthSec,
        s.reverbHighCutHz,
        s.reverbLowCutHz,
        s.reverbDampHighHz,
        s.reverbDampLowHz,
        s.wideRateHz,
        s.parallelCompAttackMs,
        s.parallelCompReleaseMs,
        inputGain,
        outputGain,
    }};
    for (std::size_t i = 0; i < knobIds.size(); ++i)
        pass = pass && match(knobIds[i], expectedKnobs[i]);
    for (std::size_t i = 0; i < routeIds.size(); ++i)
        pass = pass
            && match(routeIds[i], static_cast<float>(s.routeOrder[i]));
    return pass;
}

bool verifyFactoryPresets(SuperVoxAudioProcessor& processor)
{
    auto& apvts = processor.getApvts();
    constexpr auto inputGain = -7.3f;
    constexpr auto outputGain = 3.1f;
    if (! setPlainValue(apvts, supervox::params::INPUT_GAIN_DB, inputGain)
        || ! setPlainValue(apvts, supervox::params::OUTPUT_GAIN_DB, outputGain))
        return false;

    auto pass = true;
    auto streamerCount = 0;
    auto musicCount = 0;
    auto totalCount = 0;
    for (const auto& folder : supervox::core::kPresetFolders)
    {
        const auto mode = supervox::core::indexFromCategory(folder.category);
        processor.switchToMode(mode);
        for (std::size_t index = 0; index < folder.presetCount; ++index)
        {
            const auto& preset = folder.presets[index];
            if (! preset.visibleInPresetMenu)
                continue;
            setPlainValue(apvts, supervox::params::PRESET_SELECT,
                          static_cast<float>(index));
            processor.applyCurrentPresetToParameters();
            pass = pass
                && verifyPresetSnapshot(apvts, preset.parameters,
                                        inputGain, outputGain);
            ++totalCount;
            if (mode == 0)
                ++streamerCount;
            else
                ++musicCount;
        }
    }
    return pass
        && streamerCount == 7
        && musicCount == 8
        && totalCount == 15;
}

bool verifyAuthorizedStreamerPresetUpdates()
{
    const auto& streamerFolder =
        supervox::core::getFolder(supervox::core::Category::Streamer);
    const supervox::core::SuperVoxPreset* liveReady = nullptr;
    const supervox::core::SuperVoxPreset* radioBody = nullptr;
    for (std::size_t index = 0; index < streamerFolder.presetCount; ++index)
    {
        const auto& preset = streamerFolder.presets[index];
        if (std::string(preset.id) == "streamer_live_ready")
            liveReady = &preset;
        else if (std::string(preset.id) == "streamer_radio_body")
            radioBody = &preset;
    }

    if (liveReady == nullptr || radioBody == nullptr)
        return false;

    const auto& live = liveReady->parameters;
    const auto& radio = radioBody->parameters;
    return close(live.airFrequencyHz, 10100.0f, 0.001f)
        && close(radio.compThresholdDb, -21.6999989f, 0.0001f)
        && close(radio.airFrequencyHz, 10205.0f, 0.001f)
        && close(radio.airMix, 0.698000014f, 0.000001f)
        && close(radio.parallelCompAttackMs, 0.5f, 0.000001f)
        && close(radio.wideAmount, 0.345000029f, 0.000001f)
        && close(radio.spaceAmount, 0.0120000001f, 0.000001f);
}

bool verifyStateRestore(SuperVoxAudioProcessor& processor)
{
    auto& apvts = processor.getApvts();
    std::uint32_t randomState = 0xa3c59ac3u;
    for (const auto* id : knobIds)
    {
        auto* parameter = apvts.getParameter(id);
        if (parameter == nullptr)
            return false;
        randomState = randomState * 1664525u + 1013904223u;
        const auto normalised =
            static_cast<float>(randomState & 0x00ffffffu)
            / static_cast<float>(0x01000000u);
        parameter->setValueNotifyingHost(normalised);
    }
    forEachId(toggleIds, [&] (const char* id)
    {
        if (auto* parameter = apvts.getParameter(id))
            parameter->setValueNotifyingHost(1.0f - parameter->getValue());
    });

    const auto expected = apvts.copyState();
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    SuperVoxAudioProcessor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));

    const auto ids = auditedIds();
    for (const auto* id : ids)
    {
        const auto* parameter = apvts.getParameter(id);
        if (parameter == nullptr
            || ! close(plainValue(restored.getApvts(), id),
                       plainValue(apvts, id),
                       toleranceFor(*parameter)))
            return false;
    }

    const auto expectedXml = expected.createXml();
    const auto restoredXml = restored.getApvts().copyState().createXml();
    return expectedXml != nullptr
        && restoredXml != nullptr
        && expectedXml->toString() == restoredXml->toString();
}

bool verifyRoutingContract()
{
    std::array<int, 5> order {{ 0, 1, 2, 3, 4 }};
    auto validCount = 0;
    do
    {
        std::array<double, 5> candidate {};
        std::transform(order.begin(), order.end(), candidate.begin(),
                       [] (int value) { return static_cast<double>(value); });
        const auto result =
            supervox::ui2::validateRoutingPermutation(candidate);
        if (! result.has_value())
            return false;
        ++validCount;
    }
    while (std::next_permutation(order.begin(), order.end()));

    const std::array<std::array<double, 5>, 6> invalid {{
        {{ 0.0, 1.0, 2.0, 3.0, 3.0 }},
        {{ 0.0, 1.0, 2.0, 3.0, 5.0 }},
        {{ -1.0, 1.0, 2.0, 3.0, 4.0 }},
        {{ 0.0, 1.0, 2.5, 3.0, 4.0 }},
        {{ 0.0, 1.0, std::numeric_limits<double>::quiet_NaN(), 3.0, 4.0 }},
        {{ 0.0, 1.0, std::numeric_limits<double>::infinity(), 3.0, 4.0 }},
    }};
    return validCount == 120
        && std::all_of(invalid.begin(), invalid.end(), [] (const auto& candidate)
        {
            return ! supervox::ui2::validateRoutingPermutation(candidate).has_value();
        });
}

bool verifyTubeContract()
{
    const auto mic =
        supervox::ui2::tubePairForMode(supervox::ui2::TubeMode::tubeMic);
    const auto crush =
        supervox::ui2::tubePairForMode(supervox::ui2::TubeMode::tubeCrush);
    return mic.mic && ! mic.crush
        && ! crush.mic && crush.crush;
}

bool verifyGestureSequence()
{
    supervox::ui2::GestureSequenceGuard guard;
    return guard.accept(1)
        && ! guard.accept(1)
        && ! guard.accept(0)
        && guard.accept(2)
        && guard.getLastSequence() == 2;
}

bool verifyLatestGestureValueBuffer()
{
    supervox::ui2::LatestGestureValueBuffer buffer;
    if (buffer.take().has_value()
        || buffer.store(std::numeric_limits<double>::quiet_NaN()))
        return false;

    if (! buffer.store(0.1)
        || ! buffer.store(0.2)
        || ! buffer.store(0.3))
        return false;
    const auto latest = buffer.take();
    if (! latest.has_value()
        || std::abs(*latest - 0.3f) > 0.000001f
        || buffer.take().has_value())
        return false;

    if (! buffer.store(-1.0))
        return false;
    const auto clampedLow = buffer.take();
    if (! clampedLow.has_value() || *clampedLow != 0.0f)
        return false;

    if (! buffer.store(2.0))
        return false;
    const auto clampedHigh = buffer.take();
    if (! clampedHigh.has_value() || *clampedHigh != 1.0f)
        return false;

    if (! buffer.store(0.4))
        return false;
    buffer.clear();
    return ! buffer.take().has_value();
}

bool verifyTapTempoAlgorithm()
{
    const std::array<std::pair<double, float>, 5> cases {{
        { 500.0, 120.0f },
        { 468.75, 128.0f },
        { 600.0, 100.0f },
        { 750.0, 80.0f },
        { 333.333, 180.0f },
    }};

    auto pass = true;
    for (const auto& [intervalMs, expectedBpm] : cases)
    {
        supervox::ui2::TapTempoTracker tracker;
        pass = pass && ! tracker.tap(1000.0).has_value();
        const auto measured = tracker.tap(1000.0 + intervalMs);
        pass = pass
            && measured.has_value()
            && std::abs(*measured - expectedBpm) <= 0.01f;
    }

    supervox::ui2::TapTempoTracker fastBoundary;
    pass = pass
        && ! fastBoundary.tap(1000.0).has_value()
        && ! fastBoundary.tap(1220.0).has_value();
    const auto fastRecovery = fastBoundary.tap(1720.0);
    pass = pass
        && fastRecovery.has_value()
        && std::abs(*fastRecovery - 120.0f) <= 0.001f;

    supervox::ui2::TapTempoTracker slowBoundary;
    pass = pass
        && ! slowBoundary.tap(1000.0).has_value()
        && ! slowBoundary.tap(3000.0).has_value();
    const auto slowRecovery = slowBoundary.tap(3500.0);
    pass = pass
        && slowRecovery.has_value()
        && std::abs(*slowRecovery - 120.0f) <= 0.001f;

    supervox::ui2::GestureSequenceGuard orderedTaps;
    for (std::uint64_t sequence = 1; sequence <= 200; ++sequence)
        pass = pass && orderedTaps.accept(sequence);
    pass = pass
        && ! orderedTaps.accept(200)
        && orderedTaps.getLastSequence() == 200;
    return pass;
}

class TempoPlayHead final : public juce::AudioPlayHead
{
public:
    explicit TempoPlayHead(double tempo) : bpm(tempo) {}

    juce::Optional<juce::AudioPlayHead::PositionInfo> getPosition() const override
    {
        juce::AudioPlayHead::PositionInfo position;
        position.setBpm(bpm);
        return position;
    }

private:
    double bpm = 120.0;
};

bool verifyTempoResolverAndStateContract()
{
    SuperVoxAudioProcessor processor;
    processor.prepareToPlay(48000.0, 64);
    juce::AudioBuffer<float> buffer(2, 64);
    juce::MidiBuffer midi;
    buffer.clear();

    const auto leftBefore = plainValue(
        processor.getApvts(), supervox::params::DELAY_LEFT_MS);
    const auto rightBefore = plainValue(
        processor.getApvts(), supervox::params::DELAY_RIGHT_MS);
    const auto syncBefore = plainValue(
        processor.getApvts(), supervox::params::DELAY_BPM_SYNC);
    const auto latencyBefore = processor.getLatencySamples();
    juce::MemoryBlock stateBefore;
    processor.getStateInformation(stateBefore);

    processor.setTapTempoBpm(100.0f);
    auto pass = std::abs(processor.getCurrentTempoBpm() - 100.0f) <= 0.001f
        && ! processor.hasHostTempo();

    TempoPlayHead hostTempo(128.0);
    processor.setPlayHead(&hostTempo);
    processor.processBlock(buffer, midi);
    pass = pass
        && processor.hasHostTempo()
        && std::abs(processor.getCurrentTempoBpm() - 128.0f) <= 0.001f;

    processor.setTapTempoBpm(80.0f);
    pass = pass
        && std::abs(processor.getCurrentTempoBpm() - 128.0f) <= 0.001f;

    processor.setPlayHead(nullptr);
    processor.processBlock(buffer, midi);
    pass = pass
        && ! processor.hasHostTempo()
        && std::abs(processor.getCurrentTempoBpm() - 80.0f) <= 0.001f
        && close(plainValue(processor.getApvts(), supervox::params::DELAY_LEFT_MS),
                 leftBefore, 0.00001f)
        && close(plainValue(processor.getApvts(), supervox::params::DELAY_RIGHT_MS),
                 rightBefore, 0.00001f)
        && close(plainValue(processor.getApvts(), supervox::params::DELAY_BPM_SYNC),
                 syncBefore, 0.00001f)
        && processor.getLatencySamples() == latencyBefore;

    juce::MemoryBlock stateAfter;
    processor.getStateInformation(stateAfter);
    pass = pass && stateBefore == stateAfter;

    SuperVoxAudioProcessor secondInstance;
    secondInstance.setTapTempoBpm(140.0f);
    pass = pass
        && std::abs(processor.getCurrentTempoBpm() - 80.0f) <= 0.001f
        && std::abs(secondInstance.getCurrentTempoBpm() - 140.0f) <= 0.001f;
    processor.releaseResources();
    return pass;
}

bool verifySourceContract()
{
    const auto cmake = readSource("CMakeLists.txt");
    const auto editor = readSource("Source/PluginEditor.cpp");
    const auto bridge = readSource("WebUI/src/bridge/superVoxNativeBridge.ts");
    const auto app = readSource("WebUI/src/App.tsx");
    const auto schema = readSource("WebUI/src/ui2/UI2ParameterSchema.ts");
    const auto store = readSource("WebUI/src/ui2/UI2ParameterStore.ts");
    const auto gesture = readSource("WebUI/src/ui2/useUI2ParameterGesture.ts");
    const auto parameterValue = readSource(
        "WebUI/src/ui2/controls/ParameterValue.tsx");
    const auto goInteraction = readSource(
        "WebUI/src/components/GoMacroInteractionLayer.tsx");
    const auto signatureVisual = readSource(
        "WebUI/src/components/SignatureVisualPlaceholder.tsx");
    const auto styles = readSource("WebUI/src/styles.css");
    const auto ui2Css = readSource("WebUI/src/ui2/ui2.css");
    const auto conversion = readSource(
        "WebUI/src/ui2/UI2ParameterConversion.ts");
    const auto diagnosticFeatures = readSource(
        "WebUI/src/stability/DiagnosticFeatureSet.ts");
    const auto frameScheduler = readSource(
        "WebUI/src/visual-engine/Motion/VisualFrameScheduler.ts");
    const auto hostViewportState = readSource(
        "WebUI/src/layout/HostViewportState.ts");
    const auto signatureScene = readSource(
        "WebUI/src/visual-engine/SignatureScene/SignatureScene.tsx");
    const auto glowKnobCss = readSource(
        "WebUI/src/visual-engine/Controls/GlowKnob.css");
    const auto glowKnob = readSource(
        "WebUI/src/visual-engine/Controls/GlowKnob.tsx");
    const auto tube = readSource("WebUI/src/ui2/modules/TubeWidthUtilityModule.tsx");
    const auto routing = readSource("WebUI/src/ui2/RoutableModuleRow.tsx");
    const auto delay = readSource(
        "WebUI/src/ui2/modules/SpaceDelayReverbModule.tsx");
    const auto tap = readSource(
        "WebUI/src/ui2/controls/DelayTapTempoControl.tsx");
    const auto synchronousPointerStreamStart = gesture.find(
        "const streamPendingPointerUpdate = (");
    const auto asynchronousNativeRequestStart = gesture.find(
        "const sendPendingNativeRequest = async");
    const auto pointerPumpStart = gesture.find("const pumpPending = (");
    const auto pointerSampleStart = gesture.find(
        "const applyLatestPointerSample = (");
    const auto synchronousPointerStream =
        synchronousPointerStreamStart != std::string::npos
            && asynchronousNativeRequestStart != std::string::npos
            && synchronousPointerStreamStart < asynchronousNativeRequestStart
        ? gesture.substr(
            synchronousPointerStreamStart,
            asynchronousNativeRequestStart - synchronousPointerStreamStart)
        : std::string {};
    const auto asynchronousNativeRequest =
        asynchronousNativeRequestStart != std::string::npos
            && pointerPumpStart != std::string::npos
            && asynchronousNativeRequestStart < pointerPumpStart
        ? gesture.substr(
            asynchronousNativeRequestStart,
            pointerPumpStart - asynchronousNativeRequestStart)
        : std::string {};
    const auto pointerPump =
        pointerPumpStart != std::string::npos
            && pointerSampleStart != std::string::npos
            && pointerPumpStart < pointerSampleStart
        ? gesture.substr(pointerPumpStart, pointerSampleStart - pointerPumpStart)
        : std::string {};
    const auto pointerStreamCreatesNoPromise =
        ! synchronousPointerStream.empty()
        && synchronousPointerStream.find("streamUI2ParameterNormalized")
            != std::string::npos
        && synchronousPointerStream.find("Promise") == std::string::npos
        && synchronousPointerStream.find("async") == std::string::npos
        && synchronousPointerStream.find("await") == std::string::npos
        && synchronousPointerStream.find(".then(") == std::string::npos
        && synchronousPointerStream.find(".finally(") == std::string::npos
        && synchronousPointerStream.find("beginPromise") == std::string::npos
        && synchronousPointerStream.find("inFlight") == std::string::npos
        && ! asynchronousNativeRequest.empty()
        && asynchronousNativeRequest.find("streamUI2ParameterNormalized")
            == std::string::npos
        && pointerPump.find("if (gesture.streamsPointerUpdates)")
            != std::string::npos
        && pointerPump.find("streamPendingPointerUpdate") != std::string::npos
        && pointerPump.find("return") != std::string::npos;

    return editor.find("\"ui2RequestSnapshot\"") != std::string::npos
        && editor.find("\"ui2RequestTempoState\"") != std::string::npos
        && editor.find("\"ui2DelayTap\"") != std::string::npos
        && editor.find("\"ui2TempoState\"") != std::string::npos
        && editor.find("\"ui2BeginGesture\"") != std::string::npos
        && editor.find("\"ui2SetParameterNormalized\"") != std::string::npos
        && editor.find("\"ui2StepParameter\"") != std::string::npos
        && editor.find("\"ui2EndGesture\"") != std::string::npos
        && editor.find("\"supervoxParameterStreamVersion\"")
            != std::string::npos
        && editor.find(".withEventListener(\"ui2ParameterGestureStream\"")
            != std::string::npos
        && editor.find(".withEventListener(\"ui1ParameterGestureStream\"")
            != std::string::npos
        && editor.find(".withEventListener(\"supervoxDiagnosticStream\"")
            != std::string::npos
        && editor.find("parameter->convertTo0to1") != std::string::npos
        && editor.find("parameter->convertFrom0to1") != std::string::npos
        && editor.find("parameter->getText") != std::string::npos
        && editor.find("if (! isShowing())")
            != std::string::npos
        && editor.find("stopTimer();")
            != std::string::npos
        && editor.find("endAllGestures();")
            != std::string::npos
        && editor.find(
            "active->second.gestureId != \"ui1:\" + parameterId")
            != std::string::npos
        && editor.find("finalNormalisedValue.has_value()")
            != std::string::npos
        && editor.find("cacheCompletedUi2GestureResult")
            != std::string::npos
        && editor.find(
            "\"revision\", static_cast<juce::int64>(uiStateRevision)")
            != std::string::npos
        && editor.find("gesture.pendingUi2StreamValue.take()")
            != std::string::npos
        && editor.find("commitUiCommand(\"Change \" + id")
            != std::string::npos
        && editor.find("browserLifetimeState") != std::string::npos
        && editor.find("generation.load(std::memory_order_acquire)")
            != std::string::npos
        && editor.find("safeThis == nullptr") != std::string::npos
        && editor.find("shuttingDown.load(std::memory_order_acquire)")
            != std::string::npos
        && editor.find("\"reason\", \"editor_closed\"")
            == std::string::npos
        && bridge.find("ui2StepParameter") != std::string::npos
        && bridge.find("hasNativeFunction(\"ui2SetTubeMode\")")
            != std::string::npos
        && bridge.find("hasNativeFunction(\"ui2SetRoutingPermutation\")")
            != std::string::npos
        && bridge.find("hasNativeFunction(\"ui2DelayTap\")")
            != std::string::npos
        && bridge.find("ui2TempoEventChannel") != std::string::npos
        && bridge.find("streamUI2ParameterNormalized") != std::string::npos
        && bridge.find("emitEvent(\"ui2ParameterGestureStream\"")
            != std::string::npos
        && bridge.find(
            "if (!currentBackend || !ui2ParameterStreamAvailable()) return false")
            != std::string::npos
        && bridge.find("__juce__registeredGlobalEventIds")
            != std::string::npos
        && bridge.find("hasNativeEventListener(\"ui2ParameterGestureStream\"")
            != std::string::npos
        && bridge.find("hasNativeEventListener(\"ui1ParameterGestureStream\"")
            != std::string::npos
        && bridge.find("hasNativeEventListener(\"supervoxDiagnosticStream\"")
            != std::string::npos
        && bridge.find("emitEvent(\"supervoxDiagnosticStream\"")
            != std::string::npos
        && bridge.find("if (!stabilityTelemetry.enabled) return")
            != std::string::npos
        && bridge.find("legacyStreamGestures") != std::string::npos
        && bridge.find("startLegacyStreamGesture") != std::string::npos
        && bridge.find("endPromise: Promise<boolean> | null")
            != std::string::npos
        && bridge.find("legacyGestureLifecycleGeneration")
            != std::string::npos
        && bridge.find("invalidateLegacyGestureLifecycle")
            != std::string::npos
        && bridge.find("call.legacyLifecycleGeneration")
            != std::string::npos
        && bridge.find("requiredGestureId") != std::string::npos
        && bridge.find("gesture.latestValue,") != std::string::npos
        && app.find("goGestureGenerationRef") != std::string::npos
        && goInteraction.find("valueSource.subscribe(syncValue)")
            != std::string::npos
        && signatureVisual.find("valueSource={goAmountStore}")
            != std::string::npos
        && cmake.find("SUPER_VOX_WEBUI_DIST_FILES CONFIGURE_DEPENDS")
            != std::string::npos
        && cmake.find("CMAKE_CONFIGURE_DEPENDS") != std::string::npos
        && cmake.find("SuperVoxWebUiPreflight") != std::string::npos
        && cmake.find("verify_webui_bundle.py") != std::string::npos
        && cmake.find("SuperVoxHumanAcceptanceCandidate")
            != std::string::npos
        && cmake.find("--binary \"au=$<TARGET_FILE:SuperVox_AU>\"")
            != std::string::npos
        && app.find("superVoxNativeBridge.requestUI2Snapshot()")
            == std::string::npos
        && store.find("plainToNormalized") == std::string::npos
        && store.find("normalizedToPlain") == std::string::npos
        && store.find("batch.revision > pendingEcho.revisionFence")
            != std::string::npos
        && store.find("lastAppliedRevisions.get(parameterId)")
            != std::string::npos
        && store.find("getInteractionNormalizedValue")
            != std::string::npos
        && store.find("choice.value /") == std::string::npos
        && store.find("definition.defaultValue - definition.min")
            == std::string::npos
        && schema.find("createDefaultUI2Snapshot") == std::string::npos
        && schema.find("schema.defaultValue - schema.min")
            == std::string::npos
        && gesture.find("stepUI2Parameter") != std::string::npos
        && gesture.find("setPointerCapture") != std::string::npos
        && gesture.find("sharedMotionClock.subscribe") != std::string::npos
        && gesture.find("requestAnimationFrame") == std::string::npos
        && gesture.find("normalizedToPlainValue(") != std::string::npos
        && gesture.find("applyTransientValue(gesture, gesture.normalized)")
            != std::string::npos
        && gesture.find("ended?.value,") != std::string::npos
        && gesture.find(
            "formatUI2Parameter(parameterId, plainValue!, language)")
            != std::string::npos
        && gesture.find("await finishRef.current()") != std::string::npos
        && gesture.find("event.stopPropagation()") != std::string::npos
        && gesture.find("metadata.defaultNormalizedValue")
            != std::string::npos
        && gesture.find("metadata.defaultValue") != std::string::npos
        && gesture.find("beginUI2Gesture") != std::string::npos
        && gesture.find("setUI2ParameterNormalized") != std::string::npos
        && gesture.find("streamUI2ParameterNormalized") != std::string::npos
        && pointerStreamCreatesNoPromise
        && app.find("useGoAmount") == std::string::npos
        && gesture.find("surface.dataset.glowKnob") == std::string::npos
        && gesture.find("setDomAttributeIfChanged") != std::string::npos
        && gesture.find("applyKnobTransientVisual") == std::string::npos
        && gesture.find("gesture.streamsPointerUpdates = false")
            != std::string::npos
        && gesture.find("for (let attempt = 0; attempt < 2; attempt += 1)")
            != std::string::npos
        && gesture.find("if (!committed) {") != std::string::npos
        && gesture.find("surface: root.querySelector<HTMLElement>")
            != std::string::npos
        && gesture.find("progress: root.querySelector<SVGCircleElement>")
            != std::string::npos
        && gesture.find("--knob-light-position") != std::string::npos
        && glowKnob.find("--knob-light-position") != std::string::npos
        && gesture.find("restoreGestureVisual") != std::string::npos
        && gesture.find("shouldUpdatePointerKnobText") == std::string::npos
        && gesture.find("lastTextUpdateAtMs") == std::string::npos
        && gesture.find("setTextNodeIfChanged") != std::string::npos
        && gesture.find("setInputValueIfChanged") == std::string::npos
        && gesture.find("valueElement.textContent = formatted.value")
            == std::string::npos
        && gesture.find("unitElement.textContent = formatted.unit")
            == std::string::npos
        && gesture.find("indicator: root.querySelector<SVGGElement>")
            != std::string::npos
        && gesture.find("pointer.setAttribute") == std::string::npos
        && gesture.find("hotspotElement.setAttribute") == std::string::npos
        && gesture.find("diagnosticFeatures.staticKnobLight")
            == std::string::npos
        && gesture.find("diagnosticFeatures.staticKnobVisual")
            == std::string::npos
        && gesture.find("diagnosticFeatures.staticKnobGeometry")
            == std::string::npos
        && gesture.find("diagnosticFeatures.staticKnobReadout")
            == std::string::npos
        && gesture.find("diagnosticFeatures.staticKnobAria")
            == std::string::npos
        && gesture.find("diagnosticFeatures.staticKnobText")
            == std::string::npos
        && parameterValue.find("ui2-parameter-value__text")
            != std::string::npos
        && parameterValue.find("ui2-parameter-value__unit")
            != std::string::npos
        && parameterValue.find("<input") == std::string::npos
        && parameterValue.find("KNOB_GLYPH_STRIP_TEXT")
            == std::string::npos
        && ui2Css.find(".ui2-parameter-value__glyph-reel")
            == std::string::npos
        && ui2Css.find(".ui2-parameter-value__gesture-portal")
            == std::string::npos
        && gesture.find("endUI2Gesture") != std::string::npos
        && gesture.find(
            "addEventListener(\"wheel\", handleWheel, { passive: false })")
            != std::string::npos
        && gesture.find("gesture.failed")
            != std::string::npos
        && gesture.find("gesture.startNormalized")
            != std::string::npos
        && conversion.find("export function normalizedToPlainValue")
            != std::string::npos
        && conversion.find("export function plainToNormalizedValue")
            != std::string::npos
        && conversion.find("metadata.interval") != std::string::npos
        && conversion.find("metadata.skew") != std::string::npos
        && conversion.find("choice.normalizedValue") != std::string::npos
        && frameScheduler.find("[...jobs.values()]") == std::string::npos
        && frameScheduler.find("[...this.subscribers.get(phase)!]")
            == std::string::npos
        && hostViewportState.find(
            "export function subscribeHostViewportState")
            != std::string::npos
        && signatureScene.find("getHostViewportState")
            != std::string::npos
        && signatureScene.find("requestedDpr * viewportScale")
            != std::string::npos
        && signatureScene.find("subscribeHostViewportState(resize)")
            != std::string::npos
        && signatureScene.find("if (backingSizeChanged)")
            != std::string::npos
        && signatureScene.find(
            "canvas.dataset.reducedMotion !== reducedMotionValue")
            != std::string::npos
        && styles.find(
            "  transform:\n"
            "    translate(var(--host-offset-x), var(--host-offset-y))\n"
            "    scale(var(--host-scale));\n"
            "  transform-origin: left top;\n"
            "  overflow: visible;\n"
            "  background: #000;\n"
            "  contain: size layout style;\n}")
            != std::string::npos
        && styles.find("transform: translateZ(0);") == std::string::npos
        && styles.find("will-change: opacity;") == std::string::npos
        && styles.find(
            ".ui-page-layer {\n"
            "  position: absolute;\n"
            "  inset: 0;\n"
            "  contain: layout style;")
            != std::string::npos
        && styles.find(
            ".ui-page-layer[data-page-active=\"false\"] {\n"
            "  opacity: 0;\n  visibility: hidden;")
            != std::string::npos
        && styles.find(
            ".space-knob[data-dragging=\"true\"]:focus-visible")
            == std::string::npos
        && glowKnobCss.find("background 220ms var(--ease-premium)")
            == std::string::npos
        && glowKnobCss.find("background-color 220ms var(--ease-premium)")
            != std::string::npos
        && glowKnobCss.find(
            ".glow-knob-control[data-dragging=\"true\"] {\n"
            "  filter: none;\n}")
            == std::string::npos
        && glowKnobCss.find(
            ".glow-knob-control:hover,\n"
            ".glow-knob-control:focus-visible {\n"
            "  filter: brightness(1.08);\n}")
            == std::string::npos
        && glowKnobCss.find(
            ".glow-knob-control:hover .glow-knob-face,\n"
            ".glow-knob-control:focus-visible .glow-knob-face {\n"
            "  filter: brightness(1.08);")
            != std::string::npos
        && glowKnobCss.find("will-change: transform") == std::string::npos
        && glowKnobCss.find("ui2-no-knob-filters") == std::string::npos
        && glowKnob.find("className=\"glow-knob-indicator\"")
            != std::string::npos
        && diagnosticFeatures.find("ui2-static-light") == std::string::npos
        && diagnosticFeatures.find("ui2-static-knob-visual")
            == std::string::npos
        && diagnosticFeatures.find("ui2-static-knob-geometry")
            == std::string::npos
        && diagnosticFeatures.find("ui2-static-knob-readout")
            == std::string::npos
        && diagnosticFeatures.find("ui2-static-knob-aria")
            == std::string::npos
        && diagnosticFeatures.find("ui2-static-knob-text")
            == std::string::npos
        && diagnosticFeatures.find("ui2-no-knob-filters")
            == std::string::npos
        && app.find("data-diagnostic-feature=") == std::string::npos
        && tube.find("setUI2TubeMode") != std::string::npos
        && routing.find("setUI2RoutingPermutation") != std::string::npos
        && delay.find("DelayTapTempoControl") != std::string::npos
        && tap.find("data-param-control") != std::string::npos
        && tap.find("delayTap(nextTapSequence)") != std::string::npos;
}

bool verifySpaceKnobVisualContract()
{
    const auto footer = readSource("WebUI/src/components/FooterConsole.tsx");
    const auto styles = readSource("WebUI/src/styles.css");
    const auto glowKnobCss = readSource(
        "WebUI/src/visual-engine/Controls/GlowKnob.css");
    const auto glowKnob = readSource(
        "WebUI/src/visual-engine/Controls/GlowKnob.tsx");
    const auto premiumKnob = readSource(
        "WebUI/src/ui2/controls/PremiumGlassKnob.tsx");
    const auto gesture = readSource(
        "WebUI/src/ui2/useUI2ParameterGesture.ts");

    const auto pointerStart = footer.find(
        "function start(event: ReactPointerEvent<HTMLButtonElement>)");
    const auto pointerMove = footer.find(
        "function move(event: ReactPointerEvent<HTMLButtonElement>)");
    const auto wheelStart = footer.find("const handleWheel = (event: WheelEvent)");
    const auto windowKeyStart = footer.find(
        "const handleWindowKeyDown = (event: globalThis.KeyboardEvent)");
    const auto clearStart = footer.find(
        "function clearPointerDrag(target: HTMLButtonElement");
    const auto pointerEnd = footer.find(
        "function end(event: ReactPointerEvent<HTMLButtonElement>)");
    const auto pointerStartBlock =
        pointerStart != std::string::npos
            && pointerMove != std::string::npos
            && pointerStart < pointerMove
        ? footer.substr(pointerStart, pointerMove - pointerStart)
        : std::string {};
    const auto wheelBlock =
        wheelStart != std::string::npos
            && windowKeyStart != std::string::npos
            && wheelStart < windowKeyStart
        ? footer.substr(wheelStart, windowKeyStart - wheelStart)
        : std::string {};
    const auto clearBlock =
        clearStart != std::string::npos
            && pointerEnd != std::string::npos
            && clearStart < pointerEnd
        ? footer.substr(clearStart, pointerEnd - clearStart)
        : std::string {};
    const auto clearRef = clearBlock.find("dragRef.current = null");
    const auto releaseCapture = clearBlock.find("releasePointerCapture");
    const auto noFullRingStart = glowKnobCss.find(
        "/* Space keeps its neutral face edge;");
    const auto noFullRingRules = noFullRingStart != std::string::npos
        ? glowKnobCss.substr(noFullRingStart)
        : std::string {};

    return footer.find(
               "className=\"space-knob glow-knob-control "
               "glow-knob-control--no-full-ring\"")
            != std::string::npos
        && footer.find("onPointerUp={end}") != std::string::npos
        && footer.find("onPointerCancel={end}") != std::string::npos
        && footer.find("onLostPointerCapture={end}") != std::string::npos
        && footer.find("onBlur={(event) => {") != std::string::npos
        && footer.find("clearPointerDrag(event.currentTarget)")
            != std::string::npos
        && ! pointerStartBlock.empty()
        && pointerStartBlock.find("event.currentTarget.blur()")
            != std::string::npos
        && pointerStartBlock.find(".focus(") == std::string::npos
        && ! wheelBlock.empty()
        && wheelBlock.find("knob.focus(") == std::string::npos
        && clearRef != std::string::npos
        && releaseCapture != std::string::npos
        && clearRef < releaseCapture
        && styles.find(
            ".space-knob:focus-visible {\n"
            "  outline: 0;\n"
            "  outline-offset: 0;\n}")
            != std::string::npos
        && styles.find(".space-knob:focus-visible + .space-value")
            != std::string::npos
        && styles.find(
            ".go-macro-interaction {\n"
            "  width: 390px;")
            != std::string::npos
        && styles.find("  outline: 0;\n  pointer-events: auto;")
            != std::string::npos
        && styles.find(
            ".go-macro-interaction:focus-visible + .signature-copy "
            ".signature-value::after")
            != std::string::npos
        && ! noFullRingRules.empty()
        && noFullRingRules.find(
            ".glow-knob-control.glow-knob-control--no-full-ring "
            ".glow-knob-face")
            != std::string::npos
        && noFullRingRules.find("border-color: transparent")
            != std::string::npos
        && noFullRingRules.find("border-color: rgba(") == std::string::npos
        && noFullRingRules.find("\n    0 0 ") == std::string::npos
        && glowKnob.find("const GLOW_KNOB_ARC_PATH_PERCENT = 75")
            != std::string::npos
        && glowKnob.find("strokeDasharray={progressDasharray}")
            != std::string::npos
        && premiumKnob.find("<GlowKnobSurface value={progress} />")
            != std::string::npos
        && gesture.find(
            "\"stroke-dasharray\",\n    visual.progressDasharray")
            != std::string::npos;
}

bool verifyFrontendPreviewContract(
    juce::AudioProcessorValueTreeState& apvts)
{
    const auto schema = readSource("WebUI/src/ui2/UI2ParameterSchema.ts");
    const auto store = readSource("WebUI/src/ui2/UI2ParameterStore.ts");
    const std::regex entryPattern(
        R"(^  ([A-Z0-9_]+): (?:definition|routingDefinition)\(\{)",
        std::regex::ECMAScript | std::regex::multiline);
    std::vector<std::pair<std::string, std::size_t>> entries;
    for (auto iterator = std::sregex_iterator(
             schema.begin(), schema.end(), entryPattern);
         iterator != std::sregex_iterator();
         ++iterator)
        entries.emplace_back((*iterator)[1].str(),
                             static_cast<std::size_t>((*iterator).position()));

    if (entries.size() != 63)
        return false;

    auto pass = true;
    for (std::size_t i = 0; i < entries.size(); ++i)
    {
        const auto& [id, start] = entries[i];
        const auto end = i + 1 < entries.size()
            ? entries[i + 1].second : schema.size();
        const auto block = schema.substr(start, end - start);
        auto* parameter = apvts.getParameter(id);
        if (parameter == nullptr)
        {
            pass = false;
            continue;
        }

        const auto number = [&block] (const char* field)
            -> std::optional<double>
        {
            std::smatch match;
            const std::regex pattern(
                std::string("\\b") + field
                + R"(\s*:\s*([-+]?[0-9]*\.?[0-9]+(?:[eE][-+]?[0-9]+)?))");
            if (! std::regex_search(block, match, pattern))
                return std::nullopt;
            return std::stod(match[1].str());
        };
        const auto stringValue = [&block] (const char* field)
            -> std::optional<std::string>
        {
            std::smatch match;
            const std::regex pattern(
                std::string("\\b") + field
                + R"regex(\s*:\s*"([^"]+)")regex");
            if (! std::regex_search(block, match, pattern))
                return std::nullopt;
            return match[1].str();
        };

        const auto min = number("min");
        const auto max = number("max");
        const auto defaultValue = number("defaultValue");
        const auto type = stringValue("type");
        const auto& range = parameter->getNormalisableRange();
        const auto tolerance = static_cast<double>(toleranceFor(*parameter));
        pass = pass
            && min.has_value()
            && max.has_value()
            && defaultValue.has_value()
            && type.has_value()
            && std::abs(*min - range.start) <= tolerance
            && std::abs(*max - range.end) <= tolerance
            && std::abs(*defaultValue
                        - parameter->convertFrom0to1(
                            parameter->getDefaultValue())) <= tolerance
            && *type == parameterType(*parameter);

        std::smatch previewMatch;
        const std::regex previewPattern(
            std::string("\\n\\s*") + id
            + R"(\s*:\s*([-+]?[0-9]*\.?[0-9]+(?:[eE][-+]?[0-9]+)?),)");
        if (! std::regex_search(store, previewMatch, previewPattern))
        {
            pass = false;
            continue;
        }
        const auto previewNormalised = std::stod(previewMatch[1].str());
        pass = pass
            && std::abs(previewNormalised - parameter->getDefaultValue())
                <= 0.000001;
    }
    return pass;
}

juce::var buildNativeSnapshotForBrowserProbe(
    SuperVoxAudioProcessor& processor)
{
    auto& apvts = processor.getApvts();
    auto values = std::make_unique<juce::DynamicObject>();
    auto normalisedValues = std::make_unique<juce::DynamicObject>();
    auto texts = std::make_unique<juce::DynamicObject>();
    auto metadata = std::make_unique<juce::DynamicObject>();
    auto choices = std::make_unique<juce::DynamicObject>();

    for (auto* rawParameter : processor.getParameters())
    {
        auto* parameter = dynamic_cast<juce::RangedAudioParameter*>(rawParameter);
        if (parameter == nullptr)
            continue;
        const auto id = parameter->getParameterID();
        const auto* rawValue = apvts.getRawParameterValue(id);
        if (rawValue == nullptr)
            continue;

        const auto plain = rawValue->load(std::memory_order_relaxed);
        const auto normalised = parameter->convertTo0to1(plain);
        const auto identifier = juce::Identifier(id);
        values->setProperty(identifier, plain);
        normalisedValues->setProperty(identifier, normalised);
        texts->setProperty(identifier, parameter->getText(normalised, 128));

        const auto& range = parameter->getNormalisableRange();
        const auto valueStrings = parameter->getAllValueStrings();
        juce::Array<juce::var> nativeChoices;
        for (int index = 0; index < valueStrings.size(); ++index)
        {
            auto choice = std::make_unique<juce::DynamicObject>();
            choice->setProperty("value", index);
            choice->setProperty(
                "normalizedValue",
                parameter->convertTo0to1(static_cast<float>(index)));
            choice->setProperty("label", valueStrings[index]);
            nativeChoices.add(juce::var(choice.release()));
        }
        if (! nativeChoices.isEmpty())
            choices->setProperty(identifier, nativeChoices);

        auto parameterMetadata = std::make_unique<juce::DynamicObject>();
        parameterMetadata->setProperty("parameterId", id);
        parameterMetadata->setProperty("name", parameter->getName(128));
        parameterMetadata->setProperty(
            "type", juce::String(parameterType(*parameter)));
        parameterMetadata->setProperty("min", range.start);
        parameterMetadata->setProperty("max", range.end);
        parameterMetadata->setProperty("interval", range.interval);
        parameterMetadata->setProperty("skew", range.skew);
        parameterMetadata->setProperty(
            "defaultValue",
            parameter->convertFrom0to1(parameter->getDefaultValue()));
        parameterMetadata->setProperty(
            "defaultNormalizedValue",
            parameter->getDefaultValue());
        parameterMetadata->setProperty("unit", parameter->getLabel());
        parameterMetadata->setProperty("choiceCount", valueStrings.size());
        parameterMetadata->setProperty("automatable", parameter->isAutomatable());
        parameterMetadata->setProperty("discrete", parameter->isDiscrete());
        parameterMetadata->setProperty("numSteps", parameter->getNumSteps());
        metadata->setProperty(identifier, juce::var(parameterMetadata.release()));
    }

    juce::Array<juce::var> routingOrder;
    for (const auto* id : routeIds)
        routingOrder.add(static_cast<int>(plainValue(apvts, id) + 0.5f));
    const auto mic = plainValue(apvts, supervox::params::TUBE_MOD1) >= 0.5f;
    const auto crush = plainValue(apvts, supervox::params::TUBE_MOD2) >= 0.5f;

    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("schemaVersion", 2);
    root->setProperty("source", "apvts");
    root->setProperty("revision", 1);
    root->setProperty("mode", "streamer");
    root->setProperty("presetId", "");
    root->setProperty("values", juce::var(values.release()));
    root->setProperty("normalizedValues", juce::var(normalisedValues.release()));
    root->setProperty("texts", juce::var(texts.release()));
    root->setProperty("metadata", juce::var(metadata.release()));
    root->setProperty("choices", juce::var(choices.release()));
    root->setProperty("hostBypassed", false);
    root->setProperty("canUndo", false);
    root->setProperty("canRedo", false);
    root->setProperty(
        "tubeMode",
        mic == crush ? (mic ? "invalid" : "off") : (mic ? "tubeMic" : "tubeCrush"));
    root->setProperty("routingOrder", routingOrder);
    return juce::var(root.release());
}

void dumpContractTsv(juce::AudioProcessorValueTreeState& apvts)
{
    std::cout << "parameter_id\ttype\tmin\tmax\tinterval\tskew\tdefault"
                 "\tdefault_normalized\tunit\tchoices\tnative_name"
                 "\tautomatable\tdiscrete\tnum_steps\n";
    std::cout << std::setprecision(9);
    for (const auto* id : auditedIds())
    {
        const auto* parameter = apvts.getParameter(id);
        if (parameter == nullptr)
            continue;
        const auto& range = parameter->getNormalisableRange();
        std::ostringstream choiceText;
        for (const auto& choice : parameter->getAllValueStrings())
        {
            if (choiceText.tellp() > 0)
                choiceText << " | ";
            choiceText << choice.toStdString();
        }
        std::cout << id
                  << '\t' << parameterType(*parameter)
                  << '\t' << range.start
                  << '\t' << range.end
                  << '\t' << range.interval
                  << '\t' << range.skew
                  << '\t' << parameter->convertFrom0to1(
                      parameter->getDefaultValue())
                  << '\t' << parameter->getDefaultValue()
                  << '\t' << parameter->getLabel().toStdString()
                  << '\t' << choiceText.str()
                  << '\t' << parameter->getName(128).toStdString()
                  << '\t' << parameter->isAutomatable()
                  << '\t' << parameter->isDiscrete()
                  << '\t' << parameter->getNumSteps()
                  << '\n';
    }
}
}

int main(int argc, char** argv)
{
    SuperVoxAudioProcessor processor;
    auto& apvts = processor.getApvts();
    const auto ids = auditedIds();

    if (argc == 2 && std::string(argv[1]) == "--dump-defaults")
    {
        std::cout << std::fixed << std::setprecision(9);
        for (auto* rawParameter : processor.getParameters())
        {
            auto* parameter = dynamic_cast<juce::RangedAudioParameter*>(rawParameter);
            if (parameter == nullptr)
                continue;
            std::cout << parameter->getParameterID().toStdString()
                      << '=' << parameter->getDefaultValue() << '\n';
        }
        return 0;
    }
    if (argc == 2 && std::string(argv[1]) == "--dump-ui2-snapshot-json")
    {
        std::cout << juce::JSON::toString(
            buildNativeSnapshotForBrowserProbe(processor), false)
                  << '\n';
        return 0;
    }
    if (argc == 2 && std::string(argv[1]) == "--dump-contract-tsv")
    {
        dumpContractTsv(apvts);
        return 0;
    }

    const auto uniqueIdsPass =
        std::vector<std::string>(ids.begin(), ids.end()).size() == 58
        && [&]
        {
            std::vector<std::string> unique(ids.begin(), ids.end());
            std::sort(unique.begin(), unique.end());
            return std::adjacent_find(unique.begin(), unique.end()) == unique.end();
        }();
    const auto allIdsExistPass = std::all_of(
        ids.begin(), ids.end(), [&] (const char* id)
        {
            const auto* parameter = apvts.getParameter(id);
            return parameter != nullptr && parameter->isAutomatable();
        });
    const auto typePass = verifyParameterTypes(apvts);
    const auto normalisationPass = verifyNormalisation(apvts);

    const auto canonical = buildCanonicalContract(apvts, ids);
    const auto contractHashHex = fnv1a64(canonical);
    const auto contractHashPass =
        contractHashHex == expectedParameterContractFnv1a64;

    const auto presetPass = verifyFactoryPresets(processor);
    const auto authorizedPresetPass = verifyAuthorizedStreamerPresetUpdates();
    const auto stateRestorePass = verifyStateRestore(processor);
    const auto routingPass = verifyRoutingContract();
    const auto tubePass = verifyTubeContract();
    const auto gestureSequencePass = verifyGestureSequence();
    const auto latestGestureValuePass = verifyLatestGestureValueBuffer();
    const auto tapTempoAlgorithmPass = verifyTapTempoAlgorithm();
    const auto tempoResolverPass = verifyTempoResolverAndStateContract();
    const auto sourceContractPass = verifySourceContract();
    const auto spaceKnobVisualContractPass = verifySpaceKnobVisualContract();
    const auto frontendPreviewPass = verifyFrontendPreviewContract(apvts);

    const auto pass = uniqueIdsPass
        && allIdsExistPass
        && typePass
        && normalisationPass
        && contractHashPass
        && presetPass
        && authorizedPresetPass
        && stateRestorePass
        && routingPass
        && tubePass
        && gestureSequencePass
        && latestGestureValuePass
        && tapTempoAlgorithmPass
        && tempoResolverPass
        && sourceContractPass
        && spaceKnobVisualContractPass
        && frontendPreviewPass;

    std::cout << "ui2_audited_parameter_count=" << ids.size() << '\n'
              << "ui2_visible_knob_count=" << knobIds.size() << '\n'
              << "ui2_unique_ids_pass=" << uniqueIdsPass << '\n'
              << "ui2_all_ids_exist_automatable_pass=" << allIdsExistPass << '\n'
              << "ui2_parameter_type_pass=" << typePass << '\n'
              << "ui2_native_normalisation_pass=" << normalisationPass << '\n'
              << "ui2_parameter_contract_fnv1a64=" << contractHashHex << '\n'
              << "ui2_parameter_contract_hash_pass=" << contractHashPass << '\n'
              << "ui2_factory_15_preset_pass=" << presetPass << '\n'
              << "ui2_authorized_streamer_preset_update_pass="
              << authorizedPresetPass << '\n'
              << "ui2_state_restore_pass=" << stateRestorePass << '\n'
              << "ui2_routing_120_permutations_pass=" << routingPass << '\n'
              << "ui2_tube_pair_pass=" << tubePass << '\n'
              << "ui2_gesture_sequence_pass=" << gestureSequencePass << '\n'
              << "ui2_latest_gesture_value_pass="
              << latestGestureValuePass << '\n'
              << "ui2_tap_tempo_original_algorithm_pass="
              << tapTempoAlgorithmPass << '\n'
              << "ui2_tempo_resolver_state_contract_pass="
              << tempoResolverPass << '\n'
              << "ui2_source_contract_pass=" << sourceContractPass << '\n'
              << "space_knob_no_full_ring_contract_pass="
              << spaceKnobVisualContractPass << '\n'
              << "ui2_frontend_preview_native_default_pass="
              << frontendPreviewPass << '\n'
              << "SUPERVOX_UI2_STAGE3_BRIDGE_CONTRACT="
              << (pass ? "PASS" : "FAIL") << '\n';
    return pass ? 0 : 1;
}
