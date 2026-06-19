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

enum class Scenario
{
    rightHold,
    leftHold,
    trueStereo,
    rightToTrueStereo
};

struct SegmentMetrics
{
    double leftRmsDb = -280.0;
    double rightRmsDb = -280.0;
    double diffDb = 0.0;
    double correlation = 0.0;
    double sideToMidDb = -280.0;
    int nonFinite = 0;
};

juce::AudioBuffer<float> makeScenario(Scenario scenario)
{
    const int samples = static_cast<int>(sampleRate * 9.0);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        const auto phraseEnv = ((t >= 0.25 && t < 1.20) || (t >= 4.90 && t < 5.85))
            ? std::min(1.0, std::fmod(t, 4.65) / 0.030)
            : 0.0;
        const auto voice = phraseEnv * dbToGain(-22.0)
            * (std::sin(2.0 * pi * 185.0 * t)
               + 0.38 * std::sin(2.0 * pi * 370.0 * t + 0.2)
               + 0.15 * std::sin(2.0 * pi * 2600.0 * t + 0.4));
        const auto micRoom = dbToGain(-50.0)
            * (0.45 * std::sin(2.0 * pi * 91.0 * t + 0.1)
               + 0.20 * std::sin(2.0 * pi * 1270.0 * t + 0.6)
               + 0.12 * std::sin(2.0 * pi * 7200.0 * t + 1.3));
        const auto inactiveNoise = dbToGain(-66.0)
            * (0.40 * std::sin(2.0 * pi * 3300.0 * t + 0.9)
               + 0.28 * std::sin(2.0 * pi * 8100.0 * t + 1.7));
        const auto mic = static_cast<float>(voice + micRoom);

        if (scenario == Scenario::rightHold)
        {
            buffer.setSample(0, i, static_cast<float>(inactiveNoise));
            buffer.setSample(1, i, mic);
        }
        else if (scenario == Scenario::leftHold)
        {
            buffer.setSample(0, i, mic);
            buffer.setSample(1, i, static_cast<float>(inactiveNoise));
        }
        else if (scenario == Scenario::trueStereo)
        {
            buffer.setSample(0, i, static_cast<float>(dbToGain(-24.0) * std::sin(2.0 * pi * 180.0 * t) + dbToGain(-33.0) * std::sin(2.0 * pi * 940.0 * t)));
            buffer.setSample(1, i, static_cast<float>(dbToGain(-22.0) * std::sin(2.0 * pi * 231.0 * t + 0.7) + dbToGain(-32.0) * std::sin(2.0 * pi * 1320.0 * t + 1.1)));
        }
        else
        {
            if (t < 5.0)
            {
                buffer.setSample(0, i, static_cast<float>(inactiveNoise));
                buffer.setSample(1, i, mic);
            }
            else
            {
                buffer.setSample(0, i, static_cast<float>(dbToGain(-24.0) * std::sin(2.0 * pi * 180.0 * t) + dbToGain(-34.0) * std::sin(2.0 * pi * 970.0 * t)));
                buffer.setSample(1, i, static_cast<float>(dbToGain(-22.0) * std::sin(2.0 * pi * 245.0 * t + 0.8) + dbToGain(-33.0) * std::sin(2.0 * pi * 1500.0 * t + 1.4)));
            }
        }
    }

    return buffer;
}

juce::AudioBuffer<float> render(const juce::AudioBuffer<float>& input, int blockSize)
{
    SuperVoxAudioProcessor processor;
    processor.setBusesLayout(juce::AudioProcessor::BusesLayout {
        { juce::AudioChannelSet::stereo() },
        { juce::AudioChannelSet::stereo() }
    });
    processor.prepareToPlay(sampleRate, blockSize);

    auto& apvts = processor.getApvts();
    setParameter(apvts, supervox::params::MODE_SELECT, 1.0f);
    setParameter(apvts, supervox::params::PRESET_SELECT, 0.0f);
    processor.applyCurrentPresetToParameters();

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

    return output;
}

SegmentMetrics measureSegment(const juce::AudioBuffer<float>& buffer, double startSeconds, double endSeconds)
{
    SegmentMetrics m;
    const int start = std::max(0, static_cast<int>(startSeconds * sampleRate));
    const int end = std::min(buffer.getNumSamples(), static_cast<int>(endSeconds * sampleRate));
    double sumL = 0.0;
    double sumR = 0.0;
    double cross = 0.0;
    double midSum = 0.0;
    double sideSum = 0.0;
    int count = 0;

    for (int i = start; i < end; ++i)
    {
        const auto rawL = buffer.getSample(0, i);
        const auto rawR = buffer.getSample(1, i);
        if (! std::isfinite(rawL))
            ++m.nonFinite;
        if (! std::isfinite(rawR))
            ++m.nonFinite;
        const auto l = std::isfinite(rawL) ? static_cast<double>(rawL) : 0.0;
        const auto r = std::isfinite(rawR) ? static_cast<double>(rawR) : 0.0;
        sumL += l * l;
        sumR += r * r;
        cross += l * r;
        const auto mid = (l + r) * 0.5;
        const auto side = (l - r) * 0.5;
        midSum += mid * mid;
        sideSum += side * side;
        ++count;
    }

    const auto leftRms = std::sqrt(sumL / static_cast<double>(std::max(1, count)));
    const auto rightRms = std::sqrt(sumR / static_cast<double>(std::max(1, count)));
    m.leftRmsDb = gainToDb(leftRms);
    m.rightRmsDb = gainToDb(rightRms);
    m.diffDb = m.leftRmsDb - m.rightRmsDb;
    m.correlation = (sumL > 1.0e-18 && sumR > 1.0e-18) ? cross / std::sqrt(sumL * sumR) : 0.0;
    m.sideToMidDb = gainToDb(std::sqrt(sideSum / static_cast<double>(std::max(1, count))))
        - gainToDb(std::sqrt(midSum / static_cast<double>(std::max(1, count))));
    return m;
}

void printMetric(const std::string& name, const SegmentMetrics& m)
{
    std::cout << std::fixed << std::setprecision(4)
              << name
              << " l=" << m.leftRmsDb
              << " r=" << m.rightRmsDb
              << " diff=" << m.diffDb
              << " corr=" << m.correlation
              << " side_mid=" << m.sideToMidDb
              << " nonfinite=" << m.nonFinite
              << "\n";
}

void writeMetric(std::ofstream& os, const char* name, const SegmentMetrics& m, bool last)
{
    os << "    \"" << name << "\": {"
       << "\"left_rms_db\": " << m.leftRmsDb
       << ", \"right_rms_db\": " << m.rightRmsDb
       << ", \"diff_db\": " << m.diffDb
       << ", \"correlation\": " << m.correlation
       << ", \"side_to_mid_db\": " << m.sideToMidDb
       << ", \"non_finite\": " << m.nonFinite
       << "}" << (last ? "\n" : ",\n");
}
} // namespace

int main()
{
    std::filesystem::create_directories("Docs/Phase4/OneSidedMicHold");

    const auto right128 = render(makeScenario(Scenario::rightHold), 128);
    const auto left128 = render(makeScenario(Scenario::leftHold), 128);
    const auto stereo128 = render(makeScenario(Scenario::trueStereo), 128);
    const auto transition128 = render(makeScenario(Scenario::rightToTrueStereo), 128);

    const auto rightLoud = measureSegment(right128, 0.35, 1.10);
    const auto rightQuietGap = measureSegment(right128, 2.10, 4.55);
    const auto rightSecondPhrase = measureSegment(right128, 5.00, 5.75);
    const auto leftQuietGap = measureSegment(left128, 2.10, 4.55);
    const auto trueStereo = measureSegment(stereo128, 1.00, 4.50);
    const auto transitionLockedGap = measureSegment(transition128, 2.10, 4.55);
    const auto transitionStereoLate = measureSegment(transition128, 6.20, 8.50);

    printMetric("right_loud", rightLoud);
    printMetric("right_quiet_gap", rightQuietGap);
    printMetric("right_second_phrase", rightSecondPhrase);
    printMetric("left_quiet_gap", leftQuietGap);
    printMetric("true_stereo", trueStereo);
    printMetric("transition_locked_gap", transitionLockedGap);
    printMetric("transition_stereo_late", transitionStereoLate);

    bool lowBuffersStable = true;
    for (const auto blockSize : { 32, 64, 256, 512 })
    {
        const auto output = render(makeScenario(Scenario::rightHold), blockSize);
        const auto gap = measureSegment(output, 2.10, 4.55);
        printMetric("right_quiet_gap_low_buffer_" + std::to_string(blockSize), gap);
        lowBuffersStable = lowBuffersStable
            && std::abs(gap.diffDb) < 0.45
            && gap.correlation > 0.985
            && gap.sideToMidDb < -25.0
            && gap.nonFinite == 0;
    }

    const auto rightLoudCentered = std::abs(rightLoud.diffDb) < 0.35 && rightLoud.correlation > 0.985;
    const auto rightGapHeld = std::abs(rightQuietGap.diffDb) < 0.45 && rightQuietGap.correlation > 0.985 && rightQuietGap.sideToMidDb < -25.0;
    const auto rightSecondPhraseCentered = std::abs(rightSecondPhrase.diffDb) < 0.35 && rightSecondPhrase.correlation > 0.985;
    const auto leftGapHeld = std::abs(leftQuietGap.diffDb) < 0.45 && leftQuietGap.correlation > 0.985 && leftQuietGap.sideToMidDb < -25.0;
    const auto stereoPreserved = trueStereo.correlation < 0.95 && trueStereo.sideToMidDb > -18.0;
    const auto transitionGapHeld = std::abs(transitionLockedGap.diffDb) < 0.45 && transitionLockedGap.correlation > 0.985;
    const auto transitionRestoredStereo = transitionStereoLate.correlation < 0.95 && transitionStereoLate.sideToMidDb > -18.0;

    std::ofstream os("Docs/Phase4/OneSidedMicHold/one_sided_mic_hold_probe.json");
    os << std::fixed << std::setprecision(4)
       << "{\n"
       << "  \"segments\": {\n";
    writeMetric(os, "right_loud", rightLoud, false);
    writeMetric(os, "right_quiet_gap", rightQuietGap, false);
    writeMetric(os, "right_second_phrase", rightSecondPhrase, false);
    writeMetric(os, "left_quiet_gap", leftQuietGap, false);
    writeMetric(os, "true_stereo", trueStereo, false);
    writeMetric(os, "transition_locked_gap", transitionLockedGap, false);
    writeMetric(os, "transition_stereo_late", transitionStereoLate, true);
    os << "  },\n"
       << "  \"pass_flags\": {\n"
       << "    \"right_loud_centered\": " << (rightLoudCentered ? "true" : "false") << ",\n"
       << "    \"right_gap_held\": " << (rightGapHeld ? "true" : "false") << ",\n"
       << "    \"right_second_phrase_centered\": " << (rightSecondPhraseCentered ? "true" : "false") << ",\n"
       << "    \"left_gap_held\": " << (leftGapHeld ? "true" : "false") << ",\n"
       << "    \"stereo_preserved\": " << (stereoPreserved ? "true" : "false") << ",\n"
       << "    \"transition_gap_held\": " << (transitionGapHeld ? "true" : "false") << ",\n"
       << "    \"transition_restored_stereo\": " << (transitionRestoredStereo ? "true" : "false") << ",\n"
       << "    \"low_buffers_stable\": " << (lowBuffersStable ? "true" : "false") << "\n"
       << "  }\n"
       << "}\n";

    const auto pass = rightLoudCentered
        && rightGapHeld
        && rightSecondPhraseCentered
        && leftGapHeld
        && stereoPreserved
        && transitionGapHeld
        && transitionRestoredStereo
        && lowBuffersStable;

    std::cout << "one_sided_mic_hold_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
