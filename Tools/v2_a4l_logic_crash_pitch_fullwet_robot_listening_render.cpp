#include "Core/SpecialFxTypes.h"
#include "DSP/SpecialFxProcessor.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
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

std::string safeStem(const std::filesystem::path& path)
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
    auto p = 0.0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        const auto* samples = buffer.getReadPointer(channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            p = std::max(p, static_cast<double>(std::abs(samples[sample])));
    }
    return p;
}

void levelMatchToInput(juce::AudioBuffer<float>& output, const juce::AudioBuffer<float>& input)
{
    const auto inRms = rms(input);
    const auto outRms = rms(output);
    if (inRms <= 1.0e-8 || outRms <= 1.0e-8)
        return;

    auto gain = juce::jlimit(0.62, 1.38, inRms / outRms);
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

double deterministicNoise(int sample)
{
    auto x = static_cast<unsigned int>(sample) * 1664525u + 1013904223u;
    x ^= x >> 13;
    x *= 2246822519u;
    x ^= x >> 15;
    return (static_cast<double>(x & 0xffffu) / 32768.0) - 1.0;
}

juce::AudioBuffer<float> makeVowel(double hz)
{
    constexpr int sampleCount = static_cast<int>(3.2 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();
    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto fade = std::min(1.0, static_cast<double>(sample) / (0.035 * sampleRate));
        const auto value = fade * (0.088 * std::sin(2.0 * pi * hz * t)
                                   + 0.038 * std::sin(2.0 * pi * hz * 2.0 * t)
                                   + 0.022 * std::sin(2.0 * pi * hz * 3.0 * t)
                                   + 0.010 * std::sin(2.0 * pi * 1300.0 * t)
                                   + 0.007 * std::sin(2.0 * pi * 2550.0 * t));
        for (int channel = 0; channel < channels; ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }
    return buffer;
}

juce::AudioBuffer<float> makeSpeech()
{
    constexpr int sampleCount = static_cast<int>(3.2 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();
    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto syllable = 0.52 + 0.48 * std::max(0.0, std::sin(2.0 * pi * 3.8 * t));
        const auto f0 = 148.0 * (1.0 + 0.035 * std::sin(2.0 * pi * 5.7 * t));
        const auto hiss = ((t > 0.55 && t < 0.90) || (t > 1.75 && t < 2.20))
            ? deterministicNoise(sample) * 0.020
            : 0.0;
        const auto value = syllable * (0.070 * std::sin(2.0 * pi * f0 * t)
                                       + 0.034 * std::sin(2.0 * pi * f0 * 2.0 * t)
                                       + 0.018 * std::sin(2.0 * pi * f0 * 3.0 * t)
                                       + 0.010 * std::sin(2.0 * pi * 1200.0 * t)
                                       + 0.007 * std::sin(2.0 * pi * 2500.0 * t))
            + hiss;
        for (int channel = 0; channel < channels; ++channel)
            buffer.setSample(channel, sample, static_cast<float>(value));
    }
    return buffer;
}

juce::AudioBuffer<float> makePitchSlide()
{
    constexpr int sampleCount = static_cast<int>(3.2 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();
    double phase = 0.0;
    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto pos = static_cast<double>(sample) / static_cast<double>(sampleCount - 1);
        const auto hz = 145.0 * std::pow(235.0 / 145.0, pos);
        phase += hz / sampleRate;
        phase -= std::floor(phase);
        const auto value = 0.082 * std::sin(2.0 * pi * phase)
            + 0.034 * std::sin(4.0 * pi * phase)
            + 0.018 * std::sin(6.0 * pi * phase);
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
    writeAudio(outputDir / (stem + "__00_baseline_none.wav"), input, formatManager);
    writeAudio(outputDir / (stem + "__01_telephone_locked.wav"), renderFx(input, supervox::core::SpecialFxType::telephone, true), formatManager);
    writeAudio(outputDir / (stem + "__02_robot_a4l_c4_poly_saw_clearer.wav"), renderFx(input, supervox::core::SpecialFxType::robot, true), formatManager);
    writeAudio(outputDir / (stem + "__03_monster_a4l_stronger_formant_down.wav"), renderFx(input, supervox::core::SpecialFxType::monster, true), formatManager);
    writeAudio(outputDir / (stem + "__04_minion_a4l_higher_stronger_formant_up.wav"), renderFx(input, supervox::core::SpecialFxType::minion, true), formatManager);
    writeAudio(outputDir / (stem + "__05_funhouse_a4l_deeper_more_upward.wav"), renderFx(input, supervox::core::SpecialFxType::funhouse, true), formatManager);
}

void copyDirectoryIfPresent(const std::filesystem::path& source, const std::filesystem::path& dest)
{
    if (! std::filesystem::exists(source))
        return;

    std::error_code ec;
    std::filesystem::remove_all(dest, ec);
    ec.clear();
    std::filesystem::create_directories(dest.parent_path(), ec);
    ec.clear();
    std::filesystem::copy(source,
                          dest,
                          std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing,
                          ec);
}

void copyFileIfPresent(const std::filesystem::path& source, const std::filesystem::path& dest)
{
    if (! std::filesystem::exists(source))
        return;

    std::error_code ec;
    std::filesystem::create_directories(dest.parent_path(), ec);
    ec.clear();
    std::filesystem::copy_file(source, dest, std::filesystem::copy_options::overwrite_existing, ec);
}

void copyComparisonPackageIfPresent(const std::filesystem::path& source,
                                    const std::filesystem::path& dest,
                                    const std::string& prefix)
{
    if (! std::filesystem::exists(source))
        return;

    std::error_code ec;
    std::filesystem::remove_all(dest, ec);
    std::filesystem::create_directories(dest, ec);

    copyDirectoryIfPresent(source / (prefix + "_Rendered"), dest / (prefix + "_Rendered"));
    copyDirectoryIfPresent(source / (prefix + "_Diagnostics"), dest / (prefix + "_Diagnostics"));
    copyDirectoryIfPresent(source / (prefix + "_Click_Guard"), dest / (prefix + "_Click_Guard"));
    copyDirectoryIfPresent(source / "Blackbox_Reference_Notes", dest / "Blackbox_Reference_Notes");
    copyFileIfPresent(source / "README_LISTENING.md", dest / "README_LISTENING.md");
    copyFileIfPresent(source / "UI_MUTE_LABEL_NOTE.md", dest / "UI_MUTE_LABEL_NOTE.md");
}
} // namespace

int main(int argc, char** argv)
{
    const std::filesystem::path inputDir = argc > 1 ? argv[1] : "Tests/V2_A2B_UserAudio/Input";
    const std::filesystem::path packageDir = argc > 2 ? argv[2] : "Tests/V2_A4L_LogicCrash_PitchFullWet_Robot_UserAudio/Listening_Package";
    const auto renderedDir = packageDir / "A4L_Rendered";
    const auto diagnosticDir = packageDir / "A4L_Diagnostics";
    const auto referenceDir = packageDir / "Blackbox_Reference_Notes";
    std::filesystem::create_directories(renderedDir);
    std::filesystem::create_directories(diagnosticDir);
    std::filesystem::create_directories(referenceDir);

    copyComparisonPackageIfPresent("Tests/V2_A4G_KhsPitch_Robot_UI_UserAudio/Listening_Package",
                                   packageDir / "A4G_Comparison",
                                   "A4G");
    copyComparisonPackageIfPresent("Tests/V2_A4I_RobotPitchClickMute_UserAudio/Listening_Package",
                                   packageDir / "A4I_Comparison",
                                   "A4I");
    copyComparisonPackageIfPresent("Tests/V2_A4J_FormantRobotQuality_UserAudio/Listening_Package",
                                   packageDir / "A4J_Comparison",
                                   "A4J");
    copyComparisonPackageIfPresent("Tests/V2_A4K_FormantRobotRefinement_UserAudio/Listening_Package",
                                   packageDir / "A4K_Comparison",
                                   "A4K");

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

        const auto stem = safeStem(inputPath);
        renderSet(stem, input, renderedDir, formatManager);
        std::cout << "rendered=" << stem << "\n";
    }

    juce::AudioBuffer<float> silence(channels, static_cast<int>(3.2 * sampleRate));
    silence.clear();
    renderSet("diagnostic_silence", silence, diagnosticDir, formatManager);
    renderSet("diagnostic_male_vowel_110hz", makeVowel(110.0), diagnosticDir, formatManager);
    renderSet("diagnostic_female_vowel_260hz", makeVowel(260.0), diagnosticDir, formatManager);
    renderSet("diagnostic_speech_sibilant", makeSpeech(), diagnosticDir, formatManager);
    renderSet("diagnostic_pitch_slide", makePitchSlide(), diagnosticDir, formatManager);

    std::ofstream blackbox(referenceDir / "LOCAL_BLACKBOX_REFERENCE_STATUS.md");
    blackbox << "# Local blackbox reference status\n\n";
    blackbox << "- Existing A4-G kHs-style references are copied into `A4G_Comparison` when present.\n";
    blackbox << "- Existing A4-I renders are copied into `A4I_Comparison` when present.\n";
    blackbox << "- Local AU components detected for Auto-Tune Pro/Artist, kHs Pitch Shifter/Formant Filter, MVocoder, Vocoder V, Serum, and Serum2.\n";
    blackbox << "- Existing A4-J renders are copied into `A4J_Comparison` when present.\n";
    blackbox << "- A4-L runtime does not depend on proprietary plugins and no proprietary code is copied.\n";
    blackbox << "- A4-L does not include Electric user renders; Electric remains hidden.\n";
    blackbox << "- Automated proprietary-plugin renders are not required for runtime.\n";

    std::ofstream uiNote(packageDir / "UI_MUTE_LABEL_NOTE.md");
    uiNote << "# UI Mute Label Note\n\n";
    uiNote << "- English UI: global input mute button text is `Mute`.\n";
    uiNote << "- Chinese UI: global input mute button text is `静音`.\n";
    uiNote << "- Preset selector layout/mapping is not changed by A4-L.\n";
    uiNote << "- Electric remains hidden from the selectable preset menu.\n";

    std::ofstream readme(packageDir / "README_LISTENING.md");
    readme << "# Super Vox V2 A4-L Logic Crash / Pitch Full-Wet / Robot Listening Package\n\n";
    readme << "A4L_Rendered contains current A4-L user-audio renders.\n";
    readme << "A4L_Diagnostics contains synthetic speech/vowel/slide checks.\n";
    readme << "A4K_Comparison, A4J_Comparison, A4I_Comparison, and A4G_Comparison are copied when previous packages are present.\n\n";
    readme << "Checklist:\n";
    readme << "- Logic crash audit: popup root-menu mutation removed; user should still do a live Logic load/unload check.\n";
    readme << "- Monster/Minion/Funhouse: pitch FX are single-path full-wet with no dry body branch.\n";
    readme << "- Minion: clearly higher, more 小黄人, stronger formant-up, still clean.\n";
    readme << "- Monster: stronger Little-AlterBoy-style formant-down character, still clear.\n";
    readme << "- Funhouse: bigger depth, upward motion obvious, still smooth.\n";
    readme << "- Robot: clearer words, richer C4/poly-saw carrier, less electric burr/noise bed.\n";
    readme << "- Telephone should remain unchanged.\n";
    readme << "- Electric is intentionally absent from user-facing renders.\n";
    readme << "- Preset UI is untouched by A4-L.\n";
    readme << "- User listening approval is intentionally not claimed.\n";

    std::cout << "output_dir=" << packageDir << "\n";
    return 0;
}
