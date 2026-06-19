#include "DSP/SuperVoxAudioEngine.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <array>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace
{
constexpr double targetSampleRate = 48000.0;
constexpr int blockSize = 512;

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

    const auto wantedSamples = static_cast<int>(targetSampleRate * 10.0);
    const auto readSamples = static_cast<int>(juce::jmin<juce::int64>(reader->lengthInSamples, wantedSamples));
    juce::AudioBuffer<float> input(2, readSamples);
    input.clear();

    juce::AudioBuffer<float> source(static_cast<int>(reader->numChannels), readSamples);
    source.clear();
    reader->read(&source, 0, readSamples, 0, true, true);

    if (std::abs(reader->sampleRate - targetSampleRate) > 1.0)
    {
        // These renders are listening references only. Keep the tool simple and explicit
        // rather than hiding a resampler in the measurement path.
        std::cerr << "Input sample rate must be 48 kHz for this render tool: " << reader->sampleRate << "\n";
        return {};
    }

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

juce::AudioBuffer<float> render(const juce::AudioBuffer<float>& input, RealtimeState state)
{
    juce::dsp::ProcessSpec spec { targetSampleRate, static_cast<juce::uint32>(blockSize), 2 };
    SuperVoxAudioEngine engine;
    engine.prepare(spec);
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

RealtimeState processedBase()
{
    RealtimeState s;
    s.goAmount = 0.65f;
    return s;
}

RealtimeState dryState()
{
    RealtimeState s;
    s.goAmount = 0.0f;
    s.eqEnable = false;
    s.compEnable = false;
    s.airExciterEnable = false;
    s.smartEqMix = 0.0f;
    s.colorDrive = 0.0f;
    s.crushAmount = 0.0f;
    s.parallelCompAmount = 0.0f;
    s.widenerAmount = 0.0f;
    s.spaceAmount = 0.0f;
    s.tubeMod1 = false;
    s.tubeMod2 = false;
    return s;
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

    auto outDir = std::filesystem::path("Docs/Phase4/ModuleListening/Renders");
    if (const auto* manualOutput = std::getenv("SUPERVOX_RENDER_OUTPUT_DIR"))
        outDir = std::filesystem::path(manualOutput);
    std::filesystem::create_directories(outDir);

    std::vector<std::pair<std::string, RealtimeState>> states;
    if (std::getenv("SUPERVOX_MANUAL_BLACKBOX") != nullptr)
    {
        states.push_back({ "supervox_after_blackbox_tuned.wav", processedBase() });
        states.push_back({ "supervox_after.wav", processedBase() });
        auto air = processedBase(); air.spaceAmount = 0.0f; air.widenerAmount = 0.0f; states.push_back({ "supervox_after_air_focus.wav", air });
        auto space = processedBase(); space.airExciterEnable = false; states.push_back({ "supervox_after_space_focus.wav", space });
        auto glue = processedBase(); glue.airExciterEnable = false; states.push_back({ "supervox_after_space_glue_focus.wav", glue });
        auto reverbAfter = processedBase(); reverbAfter.spaceAmount = 0.7f; reverbAfter.delayAmount = 0.0f; reverbAfter.reverbMix = 1.0f; states.push_back({ "reverb_only_after.wav", reverbAfter });
        auto delayReverbAfter = processedBase(); delayReverbAfter.spaceAmount = 0.7f; delayReverbAfter.delayAmount = 0.55f; delayReverbAfter.reverbMix = 1.0f; states.push_back({ "delay_reverb_after.wav", delayReverbAfter });
        auto monoSpace = processedBase(); monoSpace.spaceAmount = 0.5f; states.push_back({ "mono_input_space_test.wav", monoSpace });
        auto monoStereoSpace = processedBase(); monoStereoSpace.spaceAmount = 0.7f; states.push_back({ "mono_input_stereo_space_after.wav", monoStereoSpace });
        auto monoReverb = processedBase(); monoReverb.spaceAmount = 0.7f; monoReverb.delayAmount = 0.0f; monoReverb.reverbMix = 1.0f; states.push_back({ "mono_input_reverb_test.wav", monoReverb });
        auto monoDelay = processedBase(); monoDelay.spaceAmount = 0.7f; monoDelay.delayAmount = 0.55f; monoDelay.reverbMix = 0.0f; states.push_back({ "mono_input_delay_test.wav", monoDelay });
        states.push_back({ "mono_fold_down_test.wav", processedBase() });
        states.push_back({ "mono_fold_down_after.wav", processedBase() });
    }
    else
    {
    states.push_back({ "00_dry_minimal.wav", dryState() });
    for (auto go : { 0.0f, 0.5f, 1.0f })
    {
        auto s = processedBase();
        s.goAmount = go;
        states.push_back({ "go_" + std::to_string(static_cast<int>(go * 100.0f)) + ".wav", s });
    }
    auto aiOff = processedBase(); aiOff.beastMode = true; states.push_back({ "ai_bypass_beast.wav", aiOff });
    auto aiOn = processedBase(); aiOn.beastMode = false; states.push_back({ "ai_on_full.wav", aiOn });
    for (auto space : { 0.0f, 0.5f, 1.0f })
    {
        auto s = processedBase();
        s.spaceAmount = space;
        states.push_back({ "space_" + std::to_string(static_cast<int>(space * 100.0f)) + ".wav", s });
    }
    auto delayOnly = processedBase(); delayOnly.spaceAmount = 0.7f; delayOnly.reverbMix = 0.0f; delayOnly.delayAmount = 0.55f; states.push_back({ "delay_only.wav", delayOnly });
    auto reverbOnly = processedBase(); reverbOnly.spaceAmount = 0.7f; reverbOnly.delayAmount = 0.0f; reverbOnly.reverbMix = 1.0f; states.push_back({ "reverb_only.wav", reverbOnly });
    }

    for (const auto& [name, state] : states)
    {
        const auto rendered = render(input, state);
        if (! writeWav(outDir / name, rendered, formatManager))
        {
            std::cerr << "Failed writing " << name << "\n";
            return 1;
        }
    }

    std::ofstream manifest(outDir / "render_manifest.json");
    manifest << "{\n  \"source\":\"" << escape(inputPath.string()) << "\",\n  \"sample_rate\":" << targetSampleRate << ",\n  \"files\":[\n";
    for (std::size_t i = 0; i < states.size(); ++i)
        manifest << "    \"" << escape((outDir / states[i].first).string()) << "\"" << (i + 1 < states.size() ? "," : "") << "\n";
    manifest << "  ]\n}\n";

    std::cout << "Wrote module listening renders to " << outDir << "\n";
    return 0;
}
