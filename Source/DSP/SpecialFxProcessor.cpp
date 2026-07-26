#include "SpecialFxProcessor.h"

#include <cmath>

namespace supervox::dsp
{
namespace
{
constexpr double pi = 3.1415926535897932384626433832795;

double clampFrequency(double sampleRate, double hz) noexcept
{
    return juce::jlimit(20.0, sampleRate * 0.46, hz);
}
} // namespace

void SpecialFxProcessor::Biquad::reset() noexcept
{
    z1 = 0.0;
    z2 = 0.0;
}

float SpecialFxProcessor::Biquad::process(float x) noexcept
{
    if (! std::isfinite(x))
        x = 0.0f;

    const auto y = b0 * static_cast<double>(x) + z1;
    z1 = b1 * static_cast<double>(x) - a1 * y + z2;
    z2 = b2 * static_cast<double>(x) - a2 * y;

    if (! std::isfinite(z1))
        z1 = 0.0;
    if (! std::isfinite(z2))
        z2 = 0.0;

    return SpecialFxProcessor::cleanSample(static_cast<float>(y), 2.0f);
}

void SpecialFxProcessor::Biquad::setHighPass(double sr, double hz, double q) noexcept
{
    hz = clampFrequency(sr, hz);
    q = juce::jlimit(0.12, 10.0, q);
    const auto w0 = 2.0 * pi * hz / sr;
    const auto c = std::cos(w0);
    const auto alpha = std::sin(w0) / (2.0 * q);
    const auto a0 = 1.0 + alpha;
    b0 = ((1.0 + c) * 0.5) / a0;
    b1 = -(1.0 + c) / a0;
    b2 = ((1.0 + c) * 0.5) / a0;
    a1 = (-2.0 * c) / a0;
    a2 = (1.0 - alpha) / a0;
}

void SpecialFxProcessor::Biquad::setLowPass(double sr, double hz, double q) noexcept
{
    hz = clampFrequency(sr, hz);
    q = juce::jlimit(0.12, 10.0, q);
    const auto w0 = 2.0 * pi * hz / sr;
    const auto c = std::cos(w0);
    const auto alpha = std::sin(w0) / (2.0 * q);
    const auto a0 = 1.0 + alpha;
    b0 = ((1.0 - c) * 0.5) / a0;
    b1 = (1.0 - c) / a0;
    b2 = ((1.0 - c) * 0.5) / a0;
    a1 = (-2.0 * c) / a0;
    a2 = (1.0 - alpha) / a0;
}

void SpecialFxProcessor::Biquad::setPeak(double sr, double hz, double q, double gainDb) noexcept
{
    hz = clampFrequency(sr, hz);
    q = juce::jlimit(0.12, 16.0, q);
    const auto a = std::pow(10.0, gainDb / 40.0);
    const auto w0 = 2.0 * pi * hz / sr;
    const auto alpha = std::sin(w0) / (2.0 * q);
    const auto c = std::cos(w0);
    const auto a0 = 1.0 + alpha / a;
    b0 = (1.0 + alpha * a) / a0;
    b1 = (-2.0 * c) / a0;
    b2 = (1.0 - alpha * a) / a0;
    a1 = (-2.0 * c) / a0;
    a2 = (1.0 - alpha / a) / a0;
}

float SpecialFxProcessor::cleanSample(float x, float limit) noexcept
{
    if (! std::isfinite(x) || std::abs(x) < 1.0e-20f)
        return 0.0f;

    return juce::jlimit(-limit, limit, x);
}

float SpecialFxProcessor::softClip(float x, float drive, float makeup) noexcept
{
    return cleanSample(std::tanh(cleanSample(x, 2.0f) * drive) * makeup, 1.2f);
}

void SpecialFxProcessor::prepare(const juce::dsp::ProcessSpec& spec)
{
    sampleRate = juce::jmax(1.0, spec.sampleRate);
    transitionStep = 1.0f / juce::jmax(1.0f, static_cast<float>(sampleRate) * 0.0045f);
    configureFilters();
    reset();
}

void SpecialFxProcessor::configureFilters() noexcept
{
    telephoneHp.setHighPass(sampleRate, 345.0, 0.72);
    telephoneLp.setLowPass(sampleRate, 3200.0, 0.58);
    telephoneGuardLp.setLowPass(sampleRate, 3380.0, 0.52);
    telephonePresence.setPeak(sampleRate, 1450.0, 1.05, 4.4);
    telephoneBite.setPeak(sampleRate, 2550.0, 0.92, 1.8);
}

void SpecialFxProcessor::resetTelephoneState() noexcept
{
    telephoneHp.reset();
    telephoneLp.reset();
    telephoneGuardLp.reset();
    telephonePresence.reset();
    telephoneBite.reset();
}

void SpecialFxProcessor::reset() noexcept
{
    telephoneStateActive = false;
    transitionMix = 0.0f;
    resetTelephoneState();
}

float SpecialFxProcessor::nextTransitionMix(bool telephoneEnabled) noexcept
{
    const auto target = telephoneEnabled ? 1.0f : 0.0f;
    if (transitionMix < target)
        transitionMix = juce::jmin(target, transitionMix + transitionStep);
    else if (transitionMix > target)
        transitionMix = juce::jmax(target, transitionMix - transitionStep);

    return transitionMix;
}

float SpecialFxProcessor::processTelephoneMonoSample(float dry) noexcept
{
    auto y = telephoneHp.process(dry);
    y = telephonePresence.process(y);
    y = telephoneBite.process(y);
    y = telephoneLp.process(y);
    y = telephoneGuardLp.process(y);
    const auto grit = softClip(y + 0.10f * y * std::abs(y), 2.35f, 0.70f);
    return cleanSample(grit * 1.10f, 1.0f);
}

void SpecialFxProcessor::process(juce::AudioBuffer<float>& buffer, core::SpecialFxType type) noexcept
{
    const auto telephoneEnabled = type == core::SpecialFxType::telephone;
    if (! telephoneEnabled && ! telephoneStateActive && transitionMix <= 0.0f)
        return;

    if (telephoneEnabled && ! telephoneStateActive)
    {
        resetTelephoneState();
        telephoneStateActive = true;
    }

    const auto channels = juce::jmin(maxFxChannels, buffer.getNumChannels());
    const auto samples = buffer.getNumSamples();
    if (channels <= 0 || samples <= 0)
        return;

    std::array<float*, maxFxChannels> channelData {};
    for (int channel = 0; channel < channels; ++channel)
        channelData[static_cast<std::size_t>(channel)] = buffer.getWritePointer(channel);

    for (int sample = 0; sample < samples; ++sample)
    {
        std::array<float, maxFxChannels> dry {};
        auto mono = 0.0f;
        for (int channel = 0; channel < channels; ++channel)
        {
            dry[static_cast<std::size_t>(channel)] =
                cleanSample(channelData[static_cast<std::size_t>(channel)][sample], 1.2f);
            mono += dry[static_cast<std::size_t>(channel)];
        }
        mono /= static_cast<float>(channels);

        const auto wet = processTelephoneMonoSample(mono);
        const auto mix = nextTransitionMix(telephoneEnabled);
        for (int channel = 0; channel < channels; ++channel)
        {
            const auto input = dry[static_cast<std::size_t>(channel)];
            channelData[static_cast<std::size_t>(channel)][sample] =
                cleanSample(input + (wet - input) * mix, 1.0f);
        }
    }

    if (! telephoneEnabled && transitionMix <= 0.0f)
    {
        telephoneStateActive = false;
        resetTelephoneState();
    }
}
} // namespace supervox::dsp
