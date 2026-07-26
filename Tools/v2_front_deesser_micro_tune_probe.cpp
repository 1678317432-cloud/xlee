#include "DSP/SuperDSPBase.h"

#include <cmath>
#include <iostream>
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

double deterministicNoise(int sample)
{
    auto x = static_cast<unsigned int>(sample) * 1664525u + 1013904223u;
    x ^= x >> 11;
    return static_cast<double>(x & 0xffffu) / 32768.0 - 1.0;
}

double phraseEnv(double t)
{
    if (t >= 0.25 && t < 0.42)
        return (t - 0.25) / 0.17;
    if (t >= 0.42 && t < 2.62)
        return 1.0;
    if (t >= 2.62 && t < 3.35)
        return std::exp(-(t - 2.62) / 0.54);
    return 0.0;
}

juce::AudioBuffer<float> makeSibilantVocal(bool loud)
{
    const int sampleCount = static_cast<int>(4.0 * sampleRate);
    juce::AudioBuffer<float> buffer(channels, sampleCount);
    buffer.clear();

    const auto bodyDb = loud ? -17.5 : -24.0;
    const auto sibilanceDb = loud ? -27.5 : -33.0;

    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto env = phraseEnv(t);
        const auto vibrato = 1.0 + 0.018 * std::sin(2.0 * pi * 5.1 * t);
        const auto f0 = (loud ? 188.0 : 228.0) * vibrato;
        const auto voice = env * dbToGain(bodyDb)
            * (std::sin(2.0 * pi * f0 * t)
               + 0.44 * std::sin(2.0 * pi * f0 * 2.0 * t + 0.2)
               + 0.24 * std::sin(2.0 * pi * 1180.0 * t + 0.4)
               + 0.13 * std::sin(2.0 * pi * 2850.0 * t + 0.7)
               + 0.030 * std::sin(2.0 * pi * 12500.0 * t));

        const auto sEvent = ((t >= 0.82 && t < 0.96) || (t >= 1.52 && t < 1.66) || (t >= 2.18 && t < 2.32))
            ? std::sin(pi * (std::fmod(t, 0.70) / 0.70))
            : 0.0;
        const auto sibilance = sEvent * dbToGain(sibilanceDb)
            * (0.62 * std::sin(2.0 * pi * 5750.0 * t)
               + 0.76 * std::sin(2.0 * pi * 7200.0 * t + 0.3)
               + 0.46 * std::sin(2.0 * pi * 9200.0 * t + 1.1));
        const auto air = (t >= 2.70 && t < 3.08)
            ? dbToGain(-48.0) * (0.56 * std::sin(2.0 * pi * 12400.0 * t)
                                 + 0.40 * std::sin(2.0 * pi * 15400.0 * t))
            : 0.0;
        const auto hiss = dbToGain(-70.0) * deterministicNoise(sample + 19);
        const auto value = static_cast<float>(voice + sibilance + air + hiss);
        buffer.setSample(0, sample, value);
        buffer.setSample(1, sample, value);
    }

    return buffer;
}

supervox::dsp::RealtimeState frontState(supervox::params::ModeSelect mode,
                                        float goAmount,
                                        bool air,
                                        supervox::core::SpecialFxType fx = supervox::core::SpecialFxType::none)
{
    supervox::dsp::RealtimeState state;
    state.mode = mode;
    state.goAmount = goAmount;
    state.specialFxType = fx;
    state.eqEnable = false;
    state.compEnable = false;
    state.airExciterEnable = air;
    state.airMix = air ? 0.72f : 0.0f;
    state.airFreqHz = 11000.0f;
    state.smartEqMix = 0.70f;
    state.crushAmount = 0.0f;
    state.colorDrive = 0.0f;
    state.parallelCompAmount = 0.0f;
    state.widenerAmount = 0.0f;
    state.spaceAmount = 0.0f;
    state.delayAmount = 0.0f;
    state.delayFeedback = 0.0f;
    state.reverbMix = 0.0f;
    state.tubeMod1 = false;
    state.tubeMod2 = false;
    return state;
}

juce::AudioBuffer<float> render(const juce::AudioBuffer<float>& input,
                                const supervox::dsp::RealtimeState& state,
                                int blockSize,
                                float* maximumMainDeEssReductionDb = nullptr)
{
    supervox::dsp::SuperDSPBase dsp;
    dsp.prepare({ sampleRate, static_cast<juce::uint32>(blockSize), channels });
    dsp.reset();

    juce::AudioBuffer<float> output(channels, input.getNumSamples());
    juce::AudioBuffer<float> block(channels, blockSize);
    output.clear();

    for (int pos = 0; pos < input.getNumSamples(); pos += blockSize)
    {
        const auto n = std::min(blockSize, input.getNumSamples() - pos);
        block.clear();
        for (int channel = 0; channel < channels; ++channel)
            block.copyFrom(channel, 0, input, channel, pos, n);
        dsp.process(block, state);
        if (maximumMainDeEssReductionDb != nullptr)
            *maximumMainDeEssReductionDb = juce::jmax(*maximumMainDeEssReductionDb,
                                                      dsp.getLastMainDeEssReductionDb());
        for (int channel = 0; channel < channels; ++channel)
            output.copyFrom(channel, pos, block, channel, 0, n);
    }

    return output;
}

double bandRmsDb(const juce::AudioBuffer<float>& buffer,
                 double lowHz,
                 double highHz,
                 double startSeconds,
                 double endSeconds)
{
    const auto start = std::max(0, static_cast<int>(startSeconds * sampleRate));
    const auto end = std::min(buffer.getNumSamples(), static_cast<int>(endSeconds * sampleRate));
    const auto lowCoeff = 1.0 - std::exp(-2.0 * pi * lowHz / sampleRate);
    const auto highCoeff = highHz >= sampleRate * 0.49 ? 0.0 : 1.0 - std::exp(-2.0 * pi * highHz / sampleRate);

    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        double lowState = 0.0;
        double highState = 0.0;
        for (int sample = 0; sample < end; ++sample)
        {
            const auto x = static_cast<double>(buffer.getSample(channel, sample));
            lowState += lowCoeff * (x - lowState);
            if (highHz < sampleRate * 0.49)
                highState += highCoeff * (x - highState);

            if (sample >= start)
            {
                const auto band = highHz >= sampleRate * 0.49 ? x - lowState : highState - lowState;
                sum += band * band;
                ++count;
            }
        }
    }

    return gainToDb(std::sqrt(sum / static_cast<double>(std::max(1, count))));
}

double diffRms(const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    double sum = 0.0;
    int count = 0;
    for (int channel = 0; channel < std::min(a.getNumChannels(), b.getNumChannels()); ++channel)
    {
        for (int sample = 0; sample < std::min(a.getNumSamples(), b.getNumSamples()); ++sample)
        {
            const auto d = static_cast<double>(a.getSample(channel, sample)) - static_cast<double>(b.getSample(channel, sample));
            sum += d * d;
            ++count;
        }
    }
    return std::sqrt(sum / static_cast<double>(std::max(1, count)));
}

juce::AudioBuffer<float> differenceBuffer(const juce::AudioBuffer<float>& input,
                                          const juce::AudioBuffer<float>& output)
{
    juce::AudioBuffer<float> diff(std::min(input.getNumChannels(), output.getNumChannels()),
                                  std::min(input.getNumSamples(), output.getNumSamples()));
    for (int channel = 0; channel < diff.getNumChannels(); ++channel)
        for (int sample = 0; sample < diff.getNumSamples(); ++sample)
            diff.setSample(channel, sample, input.getSample(channel, sample) - output.getSample(channel, sample));
    return diff;
}

bool finite(const juce::AudioBuffer<float>& buffer)
{
    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
            if (! std::isfinite(buffer.getSample(channel, sample)))
                return false;
    return true;
}
} // namespace

int main()
{
    const auto cleanFemale = makeSibilantVocal(false);
    const auto loudSpeech = makeSibilantVocal(true);

    auto musicMaximumReductionDb = 0.0f;
    auto streamerMaximumReductionDb = 0.0f;
    auto loudStreamerMaximumReductionDb = 0.0f;
    const auto music = render(cleanFemale,
                              frontState(supervox::params::ModeSelect::vocalist, 0.85f, false),
                              64,
                              &musicMaximumReductionDb);
    const auto streamer = render(cleanFemale,
                                 frontState(supervox::params::ModeSelect::streamer, 0.85f, false),
                                 64,
                                 &streamerMaximumReductionDb);
    const auto loudStreamer = render(loudSpeech,
                                     frontState(supervox::params::ModeSelect::streamer, 0.85f, false),
                                     64,
                                     &loudStreamerMaximumReductionDb);
    const auto musicAir = render(cleanFemale, frontState(supervox::params::ModeSelect::vocalist, 0.85f, true), 64);
    const auto go50 = render(cleanFemale, frontState(supervox::params::ModeSelect::vocalist, 0.50f, true), 64);
    const auto go100 = render(cleanFemale, frontState(supervox::params::ModeSelect::vocalist, 1.0f, true), 64);

    const auto telMusic = render(cleanFemale,
                                 frontState(supervox::params::ModeSelect::vocalist,
                                            0.85f,
                                            false,
                                            supervox::core::SpecialFxType::telephone),
                                 64);
    const auto telStreamer = render(cleanFemale,
                                    frontState(supervox::params::ModeSelect::streamer,
                                               0.85f,
                                               false,
                                               supervox::core::SpecialFxType::telephone),
                                    64);

    const auto musicSibilanceDelta = bandRmsDb(music, 5500.0, 9500.0, 0.80, 2.36)
        - bandRmsDb(cleanFemale, 5500.0, 9500.0, 0.80, 2.36);
    const auto streamerSibilanceDelta = bandRmsDb(streamer, 5500.0, 9500.0, 0.80, 2.36)
        - bandRmsDb(cleanFemale, 5500.0, 9500.0, 0.80, 2.36);
    const auto loudStreamerSibilanceDelta = bandRmsDb(loudStreamer, 5500.0, 9500.0, 0.80, 2.36)
        - bandRmsDb(loudSpeech, 5500.0, 9500.0, 0.80, 2.36);
    const auto musicSibilanceActionDb = bandRmsDb(differenceBuffer(cleanFemale, music), 5500.0, 9500.0, 0.80, 2.36);
    const auto streamerSibilanceActionDb = bandRmsDb(differenceBuffer(cleanFemale, streamer), 5500.0, 9500.0, 0.80, 2.36);
    const auto loudStreamerSibilanceActionDb = bandRmsDb(differenceBuffer(loudSpeech, loudStreamer), 5500.0, 9500.0, 0.80, 2.36);
    const auto musicBodyDelta = bandRmsDb(music, 180.0, 3600.0, 0.48, 2.45)
        - bandRmsDb(cleanFemale, 180.0, 3600.0, 0.48, 2.45);
    const auto streamerBodyDelta = bandRmsDb(streamer, 180.0, 3600.0, 0.48, 2.45)
        - bandRmsDb(cleanFemale, 180.0, 3600.0, 0.48, 2.45);
    const auto loudStreamerBodyDelta = bandRmsDb(loudStreamer, 180.0, 3600.0, 0.48, 2.45)
        - bandRmsDb(loudSpeech, 180.0, 3600.0, 0.48, 2.45);
    const auto musicAirDelta = bandRmsDb(music, 10500.0, 17000.0, 2.70, 3.08)
        - bandRmsDb(cleanFemale, 10500.0, 17000.0, 2.70, 3.08);
    const auto airOnSibilanceDelta = bandRmsDb(musicAir, 5500.0, 9500.0, 0.80, 2.36)
        - bandRmsDb(cleanFemale, 5500.0, 9500.0, 0.80, 2.36);
    const auto airOnHighAirDelta = bandRmsDb(musicAir, 10500.0, 17000.0, 2.70, 3.08)
        - bandRmsDb(cleanFemale, 10500.0, 17000.0, 2.70, 3.08);
    const auto goSibilanceRiseDb = bandRmsDb(go100, 5500.0, 9500.0, 0.80, 2.36)
        - bandRmsDb(go50, 5500.0, 9500.0, 0.80, 2.36);
    const auto telephoneModeDiff = diffRms(telMusic, telStreamer);

    const auto finitePass = finite(music) && finite(streamer) && finite(loudStreamer) && finite(musicAir)
        && finite(go50) && finite(go100) && finite(telMusic) && finite(telStreamer);
    const auto musicSibilancePass = musicSibilanceDelta < streamerSibilanceDelta - 0.15
        && musicSibilanceDelta < musicBodyDelta - 0.20
        && musicMaximumReductionDb >= streamerMaximumReductionDb + 1.0f;
    const auto streamerGentlePass = streamerBodyDelta > -0.30
        && loudStreamerBodyDelta > -0.45
        && streamerSibilanceDelta < streamerBodyDelta + 0.20
        && streamerMaximumReductionDb > 0.30f;
    const auto loudStreamerPass = loudStreamerMaximumReductionDb > 0.30f;
    const auto bodyAirPass = musicBodyDelta > -0.25 && musicAirDelta > -0.45;
    const auto airOnPass = airOnSibilanceDelta < 2.20 && airOnHighAirDelta > 0.80;
    const auto goPass = goSibilanceRiseDb < 2.60;
    const auto telephonePass = telephoneModeDiff < 1.0e-7;

    std::cout << "music_sibilance_delta_db=" << musicSibilanceDelta << "\n";
    std::cout << "streamer_sibilance_delta_db=" << streamerSibilanceDelta << "\n";
    std::cout << "loud_streamer_sibilance_delta_db=" << loudStreamerSibilanceDelta << "\n";
    std::cout << "music_maximum_main_deess_reduction_db=" << musicMaximumReductionDb << "\n";
    std::cout << "streamer_maximum_main_deess_reduction_db=" << streamerMaximumReductionDb << "\n";
    std::cout << "loud_streamer_maximum_main_deess_reduction_db=" << loudStreamerMaximumReductionDb << "\n";
    std::cout << "music_sibilance_action_db=" << musicSibilanceActionDb << "\n";
    std::cout << "streamer_sibilance_action_db=" << streamerSibilanceActionDb << "\n";
    std::cout << "loud_streamer_sibilance_action_db=" << loudStreamerSibilanceActionDb << "\n";
    std::cout << "music_body_delta_db=" << musicBodyDelta << "\n";
    std::cout << "streamer_body_delta_db=" << streamerBodyDelta << "\n";
    std::cout << "loud_streamer_body_delta_db=" << loudStreamerBodyDelta << "\n";
    std::cout << "music_air_delta_db=" << musicAirDelta << "\n";
    std::cout << "air_on_sibilance_delta_db=" << airOnSibilanceDelta << "\n";
    std::cout << "air_on_high_air_delta_db=" << airOnHighAirDelta << "\n";
    std::cout << "go100_vs_go50_sibilance_rise_db=" << goSibilanceRiseDb << "\n";
    std::cout << "telephone_mode_diff_rms=" << telephoneModeDiff << "\n";
    std::cout << "finite_pass=" << finitePass << "\n";
    std::cout << "music_sibilance_pass=" << musicSibilancePass << "\n";
    std::cout << "streamer_gentle_pass=" << streamerGentlePass << "\n";
    std::cout << "loud_streamer_pass=" << loudStreamerPass << "\n";
    std::cout << "body_air_pass=" << bodyAirPass << "\n";
    std::cout << "air_on_pass=" << airOnPass << "\n";
    std::cout << "go_pass=" << goPass << "\n";
    std::cout << "telephone_unchanged_pass=" << telephonePass << "\n";

    const auto pass = finitePass && musicSibilancePass && streamerGentlePass && loudStreamerPass
        && bodyAirPass && airOnPass && goPass && telephonePass;
    std::cout << "v2_front_deesser_micro_tune_probe=" << (pass ? "PASS" : "FAIL") << "\n";
    return pass ? 0 : 1;
}
