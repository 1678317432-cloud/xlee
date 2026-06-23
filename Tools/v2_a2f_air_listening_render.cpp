#include "AI/AiFrontend.h"
#include "DSP/SuperDSPBase.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <filesystem>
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

supervox::dsp::RealtimeState makeAirState(float airMix)
{
    supervox::dsp::RealtimeState state;
    state.goAmount = 1.0f;
    state.eqEnable = false;
    state.compEnable = false;
    state.airExciterEnable = true;
    state.airFreqHz = 11000.0f;
    state.airMix = juce::jlimit(0.0f, 1.0f, airMix);
    state.smartEqMix = 0.0f;
    state.crushAmount = 0.0f;
    state.colorDrive = 0.0f;
    state.parallelCompAmount = 0.0f;
    state.widenerAmount = 0.0f;
    state.spaceAmount = 0.0f;
    state.delayAmount = 0.0f;
    state.tubeMod1 = false;
    state.tubeMod2 = false;
    return state;
}

juce::AudioBuffer<float> renderDsp(const juce::AudioBuffer<float>& input, float airMix)
{
    supervox::dsp::SuperDSPBase dsp;
    juce::dsp::ProcessSpec spec { targetSampleRate, static_cast<juce::uint32>(blockSize), channels };
    dsp.prepare(spec);
    dsp.reset();

    auto state = makeAirState(airMix);
    juce::AudioBuffer<float> output(channels, input.getNumSamples());
    output.clear();
    juce::AudioBuffer<float> block(channels, blockSize);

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

juce::AudioBuffer<float> renderAiNatural(const juce::AudioBuffer<float>& input)
{
    supervox::ai::AiFrontend ai;
    ai.prepare(targetSampleRate, blockSize, channels);
    ai.reset();

    juce::AudioBuffer<float> output(channels, input.getNumSamples());
    output.clear();
    juce::AudioBuffer<float> block(channels, blockSize);

    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = juce::jmin(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);

        ai.process(block, false, supervox::ai::CleanupProfile::natural);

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
} // namespace

int main(int argc, char** argv)
{
    const std::filesystem::path inputDir = argc > 1 ? argv[1] : "Tests/V2_A2B_UserAudio/Input";
    const std::filesystem::path outputDir = argc > 2 ? argv[2] : "Tests/V2_A2F_Air_UserAudio/Listening_Package/Rendered";
    std::filesystem::create_directories(outputDir);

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

    const std::array<float, 5> airValues { 0.0f, 0.25f, 0.50f, 0.75f, 1.0f };
    for (const auto& inputPath : inputs)
    {
        const auto input = loadAudio(inputPath, formatManager);
        if (input.getNumSamples() <= 0)
            continue;

        const auto stem = stemString(inputPath);
        writeAudio(outputDir / (stem + "__AI_OFF_RAW.wav"), input, formatManager);

        for (const auto air : airValues)
        {
            const auto rendered = renderDsp(input, air);
            const auto label = static_cast<int>(std::round(air * 100.0f));
            writeAudio(outputDir / (stem + "__A2F_AIR" + std::to_string(label) + ".wav"), rendered, formatManager);
        }

        const auto aiNatural = renderAiNatural(input);
        writeAudio(outputDir / (stem + "__A2F_AI_NATURAL_ONLY.wav"), aiNatural, formatManager);
        writeAudio(outputDir / (stem + "__A2F_AI_NATURAL_AIR100.wav"), renderDsp(aiNatural, 1.0f), formatManager);
        std::cout << "rendered=" << stem << "\n";
    }

    std::cout << "output_dir=" << outputDir << "\n";
    return 0;
}
