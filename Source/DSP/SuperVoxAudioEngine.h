#pragma once

#include <juce_dsp/juce_dsp.h>
#include "AI/AiFrontend.h"
#include "RealtimeState.h"
#include "SuperDSPBase.h"

namespace supervox::dsp
{
class SuperVoxAudioEngine
{
public:
    void prepare(const juce::dsp::ProcessSpec& spec);
    void reset();
    void process(juce::AudioBuffer<float>& buffer, const RealtimeState& state) noexcept;
    int getAiLatencySamples() const noexcept { return aiFrontend.getLatencySamples(); }
    float getLastAutoGainOffset() const noexcept { return dspBase.getLastAutoGainOffset(); }
    float getLastCompGainReductionDb() const noexcept { return dspBase.getLastCompGainReductionDb(); }

private:
    ai::AiFrontend aiFrontend;
    SuperDSPBase dspBase;
};
} // namespace supervox::dsp
