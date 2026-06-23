#include "Core/SpecialFxTypes.h"
#include "DSP/SpecialFxProcessor.h"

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
constexpr double maxRenderSeconds = 35.0;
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

std::string stemString(const std::filesystem::path& path)
{
    auto stem = path.stem().string();
    for (auto& c : stem)
        if (! std::isalnum(static_cast<unsigned char>(c)))
            c = '_';
    return stem;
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

double rms(const juce::AudioBuffer<float>& buffer)
{
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* samples = buffer.getReadPointer(channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            sum += static_cast<double>(samples[sample]) * samples[sample];
            ++count;
        }
    }
    return std::sqrt(sum / static_cast<double>(std::max(1, count)));
}

double peak(const juce::AudioBuffer<float>& buffer)
{
    double value = 0.0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* samples = buffer.getReadPointer(channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            value = std::max(value, static_cast<double>(std::abs(samples[sample])));
    }
    return value;
}

void levelMatchToInput(juce::AudioBuffer<float>& output, const juce::AudioBuffer<float>& input)
{
    const auto inRms = rms(input);
    const auto outRms = rms(output);
    if (inRms <= 1.0e-7 || outRms <= 1.0e-7)
        return;

    auto gain = juce::jlimit(0.65, 1.45, inRms / outRms);
    const auto outPeak = peak(output);
    if (outPeak * gain > 0.94)
        gain = 0.94 / std::max(outPeak, 1.0e-9);

    output.applyGain(static_cast<float>(gain));
}

juce::AudioBuffer<float> renderFx(const juce::AudioBuffer<float>& input,
                                  supervox::core::SpecialFxType type,
                                  bool levelMatch)
{
    supervox::dsp::SpecialFxProcessor fx;
    fx.prepare({ sampleRate, static_cast<juce::uint32>(blockSize), channels });
    fx.reset();

    juce::AudioBuffer<float> output(channels, input.getNumSamples());
    output.makeCopyOf(input);

    for (int pos = 0; pos < output.getNumSamples(); pos += blockSize)
    {
        const auto n = juce::jmin(blockSize, output.getNumSamples() - pos);
        juce::AudioBuffer<float> block(output.getArrayOfWritePointers(), output.getNumChannels(), pos, n);
        fx.process(block, type);
    }

    if (levelMatch)
        levelMatchToInput(output, input);

    return output;
}

juce::AudioBuffer<float> makeSpeechPhrase()
{
    constexpr int sampleCount = static_cast<int>(3.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto syllable = 0.48 + 0.52 * std::max(0.0, std::sin(2.0 * pi * 3.7 * t));
        const auto f0 = 145.0 * (1.0 + 0.025 * std::sin(2.0 * pi * 5.0 * t));
        const auto value = syllable * dbToGain(-21.0)
            * (0.78 * std::sin(2.0 * pi * f0 * t)
               + 0.36 * std::sin(2.0 * pi * f0 * 2.0 * t)
               + 0.18 * std::sin(2.0 * pi * f0 * 3.0 * t)
               + 0.11 * std::sin(2.0 * pi * 1300.0 * t)
               + 0.07 * std::sin(2.0 * pi * 2700.0 * t));

        for (int channel = 0; channel < channels; ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }

    return buffer;
}

juce::AudioBuffer<float> makeSustainedVowel()
{
    constexpr int sampleCount = static_cast<int>(3.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto fadeIn = std::min(1.0, static_cast<double>(sample) / (0.035 * sampleRate));
        const auto value = fadeIn * dbToGain(-20.5)
            * (0.82 * std::sin(2.0 * pi * 180.0 * t)
               + 0.35 * std::sin(2.0 * pi * 360.0 * t)
               + 0.20 * std::sin(2.0 * pi * 540.0 * t)
               + 0.09 * std::sin(2.0 * pi * 1240.0 * t)
               + 0.06 * std::sin(2.0 * pi * 2450.0 * t));
        for (int channel = 0; channel < channels; ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }

    return buffer;
}

juce::AudioBuffer<float> makeSibilantPhrase()
{
    constexpr int sampleCount = static_cast<int>(3.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto burst = (t > 0.55 && t < 1.15) || (t > 1.75 && t < 2.25)
            ? std::sin(pi * std::fmod(t, 0.60) / 0.60)
            : 0.0;
        const auto value = dbToGain(-27.0)
            * (0.46 * std::sin(2.0 * pi * 190.0 * t)
               + burst * (0.64 * std::sin(2.0 * pi * 6300.0 * t)
                          + 0.44 * std::sin(2.0 * pi * 9100.0 * t)
                          + 0.22 * deterministicNoise(sample)));
        for (int channel = 0; channel < channels; ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }

    return buffer;
}

juce::AudioBuffer<float> makeTransientPhrase()
{
    constexpr int sampleCount = static_cast<int>(3.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        auto value = 0.0;
        for (int event = 0; event < 6; ++event)
        {
            const auto start = static_cast<int>(0.35 * sampleRate) + event * static_cast<int>(0.38 * sampleRate);
            const auto n = sample - start;
            if (n >= 0 && n < 140)
                value += std::exp(-static_cast<double>(n) / 18.0)
                    * std::sin(2.0 * pi * 2400.0 * static_cast<double>(n) / sampleRate) * dbToGain(-18.0);
        }

        for (int channel = 0; channel < channels; ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }

    return buffer;
}

void renderSet(const std::string& stem,
               const juce::AudioBuffer<float>& input,
               const std::filesystem::path& outputDir,
               juce::AudioFormatManager& formatManager)
{
    writeAudio(outputDir / (stem + "__00_dry_or_current_baseline.wav"), input, formatManager);
    writeAudio(outputDir / (stem + "__01_telephone.wav"), renderFx(input, supervox::core::SpecialFxType::telephone, true), formatManager);
    writeAudio(outputDir / (stem + "__02_electric.wav"), renderFx(input, supervox::core::SpecialFxType::electric, true), formatManager);
    writeAudio(outputDir / (stem + "__03_minion.wav"), renderFx(input, supervox::core::SpecialFxType::minion, true), formatManager);
    writeAudio(outputDir / (stem + "__04_monster.wav"), renderFx(input, supervox::core::SpecialFxType::monster, true), formatManager);
    writeAudio(outputDir / (stem + "__05_robot.wav"), renderFx(input, supervox::core::SpecialFxType::robot, true), formatManager);
}
} // namespace

int main(int argc, char** argv)
{
    const std::filesystem::path inputDir = argc > 1 ? argv[1] : "Tests/V2_A2B_UserAudio/Input";
    const std::filesystem::path packageDir = argc > 2 ? argv[2] : "Tests/V2_A4_SpecialFX_UserAudio/Listening_Package";
    const auto renderedDir = packageDir / "Rendered";
    const auto diagnosticDir = packageDir / "Diagnostics";
    std::filesystem::create_directories(renderedDir);
    std::filesystem::create_directories(diagnosticDir);

    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    std::vector<std::filesystem::path> inputs;
    if (std::filesystem::exists(inputDir))
    {
        for (const auto& entry : std::filesystem::directory_iterator(inputDir))
            if (entry.is_regular_file() && entry.path().extension() == ".wav")
                inputs.push_back(entry.path());
        std::sort(inputs.begin(), inputs.end());
    }

    for (const auto& inputPath : inputs)
    {
        const auto input = loadAudio(inputPath, formatManager);
        if (input.getNumSamples() <= 0)
            continue;

        const auto stem = stemString(inputPath);
        renderSet(stem, input, renderedDir, formatManager);
        std::cout << "rendered=" << stem << "\n";
    }

    juce::AudioBuffer<float> silence(channels, static_cast<int>(3.0 * sampleRate));
    silence.clear();
    renderSet("diagnostic_silence", silence, diagnosticDir, formatManager);
    renderSet("diagnostic_transient", makeTransientPhrase(), diagnosticDir, formatManager);
    renderSet("diagnostic_sibilant_phrase", makeSibilantPhrase(), diagnosticDir, formatManager);
    renderSet("diagnostic_sustained_vowel", makeSustainedVowel(), diagnosticDir, formatManager);
    renderSet("diagnostic_speech_phrase", makeSpeechPhrase(), diagnosticDir, formatManager);

    std::ofstream readme(packageDir / "README_LISTENING.md");
    readme << "# Super Vox V2 A4 Special FX Listening Package\n\n";
    readme << "Render order per source:\n\n";
    readme << "1. 00 dry/current baseline\n";
    readme << "2. 01 Telephone\n";
    readme << "3. 02 Electric\n";
    readme << "4. 03 Minion\n";
    readme << "5. 04 Monster\n";
    readme << "6. 05 Robot\n\n";
    readme << "Checklist:\n";
    readme << "- Telephone: old phone, intelligible, not too harsh.\n";
    readme << "- Electric: clear electronic vocal feel, no random broken pitch.\n";
    readme << "- Minion: small/funny, not painfully sharp.\n";
    readme << "- Monster: deep/powerful, not muddy.\n";
    readme << "- Robot: vocoder/robot, intelligible, not only bitcrush.\n";
    readme << "- No clicks, zipper, harsh burst, or low-buffer weirdness.\n";
    readme << "- Normal presets should remain unchanged because SpecialFxType::none is exact bypass.\n";

    std::cout << "output_dir=" << packageDir << "\n";
    return 0;
}
