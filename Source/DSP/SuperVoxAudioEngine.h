#pragma once

#include <juce_dsp/juce_dsp.h>
#include "AI/AiFrontend.h"
#include "RealtimeState.h"
#include "SuperDSPBase.h"

#ifndef SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
#define SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER 0
#endif

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
#include "Diagnostics/AudioFlightRecorder.h"
#endif

namespace supervox::dsp
{
inline constexpr int realtimeSafetyMaximumFrames = 32768;

class SuperVoxAudioEngine
{
public:
    void prepare(const juce::dsp::ProcessSpec& spec);
    void reset();
    void process(juce::AudioBuffer<float>& buffer, const RealtimeState& state
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
                 , supervox::diagnostics::AudioFlightRecorder* flightRecorder
#endif
                 ) noexcept;
    float getLastAutoGainOffset() const noexcept { return dspBase.getLastAutoGainOffset(); }
    float getLastCompGainReductionDb() const noexcept { return dspBase.getLastCompGainReductionDb(); }

private:
    ai::AiFrontend aiFrontend;
    SuperDSPBase dspBase;
};
} // namespace supervox::dsp
