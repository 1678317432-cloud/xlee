#include "PluginProcessor.h"
#include "Parameters/SuperVoxParameters.h"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace
{
constexpr double sampleRate = 48000.0;
constexpr int channels = 2;
constexpr double pi = 3.1415926535897932384626433832795;

double dbToGain(double db)
{
    return std::pow(10.0, db / 20.0);
}

double gainToDb(double gain)
{
    return gain > 1.0e-14 ? 20.0 * std::log10(gain) : -280.0;
}

void setParameter(juce::AudioProcessorValueTreeState& apvts, const char* id, float value)
{
    if (auto* parameter = apvts.getParameter(id))
        parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

enum class InputKind
{
    leftOnly,
    rightOnly,
    rightOnlyLiveNoise,
    trueStereo
};

enum class ModeKind
{
    music,
    streamer
};

struct Metrics
{
    double leftRmsDb = -280.0;
    double rightRmsDb = -280.0;
    double rmsDiffDb = 0.0;
    double leftPeakDb = -280.0;
    double rightPeakDb = -280.0;
    double correlation = 0.0;
    double sideToMidDb = -280.0;
    double silenceLeftDb = -280.0;
    double silenceRightDb = -280.0;
    double silenceDiffDb = 0.0;
    double leftOnlyResidualDb = -280.0;
    int nonFinite = 0;
};

juce::AudioBuffer<float> makeInput(InputKind kind)
{
    const int samples = static_cast<int>(sampleRate * 7.0);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        double env = 0.0;
        if (t >= 0.75 && t < 2.70)
            env = std::min(1.0, (t - 0.75) / 0.030) * std::exp(-std::max(0.0, t - 2.00) / 1.20);
        else if (t >= 4.10 && t < 5.55)
            env = 0.72 * std::min(1.0, (t - 4.10) / 0.025) * std::exp(-std::max(0.0, t - 4.95) / 0.95);

        const auto consonant = ((t >= 0.75 && t < 0.88) || (t >= 4.10 && t < 4.22))
            ? dbToGain(-38.0) * std::sin(2.0 * pi * 6200.0 * t)
            : 0.0;
        const auto voice = env * dbToGain(-23.0)
            * (std::sin(2.0 * pi * 184.0 * t)
               + 0.42 * std::sin(2.0 * pi * 368.0 * t + 0.1)
               + 0.16 * std::sin(2.0 * pi * 2570.0 * t + 0.4))
            + consonant;
        const auto micNoise = dbToGain(-49.0)
            * (0.42 * std::sin(2.0 * pi * 97.0 * t)
               + 0.25 * std::sin(2.0 * pi * 1140.0 * t + 0.2)
               + 0.18 * std::sin(2.0 * pi * 6900.0 * t + 1.1));

        const auto mic = static_cast<float>(voice + micNoise);
        const auto idleLeftElectrical = dbToGain(-64.0)
            * (0.34 * std::sin(2.0 * pi * 7810.0 * t + 0.3)
               + 0.23 * std::sin(2.0 * pi * 3200.0 * t + 1.7));

        if (kind == InputKind::leftOnly)
        {
            buffer.setSample(0, i, mic);
        }
        else if (kind == InputKind::rightOnly || kind == InputKind::rightOnlyLiveNoise)
        {
            if (kind == InputKind::rightOnlyLiveNoise)
                buffer.setSample(0, i, static_cast<float>(idleLeftElectrical));
            buffer.setSample(1, i, mic);
        }
        else
        {
            buffer.setSample(0, i, static_cast<float>(voice + micNoise * 0.78));
            buffer.setSample(1, i, static_cast<float>(voice * 0.70
                + dbToGain(-25.0) * std::sin(2.0 * pi * 231.0 * t + 0.9)
                + micNoise * 0.45));
        }
    }

    return buffer;
}

Metrics measure(const juce::AudioBuffer<float>& output)
{
    Metrics m;
    double sumL = 0.0;
    double sumR = 0.0;
    double cross = 0.0;
    double sideSum = 0.0;
    double midSum = 0.0;
    double silenceL = 0.0;
    double silenceR = 0.0;
    double leftResidual = 0.0;
    int activeCount = 0;
    int silenceCount = 0;
    int totalCount = 0;
    double peakL = 0.0;
    double peakR = 0.0;

    const auto silenceStart = static_cast<int>(2.95 * sampleRate);
    const auto silenceEnd = static_cast<int>(3.85 * sampleRate);

    for (int i = 0; i < output.getNumSamples(); ++i)
    {
        const auto rawL = output.getSample(0, i);
        const auto rawR = output.getSample(1, i);
        if (! std::isfinite(rawL))
            ++m.nonFinite;
        if (! std::isfinite(rawR))
            ++m.nonFinite;

        const auto l = std::isfinite(rawL) ? static_cast<double>(rawL) : 0.0;
        const auto r = std::isfinite(rawR) ? static_cast<double>(rawR) : 0.0;
        peakL = std::max(peakL, std::abs(l));
        peakR = std::max(peakR, std::abs(r));
        sumL += l * l;
        sumR += r * r;
        cross += l * r;
        const auto mid = (l + r) * 0.5;
        const auto side = (l - r) * 0.5;
        midSum += mid * mid;
        sideSum += side * side;
        ++totalCount;

        if (i >= silenceStart && i < silenceEnd)
        {
            silenceL += l * l;
            silenceR += r * r;
            const auto leftOnly = (l - r);
            leftResidual += leftOnly * leftOnly;
            ++silenceCount;
        }
        else
        {
            ++activeCount;
        }
    }

    const auto leftRms = std::sqrt(sumL / static_cast<double>(std::max(1, totalCount)));
    const auto rightRms = std::sqrt(sumR / static_cast<double>(std::max(1, totalCount)));
    m.leftRmsDb = gainToDb(leftRms);
    m.rightRmsDb = gainToDb(rightRms);
    m.rmsDiffDb = m.leftRmsDb - m.rightRmsDb;
    m.leftPeakDb = gainToDb(peakL);
    m.rightPeakDb = gainToDb(peakR);
    m.correlation = (sumL > 1.0e-18 && sumR > 1.0e-18) ? cross / std::sqrt(sumL * sumR) : 0.0;
    m.sideToMidDb = gainToDb(std::sqrt(sideSum / static_cast<double>(std::max(1, totalCount))))
        - gainToDb(std::sqrt(midSum / static_cast<double>(std::max(1, totalCount))));
    m.silenceLeftDb = gainToDb(std::sqrt(silenceL / static_cast<double>(std::max(1, silenceCount))));
    m.silenceRightDb = gainToDb(std::sqrt(silenceR / static_cast<double>(std::max(1, silenceCount))));
    m.silenceDiffDb = m.silenceLeftDb - m.silenceRightDb;
    m.leftOnlyResidualDb = gainToDb(std::sqrt(leftResidual / static_cast<double>(std::max(1, silenceCount))));
    (void) activeCount;
    return m;
}

Metrics renderCase(const std::string& name, ModeKind mode, InputKind inputKind, int blockSize)
{
    SuperVoxAudioProcessor processor;
    processor.setBusesLayout(juce::AudioProcessor::BusesLayout {
        { juce::AudioChannelSet::stereo() },
        { juce::AudioChannelSet::stereo() }
    });
    processor.prepareToPlay(sampleRate, blockSize);

    auto& apvts = processor.getApvts();
    setParameter(apvts, supervox::params::MODE_SELECT, mode == ModeKind::music ? 1.0f : 0.0f);
    setParameter(apvts, supervox::params::PRESET_SELECT, 0.0f);
    processor.applyCurrentPresetToParameters();

    const auto input = makeInput(inputKind);
    juce::AudioBuffer<float> output(channels, input.getNumSamples());
    juce::AudioBuffer<float> block(channels, blockSize);
    juce::MidiBuffer midi;
    output.clear();

    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);
        processor.processBlock(block, midi);
        for (int channel = 0; channel < channels; ++channel)
            output.copyFrom(channel, pos, block, channel, 0, n);
    }

    const auto m = measure(output);
    std::cout << std::fixed << std::setprecision(4)
              << name
              << " block=" << blockSize
              << " l_rms=" << m.leftRmsDb
              << " r_rms=" << m.rightRmsDb
              << " diff=" << m.rmsDiffDb
              << " l_peak=" << m.leftPeakDb
              << " r_peak=" << m.rightPeakDb
              << " corr=" << m.correlation
              << " side_mid=" << m.sideToMidDb
              << " silence_l=" << m.silenceLeftDb
              << " silence_r=" << m.silenceRightDb
              << " silence_diff=" << m.silenceDiffDb
              << " left_only_residual=" << m.leftOnlyResidualDb
              << " nonfinite=" << m.nonFinite
              << "\n";
    return m;
}

void writeMetric(std::ofstream& os, const char* name, const Metrics& m, bool last)
{
    os << "    \"" << name << "\": {"
       << "\"left_rms_db\": " << m.leftRmsDb
       << ", \"right_rms_db\": " << m.rightRmsDb
       << ", \"rms_diff_db\": " << m.rmsDiffDb
       << ", \"left_peak_db\": " << m.leftPeakDb
       << ", \"right_peak_db\": " << m.rightPeakDb
       << ", \"correlation\": " << m.correlation
       << ", \"side_to_mid_db\": " << m.sideToMidDb
       << ", \"silence_left_db\": " << m.silenceLeftDb
       << ", \"silence_right_db\": " << m.silenceRightDb
       << ", \"silence_diff_db\": " << m.silenceDiffDb
       << ", \"left_only_residual_db\": " << m.leftOnlyResidualDb
       << ", \"non_finite\": " << m.nonFinite
       << "}" << (last ? "\n" : ",\n");
}
} // namespace

int main()
{
    std::filesystem::create_directories("Docs/Phase4/MusicRightOnlyInputNoise");

    const auto musicRight = renderCase("music_right_only", ModeKind::music, InputKind::rightOnly, 128);
    const auto musicRightLiveNoise = renderCase("music_right_only_live_noise", ModeKind::music, InputKind::rightOnlyLiveNoise, 128);
    const auto musicLeft = renderCase("music_left_only", ModeKind::music, InputKind::leftOnly, 128);
    const auto streamerRight = renderCase("streamer_right_only", ModeKind::streamer, InputKind::rightOnly, 128);
    const auto streamerRightLiveNoise = renderCase("streamer_right_only_live_noise", ModeKind::streamer, InputKind::rightOnlyLiveNoise, 128);
    const auto musicStereo = renderCase("music_true_stereo", ModeKind::music, InputKind::trueStereo, 128);

    std::vector<Metrics> lowBufferMetrics;
    for (const auto blockSize : { 32, 64, 256, 512 })
        lowBufferMetrics.push_back(renderCase("music_right_only_live_noise_low_buffer", ModeKind::music, InputKind::rightOnlyLiveNoise, blockSize));

    const auto centeredRight = std::abs(musicRight.rmsDiffDb) < 0.35 && musicRight.correlation > 0.985;
    const auto centeredRightLiveNoise = std::abs(musicRightLiveNoise.rmsDiffDb) < 0.35 && musicRightLiveNoise.correlation > 0.985;
    const auto centeredLeft = std::abs(musicLeft.rmsDiffDb) < 0.35 && musicLeft.correlation > 0.985;
    const auto noLeftArtifact = std::abs(musicRight.silenceDiffDb) < 1.8
        && musicRight.leftOnlyResidualDb < musicRight.silenceRightDb + 6.0
        && musicRight.sideToMidDb < -25.0
        && std::abs(musicRightLiveNoise.silenceDiffDb) < 1.8
        && musicRightLiveNoise.leftOnlyResidualDb < musicRightLiveNoise.silenceRightDb + 6.0
        && musicRightLiveNoise.sideToMidDb < -25.0;
    const auto streamerClean = std::abs(streamerRight.rmsDiffDb) < 0.35
        && streamerRight.sideToMidDb < -25.0
        && streamerRight.nonFinite == 0
        && std::abs(streamerRightLiveNoise.rmsDiffDb) < 0.35
        && streamerRightLiveNoise.sideToMidDb < -25.0
        && streamerRightLiveNoise.nonFinite == 0;
    const auto trueStereoPreserved = std::abs(musicStereo.rmsDiffDb) > 0.5 || musicStereo.correlation < 0.97;
    bool lowBuffersClean = true;
    for (const auto& m : lowBufferMetrics)
        lowBuffersClean = lowBuffersClean
            && std::abs(m.rmsDiffDb) < 0.45
            && m.sideToMidDb < -24.0
            && std::abs(m.silenceDiffDb) < 1.8
            && m.nonFinite == 0;

    std::ofstream os("Docs/Phase4/MusicRightOnlyInputNoise/right_only_input_music_noise_probe.json");
    os << std::fixed << std::setprecision(4)
       << "{\n"
       << "  \"cases\": {\n";
    writeMetric(os, "music_right_only", musicRight, false);
    writeMetric(os, "music_right_only_live_noise", musicRightLiveNoise, false);
    writeMetric(os, "music_left_only", musicLeft, false);
    writeMetric(os, "streamer_right_only", streamerRight, false);
    writeMetric(os, "streamer_right_only_live_noise", streamerRightLiveNoise, false);
    writeMetric(os, "music_true_stereo", musicStereo, true);
    os << "  },\n"
       << "  \"pass_flags\": {\n"
       << "    \"centered_right\": " << (centeredRight ? "true" : "false") << ",\n"
       << "    \"centered_right_live_noise\": " << (centeredRightLiveNoise ? "true" : "false") << ",\n"
       << "    \"centered_left\": " << (centeredLeft ? "true" : "false") << ",\n"
       << "    \"no_left_artifact\": " << (noLeftArtifact ? "true" : "false") << ",\n"
       << "    \"streamer_clean\": " << (streamerClean ? "true" : "false") << ",\n"
       << "    \"true_stereo_preserved\": " << (trueStereoPreserved ? "true" : "false") << ",\n"
       << "    \"low_buffers_clean\": " << (lowBuffersClean ? "true" : "false") << "\n"
       << "  }\n"
       << "}\n";

    const auto pass = centeredRight
        && centeredRightLiveNoise
        && centeredLeft
        && noLeftArtifact
        && streamerClean
        && trueStereoPreserved
        && lowBuffersClean
        && musicRight.nonFinite == 0
        && musicLeft.nonFinite == 0
        && musicStereo.nonFinite == 0;

    std::cout << "right_only_input_music_noise_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
