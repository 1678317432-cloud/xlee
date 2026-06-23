#include "AI/AiFrontend.h"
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
constexpr double sampleRate = 48000.0;
constexpr int channels = 2;
constexpr int blockSize = 128;
constexpr double maxRenderSeconds = 30.0;
constexpr double pi = 3.1415926535897932384626433832795;

double dbToGain(double db)
{
    return std::pow(10.0, db / 20.0);
}

double deterministicNoise(int sample)
{
    auto x = static_cast<unsigned int>(sample) * 1664525u + 1013904223u;
    x ^= x >> 13;
    x *= 2246822519u;
    x ^= x >> 15;
    return (static_cast<double>(x & 0xffffu) / 32768.0) - 1.0;
}

double gaussianEnvelope(int sample, int centre, double sigmaSamples)
{
    const auto x = (static_cast<double>(sample) - static_cast<double>(centre)) / sigmaSamples;
    return std::exp(-0.5 * x * x);
}

juce::AudioBuffer<float> makeSibilantTransient()
{
    constexpr int sampleCount = static_cast<int>(2.25 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    const std::array<int, 6> centres {{ 4096, 8192, 12288, 24576, 32768, 49152 }};
    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        auto event = 0.0;
        for (const auto centre : centres)
        {
            const auto env = gaussianEnvelope(sample, centre, 38.0);
            const auto clickGuard = gaussianEnvelope(sample, centre + 12, 8.0);
            event += env * dbToGain(-28.5)
                * (0.82 * std::sin(2.0 * pi * 6450.0 * t)
                   + 0.70 * std::sin(2.0 * pi * 7750.0 * t)
                   + 0.26 * std::sin(2.0 * pi * 11800.0 * t))
                + clickGuard * dbToGain(-39.0) * std::sin(2.0 * pi * 15500.0 * t);
        }

        const auto voice = dbToGain(-35.0)
            * (std::sin(2.0 * pi * 190.0 * t)
               + 0.30 * std::sin(2.0 * pi * 380.0 * t)
               + 0.13 * std::sin(2.0 * pi * 2100.0 * t));
        const auto value = static_cast<float>(voice + event + dbToGain(-72.0) * deterministicNoise(sample + 311));
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }

    return buffer;
}

juce::AudioBuffer<float> makeNonSibilantTransient()
{
    constexpr int sampleCount = static_cast<int>(2.25 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    const std::array<int, 5> centres {{ 4096, 12288, 24576, 32768, 49152 }};
    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        auto event = 0.0;
        for (const auto centre : centres)
        {
            const auto env = gaussianEnvelope(sample, centre, 45.0);
            event += env * dbToGain(-24.5)
                * (0.78 * std::sin(2.0 * pi * 1400.0 * t)
                   + 0.42 * std::sin(2.0 * pi * 2800.0 * t)
                   + 0.16 * std::sin(2.0 * pi * 4300.0 * t)
                   + 0.030 * std::sin(2.0 * pi * 12200.0 * t));
        }

        const auto value = static_cast<float>(event + dbToGain(-78.0) * deterministicNoise(sample + 907));
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }

    return buffer;
}

juce::AudioBuffer<float> makeHighAirBurst()
{
    constexpr int sampleCount = static_cast<int>(2.25 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    const std::array<int, 5> centres {{ 4096, 8192, 16384, 32768, 49152 }};
    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        auto event = 0.0;
        for (const auto centre : centres)
        {
            const auto env = gaussianEnvelope(sample, centre, 42.0);
            event += env * dbToGain(-34.0)
                * (0.58 * std::sin(2.0 * pi * 10400.0 * t)
                   + 0.46 * std::sin(2.0 * pi * 13800.0 * t)
                   + 0.34 * std::sin(2.0 * pi * 16800.0 * t));
        }

        const auto value = static_cast<float>(event + dbToGain(-80.0) * deterministicNoise(sample + 1701));
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }

    return buffer;
}

juce::AudioBuffer<float> loadAudio(const std::filesystem::path& path, juce::AudioFormatManager& formatManager)
{
    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(juce::File(path.string())));
    if (reader == nullptr || std::abs(reader->sampleRate - sampleRate) > 1.0)
        return {};

    const auto wantedSamples = static_cast<juce::int64>(sampleRate * maxRenderSeconds);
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
    std::filesystem::create_directories(path.parent_path());

    auto* format = formatManager.findFormatForFileExtension("wav");
    if (format == nullptr)
        return false;

    juce::File(path.string()).deleteFile();
    std::unique_ptr<juce::FileOutputStream> stream(juce::File(path.string()).createOutputStream());
    if (stream == nullptr)
        return false;

    std::unique_ptr<juce::AudioFormatWriter> writer(format->createWriterFor(stream.get(),
                                                                            sampleRate,
                                                                            static_cast<unsigned int>(audio.getNumChannels()),
                                                                            24,
                                                                            {},
                                                                            0));
    if (writer == nullptr)
        return false;

    stream.release();
    return writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
}

supervox::dsp::RealtimeState airState(float airMix)
{
    supervox::dsp::RealtimeState state;
    state.goAmount = 1.0f;
    state.eqEnable = false;
    state.compEnable = false;
    state.airExciterEnable = airMix > 0.001f;
    state.airFreqHz = 11000.0f;
    state.airMix = juce::jlimit(0.0f, 1.0f, airMix);
    state.smartEqMix = 0.0f;
    state.crushAmount = 0.0f;
    state.colorDrive = 0.0f;
    state.parallelCompAmount = 0.0f;
    state.widenerAmount = 0.0f;
    state.spaceAmount = 0.0f;
    state.reverbMix = 0.0f;
    state.delayAmount = 0.0f;
    state.tubeMod1 = false;
    state.tubeMod2 = false;
    return state;
}

juce::AudioBuffer<float> renderAir(const juce::AudioBuffer<float>& input, float airMix)
{
    supervox::dsp::SuperDSPBase dsp;
    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32>(blockSize), channels };
    dsp.prepare(spec);
    dsp.reset();

    const auto state = airState(airMix);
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

juce::AudioBuffer<float> renderAiNaturalAir100(const juce::AudioBuffer<float>& input)
{
    supervox::ai::AiFrontend ai;
    ai.prepare(sampleRate, blockSize, channels);
    ai.reset();

    juce::AudioBuffer<float> aiOut(channels, input.getNumSamples());
    aiOut.clear();
    juce::AudioBuffer<float> block(channels, blockSize);

    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = juce::jmin(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);

        ai.process(block, false, supervox::ai::CleanupProfile::natural);

        for (int channel = 0; channel < channels; ++channel)
            aiOut.copyFrom(channel, pos, block, channel, 0, n);
    }

    return renderAir(aiOut, 1.0f);
}

std::string stemString(const std::filesystem::path& path)
{
    auto stem = path.stem().string();
    for (auto& c : stem)
        if (! std::isalnum(static_cast<unsigned char>(c)))
            c = '_';
    return stem;
}

void writeVariants(const std::filesystem::path& outputDir,
                   const std::string& stem,
                   const juce::AudioBuffer<float>& input,
                   juce::AudioFormatManager& formatManager)
{
    writeAudio(outputDir / "Rendered" / (stem + "__A2F2_AIR_OFF.wav"), renderAir(input, 0.0f), formatManager);
    writeAudio(outputDir / "Rendered" / (stem + "__A2F2_AIR50.wav"), renderAir(input, 0.50f), formatManager);
    writeAudio(outputDir / "Rendered" / (stem + "__A2F2_AIR100.wav"), renderAir(input, 1.0f), formatManager);
    writeAudio(outputDir / "Rendered" / (stem + "__A2F2_AI_NATURAL_AIR100.wav"), renderAiNaturalAir100(input), formatManager);
}

void copyPreviousReferences(const std::filesystem::path& outputDir)
{
    const std::filesystem::path previous = "Tests/V2_A2F_Air_UserAudio/Listening_Package/Rendered";
    if (! std::filesystem::exists(previous))
        return;

    const auto target = outputDir / "Previous_A2F_Reference";
    std::filesystem::create_directories(target);
    for (const auto& entry : std::filesystem::directory_iterator(previous))
    {
        if (! entry.is_regular_file() || entry.path().extension() != ".wav")
            continue;

        std::filesystem::copy_file(entry.path(),
                                   target / entry.path().filename(),
                                   std::filesystem::copy_options::overwrite_existing);
    }
}

void writeReadme(const std::filesystem::path& outputDir)
{
    std::ofstream readme(outputDir / "README_LISTENING.md");
    readme << "# Super Vox V2 A2-F2 Air Click Listening Package\n\n"
           << "Use this package to check whether the high-frequency click is gone while the A2-F Air tone stays strong.\n\n"
           << "Rendered fixed variants:\n\n"
           << "- `A2F2_AIR_OFF`\n"
           << "- `A2F2_AIR50`\n"
           << "- `A2F2_AIR100`\n"
           << "- `A2F2_AI_NATURAL_AIR100`\n\n"
           << "Synthetic click checks:\n\n"
           << "- `synthetic_sibilant_transient`\n"
           << "- `synthetic_nonsibilant_transient`\n"
           << "- `synthetic_high_air_burst`\n\n"
           << "If present, `Previous_A2F_Reference/` contains the earlier A2-F listening renders for manual A/B only.\n\n"
           << "Checklist:\n\n"
           << "1. Is the high-frequency click gone?\n"
           << "2. Does Air still sound as strong/open as A2-F?\n"
           << "3. Is Air 100 still intense?\n"
           << "4. Does hidden de-ess still catch S/T/SH?\n"
           << "5. Are non-sibilant transients still alive?\n"
           << "6. No new dullness, lisp, pumping, or clamp?\n\n"
           << "No final listening approval is claimed; user listening is required.\n";
}
} // namespace

int main(int argc, char** argv)
{
    const std::filesystem::path inputDir = argc > 1 ? argv[1] : "Tests/V2_A2B_UserAudio/Input";
    const std::filesystem::path outputDir = argc > 2 ? argv[2] : "Tests/V2_A2F2_AirClick_UserAudio/Listening_Package";
    std::filesystem::create_directories(outputDir / "Rendered");

    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    writeVariants(outputDir, "synthetic_sibilant_transient", makeSibilantTransient(), formatManager);
    writeVariants(outputDir, "synthetic_nonsibilant_transient", makeNonSibilantTransient(), formatManager);
    writeVariants(outputDir, "synthetic_high_air_burst", makeHighAirBurst(), formatManager);

    std::vector<std::filesystem::path> inputs;
    if (std::filesystem::exists(inputDir))
        for (const auto& entry : std::filesystem::directory_iterator(inputDir))
            if (entry.is_regular_file() && entry.path().extension() == ".wav")
                inputs.push_back(entry.path());
    std::sort(inputs.begin(), inputs.end());

    for (const auto& inputPath : inputs)
    {
        const auto input = loadAudio(inputPath, formatManager);
        if (input.getNumSamples() <= 0)
            continue;

        const auto stem = stemString(inputPath);
        writeVariants(outputDir, stem, input, formatManager);
        std::cout << "rendered=" << stem << "\n";
    }

    copyPreviousReferences(outputDir);
    writeReadme(outputDir);

    std::cout << "output_dir=\"" << outputDir.string() << "\"\n";
    return 0;
}
