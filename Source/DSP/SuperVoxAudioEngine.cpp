#include "SuperVoxAudioEngine.h"

namespace supervox::dsp
{
void SuperVoxAudioEngine::prepare(const juce::dsp::ProcessSpec& spec)
{
    auto processingSpec = spec;
    // Host callbacks may exceed the prepare hint.
    // Keep every fixed-capacity AI/DSP work buffer aligned with the processor's
    // existing realtime safety ceiling so callbacks through that ceiling are
    // fully processed without crossing a scratch-buffer boundary.
    processingSpec.maximumBlockSize = juce::jmax(
        static_cast<juce::uint32> (realtimeSafetyMaximumFrames),
        spec.maximumBlockSize);
    aiFrontend.prepare(processingSpec.sampleRate,
                       static_cast<int> (processingSpec.maximumBlockSize),
                       static_cast<int> (processingSpec.numChannels));
    dspBase.prepare(processingSpec);
}

void SuperVoxAudioEngine::reset()
{
    aiFrontend.reset();
    dspBase.reset();
}

void SuperVoxAudioEngine::process(juce::AudioBuffer<float>& buffer, const RealtimeState& state
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
                                  , supervox::diagnostics::AudioFlightRecorder* flightRecorder
#endif
                                  ) noexcept
{
    juce::ScopedNoDenormals noDenormals;
    aiFrontend.process(buffer, state.beastMode, state.aiCleanupProfile);
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
    if (flightRecorder != nullptr)
        flightRecorder->recordStage(supervox::diagnostics::AudioFlightRecorder::Stage::postAi,
                                    buffer, buffer.getNumSamples());
#endif
    auto dspState = state;
    dspState.aiResidualNoiseConfidence = aiFrontend.getMusicResidualNoiseConfidence();
    dspBase.process(buffer, dspState
#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
                    , flightRecorder
#endif
                    );
}
} // namespace supervox::dsp
