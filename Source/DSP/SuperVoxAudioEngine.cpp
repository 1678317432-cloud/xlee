#include "SuperVoxAudioEngine.h"

namespace supervox::dsp
{
void SuperVoxAudioEngine::prepare(const juce::dsp::ProcessSpec& spec)
{
    aiFrontend.prepare(spec.sampleRate,
                       static_cast<int> (spec.maximumBlockSize),
                       static_cast<int> (spec.numChannels));
    dspBase.prepare(spec);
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
    dspBase.process(buffer, state);
}
} // namespace supervox::dsp
