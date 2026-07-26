#pragma once

#include <juce_dsp/juce_dsp.h>

#include <array>

#include "Core/SpecialFxTypes.h"

namespace supervox::dsp
{
class SpecialFxProcessor
{
public:
    void prepare(const juce::dsp::ProcessSpec& spec);
    void reset() noexcept;
    void process(juce::AudioBuffer<float>& buffer, core::SpecialFxType type) noexcept;

private:
    static constexpr int maxFxChannels = 2;

    struct Biquad
    {
        void reset() noexcept;
        float process(float x) noexcept;
        void setHighPass(double sr, double hz, double q) noexcept;
        void setLowPass(double sr, double hz, double q) noexcept;
        void setPeak(double sr, double hz, double q, double gainDb) noexcept;

        double b0 = 1.0;
        double b1 = 0.0;
        double b2 = 0.0;
        double a1 = 0.0;
        double a2 = 0.0;
        double z1 = 0.0;
        double z2 = 0.0;
    };

    void configureFilters() noexcept;
    void resetTelephoneState() noexcept;
    float processTelephoneMonoSample(float dry) noexcept;
    float nextTransitionMix(bool telephoneEnabled) noexcept;
    static float cleanSample(float x, float limit = 1.2f) noexcept;
    static float softClip(float x, float drive, float makeup = 1.0f) noexcept;

    double sampleRate = 48000.0;
    bool telephoneStateActive = false;
    float transitionMix = 0.0f;
    float transitionStep = 1.0f;

    Biquad telephoneHp;
    Biquad telephoneLp;
    Biquad telephoneGuardLp;
    Biquad telephonePresence;
    Biquad telephoneBite;
};
} // namespace supervox::dsp
