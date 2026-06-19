#include "Core/SuperVoxPreset.h"
#include "DSP/RealtimeState.h"
#include "DSP/SmartMicLevel.h"
#include "DSP/SuperVoxAudioEngine.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace
{
constexpr double targetSampleRate = 48000.0;
constexpr int blockSize = 512;

using supervox::core::AdvancedParameterSnapshot;
using supervox::dsp::RealtimeState;
using supervox::dsp::SuperVoxAudioEngine;

std::string escape(const std::string& text)
{
    std::string out;
    out.reserve(text.size());
    for (auto c : text)
        out += c == '"' || c == '\\' ? std::string("\\") + c : std::string(1, c);
    return out;
}

std::filesystem::path firstManifestPath()
{
    if (const auto* manualInput = std::getenv("SUPERVOX_RENDER_INPUT"))
    {
        const auto path = std::filesystem::path(manualInput);
        if (std::filesystem::exists(path))
            return path;
    }

    const auto manifest = std::filesystem::path("Docs/Phase4/VocalTests/Input/manifest.json");
    std::ifstream in(manifest);
    if (! in)
        return {};

    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    auto key = text.find("\":");
    while (key != std::string::npos)
    {
        auto quote = text.find('"', key + 2);
        if (quote == std::string::npos)
            return {};
        auto end = text.find('"', quote + 1);
        if (end == std::string::npos)
            return {};
        auto path = std::filesystem::path(text.substr(quote + 1, end - quote - 1));
        if (std::filesystem::exists(path))
            return path;
        key = text.find("\":", end + 1);
    }

    return {};
}

juce::AudioBuffer<float> loadAudio(const std::filesystem::path& path, juce::AudioFormatManager& formatManager)
{
    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(juce::File(path.string())));
    if (reader == nullptr)
        return {};

    if (std::abs(reader->sampleRate - targetSampleRate) > 1.0)
    {
        std::cerr << "Input sample rate must be 48 kHz for this render tool: " << reader->sampleRate << "\n";
        return {};
    }

    const auto wantedSamples = static_cast<int>(targetSampleRate * 10.0);
    const auto readSamples = static_cast<int>(juce::jmin<juce::int64>(reader->lengthInSamples, wantedSamples));
    juce::AudioBuffer<float> input(2, readSamples);
    input.clear();

    juce::AudioBuffer<float> source(static_cast<int>(reader->numChannels), readSamples);
    source.clear();
    reader->read(&source, 0, readSamples, 0, true, true);

    for (int sample = 0; sample < readSamples; ++sample)
    {
        const auto mono = source.getNumChannels() > 1
            ? (source.getSample(0, sample) + source.getSample(1, sample)) * 0.5f
            : source.getSample(0, sample);
        input.setSample(0, sample, mono);
        input.setSample(1, sample, mono);
    }

    return input;
}

RealtimeState toRealtimeState(const AdvancedParameterSnapshot& snapshot,
                              supervox::core::Category category,
                              int presetIndex)
{
    RealtimeState state;
    state.goAmount = snapshot.goAmount;
    state.beastMode = snapshot.beastMode;
    state.inputGainDb = snapshot.inputGainDb;
    state.outputGainDb = snapshot.outputGainDb;
    state.smartMicLevelProfile = static_cast<supervox::dsp::SmartMicLevel::Profile>(juce::jlimit(0, 4, snapshot.smartMicLevelProfile));
    state.mode = category == supervox::core::Category::Music
        ? supervox::params::ModeSelect::vocalist
        : supervox::params::ModeSelect::streamer;
    state.presetIndex = presetIndex;
    state.routingOrder = snapshot.routingOrder == 1
        ? supervox::params::RoutingOrder::compEqColor
        : supervox::params::RoutingOrder::eqCompColor;
    state.routeOrder = snapshot.routeOrder;
    state.eqEnable = snapshot.eqEnable;
    state.compEnable = snapshot.compEnable;
    state.compSmart = snapshot.compSmart;
    state.compThresholdDb = snapshot.compThresholdDb;
    state.compRatio = snapshot.compRatio;
    state.compAttackMs = snapshot.compAttackMs;
    state.compReleaseMs = snapshot.compReleaseMs;
    state.compGainDb = snapshot.compGainDb;
    state.eqSmart = snapshot.eqSmart;
    state.eqFrequencyHz = snapshot.eqFocusFrequencyHz;
    state.eqGainDb = snapshot.eqFocusGainDb;
    state.eqFreqHz = snapshot.eqFrequencyHz;
    state.eqGainDbBands = snapshot.eqGainDb;
    state.airExciterEnable = snapshot.airEnable;
    state.airFreqHz = snapshot.airFrequencyHz;
    state.airMix = snapshot.airMix;
    state.smartEqMix = snapshot.smartEqMix;
    state.crushAmount = snapshot.tubeAmount;
    state.colorDrive = snapshot.tapeAmount;
    state.parallelCompAmount = snapshot.parallelCompAmount;
    state.parallelCompAttackMs = snapshot.parallelCompAttackMs;
    state.parallelCompReleaseMs = snapshot.parallelCompReleaseMs;
    state.widenerAmount = snapshot.wideAmount;
    state.wideRate = snapshot.wideRateHz;
    state.spaceAmount = snapshot.spaceAmount;
    state.spaceRouting = snapshot.spaceRouting == 1
        ? supervox::params::SpaceRouting::reverbIntoDelay
        : supervox::params::SpaceRouting::delayIntoReverb;
    state.reverbMix = snapshot.reverbMix;
    state.reverbSmart = snapshot.reverbSmart;
    state.reverbLengthSec = snapshot.reverbLengthSec;
    state.reverbPredelayMs = snapshot.reverbPredelayMs;
    state.reverbHighCutHz = snapshot.reverbHighCutHz;
    state.reverbLowCutHz = snapshot.reverbLowCutHz;
    state.reverbDampHighHz = snapshot.reverbDampHighHz;
    state.reverbDampLowHz = snapshot.reverbDampLowHz;
    state.delayAmount = snapshot.delayMix;
    state.delaySmart = snapshot.delaySmart;
    state.delayBpmSync = snapshot.delayBpmSync;
    state.delayMode = static_cast<supervox::params::DelayMode>(juce::jlimit(0, 2, snapshot.delayMode));
    state.delayLeftMs = snapshot.delayLeftMs;
    state.delayRightMs = snapshot.delayRightMs;
    state.delayLeftDivision = static_cast<supervox::params::DelayDivision>(juce::jlimit(0, 6, snapshot.delayLeftDivision));
    state.delayRightDivision = static_cast<supervox::params::DelayDivision>(juce::jlimit(0, 6, snapshot.delayRightDivision));
    state.delayFeedback = snapshot.delayFeedback;
    state.tubeMod1 = ! snapshot.tubeCrushMode;
    state.tubeMod2 = snapshot.tubeCrushMode;
    return state;
}

juce::AudioBuffer<float> render(const juce::AudioBuffer<float>& input, RealtimeState state)
{
    juce::dsp::ProcessSpec spec { targetSampleRate, static_cast<juce::uint32>(blockSize), 2 };
    supervox::dsp::SmartMicLevel smartMicLevel;
    SuperVoxAudioEngine engine;
    smartMicLevel.prepare(targetSampleRate, blockSize, 2);
    engine.prepare(spec);
    smartMicLevel.reset();
    engine.reset();

    juce::AudioBuffer<float> output(2, input.getNumSamples());
    output.clear();
    juce::AudioBuffer<float> block(2, blockSize);

    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = juce::jmin(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < 2; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);
        smartMicLevel.process(block, 2, state.smartMicLevelProfile);
        engine.process(block, state);
        for (int channel = 0; channel < 2; ++channel)
            output.copyFrom(channel, pos, block, channel, 0, n);
    }

    return output;
}

bool writeWav(const std::filesystem::path& path, const juce::AudioBuffer<float>& audio, juce::AudioFormatManager& formatManager)
{
    juce::File file(path.string());
    file.deleteFile();
    std::unique_ptr<juce::FileOutputStream> stream(file.createOutputStream());
    if (stream == nullptr)
        return false;

    auto* wav = formatManager.findFormatForFileExtension("wav");
    if (wav == nullptr)
        return false;

    std::unique_ptr<juce::AudioFormatWriter> writer(wav->createWriterFor(stream.get(), targetSampleRate, 2, 24, {}, 0));
    if (writer == nullptr)
        return false;

    stream.release();
    return writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
}

std::string fileNameForPreset(const char* id)
{
    auto name = std::string(id);
    const auto streamerPrefix = std::string("streamer_");
    const auto musicPrefix = std::string("music_");
    if (name.rfind(streamerPrefix, 0) == 0)
        name.erase(0, streamerPrefix.size());
    else if (name.rfind(musicPrefix, 0) == 0)
        name.erase(0, musicPrefix.size());
    return name + ".wav";
}
} // namespace

int main()
{
    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    const auto inputPath = firstManifestPath();
    if (inputPath.empty())
    {
        std::cerr << "No usable input file found in manifest.\n";
        return 1;
    }

    const auto input = loadAudio(inputPath, formatManager);
    if (input.getNumSamples() <= 0)
        return 1;

    auto outDir = std::filesystem::path("Docs/Phase4/FactoryPresets/Renders");
    if (const auto* manualOutput = std::getenv("SUPERVOX_RENDER_OUTPUT_DIR"))
        outDir = std::filesystem::path(manualOutput);
    std::filesystem::create_directories(outDir);

    std::vector<std::filesystem::path> renderedFiles;
    for (const auto& folder : supervox::core::kPresetFolders)
    {
        for (std::size_t i = 0; i < folder.presetCount; ++i)
        {
            const auto& preset = folder.presets[i];
            const auto state = toRealtimeState(preset.parameters, preset.category, static_cast<int>(i));
            const auto output = render(input, state);
            const auto file = outDir / fileNameForPreset(preset.id);
            if (! writeWav(file, output, formatManager))
            {
                std::cerr << "Failed writing " << file << "\n";
                return 1;
            }
            renderedFiles.push_back(file);
        }
    }

    std::ofstream manifest(outDir / "render_manifest.json");
    manifest << "{\n  \"source\":\"" << escape(inputPath.string()) << "\",\n  \"sample_rate\":" << targetSampleRate << ",\n  \"files\":[\n";
    for (std::size_t i = 0; i < renderedFiles.size(); ++i)
        manifest << "    \"" << escape(renderedFiles[i].string()) << "\"" << (i + 1 < renderedFiles.size() ? "," : "") << "\n";
    manifest << "  ]\n}\n";

    std::cout << "Wrote " << renderedFiles.size() << " factory preset renders to " << outDir << "\n";
    return renderedFiles.size() == 14 ? 0 : 1;
}
