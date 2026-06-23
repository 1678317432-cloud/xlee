#include "AI/AiFrontend.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <cmath>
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

using supervox::ai::AiFrontend;
using supervox::ai::CleanupProfile;

std::string escapeJson(const std::string& text)
{
    std::string out;
    out.reserve(text.size());
    for (const auto c : text)
    {
        if (c == '"' || c == '\\')
            out += '\\';
        out += c;
    }
    return out;
}

double maxRenderSeconds()
{
    if (const auto* value = std::getenv("SUPERVOX_A2B_MAX_SECONDS"))
    {
        const auto seconds = std::atof(value);
        if (seconds > 1.0)
            return seconds;
    }

    return 60.0;
}

CleanupProfile parseProfile(const std::string& profile)
{
    if (profile == "streamer")
        return CleanupProfile::streamer;
    if (profile == "noiseSafe")
        return CleanupProfile::noiseSafe;
    if (profile == "lowLatency")
        return CleanupProfile::lowLatency;
    return CleanupProfile::natural;
}

juce::AudioBuffer<float> loadAudio(const std::filesystem::path& path,
                                   juce::AudioFormatManager& formatManager)
{
    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(juce::File(path.string())));
    if (reader == nullptr)
    {
        std::cerr << "Failed to read " << path << "\n";
        return {};
    }

    if (std::abs(reader->sampleRate - targetSampleRate) > 1.0)
    {
        std::cerr << "Input sample rate must be 48 kHz for A2-B renderer: " << reader->sampleRate << "\n";
        return {};
    }

    const auto wantedSamples = static_cast<juce::int64>(targetSampleRate * maxRenderSeconds());
    const auto readSamples = static_cast<int>(juce::jmin<juce::int64>(reader->lengthInSamples, wantedSamples));
    juce::AudioBuffer<float> source(static_cast<int>(reader->numChannels), readSamples);
    source.clear();
    reader->read(&source, 0, readSamples, 0, true, true);

    juce::AudioBuffer<float> input(2, readSamples);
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

juce::AudioBuffer<float> renderAi(const juce::AudioBuffer<float>& input, CleanupProfile profile)
{
    AiFrontend ai;
    ai.prepare(targetSampleRate, blockSize, 2);
    ai.reset();

    juce::AudioBuffer<float> output(2, input.getNumSamples());
    output.clear();
    juce::AudioBuffer<float> block(2, blockSize);

    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = juce::jmin(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < 2; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);

        ai.process(block, false, profile);

        for (int channel = 0; channel < 2; ++channel)
            output.copyFrom(channel, pos, block, channel, 0, n);
    }

    return output;
}

float onePoleCoeff(float cutoffHz)
{
    return 1.0f - std::exp(-2.0f * juce::MathConstants<float>::pi * cutoffHz / static_cast<float>(targetSampleRate));
}

juce::AudioBuffer<float> applyDynamicDeEss(const juce::AudioBuffer<float>& input, float maxReductionDb)
{
    juce::AudioBuffer<float> output(input);
    const auto c4 = onePoleCoeff(4000.0f);
    const auto c9 = onePoleCoeff(9000.0f);
    const auto bandAttack = 1.0f - std::exp(-1.0f / static_cast<float>(targetSampleRate * 0.003));
    const auto bandRelease = 1.0f - std::exp(-1.0f / static_cast<float>(targetSampleRate * 0.080));
    const auto gainAttack = 1.0f - std::exp(-1.0f / static_cast<float>(targetSampleRate * 0.002));
    const auto gainRelease = 1.0f - std::exp(-1.0f / static_cast<float>(targetSampleRate * 0.095));
    const auto maxReduction = 1.0f - juce::Decibels::decibelsToGain(-std::abs(maxReductionDb));

    for (int channel = 0; channel < output.getNumChannels(); ++channel)
    {
        auto* samples = output.getWritePointer(channel);
        auto lp4 = 0.0f;
        auto lp9 = 0.0f;
        auto bandEnv = 0.0f;
        auto fullEnv = 0.0f;
        auto gain = 1.0f;

        for (int sample = 0; sample < output.getNumSamples(); ++sample)
        {
            const auto x = std::isfinite(samples[sample]) ? samples[sample] : 0.0f;
            lp4 += c4 * (x - lp4);
            lp9 += c9 * (x - lp9);
            const auto band = lp9 - lp4;
            const auto bandAbs = std::abs(band);
            const auto fullAbs = std::abs(x);
            bandEnv += ((bandAbs > bandEnv) ? bandAttack : bandRelease) * (bandAbs - bandEnv);
            fullEnv += ((fullAbs > fullEnv) ? bandAttack : bandRelease) * (fullAbs - fullEnv);

            const auto ratio = bandEnv / juce::jmax(1.0e-5f, fullEnv * 0.55f);
            const auto eventAmount = juce::jlimit(0.0f, 1.0f, (ratio - 0.30f) / 0.72f)
                * juce::jlimit(0.0f, 1.0f, (bandEnv - 0.0012f) / 0.022f);
            const auto targetGain = 1.0f - eventAmount * maxReduction;
            gain += ((targetGain < gain) ? gainAttack : gainRelease) * (targetGain - gain);
            samples[sample] = juce::jlimit(-0.98f, 0.98f, x - band * (1.0f - gain));
        }
    }

    return output;
}

juce::AudioBuffer<float> blendWithDry(const juce::AudioBuffer<float>& dry,
                                      const juce::AudioBuffer<float>& wet,
                                      float wetAmount)
{
    juce::AudioBuffer<float> output(dry);
    const auto blend = juce::jlimit(0.0f, 1.0f, wetAmount);
    for (int channel = 0; channel < output.getNumChannels(); ++channel)
    {
        auto* out = output.getWritePointer(channel);
        const auto* drySamples = dry.getReadPointer(channel);
        const auto* wetSamples = wet.getReadPointer(channel);
        for (int sample = 0; sample < output.getNumSamples(); ++sample)
            out[sample] = drySamples[sample] + (wetSamples[sample] - drySamples[sample]) * blend;
    }
    return output;
}

std::vector<unsigned char> makeActiveMask(const juce::AudioBuffer<float>& input)
{
    const auto samples = input.getNumSamples();
    const auto frame = static_cast<int>(targetSampleRate * 0.020);
    const auto hop = static_cast<int>(targetSampleRate * 0.010);
    std::vector<float> frameRms;
    frameRms.reserve(static_cast<std::size_t>(samples / juce::jmax(1, hop) + 1));

    for (int start = 0; start < samples; start += hop)
    {
        const auto stop = juce::jmin(samples, start + frame);
        double squares = 0.0;
        int count = 0;
        for (int sample = start; sample < stop; ++sample)
        {
            const auto mono = (input.getSample(0, sample) + input.getSample(1, sample)) * 0.5f;
            squares += static_cast<double>(mono) * mono;
            ++count;
        }
        frameRms.push_back(static_cast<float>(std::sqrt(squares / static_cast<double>(juce::jmax(1, count)))));
    }

    auto sorted = frameRms;
    std::sort(sorted.begin(), sorted.end());
    const auto pick = [&sorted](float proportion)
    {
        if (sorted.empty())
            return 0.0f;
        const auto index = juce::jlimit<std::size_t>(0, sorted.size() - 1, static_cast<std::size_t>(proportion * static_cast<float>(sorted.size() - 1)));
        return sorted[index];
    };

    const auto threshold = juce::jmax(juce::Decibels::decibelsToGain(-58.0f),
                                     juce::jmax(pick(0.62f) * 0.48f, pick(0.20f) * 2.0f));
    std::vector<unsigned char> mask(static_cast<std::size_t>(samples), 0);
    for (std::size_t frameIndex = 0; frameIndex < frameRms.size(); ++frameIndex)
    {
        if (frameRms[frameIndex] <= threshold)
            continue;
        const auto start = static_cast<int>(frameIndex) * hop;
        const auto stop = juce::jmin(samples, start + frame);
        std::fill(mask.begin() + start, mask.begin() + stop, static_cast<unsigned char>(1));
    }

    if (std::count(mask.begin(), mask.end(), static_cast<unsigned char>(1)) < samples / 20)
        std::fill(mask.begin(), mask.end(), static_cast<unsigned char>(1));
    return mask;
}

float maskedRms(const juce::AudioBuffer<float>& audio, const std::vector<unsigned char>& mask)
{
    double squares = 0.0;
    int count = 0;
    for (int sample = 0; sample < audio.getNumSamples(); ++sample)
    {
        if (! mask[static_cast<std::size_t>(sample)])
            continue;
        const auto mono = (audio.getSample(0, sample) + audio.getSample(1, sample)) * 0.5f;
        squares += static_cast<double>(mono) * mono;
        ++count;
    }
    return static_cast<float>(std::sqrt(squares / static_cast<double>(juce::jmax(1, count))));
}

float levelMatchToDryVoice(const juce::AudioBuffer<float>& dry, juce::AudioBuffer<float>& output)
{
    const auto mask = makeActiveMask(dry);
    const auto dryRms = maskedRms(dry, mask);
    const auto outRms = maskedRms(output, mask);
    if (dryRms <= 1.0e-7f || outRms <= 1.0e-7f)
        return 1.0f;

    const auto gain = juce::jlimit(juce::Decibels::decibelsToGain(-1.50f),
                                  juce::Decibels::decibelsToGain(1.50f),
                                  dryRms / outRms);
    output.applyGain(gain);
    return gain;
}

bool writeWav(const std::filesystem::path& path,
              const juce::AudioBuffer<float>& audio,
              juce::AudioFormatManager& formatManager)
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

struct RenderFile
{
    std::string name;
    float levelGain = 1.0f;
};
} // namespace

int main(int argc, char** argv)
{
    if (argc < 5)
    {
        std::cerr << "Usage: SuperVoxV2A2BBlackboxRenderer <input.wav> <output-dir> <stem> <natural|streamer>\n";
        return 2;
    }

    juce::AudioFormatManager formatManager;
    formatManager.registerBasicFormats();

    const auto inputPath = std::filesystem::path(argv[1]);
    const auto outDir = std::filesystem::path(argv[2]);
    const auto stem = std::string(argv[3]);
    const auto profileText = std::string(argv[4]);
    const auto profile = parseProfile(profileText);

    const auto input = loadAudio(inputPath, formatManager);
    if (input.getNumSamples() <= 0)
        return 1;

    std::filesystem::create_directories(outDir);

    const auto aiCurrent = renderAi(input, profile);
    auto sibilanceSafe = applyDynamicDeEss(aiCurrent, 3.8f);
    auto musicSmooth = applyDynamicDeEss(blendWithDry(input, aiCurrent, 0.72f), 2.0f);
    auto streamerStrong = renderAi(input, CleanupProfile::noiseSafe);

    std::vector<std::pair<std::string, juce::AudioBuffer<float>*>> renders;
    auto dryReference = juce::AudioBuffer<float>(input);
    renders.push_back({ stem + "__AI_OFF.wav", &dryReference });
    auto aiA2 = juce::AudioBuffer<float>(aiCurrent);
    renders.push_back({ stem + "__AI_ON_A2.wav", &aiA2 });
    renders.push_back({ stem + "__AI_ON_A2_SIBILANCE_SAFE.wav", &sibilanceSafe });
    renders.push_back({ stem + "__AI_ON_A2_MUSIC_SMOOTH.wav", &musicSmooth });
    renders.push_back({ stem + "__AI_ON_A2_STREAMER_STRONG.wav", &streamerStrong });

    std::vector<RenderFile> files;
    files.reserve(renders.size());
    for (auto& [name, audio] : renders)
    {
        const auto gain = name.find("__AI_OFF.wav") != std::string::npos ? 1.0f : levelMatchToDryVoice(input, *audio);
        if (! writeWav(outDir / name, *audio, formatManager))
        {
            std::cerr << "Failed writing " << (outDir / name) << "\n";
            return 1;
        }
        files.push_back({ name, gain });
    }

    std::ofstream manifest(outDir / (stem + "__render_manifest.json"));
    manifest << "{\n";
    manifest << "  \"source\":\"" << escapeJson(inputPath.string()) << "\",\n";
    manifest << "  \"profile\":\"" << escapeJson(profileText) << "\",\n";
    manifest << "  \"sample_rate\":" << static_cast<int>(targetSampleRate) << ",\n";
    manifest << "  \"rendered_seconds\":" << static_cast<double>(input.getNumSamples()) / targetSampleRate << ",\n";
    manifest << "  \"files\":[\n";
    for (std::size_t i = 0; i < files.size(); ++i)
    {
        manifest << "    {\"name\":\"" << escapeJson(files[i].name) << "\",\"voice_level_match_gain\":"
                 << files[i].levelGain << "}" << (i + 1 < files.size() ? "," : "") << "\n";
    }
    manifest << "  ]\n";
    manifest << "}\n";

    std::cout << "Rendered A2-B AI blackbox files for " << stem << " to " << outDir << "\n";
    return 0;
}
