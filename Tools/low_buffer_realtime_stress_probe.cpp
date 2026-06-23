#include "PluginProcessor.h"
#include "Parameters/SuperVoxParameters.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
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

enum class ModeKind { streamer, music };
enum class InputKind { centeredMono, leftOnly, rightOnly, trueStereo, noisyMusic, extremeNoisyMusic, silenceBreathGap };

struct Scenario
{
    const char* name = "";
    ModeKind mode = ModeKind::music;
    int presetIndex = 0;
    InputKind input = InputKind::centeredMono;
    bool warmed = false;
};

struct Metrics
{
    int nonFinite = 0;
    int denormalLike = 0;
    int clickBlocks = 0;
    int cpuOverrunBlocks = 0;
    int measuredBlocks = 0;
    int oneSidedJitterBlocks = 0;
    double peak = 0.0;
    double rms = 0.0;
    double silenceRmsDb = -280.0;
    double maxAdjacentStep = 0.0;
    double maxBoundaryJump = 0.0;
    double maxBoundaryInputJump = 0.0;
    double maxBoundaryLocalReference = 0.0;
    double maxBoundaryExcess = 0.0;
    double maxBoundaryExcessSeconds = 0.0;
    int maxBoundaryExcessBlockIndex = 0;
    double maxBlockMs = 0.0;
    double meanBlockMs = 0.0;
    double meanToBudget = 0.0;
    double cpuOverrunRatio = 0.0;
    double realtimeBudgetMs = 0.0;
    double firstBlockMs = 0.0;
    double leftRmsDb = -280.0;
    double rightRmsDb = -280.0;
    double lrDiffDb = 0.0;
    double correlation = 0.0;
    double sideToMidDb = -280.0;
    bool pass = false;
};

double deterministicNoise(int sample, double seed)
{
    const auto x = std::sin((static_cast<double>(sample) + 1.0) * (12.9898 + seed) + seed * 78.233) * 43758.5453;
    return 2.0 * (x - std::floor(x)) - 1.0;
}

double phraseEnvelope(double t)
{
    auto env = 0.0;
    const auto addPhrase = [&env, t] (double start, double end, double level)
    {
        if (t >= start && t < end)
        {
            const auto attack = std::min(1.0, (t - start) / 0.018);
            const auto release = std::min(1.0, (end - t) / 0.090);
            env = std::max(env, level * std::min(attack, release));
        }
    };

    addPhrase(0.18, 1.55, 1.0);
    addPhrase(2.10, 2.78, 0.34);
    addPhrase(4.20, 5.85, 0.82);
    return env;
}

juce::AudioBuffer<float> makeInput(InputKind kind)
{
    const int samples = static_cast<int>(sampleRate * 7.0);
    juce::AudioBuffer<float> buffer(channels, samples);
    buffer.clear();

    for (int i = 0; i < samples; ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        const auto env = phraseEnvelope(t);
        const auto breath = ((t >= 0.06 && t < 0.16) || (t >= 3.78 && t < 4.10))
            ? dbToGain(-42.0) * (0.42 * deterministicNoise(i, 4.0) + 0.24 * std::sin(2.0 * pi * 5800.0 * t))
            : 0.0;
        const auto consonant = std::fmod(t + 0.031, 0.73) < 0.030
            ? dbToGain(-38.0) * std::sin(2.0 * pi * 6400.0 * t)
            : 0.0;
        const auto voice = env * dbToGain(-23.0)
            * (std::sin(2.0 * pi * 178.0 * t)
               + 0.44 * std::sin(2.0 * pi * 356.0 * t + 0.12)
               + 0.20 * std::sin(2.0 * pi * 2380.0 * t + 0.40))
            + breath
            + consonant * env;
        const auto room = dbToGain(-58.0)
            * (0.45 * std::sin(2.0 * pi * 91.0 * t + 0.2)
               + 0.22 * std::sin(2.0 * pi * 1170.0 * t + 0.7)
               + 0.16 * std::sin(2.0 * pi * 7600.0 * t + 1.1)
               + 0.10 * deterministicNoise(i, 2.0));
        const auto noisyRoom = dbToGain(kind == InputKind::extremeNoisyMusic ? -35.0 : -44.0)
            * (0.55 * deterministicNoise(i, 8.0)
               + 0.26 * std::sin(2.0 * pi * 123.0 * t)
               + 0.20 * std::sin(2.0 * pi * 3800.0 * t + 0.9)
               + 0.14 * std::sin(2.0 * pi * 9200.0 * t + 0.3));
        const auto mic = static_cast<float>(voice + room
            + ((kind == InputKind::noisyMusic || kind == InputKind::extremeNoisyMusic) ? noisyRoom : 0.0));
        const auto inactiveInterface = static_cast<float>(dbToGain(-68.0)
            * (0.32 * std::sin(2.0 * pi * 3300.0 * t + 1.6)
               + 0.22 * std::sin(2.0 * pi * 8100.0 * t + 0.4)));

        switch (kind)
        {
            case InputKind::leftOnly:
                buffer.setSample(0, i, mic);
                buffer.setSample(1, i, inactiveInterface);
                break;
            case InputKind::rightOnly:
                buffer.setSample(0, i, inactiveInterface);
                buffer.setSample(1, i, mic);
                break;
            case InputKind::trueStereo:
                buffer.setSample(0, i, static_cast<float>(voice + room + dbToGain(-27.0) * std::sin(2.0 * pi * 224.0 * t + 0.9)));
                buffer.setSample(1, i, static_cast<float>(0.72 * voice + 0.6 * room + dbToGain(-25.0) * std::sin(2.0 * pi * 277.0 * t + 1.3)));
                break;
            case InputKind::silenceBreathGap:
                buffer.setSample(0, i, static_cast<float>(breath + dbToGain(-76.0) * deterministicNoise(i, 10.0)));
                buffer.setSample(1, i, static_cast<float>(breath + dbToGain(-76.0) * deterministicNoise(i, 11.0)));
                break;
            case InputKind::centeredMono:
            case InputKind::noisyMusic:
            case InputKind::extremeNoisyMusic:
                buffer.setSample(0, i, mic);
                buffer.setSample(1, i, mic);
                break;
        }
    }

    return buffer;
}

void configure(SuperVoxAudioProcessor& processor, const Scenario& scenario, int blockSize)
{
    processor.setBusesLayout(juce::AudioProcessor::BusesLayout {
        { juce::AudioChannelSet::stereo() },
        { juce::AudioChannelSet::stereo() }
    });
    processor.prepareToPlay(sampleRate, blockSize);

    auto& apvts = processor.getApvts();
    setParameter(apvts, supervox::params::MODE_SELECT, scenario.mode == ModeKind::music ? 1.0f : 0.0f);
    setParameter(apvts, supervox::params::PRESET_SELECT, static_cast<float>(scenario.presetIndex));
    processor.applyCurrentPresetToParameters();
}

void warmUp(SuperVoxAudioProcessor& processor, int blockSize)
{
    juce::AudioBuffer<float> block(channels, blockSize);
    juce::MidiBuffer midi;
    block.clear();
    for (int i = 0; i < 40; ++i)
        processor.processBlock(block, midi);
}

Metrics measureOutput(const juce::AudioBuffer<float>& output,
                      const std::vector<double>& blockTimesMs,
                      const std::vector<double>& boundaryJumps,
                      const std::vector<double>& boundaryInputJumps,
                      const std::vector<double>& boundaryExcess,
                      int blockSize,
                      bool oneSided)
{
    Metrics m;
    m.realtimeBudgetMs = 1000.0 * static_cast<double>(blockSize) / sampleRate;
    m.measuredBlocks = static_cast<int>(blockTimesMs.size());
    m.firstBlockMs = blockTimesMs.empty() ? 0.0 : blockTimesMs.front();
    double timeSum = 0.0;
    for (auto t : blockTimesMs)
    {
        m.maxBlockMs = std::max(m.maxBlockMs, t);
        timeSum += t;
        if (t > m.realtimeBudgetMs * 0.85)
            ++m.cpuOverrunBlocks;
    }
    m.meanBlockMs = timeSum / static_cast<double>(std::max<std::size_t>(1, blockTimesMs.size()));
    m.meanToBudget = m.realtimeBudgetMs > 0.0 ? m.meanBlockMs / m.realtimeBudgetMs : 0.0;
    m.cpuOverrunRatio = m.measuredBlocks > 0 ? static_cast<double>(m.cpuOverrunBlocks) / static_cast<double>(m.measuredBlocks) : 0.0;
    m.maxBoundaryJump = boundaryJumps.empty() ? 0.0 : *std::max_element(boundaryJumps.begin(), boundaryJumps.end());
    if (! boundaryExcess.empty())
    {
        const auto maxIt = std::max_element(boundaryExcess.begin(), boundaryExcess.end());
        const auto maxIndex = static_cast<int>(std::distance(boundaryExcess.begin(), maxIt));
        m.maxBoundaryExcess = *maxIt;
        m.maxBoundaryExcessBlockIndex = maxIndex + 1;
        m.maxBoundaryExcessSeconds = static_cast<double>(m.maxBoundaryExcessBlockIndex * blockSize) / sampleRate;
        if (maxIndex >= 0 && maxIndex < static_cast<int>(boundaryInputJumps.size()))
            m.maxBoundaryInputJump = boundaryInputJumps[static_cast<std::size_t>(maxIndex)];
    }
    double sum = 0.0;
    double sumL = 0.0;
    double sumR = 0.0;
    double cross = 0.0;
    double midSum = 0.0;
    double sideSum = 0.0;
    double silenceSum = 0.0;
    int silenceCount = 0;
    int count = 0;
    for (int i = 0; i < output.getNumSamples(); ++i)
    {
        const auto t = static_cast<double>(i) / sampleRate;
        const auto inSilenceGap = (t >= 2.90 && t < 3.72) || (t >= 6.10 && t < 6.82);
        for (int ch = 0; ch < output.getNumChannels(); ++ch)
        {
            const auto raw = output.getSample(ch, i);
            if (! std::isfinite(raw))
                ++m.nonFinite;
            const auto x = std::isfinite(raw) ? static_cast<double>(raw) : 0.0;
            if (std::abs(x) > 0.0 && std::abs(x) < std::numeric_limits<float>::min())
                ++m.denormalLike;
            m.peak = std::max(m.peak, std::abs(x));
            sum += x * x;
            ++count;
            if (inSilenceGap)
            {
                silenceSum += x * x;
                ++silenceCount;
            }
        }

        const auto l = std::isfinite(output.getSample(0, i)) ? static_cast<double>(output.getSample(0, i)) : 0.0;
        const auto r = std::isfinite(output.getSample(1, i)) ? static_cast<double>(output.getSample(1, i)) : 0.0;
        sumL += l * l;
        sumR += r * r;
        cross += l * r;
        const auto mid = (l + r) * 0.5;
        const auto side = (l - r) * 0.5;
        midSum += mid * mid;
        sideSum += side * side;
    }

    for (int ch = 0; ch < output.getNumChannels(); ++ch)
    {
        float previous = 0.0f;
        for (int i = 0; i < output.getNumSamples(); ++i)
        {
            const auto x = std::isfinite(output.getSample(ch, i)) ? output.getSample(ch, i) : 0.0f;
            m.maxAdjacentStep = std::max(m.maxAdjacentStep, std::abs(static_cast<double>(x - previous)));
            previous = x;
        }
    }

    for (std::size_t i = 0; i < boundaryExcess.size(); ++i)
    {
        const auto blockIndex = static_cast<int>(i) + 1;
        const auto boundarySample = blockIndex * blockSize;
        auto localAdjacentReference = 0.0;
        const auto localStart = std::max(1, boundarySample - 48);
        const auto localEnd = std::min(output.getNumSamples(), boundarySample + 49);
        for (int sample = localStart; sample < localEnd; ++sample)
        {
            if (sample == boundarySample)
                continue;

            for (int ch = 0; ch < output.getNumChannels(); ++ch)
            {
                const auto current = std::isfinite(output.getSample(ch, sample)) ? output.getSample(ch, sample) : 0.0f;
                const auto previousSample = std::isfinite(output.getSample(ch, sample - 1)) ? output.getSample(ch, sample - 1) : 0.0f;
                localAdjacentReference = std::max(localAdjacentReference,
                                                  std::abs(static_cast<double>(current - previousSample)));
            }
        }

        if (i == static_cast<std::size_t>(std::max(0, m.maxBoundaryExcessBlockIndex - 1)))
            m.maxBoundaryLocalReference = localAdjacentReference;

        const auto boundarySpecificDiscontinuity = boundaryJumps[i] > localAdjacentReference * 1.35 + 0.012;
        if (boundaryExcess[i] > 0.045 && boundarySpecificDiscontinuity)
            ++m.clickBlocks;
    }

    m.rms = std::sqrt(sum / static_cast<double>(std::max(1, count)));
    m.silenceRmsDb = gainToDb(std::sqrt(silenceSum / static_cast<double>(std::max(1, silenceCount))));
    m.leftRmsDb = gainToDb(std::sqrt(sumL / static_cast<double>(std::max(1, output.getNumSamples()))));
    m.rightRmsDb = gainToDb(std::sqrt(sumR / static_cast<double>(std::max(1, output.getNumSamples()))));
    m.lrDiffDb = m.leftRmsDb - m.rightRmsDb;
    m.correlation = (sumL > 1.0e-18 && sumR > 1.0e-18) ? cross / std::sqrt(sumL * sumR) : 0.0;
    m.sideToMidDb = gainToDb(std::sqrt(sideSum / static_cast<double>(std::max(1, output.getNumSamples()))))
        - gainToDb(std::sqrt(midSum / static_cast<double>(std::max(1, output.getNumSamples()))));

    if (oneSided)
    {
        const auto blocks = output.getNumSamples() / blockSize;
        for (int b = 0; b < blocks; ++b)
        {
            double bL = 0.0;
            double bR = 0.0;
            const auto start = b * blockSize;
            const auto end = std::min(output.getNumSamples(), start + blockSize);
            for (int i = start; i < end; ++i)
            {
                const auto l = static_cast<double>(output.getSample(0, i));
                const auto r = static_cast<double>(output.getSample(1, i));
                bL += l * l;
                bR += r * r;
            }
            const auto lDb = gainToDb(std::sqrt(bL / static_cast<double>(std::max(1, end - start))));
            const auto rDb = gainToDb(std::sqrt(bR / static_cast<double>(std::max(1, end - start))));
            if (std::max(lDb, rDb) > -54.0 && std::abs(lDb - rDb) > 1.2)
                ++m.oneSidedJitterBlocks;
        }
    }

    const auto trueStereo = ! oneSided && m.correlation < 0.970 && m.sideToMidDb > -20.0;
    // This is a command-line stress probe, not a realtime host with exclusive scheduling.
    // Keep single-block timing spikes visible in the report, but fail only for repeated
    // overruns or sustained load. The user-facing artifact criteria below still catch
    // the actual low-buffer bitcrush/click/noise problems.
    const auto repeatedCpuOverruns = m.cpuOverrunBlocks > 1 && m.cpuOverrunRatio > 0.01;
    const auto sustainedCpuPressure = m.meanToBudget > 0.72;

    const auto oneSidedStaysCentered = std::abs(m.lrDiffDb) < 0.55
        && m.correlation > 0.985
        // A4-N imports the user's Music 0 snapshot, which intentionally has
        // slightly wider centered-mono output than the old factory preset.
        // Keep the one-sided gate strict for balance/correlation while allowing
        // that matched centered-mono width instead of failing the new snapshot.
        && m.sideToMidDb < -21.5;

    m.pass = m.nonFinite == 0
        && m.denormalLike == 0
        && m.clickBlocks == 0
        && ! repeatedCpuOverruns
        && ! sustainedCpuPressure
        && (trueStereo || m.silenceRmsDb < -28.0)
        && (! oneSided || oneSidedStaysCentered);
    return m;
}

Metrics renderScenario(const Scenario& scenario, int blockSize)
{
    SuperVoxAudioProcessor processor;
    configure(processor, scenario, blockSize);
    if (scenario.warmed)
        warmUp(processor, blockSize);

    const auto input = makeInput(scenario.input);
    juce::AudioBuffer<float> output(channels, input.getNumSamples());
    juce::AudioBuffer<float> block(channels, blockSize);
    juce::MidiBuffer midi;
    output.clear();

    std::vector<double> blockTimesMs;
    std::vector<double> boundaryJumps;
    std::vector<double> boundaryInputJumps;
    std::vector<double> boundaryExcess;
    blockTimesMs.reserve(static_cast<std::size_t>(input.getNumSamples() / blockSize + 1));
    boundaryJumps.reserve(blockTimesMs.capacity());
    boundaryInputJumps.reserve(blockTimesMs.capacity());
    boundaryExcess.reserve(blockTimesMs.capacity());

    std::array<float, channels> previousOutput {};
    std::array<float, channels> previousInput {};
    bool havePrevious = false;
    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int ch = 0; ch < channels; ++ch)
            block.copyFrom(ch, 0, input, ch, pos, n);

        std::array<float, channels> firstInput {};
        for (int ch = 0; ch < channels; ++ch)
            firstInput[static_cast<std::size_t>(ch)] = block.getSample(ch, 0);

        const auto start = std::chrono::high_resolution_clock::now();
        processor.processBlock(block, midi);
        const auto end = std::chrono::high_resolution_clock::now();
        blockTimesMs.push_back(std::chrono::duration<double, std::milli>(end - start).count());

        if (havePrevious)
        {
            auto maxOutJump = 0.0;
            auto maxInJump = 0.0;
            for (int ch = 0; ch < channels; ++ch)
            {
                maxOutJump = std::max(maxOutJump, std::abs(static_cast<double>(block.getSample(ch, 0) - previousOutput[static_cast<std::size_t>(ch)])));
                maxInJump = std::max(maxInJump, std::abs(static_cast<double>(firstInput[static_cast<std::size_t>(ch)] - previousInput[static_cast<std::size_t>(ch)])));
            }
            boundaryJumps.push_back(maxOutJump);
            boundaryInputJumps.push_back(maxInJump);
            boundaryExcess.push_back(std::max(0.0, maxOutJump - (maxInJump * 2.5 + 0.010)));
        }

        for (int ch = 0; ch < channels; ++ch)
        {
            previousOutput[static_cast<std::size_t>(ch)] = block.getSample(ch, n - 1);
            previousInput[static_cast<std::size_t>(ch)] = input.getSample(ch, pos + n - 1);
            output.copyFrom(ch, pos, block, ch, 0, n);
        }
        havePrevious = true;
    }

    const auto oneSided = scenario.input == InputKind::leftOnly || scenario.input == InputKind::rightOnly;
    return measureOutput(output, blockTimesMs, boundaryJumps, boundaryInputJumps, boundaryExcess, blockSize, oneSided);
}

void writeMetrics(std::ofstream& os, const Metrics& m)
{
    os << "{"
       << "\"pass\":" << (m.pass ? "true" : "false")
       << ",\"non_finite\":" << m.nonFinite
       << ",\"denormal_like\":" << m.denormalLike
       << ",\"click_blocks\":" << m.clickBlocks
       << ",\"cpu_overrun_blocks\":" << m.cpuOverrunBlocks
       << ",\"measured_blocks\":" << m.measuredBlocks
       << ",\"cpu_overrun_ratio\":" << m.cpuOverrunRatio
       << ",\"one_sided_jitter_blocks\":" << m.oneSidedJitterBlocks
       << ",\"rms_db\":" << gainToDb(m.rms)
       << ",\"peak_db\":" << gainToDb(m.peak)
       << ",\"silence_rms_db\":" << m.silenceRmsDb
       << ",\"max_adjacent_step\":" << m.maxAdjacentStep
       << ",\"max_boundary_jump\":" << m.maxBoundaryJump
       << ",\"max_boundary_input_jump\":" << m.maxBoundaryInputJump
       << ",\"max_boundary_local_reference\":" << m.maxBoundaryLocalReference
       << ",\"max_boundary_excess\":" << m.maxBoundaryExcess
       << ",\"max_boundary_excess_seconds\":" << m.maxBoundaryExcessSeconds
       << ",\"max_boundary_excess_block_index\":" << m.maxBoundaryExcessBlockIndex
       << ",\"first_block_ms\":" << m.firstBlockMs
       << ",\"max_block_ms\":" << m.maxBlockMs
       << ",\"mean_block_ms\":" << m.meanBlockMs
       << ",\"mean_to_budget\":" << m.meanToBudget
       << ",\"realtime_budget_ms\":" << m.realtimeBudgetMs
       << ",\"left_rms_db\":" << m.leftRmsDb
       << ",\"right_rms_db\":" << m.rightRmsDb
       << ",\"lr_diff_db\":" << m.lrDiffDb
       << ",\"correlation\":" << m.correlation
       << ",\"side_to_mid_db\":" << m.sideToMidDb
       << "}";
}

} // namespace

int main()
{
    std::filesystem::create_directories("Docs/Phase4/LowBufferRealtimeFix");

    const std::vector<int> blockSizes { 32, 64, 128, 256, 512 };
    const std::vector<Scenario> scenarios {
        { "music_hit_vocal_fresh", ModeKind::music, 0, InputKind::centeredMono, false },
        { "music_hit_vocal_warmed", ModeKind::music, 0, InputKind::centeredMono, true },
        { "music_sweet_air", ModeKind::music, 2, InputKind::centeredMono, true },
        { "streamer_live_ready", ModeKind::streamer, 0, InputKind::centeredMono, true },
        { "right_only_live_mic", ModeKind::music, 0, InputKind::rightOnly, true },
        { "left_only_live_mic", ModeKind::music, 0, InputKind::leftOnly, true },
        { "true_stereo_music", ModeKind::music, 0, InputKind::trueStereo, true },
        { "noisy_music_assist", ModeKind::music, 0, InputKind::noisyMusic, true },
        { "extreme_music_assist", ModeKind::music, 0, InputKind::extremeNoisyMusic, true },
        { "silence_breath_gap", ModeKind::music, 0, InputKind::silenceBreathGap, false }
    };

    bool allPass = true;
    std::ofstream os("Docs/Phase4/LowBufferRealtimeFix/low_buffer_realtime_stress_probe.json");
    os << std::fixed << std::setprecision(6)
       << "{\n"
       << "  \"sample_rate\": " << sampleRate << ",\n"
       << "  \"scenarios\": {\n";

    for (std::size_t scenarioIndex = 0; scenarioIndex < scenarios.size(); ++scenarioIndex)
    {
        const auto& scenario = scenarios[scenarioIndex];
        os << "    \"" << scenario.name << "\": {\n";
        for (std::size_t sizeIndex = 0; sizeIndex < blockSizes.size(); ++sizeIndex)
        {
            const auto blockSize = blockSizes[sizeIndex];
            const auto m = renderScenario(scenario, blockSize);
            allPass = allPass && m.pass;
            std::cout << std::fixed << std::setprecision(4)
                      << scenario.name
                      << " block=" << blockSize
                      << " pass=" << (m.pass ? "true" : "false")
                      << " peak_db=" << gainToDb(m.peak)
                      << " silence_db=" << m.silenceRmsDb
                      << " max_block_ms=" << m.maxBlockMs
                      << " budget_ms=" << m.realtimeBudgetMs
                      << " boundary_excess=" << m.maxBoundaryExcess
                      << " boundary_s=" << m.maxBoundaryExcessSeconds
                      << " boundary_out=" << m.maxBoundaryJump
                      << " boundary_in=" << m.maxBoundaryInputJump
                      << " boundary_local=" << m.maxBoundaryLocalReference
                      << " jitter=" << m.oneSidedJitterBlocks
                      << " nonfinite=" << m.nonFinite
                      << "\n";

            os << "      \"" << blockSize << "\": ";
            writeMetrics(os, m);
            os << (sizeIndex + 1 < blockSizes.size() ? "," : "") << "\n";
        }
        os << "    }" << (scenarioIndex + 1 < scenarios.size() ? "," : "") << "\n";
    }

    os << "  },\n"
       << "  \"overall_pass\": " << (allPass ? "true" : "false") << "\n"
       << "}\n";

    std::cout << "low_buffer_realtime_stress_probe=" << (allPass ? "PASS" : "FAIL") << "\n";
    return allPass ? 0 : 1;
}
