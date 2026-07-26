#include "SuperVoxAudioEngine.h"

namespace supervox::dsp
{
void SuperVoxAudioEngine::prepare(const juce::dsp::ProcessSpec& spec)
{
    auto processingSpec = spec;
    processingSpec.maximumBlockSize = juce::jmax<juce::uint32>(4096u, spec.maximumBlockSize);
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

void SuperVoxAudioEngine::process(juce::AudioBuffer<float>& buffer, const RealtimeState& state) noexcept
{
    juce::ScopedNoDenormals noDenormals;
    aiFrontend.process(buffer, state.beastMode, state.aiCleanupProfile);
    auto dspState = state;
    dspState.aiResidualNoiseConfidence = aiFrontend.getMusicResidualNoiseConfidence();
    dspBase.process(buffer, dspState);
}
} // namespace supervox::dsp
