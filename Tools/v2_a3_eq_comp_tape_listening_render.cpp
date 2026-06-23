#include "DSP/SuperDSPBase.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace
{
constexpr double targetSampleRate = 48000.0;
constexpr int channels = 2;
constexpr int blockSize = 128;
constexpr double maxRenderSeconds = 45.0;

juce::AudioBuffer<float> loadAudio(const std::filesystem::path& path,
                                   juce::AudioFormatManager& formatManager)
{
    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(juce::File(path.string())));
    if (reader == nullptr)
    {
        std::cerr << "failed_to_read=" << path << "\n";
        return {};
    }

    if (std::abs(reader->sampleRate - targetSampleRate) > 1.0)
    {
        std::cerr << "skip_non_48k=" << path << " sample_rate=" << reader->sampleRate << "\n";
        return {};
    }

    const auto wantedSamples = static_cast<juce::int64>(targetSampleRate * maxRenderSeconds);
    const auto readSamples = static_cast<int>(juce::jmin<juce::int64>(reader->lengthInSamples, wantedSamples));
    juce::AudioBuffer<float> source(static_cast<int>(reader->numChannels), readSamples);
    source.clear();
    reader->read(&source, 0, readSamples, 0, true, true);

    juce::AudioBuffer<float> input(channels, readSamples);
    input.clear();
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

bool writeAudio(const std::filesystem::path& path,
                const juce::AudioBuffer<float>& audio,
                juce::AudioFormatManager& formatManager)
{
    auto* format = formatManager.findFormatForFileExtension("wav");
    if (format == nullptr)
        return false;

    juce::File(path.string()).deleteFile();
    std::unique_ptr<juce::FileOutputStream> stream(juce::File(path.string()).createOutputStream());
    if (stream == nullptr)
        return false;

    std::unique_ptr<juce::AudioFormatWriter> writer(format->createWriterFor(stream.get(),
                                                                            targetSampleRate,
                                                                            static_cast<unsigned int>(audio.getNumChannels()),
                                                                            24,
                                                                            {},
                                                                            0));
    if (writer == nullptr)
        return false;

    stream.release();
    return writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
}

double rms(const juce::AudioBuffer<float>& audio)
{
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < audio.getNumChannels(); ++channel)
    {
        for (int sample = 0; sample < audio.getNumSamples(); ++sample)
        {
            const auto value = static_cast<double>(audio.getSample(channel, sample));
            sum += value * value;
            ++count;
        }
    }
    return std::sqrt(sum / static_cast<double>(std::max(1, count)));
}

void levelMatchTo(const juce::AudioBuffer<float>& reference, juce::AudioBuffer<float>& target)
{
    const auto refRms = rms(reference);
    const auto targetRms = rms(target);
    if (refRms <= 1.0e-9 || targetRms <= 1.0e-9)
        return;

    const auto gain = static_cast<float>(juce::jlimit(std::pow(10.0, -6.0 / 20.0),
                                                      std::pow(10.0, 6.0 / 20.0),
                                                      refRms / targetRms));
    target.applyGain(gain);
}

supervox::dsp::RealtimeState baseState()
{
    supervox::dsp::RealtimeState state;
    state.goAmount = 1.0f;
    state.eqEnable = false;
    state.compEnable = false;
    state.airExciterEnable = false;
    state.smartEqMix = 0.0f;
    state.crushAmount = 0.0f;
    state.colorDrive = 0.0f;
    state.parallelCompAmount = 0.0f;
    state.widenerAmount = 0.0f;
    state.spaceAmount = 0.0f;
    state.reverbMix = 0.0f;
    state.delayAmount = 0.0f;
    state.delayFeedback = 0.0f;
    state.tubeMod1 = false;
    state.tubeMod2 = false;
    return state;
}

supervox::dsp::RealtimeState variantState(const std::string& label)
{
    auto state = baseState();
    if (label == "A3_EQ_ONLY" || label == "A3_ALL_THREE")
    {
        state.eqEnable = true;
        state.eqSmart = true;
    }
    if (label == "A3_COMP_ONLY" || label == "A3_ALL_THREE")
    {
        state.compEnable = true;
        state.compSmart = true;
    }
    if (label == "A3_TAPE_ONLY" || label == "A3_ALL_THREE")
        state.colorDrive = 0.62f;

    return state;
}

juce::AudioBuffer<float> renderDsp(const juce::AudioBuffer<float>& input,
                                   const supervox::dsp::RealtimeState& state)
{
    supervox::dsp::SuperDSPBase dsp;
    juce::dsp::ProcessSpec spec { targetSampleRate, static_cast<juce::uint32>(blockSize), channels };
    dsp.prepare(spec);
    dsp.reset();

    juce::AudioBuffer<float> output(channels, input.getNumSamples());
    juce::AudioBuffer<float> block(channels, blockSize);
    output.clear();
    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = juce::jmin(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);
        dsp.process(block, state);
        for (int channel = 0; channel < channels; ++channel)
            output.copyFrom(channel, pos, block, channel, 0, n);
    }
    return output;
}

std::string stemString(const std::filesystem::path& path)
{
    auto stem = path.stem().string();
    for (auto& c : stem)
        if (! std::isalnum(static_cast<unsigned char>(c)))
            c = '_';
    return stem;
}

void writeReadme(const std::filesystem::path& outputDir)
{
    std::ofstream os(outputDir / "README_LISTENING.md");
    os << "# Super Vox V2 A3 EQ / Comp / Tape Listening Package\n\n"
       << "Rendered variants:\n\n"
       << "- `BASELINE_TARGET_MODULES_OFF`: target A3 modules off; no AI/Air/Space/parallel processing.\n"
       << "- `A3_EQ_ONLY`: Main EQ enabled only.\n"
       << "- `A3_COMP_ONLY`: Main Compressor enabled only.\n"
       << "- `A3_TAPE_ONLY`: Tape enabled only.\n"
       << "- `A3_ALL_THREE`: Main EQ + Main Compressor + Tape enabled.\n\n"
       << "Renders are RMS level matched to the baseline within a +/-6 dB clamp for easier A/B.\n"
       << "No final listening approval is claimed; user listening is still required.\n";
}
} // namespace

int main(int argc, char** argv)
{
    const std::filesystem::path inputDir = argc > 1 ? argv[1] : "Tests/V2_A2B_UserAudio/Input";
    const std::filesystem::path outputDir = argc > 2 ? argv[2] : "Tests/V2_A3_EQ_COMP_TAPE_UserAudio/Listening_Package/Rendered";
    std::filesystem::create_directories(outputDir);
    writeReadme(outputDir.parent_path());

    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    std::vector<std::filesystem::path> inputs;
    for (const auto& entry : std::filesystem::directory_iterator(inputDir))
        if (entry.is_regular_file() && entry.path().extension() == ".wav")
            inputs.push_back(entry.path());
    std::sort(inputs.begin(), inputs.end());

    if (inputs.empty())
    {
        std::cerr << "no_inputs=" << inputDir << "\n";
        return 1;
    }

    const std::array<std::string, 4> variants { "A3_EQ_ONLY", "A3_COMP_ONLY", "A3_TAPE_ONLY", "A3_ALL_THREE" };
    std::ofstream manifest(outputDir.parent_path() / "render_manifest.json");
    manifest << "{\n  \"input_dir\":\"" << inputDir.string() << "\",\n  \"renders\":[\n";
    bool firstRender = true;

    for (const auto& inputPath : inputs)
    {
        const auto input = loadAudio(inputPath, formatManager);
        if (input.getNumSamples() <= 0)
            continue;

        const auto stem = stemString(inputPath);
        const auto baseline = renderDsp(input, baseState());
        const auto baselineName = stem + "__BASELINE_TARGET_MODULES_OFF.wav";
        writeAudio(outputDir / baselineName, baseline, formatManager);
        manifest << (firstRender ? "" : ",\n") << "    {\"file\":\"Rendered/" << baselineName << "\",\"variant\":\"BASELINE_TARGET_MODULES_OFF\"}";
        firstRender = false;

        for (const auto& variant : variants)
        {
            auto rendered = renderDsp(input, variantState(variant));
            levelMatchTo(baseline, rendered);
            const auto fileName = stem + "__" + variant + ".wav";
            writeAudio(outputDir / fileName, rendered, formatManager);
            manifest << ",\n    {\"file\":\"Rendered/" << fileName << "\",\"variant\":\"" << variant << "\"}";
        }

        std::cout << "rendered=" << stem << "\n";
    }

    manifest << "\n  ]\n}\n";
    std::cout << "output_dir=" << outputDir.parent_path() << "\n";
    return 0;
}
