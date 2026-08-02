#include "Diagnostics/AudioFlightRecorder.h"
#include "PluginProcessor.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>
#include <string>
#include <thread>

namespace
{
thread_local bool audioScopeActive = false;
std::atomic<int> allocationsInAudioScope { 0 };
}

void* operator new(std::size_t size)
{
    if (audioScopeActive)
        allocationsInAudioScope.fetch_add(1, std::memory_order_relaxed);

    if (auto* memory = std::malloc(size))
        return memory;

    throw std::bad_alloc();
}

void* operator new[](std::size_t size)
{
    return ::operator new(size);
}

void* operator new(std::size_t size, std::align_val_t alignment)
{
    if (audioScopeActive)
        allocationsInAudioScope.fetch_add(1, std::memory_order_relaxed);

    void* memory = nullptr;
    if (posix_memalign(&memory, static_cast<std::size_t>(alignment), size) == 0)
        return memory;

    throw std::bad_alloc();
}

void* operator new[](std::size_t size, std::align_val_t alignment)
{
    return ::operator new(size, alignment);
}

void* operator new(std::size_t size, const std::nothrow_t&) noexcept
{
    try { return ::operator new(size); }
    catch (...) { return nullptr; }
}

void* operator new[](std::size_t size, const std::nothrow_t&) noexcept
{
    return ::operator new(size, std::nothrow);
}

void* operator new(std::size_t size,
                   std::align_val_t alignment,
                   const std::nothrow_t&) noexcept
{
    try { return ::operator new(size, alignment); }
    catch (...) { return nullptr; }
}

void* operator new[](std::size_t size,
                     std::align_val_t alignment,
                     const std::nothrow_t&) noexcept
{
    return ::operator new(size, alignment, std::nothrow);
}

void operator delete(void* memory) noexcept
{
    std::free(memory);
}

void operator delete[](void* memory) noexcept
{
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept
{
    std::free(memory);
}

void operator delete[](void* memory, std::size_t) noexcept
{
    std::free(memory);
}

void operator delete(void* memory, std::align_val_t) noexcept
{
    std::free(memory);
}

void operator delete[](void* memory, std::align_val_t) noexcept
{
    std::free(memory);
}

void operator delete(void* memory, std::size_t, std::align_val_t) noexcept
{
    std::free(memory);
}

void operator delete[](void* memory, std::size_t, std::align_val_t) noexcept
{
    std::free(memory);
}

void operator delete(void* memory, const std::nothrow_t&) noexcept
{
    std::free(memory);
}

void operator delete[](void* memory, const std::nothrow_t&) noexcept
{
    std::free(memory);
}

void operator delete(void* memory,
                     std::align_val_t,
                     const std::nothrow_t&) noexcept
{
    std::free(memory);
}

void operator delete[](void* memory,
                       std::align_val_t,
                       const std::nothrow_t&) noexcept
{
    std::free(memory);
}

namespace
{
using Recorder = supervox::diagnostics::AudioFlightRecorder;

static_assert(static_cast<std::size_t>(Recorder::Stage::count) == 13);

constexpr double sampleRate = 48000.0;
constexpr int blockSize = 64;
constexpr int channels = 2;
constexpr double pi = 3.1415926535897932384626433832795;

bool expect(bool condition, const char* message)
{
    if (! condition)
        std::cerr << "FAIL: " << message << '\n';
    return condition;
}

bool setProcessorPlainParameter(SuperVoxAudioProcessor& processor,
                                const char* parameterId,
                                float plainValue)
{
    if (auto* parameter = processor.getApvts().getParameter(parameterId))
    {
        parameter->setValueNotifyingHost(parameter->convertTo0to1(plainValue));
        return true;
    }
    return false;
}

Recorder::StaticMetadata makeMetadata()
{
    Recorder::StaticMetadata metadata;
    Recorder::copyFixedText(metadata.sourceCommit, "056b564b79df6f3abd94e7dd650bf49944bd6d32");
    Recorder::copyFixedText(metadata.webUiArchiveSha256, "flight-recorder-probe-webui-sha");
    Recorder::copyFixedText(metadata.buildType, "Probe");
    Recorder::copyFixedText(metadata.hostExecutable, "SuperVoxFlightRecorderProbe");
    metadata.host = Recorder::HostKind::standalone;
    metadata.instanceId = 0x535650524f4245ULL;
    metadata.randomSeed = 0xfedcba9876543210ULL;
    metadata.randomSeedKnown = true;
    return metadata;
}

Recorder::BlockContext makeContext(std::uint64_t sequence, int frames)
{
    Recorder::BlockContext context;
    context.callbackSequence = sequence;
    context.actualFrames = static_cast<std::uint32_t>(frames);
    context.inputChannels = channels;
    context.outputChannels = channels;
    context.bufferChannels = channels;
    context.preparedMaximumFrames = blockSize;
    context.callbackEntryTick = 123456789u + sequence;
    context.callbackThreadId = 0x1020304050607080ULL;
    context.obsInstanceId = 0x8877665544332211ULL;
    context.runtime.mode = 1;
    context.runtime.presetIndex = 7;
    Recorder::copyFixedText(context.runtime.presetId, "probe-preset-id");
    context.runtime.powerOn = true;
    context.runtime.hostBypassed = false;
    context.runtime.aiEnhanceParameter = false;
    context.runtime.aiProcessingActive = true;
    context.runtime.goAmount = 0.73f;
    context.runtime.spaceAmount = 0.17f;
    context.runtime.delayAmount = 0.23f;
    context.runtime.reverbMix = 1.0f;
    context.runtime.tubeMode = 1;
    context.runtime.routing = 2;
    context.runtime.routingOrder = 1;
    context.runtime.routeOrder = { 4, 3, 2, 1, 0 };
    context.runtime.delayMode = 2;
    context.runtime.delayLeftDivision = 4;
    context.runtime.delayRightDivision = 5;
    context.runtime.aiCleanupProfile = 2;
    context.runtime.effectiveTempoBpm = 123.5f;
    context.runtime.hostTempoBpm = 123.5f;
    context.runtime.tapTempoBpm = 119.25f;
    context.runtime.delayLeftMs = 243.0f;
    context.runtime.delayRightMs = 357.0f;
    context.runtime.delayFeedback = 0.41f;
    context.runtime.reverbLengthSec = 2.75f;
    context.runtime.reverbPredelayMs = 33.0f;
    context.runtime.reverbHighCutHz = 4000.0f;
    context.runtime.reverbLowCutHz = 240.0f;
    context.runtime.reverbDampHighHz = 3200.0f;
    context.runtime.reverbDampLowHz = 760.0f;
    context.runtime.parameterRevisionBegin = sequence * 2;
    context.runtime.parameterRevisionEnd = sequence * 2;
    context.runtime.editorOpen = true;
    context.runtime.editorGeneration = 9;
    context.runtime.uiPage = 1;
    context.runtime.delayBpmSync = true;
    context.runtime.hostTempoAvailable = true;
    context.runtime.nonRealtimeRender = false;
    return context;
}

void fillBlock(juce::AudioBuffer<float>& input,
               juce::AudioBuffer<float>& output,
               std::uint64_t absoluteSample,
               int frames,
               bool makeNonFinite)
{
    input.clear();
    output.clear();
    for (int sample = 0; sample < frames; ++sample)
    {
        const auto t = static_cast<double>(absoluteSample + static_cast<std::uint64_t>(sample)) / sampleRate;
        auto value = static_cast<float>(0.08 * std::sin(2.0 * pi * 997.0 * t));
        if (makeNonFinite && sample == 7)
            value = std::numeric_limits<float>::quiet_NaN();

        for (int channel = 0; channel < channels; ++channel)
        {
            input.setSample(channel, sample, value);
            output.setSample(channel, sample, std::isfinite(value) ? value * 0.5f : value);
        }
    }
}

void processDiagnosticBlock(Recorder& recorder,
                            juce::AudioBuffer<float>& input,
                            juce::AudioBuffer<float>& output,
                            std::uint64_t sequence,
                            std::uint64_t absoluteSample,
                            int frames,
                            bool makeNonFinite = false,
                            std::uint64_t fixedRevision = std::numeric_limits<std::uint64_t>::max())
{
    fillBlock(input, output, absoluteSample, frames, makeNonFinite);
    auto context = makeContext(sequence, frames);
    if (fixedRevision != std::numeric_limits<std::uint64_t>::max())
    {
        context.runtime.parameterRevisionBegin = fixedRevision;
        context.runtime.parameterRevisionEnd = fixedRevision;
    }

    audioScopeActive = true;
    recorder.beginBlock(input, context);
    recorder.recordStage(Recorder::Stage::postAi, output, frames);
    recorder.recordStage(Recorder::Stage::postSpaceSum, output, frames);
    recorder.endBlock(output, channels);
    audioScopeActive = false;
}

bool runHostInputDeclaredChannelContract()
{
    Recorder recorder;
    Recorder::Configuration configuration;
    configuration.sampleRate = 8000.0;
    configuration.preparedMaximumFrames = blockSize;
    configuration.channels = channels;
    configuration.preRollSeconds = 3.0;
    configuration.postRollSeconds = 1.0;
    configuration.deadlineAutoTriggerRatio = 0.0;
    if (! recorder.prepare(configuration, makeMetadata()))
        return false;

    juce::AudioBuffer<float> emptyBuffer(channels, 0);
    auto emptyContext = makeContext(0, 0);
    emptyContext.inputChannels = 1;
    emptyContext.outputChannels = 2;
    emptyContext.bufferChannels = 2;
    recorder.beginBlock(emptyBuffer, emptyContext);
    recorder.endBlock(emptyBuffer, 2);

    juce::AudioBuffer<float> hostBuffer(channels, blockSize);
    juce::AudioBuffer<float> output(channels, blockSize);
    for (int sample = 0; sample < blockSize; ++sample)
    {
        const auto value = static_cast<float>(0.02 * std::sin(2.0 * pi * 431.0
            * static_cast<double>(sample) / sampleRate));
        hostBuffer.setSample(0, sample, value);
        hostBuffer.setSample(1, sample, std::numeric_limits<float>::quiet_NaN());
        output.setSample(0, sample, value);
        output.setSample(1, sample, value);
    }

    auto context = makeContext(0, blockSize);
    context.inputChannels = 1;
    context.outputChannels = 2;
    context.bufferChannels = 2;
    recorder.requestTrigger(Recorder::TriggerReason::manual,
                            Recorder::Operation::powerToggle, 71);
    const auto postBlocks = static_cast<int>(std::ceil(8000.0 * 1.05 / blockSize));
    for (int block = 0; block < postBlocks; ++block)
    {
        context.callbackSequence = static_cast<std::uint64_t>(block + 1);
        audioScopeActive = true;
        recorder.beginBlock(hostBuffer, context);
        recorder.endBlock(output, 2);
        audioScopeActive = false;
    }

    const auto summary = recorder.captureSummary();
    auto poisonChannelIsZero = true;
    for (std::uint64_t sample = 0; sample < summary.sampleCount; ++sample)
        poisonChannelIsZero = poisonChannelIsZero
            && recorder.readCapturedSample(Recorder::AudioStream::input, 1, sample) == 0.0f;

    return expect(recorder.getState() == Recorder::State::sealed,
                  "mono declared-input capture seals")
        && expect(summary.triggerReason == Recorder::TriggerReason::manual,
                  "output-only poison never wins trigger authority")
        && expect(poisonChannelIsZero,
                  "output-only poison channel is zero-filled in evidence");
}

bool runProcessorMonoOutputOnlyChannelIsolationContract()
{
    SuperVoxAudioProcessor referenceProcessor;
    SuperVoxAudioProcessor poisonedProcessor;
    const auto monoToStereoLayout = juce::AudioProcessor::BusesLayout {
        { juce::AudioChannelSet::mono() },
        { juce::AudioChannelSet::stereo() }
    };
    if (! expect(referenceProcessor.setBusesLayout(monoToStereoLayout),
                 "reference processor accepts mono-input/stereo-output layout")
        || ! expect(poisonedProcessor.setBusesLayout(monoToStereoLayout),
                    "poisoned processor accepts mono-input/stereo-output layout"))
        return false;

    referenceProcessor.prepareToPlay(sampleRate, blockSize);
    poisonedProcessor.prepareToPlay(sampleRate, blockSize);
    juce::AudioBuffer<float> referenceBlock(channels, blockSize);
    juce::AudioBuffer<float> poisonedBlock(channels, blockSize);
    juce::MidiBuffer referenceMidi;
    juce::MidiBuffer poisonedMidi;
    auto pass = true;
    auto maximumDifference = 0.0f;
    auto allFinite = true;
    std::uint64_t absoluteSample = 0;

    allocationsInAudioScope.store(0, std::memory_order_release);
    for (int blockIndex = 0; blockIndex < 12; ++blockIndex)
    {
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto t = static_cast<double>(absoluteSample + static_cast<std::uint64_t>(sample)) / sampleRate;
            const auto declaredMono = static_cast<float>(0.00020 * std::sin(2.0 * pi * 307.0 * t));
            const auto outputOnlyPoison = static_cast<float>(0.31 * std::sin(2.0 * pi * 911.0 * t + 0.37));
            referenceBlock.setSample(0, sample, declaredMono);
            referenceBlock.setSample(1, sample, 0.0f);
            poisonedBlock.setSample(0, sample, declaredMono);
            poisonedBlock.setSample(1, sample, outputOnlyPoison);
        }

        audioScopeActive = true;
        referenceProcessor.processBlock(referenceBlock, referenceMidi);
        poisonedProcessor.processBlock(poisonedBlock, poisonedMidi);
        audioScopeActive = false;

        for (int channel = 0; channel < channels; ++channel)
        {
            for (int sample = 0; sample < blockSize; ++sample)
            {
                const auto reference = referenceBlock.getSample(channel, sample);
                const auto poisoned = poisonedBlock.getSample(channel, sample);
                allFinite = allFinite && std::isfinite(reference) && std::isfinite(poisoned);
                maximumDifference = juce::jmax(maximumDifference, std::abs(reference - poisoned));
            }
        }
        absoluteSample += blockSize;
    }

    pass = expect(allFinite, "mono-to-stereo output remains finite with output-only poison") && pass;
    pass = expect(maximumDifference <= 1.0e-6f,
                  "declared mono input is independent of output-only channel contents") && pass;
    pass = expect(allocationsInAudioScope.load(std::memory_order_acquire) == 0,
                  "mono output-only isolation performs zero intercepted callback allocations") && pass;
    referenceProcessor.releaseResources();
    poisonedProcessor.releaseResources();
    return pass;
}

bool runProcessorOversizeBlockContract()
{
    constexpr int oversizedFrames = 8192;
    SuperVoxAudioProcessor processor;
    if (! expect(processor.setBusesLayout(juce::AudioProcessor::BusesLayout {
                    { juce::AudioChannelSet::stereo() },
                    { juce::AudioChannelSet::stereo() }
                }),
                "oversize processor accepts stereo layout"))
        return false;

    processor.prepareToPlay(sampleRate, blockSize);
    auto& recorder = processor.getAudioFlightRecorderForDiagnostics();
    recorder.requestTrigger(Recorder::TriggerReason::manual,
                            Recorder::Operation::powerToggle, 8801);
    juce::AudioBuffer<float> block(channels, oversizedFrames);
    juce::MidiBuffer midi;
    for (int sample = 0; sample < oversizedFrames; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto value = static_cast<float>(0.025 * std::sin(2.0 * pi * 233.0 * t));
        block.setSample(0, sample, value);
        block.setSample(1, sample, value);
    }

    allocationsInAudioScope.store(0, std::memory_order_release);
    audioScopeActive = true;
    processor.processBlock(block, midi);
    audioScopeActive = false;
    auto allFinite = true;
    for (int channel = 0; channel < channels; ++channel)
        for (int sample = 0; sample < oversizedFrames; ++sample)
            allFinite = allFinite && std::isfinite(block.getSample(channel, sample));

    processor.releaseResources();
    const auto summary = recorder.captureSummary();
    Recorder::BlockRecord record;
    auto foundOversizedRecord = false;
    auto processedWholeBlock = false;
    for (std::uint64_t index = 0; index < summary.blockCount; ++index)
    {
        if (! recorder.copyCapturedBlock(index, record)
            || record.context.actualFrames != oversizedFrames)
            continue;
        foundOversizedRecord = true;
        processedWholeBlock = ! record.work.oversizeBlock
            && record.work.internalBoundsViolations == 0
            && record.work.safeFrames == oversizedFrames;
    }

    return expect(allFinite, "actual block above prepare hint remains finite")
        && expect(foundOversizedRecord, "oversize callback is retained in flight-recorder evidence")
        && expect(processedWholeBlock, "actual block above prepare hint is processed without internal truncation")
        && expect(allocationsInAudioScope.load(std::memory_order_acquire) == 0,
                  "oversize callback performs zero intercepted C++ new allocations");
}

bool runProcessorAbsoluteOversizeChunkContract()
{
    constexpr int processingCapacityFrames = supervox::dsp::realtimeSafetyMaximumFrames;
    constexpr int oversizedFrames = processingCapacityFrames + 257;
    SuperVoxAudioProcessor oversizedProcessor;
    SuperVoxAudioProcessor chunkedReferenceProcessor;
    const auto stereoLayout = juce::AudioProcessor::BusesLayout {
        { juce::AudioChannelSet::stereo() },
        { juce::AudioChannelSet::stereo() }
    };
    if (! expect(oversizedProcessor.setBusesLayout(stereoLayout),
                 "absolute-oversize processor accepts stereo layout")
        || ! expect(chunkedReferenceProcessor.setBusesLayout(stereoLayout),
                    "absolute-oversize reference accepts stereo layout"))
        return false;

    oversizedProcessor.prepareToPlay(sampleRate, blockSize);
    chunkedReferenceProcessor.prepareToPlay(sampleRate, blockSize);
    for (auto* processor : { &oversizedProcessor, &chunkedReferenceProcessor })
    {
        setProcessorPlainParameter(*processor, supervox::params::SPACE_AMOUNT, 0.62f);
        setProcessorPlainParameter(*processor, supervox::params::DELAY_AMOUNT, 0.31f);
        setProcessorPlainParameter(*processor, supervox::params::REVERB_MIX, 1.0f);
    }
    juce::AudioBuffer<float> oversizedBlock(channels, oversizedFrames);
    juce::AudioBuffer<float> chunkedReferenceBlock(channels, oversizedFrames);
    juce::MidiBuffer oversizedMidi;
    juce::MidiBuffer referenceMidi;
    auto& oversizedRecorder = oversizedProcessor.getAudioFlightRecorderForDiagnostics();
    juce::AudioBuffer<float> oversizedWarmup(channels, 512);
    juce::AudioBuffer<float> referenceWarmup(channels, 512);
    for (int sample = 0; sample < oversizedWarmup.getNumSamples(); ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto left = static_cast<float>(0.031 * std::sin(2.0 * pi * 181.0 * t));
        const auto right = static_cast<float>(0.029 * std::sin(2.0 * pi * 197.0 * t + 0.11));
        oversizedWarmup.setSample(0, sample, left);
        oversizedWarmup.setSample(1, sample, right);
        referenceWarmup.setSample(0, sample, left);
        referenceWarmup.setSample(1, sample, right);
    }
    oversizedProcessor.processBlock(oversizedWarmup, oversizedMidi);
    chunkedReferenceProcessor.processBlock(referenceWarmup, referenceMidi);
    oversizedRecorder.requestTrigger(Recorder::TriggerReason::manual,
                                     Recorder::Operation::powerToggle, 8811);
    for (int sample = 0; sample < oversizedFrames; ++sample)
    {
        const auto t = static_cast<double>(sample) / sampleRate;
        const auto left = static_cast<float>(0.041 * std::sin(2.0 * pi * 229.0 * t)
                                             + 0.013 * std::sin(2.0 * pi * 1877.0 * t));
        const auto right = static_cast<float>(0.037 * std::sin(2.0 * pi * 271.0 * t + 0.23)
                                              + 0.011 * std::sin(2.0 * pi * 1601.0 * t));
        oversizedBlock.setSample(0, sample, left);
        oversizedBlock.setSample(1, sample, right);
        chunkedReferenceBlock.setSample(0, sample, left);
        chunkedReferenceBlock.setSample(1, sample, right);
    }

    std::array<float*, channels> referencePointers {
        chunkedReferenceBlock.getWritePointer(0),
        chunkedReferenceBlock.getWritePointer(1)
    };
    juce::AudioBuffer<float> firstReferenceChunk(referencePointers.data(), channels,
                                                  0, processingCapacityFrames);
    juce::AudioBuffer<float> secondReferenceChunk(referencePointers.data(), channels,
                                                   processingCapacityFrames,
                                                   oversizedFrames - processingCapacityFrames);
    chunkedReferenceProcessor.processBlock(firstReferenceChunk, referenceMidi);
    chunkedReferenceProcessor.processBlock(secondReferenceChunk, referenceMidi);

    allocationsInAudioScope.store(0, std::memory_order_release);
    audioScopeActive = true;
    oversizedProcessor.processBlock(oversizedBlock, oversizedMidi);
    audioScopeActive = false;

    auto allFinite = true;
    auto maximumDifference = 0.0f;
    auto tailMaximumChange = 0.0f;
    for (int channel = 0; channel < channels; ++channel)
    {
        for (int sample = 0; sample < oversizedFrames; ++sample)
        {
            const auto oversized = oversizedBlock.getSample(channel, sample);
            const auto reference = chunkedReferenceBlock.getSample(channel, sample);
            allFinite = allFinite && std::isfinite(oversized) && std::isfinite(reference);
            maximumDifference = juce::jmax(maximumDifference, std::abs(oversized - reference));
            if (sample >= processingCapacityFrames)
            {
                const auto t = static_cast<double>(sample) / sampleRate;
                const auto input = channel == 0
                    ? static_cast<float>(0.041 * std::sin(2.0 * pi * 229.0 * t)
                                         + 0.013 * std::sin(2.0 * pi * 1877.0 * t))
                    : static_cast<float>(0.037 * std::sin(2.0 * pi * 271.0 * t + 0.23)
                                         + 0.011 * std::sin(2.0 * pi * 1601.0 * t));
                tailMaximumChange = juce::jmax(tailMaximumChange, std::abs(oversized - input));
            }
        }
    }

    oversizedProcessor.releaseResources();
    chunkedReferenceProcessor.releaseResources();
    const auto summary = oversizedRecorder.captureSummary();
    Recorder::BlockRecord record;
    auto foundFirstChunk = false;
    auto foundFinalChunk = false;
    auto sharedCallbackSequence = std::uint64_t { 0 };
    auto sharedHostEntryTick = std::uint64_t { 0 };
    auto matchingChunkCount = 0;
    auto sharedCallbackSequenceSet = false;
    auto chunkMetadataConsistent = true;
    auto internalCapacitySemantics = true;
    auto hostDeadlineSemantics = true;
    auto falseDeadlineTrigger = false;
    for (std::uint64_t index = 0; index < summary.blockCount; ++index)
    {
        if (! oversizedRecorder.copyCapturedBlock(index, record)
            || record.context.hostActualFrames != oversizedFrames)
            continue;

        ++matchingChunkCount;
        if (! sharedCallbackSequenceSet)
        {
            sharedCallbackSequence = record.context.callbackSequence;
            sharedCallbackSequenceSet = true;
        }
        if (sharedHostEntryTick == 0)
            sharedHostEntryTick = record.context.hostCallbackEntryTick;
        chunkMetadataConsistent = chunkMetadataConsistent
            && sharedCallbackSequence == record.context.callbackSequence
            && record.context.callbackSequence == 1
            && record.context.chunkCount == 2
            && sharedHostEntryTick == record.context.hostCallbackEntryTick
            && record.context.hostActualFrames > record.context.preparedMaximumFrames;
        internalCapacitySemantics = internalCapacitySemantics
            && ! record.work.oversizeBlock
            && record.work.internalBoundsViolations == 0
            && record.work.illegalDelayIndices == 0
            && record.work.safeFrames == record.context.actualFrames;
        falseDeadlineTrigger = falseDeadlineTrigger
            || record.firstAnomaly == Recorder::TriggerReason::callbackNearDeadline
            || record.firstAnomaly == Recorder::TriggerReason::callbackOverBudget;
        if (record.context.chunkIndex == 0)
        {
            foundFirstChunk = record.context.chunkOffsetFrames == 0
                && record.context.actualFrames == processingCapacityFrames
                && record.callbackIntervalTicks > 0;
            hostDeadlineSemantics = hostDeadlineSemantics
                && record.hostCallbackElapsedTicks == 0
                && record.hostDeadlineTicks == 0;
        }
        else if (record.context.chunkIndex == 1)
        {
            foundFinalChunk = record.context.chunkOffsetFrames == processingCapacityFrames
                && record.context.actualFrames == oversizedFrames - processingCapacityFrames
                && record.callbackIntervalTicks == 0;
            hostDeadlineSemantics = hostDeadlineSemantics
                && record.hostCallbackElapsedTicks > 0
                && record.hostDeadlineTicks > record.localDeadlineTicks;
        }
    }

    auto pass = true;
    pass = expect(allFinite, "callback above the processing capacity remains finite") && pass;
    pass = expect(maximumDifference <= 1.0e-6f,
                  "callback above the processing capacity matches manual full-callback chunking") && pass;
    pass = expect(tailMaximumChange > 1.0e-4f,
                  "final partial chunk is processed rather than returned as dry input") && pass;
    pass = expect(matchingChunkCount == 2 && foundFirstChunk && foundFinalChunk
                      && chunkMetadataConsistent,
                  "flight recorder preserves host frames and the complete internal chunk relation") && pass;
    pass = expect(internalCapacitySemantics,
                  "host callback above the prepare hint does not misreport an internal capacity breach") && pass;
    pass = expect(hostDeadlineSemantics,
                  "flight recorder evaluates deadline risk once against the complete host callback") && pass;
    pass = expect(! falseDeadlineTrigger,
                  "internal chunk timing does not create a false host callback deadline trigger") && pass;
    pass = expect(allocationsInAudioScope.load(std::memory_order_acquire) == 0,
                  "callback above the processing capacity performs zero intercepted C++ new allocations") && pass;
    return pass;
}

bool runProcessorMidBlockPowerTransitionContract()
{
    constexpr int transitionFrames = supervox::dsp::realtimeSafetyMaximumFrames + 257;
    SuperVoxAudioProcessor transitionProcessor;
    SuperVoxAudioProcessor wetReferenceProcessor;
    const auto stereoLayout = juce::AudioProcessor::BusesLayout {
        { juce::AudioChannelSet::stereo() },
        { juce::AudioChannelSet::stereo() }
    };
    if (! expect(transitionProcessor.setBusesLayout(stereoLayout),
                 "Power-transition processor accepts stereo layout")
        || ! expect(wetReferenceProcessor.setBusesLayout(stereoLayout),
                    "Power wet-reference processor accepts stereo layout"))
        return false;

    transitionProcessor.prepareToPlay(sampleRate, transitionFrames);
    wetReferenceProcessor.prepareToPlay(sampleRate, transitionFrames);
    juce::MidiBuffer transitionMidi;
    juce::MidiBuffer referenceMidi;
    juce::AudioBuffer<float> warmTransition(channels, 512);
    juce::AudioBuffer<float> warmReference(channels, 512);
    std::uint64_t absoluteSample = 0;
    for (int blockIndex = 0; blockIndex < 12; ++blockIndex)
    {
        for (int sample = 0; sample < warmTransition.getNumSamples(); ++sample)
        {
            const auto t = static_cast<double>(absoluteSample + static_cast<std::uint64_t>(sample)) / sampleRate;
            const auto value = static_cast<float>(0.09 * std::sin(2.0 * pi * 347.0 * t)
                                                  + 0.025 * std::sin(2.0 * pi * 1831.0 * t));
            for (int channel = 0; channel < channels; ++channel)
            {
                warmTransition.setSample(channel, sample, value);
                warmReference.setSample(channel, sample, value);
            }
        }
        transitionProcessor.processBlock(warmTransition, transitionMidi);
        wetReferenceProcessor.processBlock(warmReference, referenceMidi);
        absoluteSample += static_cast<std::uint64_t>(warmTransition.getNumSamples());
    }

    juce::AudioBuffer<float> transitionBlock(channels, transitionFrames);
    juce::AudioBuffer<float> wetReferenceBlock(channels, transitionFrames);
    for (int sample = 0; sample < transitionFrames; ++sample)
    {
        const auto t = static_cast<double>(absoluteSample + static_cast<std::uint64_t>(sample)) / sampleRate;
        const auto value = static_cast<float>(0.09 * std::sin(2.0 * pi * 347.0 * t)
                                              + 0.025 * std::sin(2.0 * pi * 1831.0 * t));
        for (int channel = 0; channel < channels; ++channel)
        {
            transitionBlock.setSample(channel, sample, value);
            wetReferenceBlock.setSample(channel, sample, value);
        }
    }

    std::atomic<bool> callbackStarted { false };
    std::thread audioThread([&]
    {
        callbackStarted.store(true, std::memory_order_release);
        audioScopeActive = true;
        transitionProcessor.processBlock(transitionBlock, transitionMidi);
        audioScopeActive = false;
    });
    while (! callbackStarted.load(std::memory_order_acquire))
        std::this_thread::yield();
    juce::Thread::sleep(2);
    transitionProcessor.setPowerEnabled(false, false);
    audioThread.join();

    wetReferenceProcessor.processBlock(wetReferenceBlock, referenceMidi);
    auto inFlightDifferenceSquares = 0.0;
    auto allFinite = true;
    for (int channel = 0; channel < channels; ++channel)
    {
        for (int sample = 0; sample < transitionFrames; ++sample)
        {
            const auto transitioned = transitionBlock.getSample(channel, sample);
            const auto wetReference = wetReferenceBlock.getSample(channel, sample);
            allFinite = allFinite && std::isfinite(transitioned) && std::isfinite(wetReference);
            const auto difference = static_cast<double>(transitioned - wetReference);
            inFlightDifferenceSquares += difference * difference;
        }
    }

    juce::AudioBuffer<float> nextTransitionBlock(channels, transitionFrames);
    juce::AudioBuffer<float> nextWetReferenceBlock(channels, transitionFrames);
    absoluteSample += transitionFrames;
    for (int sample = 0; sample < transitionFrames; ++sample)
    {
        const auto t = static_cast<double>(absoluteSample + static_cast<std::uint64_t>(sample)) / sampleRate;
        const auto value = static_cast<float>(0.09 * std::sin(2.0 * pi * 347.0 * t)
                                              + 0.025 * std::sin(2.0 * pi * 1831.0 * t));
        for (int channel = 0; channel < channels; ++channel)
        {
            nextTransitionBlock.setSample(channel, sample, value);
            nextWetReferenceBlock.setSample(channel, sample, value);
        }
    }
    transitionProcessor.processBlock(nextTransitionBlock, transitionMidi);
    wetReferenceProcessor.processBlock(nextWetReferenceBlock, referenceMidi);

    constexpr int comparedHeadFrames = 64;
    constexpr int comparedTailFrames = 4096;
    auto headDifferenceSquares = 0.0;
    auto tailDifferenceSquares = 0.0;
    for (int channel = 0; channel < channels; ++channel)
    {
        for (int sample = 0; sample < transitionFrames; ++sample)
        {
            const auto transitioned = nextTransitionBlock.getSample(channel, sample);
            const auto wetReference = nextWetReferenceBlock.getSample(channel, sample);
            allFinite = allFinite && std::isfinite(transitioned) && std::isfinite(wetReference);
            const auto difference = static_cast<double>(transitioned - wetReference);
            if (sample < comparedHeadFrames)
                headDifferenceSquares += difference * difference;
            if (sample >= transitionFrames - comparedTailFrames)
                tailDifferenceSquares += difference * difference;
        }
    }
    const auto inFlightDifferenceRms = std::sqrt(inFlightDifferenceSquares
        / static_cast<double>(channels * transitionFrames));
    const auto headDifferenceRms = std::sqrt(headDifferenceSquares
        / static_cast<double>(channels * comparedHeadFrames));
    const auto tailDifferenceRms = std::sqrt(tailDifferenceSquares
        / static_cast<double>(channels * comparedTailFrames));

    const auto pass = expect(! transitionProcessor.isPowerEnabled(),
                             "Power changes while the callback is in flight")
        && expect(allFinite, "mid-block Power transition remains finite")
        && expect(inFlightDifferenceRms <= 1.0e-6,
                  "Power state is latched for the callback already in flight")
        && expect(tailDifferenceRms > 1.0e-5,
                  "the following callback reaches the dry Power state")
        && expect(headDifferenceRms < tailDifferenceRms * 0.35,
                  "the following callback begins with a 15ms wet-to-dry crossfade instead of a snap");
    transitionProcessor.releaseResources();
    wetReferenceProcessor.releaseResources();
    return pass;
}

bool runReverbDisableClearsFrozenDiffuserTailContract()
{
    constexpr int preparedFrames = 2048;
    supervox::dsp::SuperDSPBase excitedDsp;
    supervox::dsp::SuperDSPBase cleanReferenceDsp;
    const juce::dsp::ProcessSpec spec {
        sampleRate,
        static_cast<juce::uint32>(preparedFrames),
        static_cast<juce::uint32>(channels)
    };
    excitedDsp.prepare(spec);
    cleanReferenceDsp.prepare(spec);

    supervox::dsp::RealtimeState state;
    state.goAmount = 0.0f;
    state.eqEnable = false;
    state.compEnable = false;
    state.airExciterEnable = false;
    state.smartEqMix = 0.0f;
    state.colorDrive = 0.0f;
    state.crushAmount = 0.0f;
    state.parallelCompAmount = 0.0f;
    state.widenerAmount = 0.0f;
    state.tubeMod1 = false;
    state.tubeMod2 = false;
    state.spaceAmount = 0.80f;
    state.delayAmount = 0.0f;
    state.reverbMix = 1.0f;
    state.reverbLengthSec = 3.5f;
    state.reverbPredelayMs = 1.0f;
    state.spaceRouting = supervox::params::SpaceRouting::delayIntoReverb;

    juce::AudioBuffer<float> excited(channels, preparedFrames);
    juce::AudioBuffer<float> cleanReference(channels, preparedFrames);
    std::uint64_t absoluteSample = 0;
    for (int blockIndex = 0; blockIndex < 8; ++blockIndex)
    {
        cleanReference.clear();
        for (int sample = 0; sample < preparedFrames; ++sample)
        {
            const auto t = static_cast<double>(absoluteSample + static_cast<std::uint64_t>(sample)) / sampleRate;
            const auto value = static_cast<float>(0.32 * std::sin(2.0 * pi * 613.0 * t)
                                                  + 0.11 * std::sin(2.0 * pi * 2711.0 * t));
            for (int channel = 0; channel < channels; ++channel)
                excited.setSample(channel, sample, value);
        }
        excitedDsp.process(excited, state, nullptr);
        cleanReferenceDsp.process(cleanReference, state, nullptr);
        absoluteSample += preparedFrames;
    }

    state.spaceAmount = 0.0f;
    excited.setSize(channels, blockSize, false, false, true);
    cleanReference.setSize(channels, blockSize, false, false, true);
    for (int blockIndex = 0; blockIndex < 4000; ++blockIndex)
    {
        excited.clear();
        cleanReference.clear();
        excitedDsp.process(excited, state, nullptr);
        cleanReferenceDsp.process(cleanReference, state, nullptr);
    }

    state.spaceAmount = 0.80f;
    excited.setSize(channels, preparedFrames, false, false, true);
    cleanReference.setSize(channels, preparedFrames, false, false, true);
    excited.clear();
    cleanReference.clear();
    Recorder excitedRecorder;
    Recorder cleanReferenceRecorder;
    Recorder::Configuration recorderConfiguration;
    recorderConfiguration.sampleRate = sampleRate;
    recorderConfiguration.preparedMaximumFrames = preparedFrames;
    recorderConfiguration.channels = channels;
    recorderConfiguration.preRollSeconds = 3.0;
    recorderConfiguration.postRollSeconds = 1.0;
    recorderConfiguration.deadlineAutoTriggerRatio = 0.0;
    if (! excitedRecorder.prepare(recorderConfiguration, makeMetadata())
        || ! cleanReferenceRecorder.prepare(recorderConfiguration, makeMetadata()))
        return false;

    auto context = makeContext(1, preparedFrames);
    context.preparedMaximumFrames = preparedFrames;
    excitedRecorder.requestTrigger(Recorder::TriggerReason::manual,
                                    Recorder::Operation::spaceGesture, 9201);
    excitedRecorder.beginBlock(excited, context);
    excitedDsp.process(excited, state, &excitedRecorder);
    excitedRecorder.endBlock(excited, channels);
    excitedRecorder.sealPartialCaptureForShutdown();

    cleanReferenceRecorder.requestTrigger(Recorder::TriggerReason::manual,
                                           Recorder::Operation::spaceGesture, 9202);
    cleanReferenceRecorder.beginBlock(cleanReference, context);
    cleanReferenceDsp.process(cleanReference, state, &cleanReferenceRecorder);
    cleanReferenceRecorder.endBlock(cleanReference, channels);
    cleanReferenceRecorder.sealPartialCaptureForShutdown();

    auto allFinite = true;
    for (int channel = 0; channel < channels; ++channel)
    {
        for (int sample = 0; sample < preparedFrames; ++sample)
        {
            const auto actual = excited.getSample(channel, sample);
            const auto reference = cleanReference.getSample(channel, sample);
            allFinite = allFinite && std::isfinite(actual) && std::isfinite(reference);
        }
    }

    Recorder::BlockRecord excitedRecord;
    Recorder::BlockRecord referenceRecord;
    const auto copiedRecords = excitedRecorder.copyCapturedBlock(0, excitedRecord)
        && cleanReferenceRecorder.copyCapturedBlock(0, referenceRecord);
    const auto reverbStage = static_cast<std::size_t>(Recorder::Stage::postReverb);
    const auto reverbRmsDifference = copiedRecords
        ? std::abs(excitedRecord.stages[reverbStage].rms
                   - referenceRecord.stages[reverbStage].rms)
        : std::numeric_limits<float>::infinity();
    const auto reverbPeakDifference = copiedRecords
        ? std::abs(excitedRecord.stages[reverbStage].peak
                   - referenceRecord.stages[reverbStage].peak)
        : std::numeric_limits<float>::infinity();
    if (reverbRmsDifference > 1.0e-6f || reverbPeakDifference > 1.0e-5f)
        std::cerr << "reverb_stage_rms=" << excitedRecord.stages[reverbStage].rms
                  << " reference_rms=" << referenceRecord.stages[reverbStage].rms
                  << " reverb_stage_peak=" << excitedRecord.stages[reverbStage].peak
                  << " reference_peak=" << referenceRecord.stages[reverbStage].peak << '\n';

    return expect(allFinite, "Reverb re-enable after a disabled interval remains finite")
        && expect(copiedRecords, "Reverb reset probe retains both post-Reverb stage records")
        && expect(reverbRmsDifference <= 1.0e-6f && reverbPeakDifference <= 1.0e-5f,
                  "Reverb disable clears all frozen diffuser tail state before re-enable");
}

bool runSpaceDisableTransitionRealtimeContract()
{
    constexpr std::array<double, 4> sampleRates { 44100.0, 48000.0, 88200.0, 96000.0 };
    constexpr std::array<int, 6> blockSizes { 16, 32, 64, 128, 256, 512 };
    constexpr int stableDisabledBlocks = 8;
    constexpr int warmupTransitions = 4;
    constexpr int measuredTransitions = 128;
    constexpr double p99BudgetRatioLimit = 0.80;
    const auto tickFrequency = static_cast<double>(juce::Time::getHighResolutionTicksPerSecond());
    auto pass = true;
    auto nonFiniteSamples = std::uint64_t { 0 };
    auto deadlineMisses = 0;
    auto worstP99Ratio = 0.0;
    auto worstMaximumRatio = 0.0;
    auto worstP99Rate = 0.0;
    auto worstP99Block = 0;
    auto worstMaximumRate = 0.0;
    auto worstMaximumBlock = 0;
    allocationsInAudioScope.store(0, std::memory_order_release);

    for (const auto rate : sampleRates)
    {
        for (const auto frames : blockSizes)
        {
            SuperVoxAudioProcessor processor;
            const auto layoutAccepted = processor.setBusesLayout(juce::AudioProcessor::BusesLayout {
                { juce::AudioChannelSet::stereo() },
                { juce::AudioChannelSet::stereo() }
            });
            pass = expect(layoutAccepted, "Space transition processor accepts stereo layout") && pass;
            if (! layoutAccepted)
                continue;

            processor.prepareToPlay(rate, frames);
            const auto parametersFound = setProcessorPlainParameter(
                    processor, supervox::params::DELAY_AMOUNT, 0.31f)
                && setProcessorPlainParameter(processor, supervox::params::REVERB_MIX, 1.0f)
                && setProcessorPlainParameter(processor, supervox::params::SPACE_AMOUNT, 0.78f);
            pass = expect(parametersFound, "Space transition parameters exist") && pass;
            if (! parametersFound)
            {
                processor.releaseResources();
                continue;
            }

            juce::AudioBuffer<float> block(channels, frames);
            juce::MidiBuffer midi;
            auto absoluteSample = std::uint64_t { 0 };
            auto cellNonFiniteSamples = std::uint64_t { 0 };
            const auto cellAllocationsBefore = allocationsInAudioScope.load(std::memory_order_acquire);
            const auto fillBlock = [&]
            {
                for (int sample = 0; sample < frames; ++sample)
                {
                    const auto t = static_cast<double>(absoluteSample + static_cast<std::uint64_t>(sample)) / rate;
                    const auto left = static_cast<float>(0.073 * std::sin(2.0 * pi * 347.0 * t)
                                                         + 0.019 * std::sin(2.0 * pi * 2137.0 * t));
                    const auto right = static_cast<float>(0.069 * std::sin(2.0 * pi * 401.0 * t + 0.17)
                                                          + 0.017 * std::sin(2.0 * pi * 1789.0 * t));
                    block.setSample(0, sample, left);
                    block.setSample(1, sample, right);
                }
                absoluteSample += static_cast<std::uint64_t>(frames);
            };
            const auto processAndMeasure = [&]
            {
                fillBlock();
                const auto startTick = static_cast<std::uint64_t>(juce::Time::getHighResolutionTicks());
                audioScopeActive = true;
                processor.processBlock(block, midi);
                audioScopeActive = false;
                const auto endTick = static_cast<std::uint64_t>(juce::Time::getHighResolutionTicks());
                for (int channel = 0; channel < channels; ++channel)
                    for (int sample = 0; sample < frames; ++sample)
                    {
                        const auto nonFinite = std::isfinite(block.getSample(channel, sample)) ? 0u : 1u;
                        nonFiniteSamples += nonFinite;
                        cellNonFiniteSamples += nonFinite;
                    }
                return static_cast<double>(endTick - startTick) * 1000.0 / tickFrequency;
            };

            auto& recorder = processor.getAudioFlightRecorderForDiagnostics();
            recorder.requestTrigger(Recorder::TriggerReason::manual,
                                    Recorder::Operation::spaceGesture,
                                    static_cast<std::uint64_t>(rate) + static_cast<std::uint64_t>(frames));
            setProcessorPlainParameter(processor, supervox::params::SPACE_AMOUNT, 0.78f);
            processAndMeasure();
            setProcessorPlainParameter(processor, supervox::params::SPACE_AMOUNT, 0.0f);
            processAndMeasure();
            for (int blockIndex = 0; blockIndex < stableDisabledBlocks; ++blockIndex)
                processAndMeasure();

            const auto sealedResetCapture = recorder.sealPartialCaptureForShutdown();
            const auto resetSummary = recorder.captureSummary();
            Recorder::BlockRecord resetRecord;
            auto resetRecordCount = 0;
            auto stableDisabledRecordCount = 0;
            auto enabledRecordValid = false;
            auto transitionRecordValid = false;
            auto stableDisabledRecordsValid = true;
            auto resetRecordsInternallySafe = true;
            for (std::uint64_t index = 0; index < resetSummary.blockCount; ++index)
            {
                if (! recorder.copyCapturedBlock(index, resetRecord))
                {
                    resetRecordsInternallySafe = false;
                    continue;
                }

                ++resetRecordCount;
                resetRecordsInternallySafe = resetRecordsInternallySafe
                    && ! resetRecord.work.oversizeBlock
                    && resetRecord.work.safeFrames == static_cast<std::uint32_t>(frames)
                    && resetRecord.work.internalBoundsViolations == 0
                    && resetRecord.work.illegalDelayIndices == 0;
                for (std::size_t stage = 0;
                     stage < static_cast<std::size_t>(Recorder::Stage::count);
                     ++stage)
                {
                    if ((resetRecord.stageMask & (1u << static_cast<std::uint32_t>(stage))) != 0)
                        resetRecordsInternallySafe = resetRecordsInternallySafe
                            && resetRecord.stages[stage].nonFinite == 0;
                }

                if (resetRecord.context.callbackSequence == 0)
                {
                    enabledRecordValid = resetRecord.work.resetMask == 0
                        && resetRecord.work.resetCount == 0
                        && resetRecord.work.largeResetBytes == 0;
                }
                else if (resetRecord.context.callbackSequence == 1)
                {
                    transitionRecordValid = resetRecord.work.resetMask == 1u
                        && resetRecord.work.resetCount == 11
                        && resetRecord.work.largeResetBytes > 0;
                }
                else if (resetRecord.context.callbackSequence
                             < static_cast<std::uint64_t>(stableDisabledBlocks + 2))
                {
                    ++stableDisabledRecordCount;
                    stableDisabledRecordsValid = stableDisabledRecordsValid
                        && resetRecord.work.resetMask == 0
                        && resetRecord.work.resetCount == 0
                        && resetRecord.work.largeResetBytes == 0;
                }
                else
                {
                    stableDisabledRecordsValid = false;
                }
            }
            const auto resetStructureValid = sealedResetCapture
                && resetRecordCount == stableDisabledBlocks + 2
                && enabledRecordValid
                && transitionRecordValid
                && stableDisabledRecordCount == stableDisabledBlocks
                && stableDisabledRecordsValid
                && resetRecordsInternallySafe;
            pass = expect(resetStructureValid,
                          "Space reset occurs once on enabled-to-disabled and never while stable-disabled") && pass;

            std::array<double, measuredTransitions> disableMilliseconds {};
            for (int transition = -warmupTransitions;
                 transition < measuredTransitions;
                 ++transition)
            {
                setProcessorPlainParameter(processor, supervox::params::SPACE_AMOUNT, 0.78f);
                processAndMeasure();
                setProcessorPlainParameter(processor, supervox::params::SPACE_AMOUNT, 0.0f);
                const auto elapsedMilliseconds = processAndMeasure();
                if (transition >= 0)
                    disableMilliseconds[static_cast<std::size_t>(transition)] = elapsedMilliseconds;
            }

            std::sort(disableMilliseconds.begin(), disableMilliseconds.end());
            const auto budgetMilliseconds = static_cast<double>(frames) * 1000.0 / rate;
            const auto p99Milliseconds = disableMilliseconds[static_cast<std::size_t>(
                std::ceil(0.99 * static_cast<double>(measuredTransitions)) - 1.0)];
            const auto maximumMilliseconds = disableMilliseconds.back();
            const auto p99Ratio = p99Milliseconds / budgetMilliseconds;
            const auto maximumRatio = maximumMilliseconds / budgetMilliseconds;
            const auto cellDeadlineMisses = static_cast<int>(std::count_if(
                disableMilliseconds.begin(), disableMilliseconds.end(),
                [budgetMilliseconds] (double elapsed) { return elapsed > budgetMilliseconds; }));
            deadlineMisses += cellDeadlineMisses;
            const auto cellAllocations = allocationsInAudioScope.load(std::memory_order_acquire)
                - cellAllocationsBefore;
            if (p99Ratio > worstP99Ratio)
            {
                worstP99Ratio = p99Ratio;
                worstP99Rate = rate;
                worstP99Block = frames;
            }
            if (maximumRatio > worstMaximumRatio)
            {
                worstMaximumRatio = maximumRatio;
                worstMaximumRate = rate;
                worstMaximumBlock = frames;
            }
            std::cout << "space_disable_transition_cell rate=" << rate
                      << " block=" << frames
                      << " budget_ms=" << budgetMilliseconds
                      << " p99_ms=" << p99Milliseconds
                      << " max_ms=" << maximumMilliseconds
                      << " p99_budget_ratio=" << p99Ratio
                      << " max_budget_ratio=" << maximumRatio
                      << " deadline_misses=" << cellDeadlineMisses
                      << " nonfinite=" << cellNonFiniteSamples
                      << " callback_cpp_new=" << cellAllocations
                      << " reset_contract=" << (resetStructureValid ? "PASS" : "FAIL") << '\n';
            pass = expect(p99Ratio <= p99BudgetRatioLimit,
                          "Space transition p99 remains within 80 percent of the local buffer budget") && pass;
            processor.releaseResources();
        }
    }

    std::cout << "space_disable_transition_worst_p99_budget_ratio=" << worstP99Ratio
              << " rate=" << worstP99Rate
              << " block=" << worstP99Block
              << " worst_max_budget_ratio=" << worstMaximumRatio
              << " max_rate=" << worstMaximumRate
              << " max_block=" << worstMaximumBlock
              << " deadline_misses=" << deadlineMisses << '\n';
    pass = expect(nonFiniteSamples == 0,
                  "Space enabled-to-disabled transitions remain finite across the full rate/block matrix") && pass;
    pass = expect(allocationsInAudioScope.load(std::memory_order_acquire) == 0,
                  "Space transition matrix performs zero intercepted callback C++ new allocations") && pass;
    return pass;
}

bool runTinyVariableBlockRetentionContract()
{
    Recorder recorder;
    Recorder::Configuration configuration;
    configuration.sampleRate = 8000.0;
    configuration.preparedMaximumFrames = blockSize;
    configuration.channels = channels;
    configuration.preRollSeconds = 3.0;
    configuration.postRollSeconds = 1.0;
    configuration.deadlineAutoTriggerRatio = 0.0;
    configuration.metricHistoryQuantumFrames = 16;
    if (! recorder.prepare(configuration, makeMetadata()))
        return false;

    juce::AudioBuffer<float> inputOne(channels, 1);
    juce::AudioBuffer<float> outputOne(channels, 1);
    juce::AudioBuffer<float> inputFifteen(channels, 15);
    juce::AudioBuffer<float> outputFifteen(channels, 15);
    std::uint64_t sequence = 0;
    std::uint64_t absoluteSample = 0;
    const auto feedUntil = [&] (std::uint64_t targetSample)
    {
        while (absoluteSample < targetSample)
        {
            const auto frames = (sequence & 1u) == 0u ? 1 : 15;
            auto& input = frames == 1 ? inputOne : inputFifteen;
            auto& output = frames == 1 ? outputOne : outputFifteen;
            processDiagnosticBlock(recorder, input, output, sequence++, absoluteSample, frames);
            absoluteSample += static_cast<std::uint64_t>(frames);
        }
    };

    feedUntil(static_cast<std::uint64_t>(8000.0 * 3.25));
    auto pass = expect(recorder.getState() == Recorder::State::armed,
                       "real 1/15-frame prefill does not auto-trigger");
    recorder.requestTrigger(Recorder::TriggerReason::manual, Recorder::Operation::powerToggle, 91);
    feedUntil(absoluteSample + static_cast<std::uint64_t>(8000.0 * 1.10));

    const auto summary = recorder.captureSummary();
    Recorder::BlockRecord record;
    auto firstAbsoluteSample = std::numeric_limits<std::uint64_t>::max();
    auto lastAbsoluteSample = std::uint64_t { 0 };
    for (std::uint64_t index = 0; index < summary.blockCount; ++index)
    {
        if (! recorder.copyCapturedBlock(index, record))
            continue;
        firstAbsoluteSample = std::min(firstAbsoluteSample, record.absoluteSampleStart);
        lastAbsoluteSample = std::max(lastAbsoluteSample,
                                      record.absoluteSampleStart + record.context.actualFrames);
    }

    auto audioContinuous = true;
    for (std::uint64_t sample = 0; sample < summary.sampleCount; ++sample)
    {
        const auto absolute = summary.captureStartAbsoluteSample + sample;
        const auto expectedInput = static_cast<float>(0.08 * std::sin(
            2.0 * pi * 997.0 * static_cast<double>(absolute) / sampleRate));
        const auto capturedInput = recorder.readCapturedSample(
            Recorder::AudioStream::input, 0, sample);
        const auto capturedOutput = recorder.readCapturedSample(
            Recorder::AudioStream::output, 0, sample);
        audioContinuous = audioContinuous
            && std::abs(capturedInput - expectedInput) < 1.0e-6f
            && std::abs(capturedOutput - expectedInput * 0.5f) < 1.0e-6f;
    }

    pass = expect(recorder.getState() == Recorder::State::sealed,
                  "1/15-frame variable stream seals") && pass;
    pass = expect(summary.triggerReason == Recorder::TriggerReason::manual,
                  "real 1/15-frame stream retains manual trigger authority") && pass;
    pass = expect(firstAbsoluteSample <= summary.captureStartAbsoluteSample + 32,
                  "metric sampling spans tiny-block pre-roll") && pass;
    pass = expect(lastAbsoluteSample + 32 >= summary.captureEndAbsoluteSample,
                  "metric sampling spans tiny-block post-roll") && pass;
    pass = expect(audioContinuous,
                  "real 1/15-frame audio ring has no gaps, repeats, or misalignment") && pass;
    return pass;
}

bool runManualCaptureContract(const juce::File& exportRoot)
{
    Recorder recorder;
    Recorder::Configuration configuration;
    configuration.sampleRate = sampleRate;
    configuration.preparedMaximumFrames = blockSize;
    configuration.channels = channels;
    configuration.preRollSeconds = 3.0;
    configuration.postRollSeconds = 1.0;
    configuration.deadlineAutoTriggerRatio = 0.0;

    bool pass = expect(recorder.prepare(configuration, makeMetadata()), "prepare succeeds")
        && expect(recorder.getState() == Recorder::State::armed, "recorder arms after prepare");

    juce::AudioBuffer<float> input(channels, blockSize);
    juce::AudioBuffer<float> output(channels, blockSize);
    std::uint64_t sequence = 0;
    std::uint64_t absoluteSample = 0;

    const auto prefillBlocks = static_cast<int>(std::ceil(sampleRate * 3.25 / blockSize));
    for (int block = 0; block < prefillBlocks; ++block)
    {
        processDiagnosticBlock(recorder, input, output, sequence++, absoluteSample, blockSize);
        absoluteSample += blockSize;
    }

    constexpr auto triggerRevision = std::numeric_limits<std::uint64_t>::max() - 7u;
    recorder.noteParameterChange(0x47524142u, 0.625f, triggerRevision - 1u);
    recorder.requestTrigger(Recorder::TriggerReason::manual,
                            Recorder::Operation::powerToggle,
                            triggerRevision);

    const auto postBlocks = static_cast<int>(std::ceil(sampleRate * 1.10 / blockSize));
    for (int block = 0; block < postBlocks; ++block)
    {
        processDiagnosticBlock(recorder, input, output, sequence++, absoluteSample, blockSize);
        absoluteSample += blockSize;
    }

    const auto summary = recorder.captureSummary();
    pass = expect(recorder.getState() == Recorder::State::sealed, "manual capture seals after post-roll") && pass;
    pass = expect(summary.triggerReason == Recorder::TriggerReason::manual, "manual reason is retained") && pass;
    pass = expect(summary.triggerOperation == Recorder::Operation::powerToggle, "power operation is retained") && pass;
    pass = expect(summary.triggerOperationRevision == triggerRevision, "full 64-bit operation revision is retained") && pass;
    pass = expect(summary.sampleCount >= static_cast<std::uint64_t>(sampleRate * 3.95), "capture retains requested pre/post audio") && pass;
    pass = expect(summary.sampleCount <= static_cast<std::uint64_t>(sampleRate * 4.05 + blockSize), "capture remains bounded") && pass;
    pass = expect(summary.blockCount > 0, "block metrics are retained") && pass;
    pass = expect(summary.staticMetadata.instanceId == makeMetadata().instanceId, "static metadata is retained") && pass;
    pass = expect(summary.staticMetadata.randomSeedKnown
                      && summary.staticMetadata.randomSeed == makeMetadata().randomSeed
                      && std::string(summary.staticMetadata.hostExecutable.data())
                          == "SuperVoxFlightRecorderProbe",
                  "static provenance and reproduction seed are retained") && pass;
    pass = expect(allocationsInAudioScope.load(std::memory_order_acquire) == 0,
                  "audio calls perform zero intercepted C++ new allocations") && pass;

    Recorder::BlockRecord record;
    auto foundStageMetrics = false;
    auto foundRuntimeState = false;
    for (std::uint64_t index = 0; index < summary.blockCount; ++index)
    {
        if (! recorder.copyCapturedBlock(index, record))
            continue;

        foundStageMetrics = foundStageMetrics
            || ((record.stageMask & Recorder::stageBit(Recorder::Stage::postAi)) != 0
                && record.stages[static_cast<std::size_t>(Recorder::Stage::postAi)].peak > 0.0f);
        foundRuntimeState = foundRuntimeState
            || (record.context.runtime.powerOn
                && ! record.context.runtime.hostBypassed
                && ! record.context.runtime.nonRealtimeRender
                && record.context.runtime.parameterRevisionBegin == record.context.runtime.parameterRevisionEnd
                && record.context.runtime.mode == 1
                && record.context.runtime.presetIndex == 7
                && std::string(record.context.runtime.presetId.data()) == "probe-preset-id"
                && std::abs(record.context.runtime.goAmount - 0.73f) < 1.0e-6f
                && std::abs(record.context.runtime.reverbHighCutHz - 4000.0f) < 1.0e-6f
                && record.context.runtime.routeOrder == std::array<std::uint32_t, 5> { 4, 3, 2, 1, 0 }
                && record.context.runtime.editorGeneration == 9
                && record.context.callbackThreadId == 0x1020304050607080ULL
                && record.context.obsInstanceId == 0x8877665544332211ULL);
    }
    pass = expect(foundStageMetrics, "per-stage metrics are captured") && pass;
    pass = expect(foundRuntimeState, "runtime state and revision are captured") && pass;

    const auto firstInput = recorder.readCapturedSample(Recorder::AudioStream::input, 0, 0);
    const auto firstOutput = recorder.readCapturedSample(Recorder::AudioStream::output, 0, 0);
    pass = expect(std::isfinite(firstInput) && std::isfinite(firstOutput), "chronological audio is readable") && pass;
    pass = expect(std::abs(firstOutput - firstInput * 0.5f) < 1.0e-6f, "input/output pre-roll stays aligned") && pass;

    const auto captureDirectory = exportRoot.getChildFile("manual-capture");
    const auto exportResult = recorder.exportCapture(captureDirectory);
    pass = expect(exportResult.ok, "non-realtime export succeeds") && pass;
    pass = expect(captureDirectory.getChildFile("input.wav").existsAsFile(), "input WAV is exported") && pass;
    pass = expect(captureDirectory.getChildFile("output.wav").existsAsFile(), "output WAV is exported") && pass;
    pass = expect(captureDirectory.getChildFile("blocks.csv").existsAsFile(), "block CSV is exported") && pass;
    pass = expect(captureDirectory.getChildFile("stages.csv").existsAsFile(), "stage CSV is exported") && pass;
    pass = expect(captureDirectory.getChildFile("actions.csv").existsAsFile(), "action CSV is exported") && pass;
    pass = expect(captureDirectory.getChildFile("metadata.json").existsAsFile(), "metadata JSON is exported") && pass;
    const auto blocksCsv = captureDirectory.getChildFile("blocks.csv").loadFileAsString();
    const auto stagesCsv = captureDirectory.getChildFile("stages.csv").loadFileAsString();
    const auto actionsCsv = captureDirectory.getChildFile("actions.csv").loadFileAsString();
    const auto metadataJson = captureDirectory.getChildFile("metadata.json").loadFileAsString();
    pass = expect(blocksCsv.contains("probe-preset-id")
                      && blocksCsv.contains("callback_sequence")
                      && blocksCsv.contains("host_frames")
                      && blocksCsv.contains("chunk_count")
                      && blocksCsv.contains("123.5000")
                      && blocksCsv.contains("route_module_4")
                      && blocksCsv.contains("dominant_anomaly"),
                  "block CSV persists full runtime and timing context") && pass;
    pass = expect(stagesCsv.contains("host_input") && stagesCsv.contains("stage,revision")
                      && stagesCsv.contains("max_repeat_run")
                      && stagesCsv.contains("sample_hold_channels"),
                  "stage CSV persists diagnostic metrics") && pass;
    pass = expect(actionsCsv.contains("parameter") && actionsCsv.contains("1196572994"),
                  "action CSV persists parameter changes") && pass;
    pass = expect(metadataJson.contains("IEEE_FLOAT_32")
                      && metadataJson.contains("SuperVoxFlightRecorderProbe")
                      && metadataJson.contains("18364758544493064720")
                      && metadataJson.contains("reproduction_seed_known")
                      && metadataJson.contains("sample_hold_activity_run")
                      && metadataJson.contains("diagnostic_schema_version"),
                  "metadata identifies lossless float evidence and stage contract") && pass;
    const auto validateWave = [&] (const char* fileName, Recorder::AudioStream stream)
    {
        juce::WavAudioFormat wavFormat;
        std::unique_ptr<juce::AudioFormatReader> reader(wavFormat.createReaderFor(
            captureDirectory.getChildFile(fileName).createInputStream().release(), true));
        auto valid = reader != nullptr
            && reader->usesFloatingPointData
            && reader->bitsPerSample == 32
            && std::abs(reader->sampleRate - summary.sampleRate) < 0.001
            && reader->numChannels == summary.channels
            && static_cast<std::uint64_t>(reader->lengthInSamples) == summary.sampleCount;
        if (! valid)
            return false;

        const auto frames = static_cast<int>(std::min<std::uint64_t>(256, summary.sampleCount));
        juce::AudioBuffer<float> decoded(static_cast<int>(summary.channels), frames);
        valid = reader->read(&decoded, 0, frames, 0, true, true);
        for (std::uint32_t channel = 0; valid && channel < summary.channels; ++channel)
        {
            for (int sample = 0; sample < frames; ++sample)
            {
                const auto expected = recorder.readCapturedSample(
                    stream, channel, static_cast<std::uint64_t>(sample));
                valid = std::abs(decoded.getSample(static_cast<int>(channel), sample) - expected)
                    < 1.0e-7f;
                if (! valid)
                    break;
            }
        }
        return valid;
    };
    pass = expect(validateWave("input.wav", Recorder::AudioStream::input),
                  "input evidence WAV is aligned IEEE Float32 with exact dimensions") && pass;
    pass = expect(validateWave("output.wav", Recorder::AudioStream::output),
                  "output evidence WAV is aligned IEEE Float32 with exact dimensions") && pass;
    return pass;
}

bool runAutomaticTriggerContract()
{
    Recorder recorder;
    Recorder::Configuration configuration;
    configuration.sampleRate = sampleRate;
    configuration.preparedMaximumFrames = blockSize;
    configuration.channels = channels;
    configuration.preRollSeconds = 3.0;
    configuration.postRollSeconds = 1.0;
    configuration.deadlineAutoTriggerRatio = 0.0;
    if (! recorder.prepare(configuration, makeMetadata()))
        return false;

    juce::AudioBuffer<float> input(channels, blockSize);
    juce::AudioBuffer<float> output(channels, blockSize);
    std::uint64_t sequence = 0;
    std::uint64_t absoluteSample = 0;
    processDiagnosticBlock(recorder, input, output, sequence++, absoluteSample, blockSize, true);
    absoluteSample += blockSize;

    const auto postBlocks = static_cast<int>(std::ceil(sampleRate * 1.05 / blockSize));
    for (int block = 0; block < postBlocks; ++block)
    {
        processDiagnosticBlock(recorder, input, output, sequence++, absoluteSample, blockSize);
        absoluteSample += blockSize;
    }

    const auto summary = recorder.captureSummary();
    return expect(recorder.getState() == Recorder::State::sealed, "nonfinite capture seals")
        && expect(summary.triggerReason == Recorder::TriggerReason::nonFinite, "nonfinite data triggers automatically");
}

bool runSampleHoldQualificationContract()
{
    allocationsInAudioScope.store(0, std::memory_order_release);

    const auto prepareRecorder = [] (Recorder& recorder, int frames)
    {
        Recorder::Configuration configuration;
        configuration.sampleRate = sampleRate;
        configuration.preparedMaximumFrames = static_cast<std::uint32_t>(frames);
        configuration.channels = channels;
        configuration.preRollSeconds = 3.0;
        configuration.postRollSeconds = 1.0;
        configuration.deadlineAutoTriggerRatio = 0.0;
        configuration.impossiblePeak = 64.0f;
        configuration.boundaryJumpAbsolute = 8.0f;
        configuration.isolatedSpikeAbsolute = 8.0f;
        configuration.sampleHoldRun = 32;
        return recorder.prepare(configuration, makeMetadata());
    };

    const auto processBlock = [] (Recorder& recorder,
                                  juce::AudioBuffer<float>& input,
                                  juce::AudioBuffer<float>& output,
                                  std::uint64_t sequence,
                                  int frames,
                                  bool recordDelayStage = false)
    {
        auto context = makeContext(sequence, frames);
        context.preparedMaximumFrames = static_cast<std::uint16_t>(frames);
        audioScopeActive = true;
        recorder.beginBlock(input, context);
        if (recordDelayStage)
            recorder.recordStage(Recorder::Stage::postDelay, output, frames);
        recorder.endBlock(output, channels);
        audioScopeActive = false;
    };

    const auto processBlockWithDelay = [] (Recorder& recorder,
                                           juce::AudioBuffer<float>& input,
                                           juce::AudioBuffer<float>& delayStage,
                                           juce::AudioBuffer<float>& output,
                                           std::uint64_t sequence,
                                           int frames)
    {
        auto context = makeContext(sequence, frames);
        context.preparedMaximumFrames = static_cast<std::uint16_t>(frames);
        audioScopeActive = true;
        recorder.beginBlock(input, context);
        recorder.recordStage(Recorder::Stage::postDelay, delayStage, frames);
        recorder.endBlock(output, channels);
        audioScopeActive = false;
    };

    auto pass = true;

    {
        Recorder recorder;
        pass = expect(prepareRecorder(recorder, blockSize),
                      "sample-hold idle-DC recorder prepares") && pass;
        juce::AudioBuffer<float> input(channels, blockSize);
        juce::AudioBuffer<float> output(channels, blockSize);
        input.clear();
        output.clear();
        for (int block = 0; block < 8; ++block)
        {
            for (int channel = 0; channel < channels; ++channel)
                for (int sample = 0; sample < blockSize; ++sample)
                {
                    const auto value = block == 0 && sample < 16
                        ? -0.00020f - static_cast<float>(sample) * 0.00002f
                        : -0.000712029f;
                    output.setSample(channel, sample, value);
                }
            processBlock(recorder, input, output, static_cast<std::uint64_t>(block),
                         blockSize, true);
        }
        pass = expect(recorder.getState() == Recorder::State::armed,
                      "startup silence plus settling into a stable nonzero DSP idle value does not trigger sample-hold") && pass;
    }

    for (const auto activeChannel : std::array<int, 2> { 0, 1 })
    {
        Recorder recorder;
        pass = expect(prepareRecorder(recorder, blockSize),
                      "sample-hold channel-binding recorder prepares") && pass;
        juce::AudioBuffer<float> input(channels, blockSize);
        juce::AudioBuffer<float> output(channels, blockSize);
        input.clear();
        output.clear();
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto value = static_cast<float>(0.01 * std::sin(2.0 * pi * 431.0
                * static_cast<double>(sample) / sampleRate));
            input.setSample(activeChannel, sample, value);
            output.setSample(activeChannel, sample, value);
        }
        processBlock(recorder, input, output, 0, blockSize, true);
        pass = expect(recorder.getState() == Recorder::State::armed,
                      "one silent channel cannot borrow the active channel RMS to trigger sample-hold") && pass;
    }

    {
        Recorder recorder;
        pass = expect(prepareRecorder(recorder, blockSize),
                      "sample-hold sparse-zero recorder prepares") && pass;
        juce::AudioBuffer<float> input(channels, blockSize);
        juce::AudioBuffer<float> output(channels, blockSize);
        input.clear();
        output.clear();
        input.setSample(1, blockSize / 2, 0.01f);
        output.setSample(1, blockSize / 2, 0.01f);
        processBlock(recorder, input, output, 0, blockSize, true);
        pass = expect(recorder.getState() == Recorder::State::armed,
                      "long zero runs around a sparse impulse do not count as a held sample") && pass;
    }

    {
        Recorder recorder;
        pass = expect(prepareRecorder(recorder, 16),
                      "sample-hold oversized timeline recorder prepares with a small host hint") && pass;
        constexpr auto oversizedFrames = 512;
        juce::AudioBuffer<float> input(channels, oversizedFrames);
        juce::AudioBuffer<float> stage(channels, oversizedFrames);
        juce::AudioBuffer<float> output(channels, oversizedFrames);
        input.clear();
        stage.clear();
        output.clear();
        const auto heldValue = static_cast<float>(
            0.02 * std::sin(2.0 * pi * 307.0 * 100.0 / sampleRate));
        for (int sample = 0; sample < oversizedFrames; ++sample)
        {
            const auto liveValue = static_cast<float>(
                0.02 * std::sin(2.0 * pi * 307.0
                    * static_cast<double>(sample + 1) / sampleRate));
            if (sample >= 64)
                input.setSample(0, sample, liveValue);
            stage.setSample(0, sample,
                            sample < 64 ? 0.0f
                                : sample < 100 ? liveValue
                                : sample < 140 ? heldValue
                                : liveValue);
            output.setSample(0, sample, liveValue);
            output.setSample(1, sample, -liveValue);
        }
        auto context = makeContext(0, oversizedFrames);
        context.preparedMaximumFrames = 16;
        audioScopeActive = true;
        recorder.beginBlock(input, context);
        recorder.recordStage(Recorder::Stage::postAi, stage, oversizedFrames);
        recorder.endBlock(output, channels);
        audioScopeActive = false;
        pass = expect(recorder.getState() == Recorder::State::triggered,
                      "host activity beyond the prepare hint still qualifies a later same-channel hold") && pass;
    }

    {
        Recorder recorder;
        pass = expect(prepareRecorder(recorder, blockSize),
                      "sample-hold future-activity recorder prepares") && pass;
        juce::AudioBuffer<float> input(channels, blockSize);
        juce::AudioBuffer<float> stage(channels, blockSize);
        juce::AudioBuffer<float> output(channels, blockSize);
        input.clear();
        stage.clear();
        output.clear();
        const auto heldValue = 0.02f;
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto liveValue = sample % 2 == 0 ? 0.02f : -0.02f;
            if (sample >= 40)
                input.setSample(0, sample, liveValue);
            stage.setSample(0, sample,
                            sample < 5 ? liveValue
                                : sample < 40 ? heldValue
                                : liveValue);
            output.setSample(0, sample, liveValue);
            output.setSample(1, sample, -liveValue);
        }
        auto context = makeContext(0, blockSize);
        context.preparedMaximumFrames = blockSize;
        audioScopeActive = true;
        recorder.beginBlock(input, context);
        recorder.recordStage(Recorder::Stage::postAi, stage, blockSize);
        recorder.endBlock(output, channels);
        audioScopeActive = false;
        pass = expect(recorder.getState() == Recorder::State::armed,
                      "future host activity cannot retroactively authorize an earlier hold") && pass;
    }

    {
        Recorder recorder;
        pass = expect(prepareRecorder(recorder, blockSize),
                      "sample-hold within-block causality recorder prepares") && pass;
        juce::AudioBuffer<float> input(channels, blockSize);
        juce::AudioBuffer<float> delayStage(channels, blockSize);
        juce::AudioBuffer<float> output(channels, blockSize);
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto value = sample % 2 == 0 ? 0.02f : -0.02f;
            for (int channel = 0; channel < channels; ++channel)
            {
                input.setSample(channel, sample, value);
                delayStage.setSample(channel, sample, value);
                output.setSample(channel, sample, value);
            }
        }
        processBlockWithDelay(recorder, input, delayStage, output, 0, blockSize);

        const auto heldValue = delayStage.getSample(0, blockSize - 1);
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto liveValue = sample % 2 == 0 ? 0.015f : -0.015f;
            for (int channel = 0; channel < channels; ++channel)
            {
                input.setSample(channel, sample, liveValue);
                delayStage.setSample(channel, sample,
                                     sample < 40 ? heldValue : liveValue);
                output.setSample(channel, sample, liveValue);
            }
        }
        processBlockWithDelay(recorder, input, delayStage, output, 1, blockSize);
        pass = expect(recorder.getState() == Recorder::State::triggered,
                      "a qualified hold that recovers before block end is not hidden by future host activity") && pass;
    }

    {
        Recorder recorder;
        pass = expect(prepareRecorder(recorder, blockSize),
                      "sample-hold true-stereo isolation recorder prepares") && pass;
        juce::AudioBuffer<float> input(channels, blockSize);
        juce::AudioBuffer<float> delayStage(channels, blockSize);
        juce::AudioBuffer<float> output(channels, blockSize);
        const auto processIdentityStageBlock = [&] (std::uint64_t sequence)
        {
            auto context = makeContext(sequence, blockSize);
            context.preparedMaximumFrames = blockSize;
            audioScopeActive = true;
            recorder.beginBlock(input, context);
            recorder.recordStage(Recorder::Stage::postAi, delayStage, blockSize);
            recorder.endBlock(output, channels);
            audioScopeActive = false;
        };
        input.clear();
        delayStage.clear();
        output.clear();
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto liveValue = sample % 2 == 0 ? 0.02f : -0.02f;
            input.setSample(0, sample, liveValue);
            delayStage.setSample(1, sample, liveValue);
            output.setSample(0, sample, liveValue);
            output.setSample(1, sample, -liveValue);
        }
        processIdentityStageBlock(0);

        const auto heldRight = delayStage.getSample(1, blockSize - 1);
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto liveValue = sample % 2 == 0 ? 0.015f : -0.015f;
            input.setSample(0, sample, liveValue);
            input.setSample(1, sample, 0.0f);
            delayStage.setSample(0, sample, 0.0f);
            delayStage.setSample(1, sample, heldRight);
            output.setSample(0, sample, liveValue);
            output.setSample(1, sample, -liveValue);
        }
        processIdentityStageBlock(1);
        pass = expect(recorder.getState() == Recorder::State::armed,
                      "an identity stage cannot borrow true-stereo host channel zero activity for channel one") && pass;
    }

    {
        Recorder recorder;
        pass = expect(prepareRecorder(recorder, blockSize),
                      "sample-hold true-stereo crossfeed recorder prepares") && pass;
        juce::AudioBuffer<float> input(channels, blockSize);
        juce::AudioBuffer<float> delayStage(channels, blockSize);
        juce::AudioBuffer<float> output(channels, blockSize);
        input.clear();
        delayStage.clear();
        output.clear();
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto liveValue = sample % 2 == 0 ? 0.02f : -0.02f;
            input.setSample(0, sample, liveValue);
            delayStage.setSample(1, sample, liveValue);
            output.setSample(0, sample, liveValue);
            output.setSample(1, sample, -liveValue);
        }
        processBlockWithDelay(recorder, input, delayStage, output, 0, blockSize);

        const auto heldRight = delayStage.getSample(1, blockSize - 1);
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto liveValue = sample % 2 == 0 ? 0.015f : -0.015f;
            input.setSample(0, sample, liveValue);
            input.setSample(1, sample, 0.0f);
            delayStage.setSample(0, sample, 0.0f);
            delayStage.setSample(1, sample, heldRight);
            output.setSample(0, sample, liveValue);
            output.setSample(1, sample, -liveValue);
        }
        processBlockWithDelay(recorder, input, delayStage, output, 1, blockSize);
        pass = expect(recorder.getState() == Recorder::State::triggered,
                      "a crossfeed stage can bind channel one evidence to active true-stereo host channel zero") && pass;
    }

    {
        Recorder recorder;
        pass = expect(prepareRecorder(recorder, blockSize),
                      "sample-hold mono-to-stereo mapping recorder prepares") && pass;
        juce::AudioBuffer<float> input(channels, blockSize);
        juce::AudioBuffer<float> delayStage(channels, blockSize);
        juce::AudioBuffer<float> output(channels, blockSize);
        const auto processMonoBlock = [&] (std::uint64_t sequence)
        {
            auto context = makeContext(sequence, blockSize);
            context.inputChannels = 1;
            context.preparedMaximumFrames = blockSize;
            audioScopeActive = true;
            recorder.beginBlock(input, context);
            recorder.recordStage(Recorder::Stage::postAi, delayStage, blockSize);
            recorder.endBlock(output, channels);
            audioScopeActive = false;
        };

        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto liveValue = sample % 2 == 0 ? 0.02f : -0.02f;
            input.setSample(0, sample, liveValue);
            input.setSample(1, sample, 0.0f);
            delayStage.setSample(0, sample, liveValue);
            delayStage.setSample(1, sample, -liveValue);
            output.setSample(0, sample, liveValue);
            output.setSample(1, sample, liveValue);
        }
        processMonoBlock(0);

        const auto heldRight = delayStage.getSample(1, blockSize - 1);
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto liveValue = sample % 2 == 0 ? 0.015f : -0.015f;
            input.setSample(0, sample, liveValue);
            input.setSample(1, sample, 0.0f);
            delayStage.setSample(0, sample, liveValue);
            delayStage.setSample(1, sample, heldRight);
            output.setSample(0, sample, liveValue);
            output.setSample(1, sample, liveValue);
        }
        processMonoBlock(1);
        pass = expect(recorder.getState() == Recorder::State::triggered,
                      "mono host channel zero authorizes the copied downstream channel one hold") && pass;
        pass = expect(recorder.sealPartialCaptureForShutdown(),
                      "mono-to-stereo sample-hold capture seals") && pass;
        const auto summary = recorder.captureSummary();
        Recorder::BlockRecord holdRecord;
        const auto delayStageIndex = static_cast<std::size_t>(Recorder::Stage::postAi);
        pass = expect(summary.blockCount > 0
                          && recorder.copyCapturedBlock(summary.blockCount - 1, holdRecord)
                          && holdRecord.stages[delayStageIndex].sampleHoldChannels == 0b10u,
                      "mono-to-stereo hold evidence identifies only downstream channel one") && pass;
    }

    {
        Recorder recorder;
        pass = expect(prepareRecorder(recorder, blockSize),
                      "sample-hold right-only source mapping recorder prepares") && pass;
        juce::AudioBuffer<float> input(channels, blockSize);
        juce::AudioBuffer<float> delayStage(channels, blockSize);
        juce::AudioBuffer<float> output(channels, blockSize);
        const auto processRightSourceBlock = [&] (std::uint64_t sequence)
        {
            auto context = makeContext(sequence, blockSize);
            context.preparedMaximumFrames = blockSize;
            audioScopeActive = true;
            recorder.beginBlock(input, context);
            recorder.setAllStageChannelHostSourceMask(0, 0b10u);
            recorder.setAllStageChannelHostSourceMask(1, 0b10u);
            recorder.recordStage(Recorder::Stage::postAi, delayStage, blockSize);
            recorder.endBlock(output, channels);
            audioScopeActive = false;
        };

        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto liveValue = sample % 2 == 0 ? 0.02f : -0.02f;
            input.setSample(0, sample, 0.0f);
            input.setSample(1, sample, liveValue);
            delayStage.setSample(0, sample, -liveValue);
            delayStage.setSample(1, sample, liveValue);
            output.setSample(0, sample, -liveValue);
            output.setSample(1, sample, liveValue);
        }
        processRightSourceBlock(0);

        const auto heldLeft = delayStage.getSample(0, blockSize - 1);
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto liveValue = sample % 2 == 0 ? 0.015f : -0.015f;
            input.setSample(0, sample, 0.0f);
            input.setSample(1, sample, liveValue);
            delayStage.setSample(0, sample, heldLeft);
            delayStage.setSample(1, sample, liveValue);
            output.setSample(0, sample, -liveValue);
            output.setSample(1, sample, liveValue);
        }
        processRightSourceBlock(1);
        pass = expect(recorder.getState() == Recorder::State::triggered,
                      "right-only host source authorizes its mapped downstream channel zero hold") && pass;
        pass = expect(recorder.sealPartialCaptureForShutdown(),
                      "right-only mapped sample-hold capture seals") && pass;
        const auto summary = recorder.captureSummary();
        Recorder::BlockRecord holdRecord;
        const auto delayStageIndex = static_cast<std::size_t>(Recorder::Stage::postAi);
        pass = expect(summary.blockCount > 0
                          && recorder.copyCapturedBlock(summary.blockCount - 1, holdRecord)
                          && holdRecord.stages[delayStageIndex].sampleHoldChannels == 0b01u,
                      "right-only source mapping records only the held downstream channel zero") && pass;
    }

    for (const auto frames : std::array<int, 4> { 16, 32, 64, 512 })
    {
        Recorder recorder;
        pass = expect(prepareRecorder(recorder, frames),
                      "sample-hold positive recorder prepares") && pass;
        juce::AudioBuffer<float> input(channels, frames);
        juce::AudioBuffer<float> delayStage(channels, frames);
        juce::AudioBuffer<float> output(channels, frames);
        for (int sample = 0; sample < frames; ++sample)
        {
            const auto value = static_cast<float>(0.02 * std::sin(2.0 * pi * 307.0
                * static_cast<double>(sample + 1) / sampleRate));
            for (int channel = 0; channel < channels; ++channel)
            {
                input.setSample(channel, sample, value);
                delayStage.setSample(channel, sample, value);
                output.setSample(channel, sample, value);
            }
        }
        processBlockWithDelay(recorder, input, delayStage, output, 0, frames);

        const auto heldValue = delayStage.getSample(0, frames - 1);
        auto sequence = std::uint64_t { 1 };
        for (int block = 0; block < 4 && recorder.getState() == Recorder::State::armed; ++block)
        {
            for (int sample = 0; sample < frames; ++sample)
            {
                const auto value = static_cast<float>(0.02 * std::sin(2.0 * pi * 307.0
                    * static_cast<double>(sequence * static_cast<std::uint64_t>(frames)
                        + static_cast<std::uint64_t>(sample) + 1u) / sampleRate));
                for (int channel = 0; channel < channels; ++channel)
                {
                    input.setSample(channel, sample, value);
                    delayStage.setSample(channel, sample, heldValue);
                    output.setSample(channel, sample, value);
                }
            }
            processBlockWithDelay(recorder, input, delayStage, output, sequence++, frames);
        }
        pass = expect(recorder.getState() == Recorder::State::triggered,
                      "a bit-exact nonzero hold after real same-channel activity triggers across block sizes") && pass;
        pass = expect(recorder.sealPartialCaptureForShutdown(),
                      "sample-hold positive capture seals") && pass;
        pass = expect(recorder.captureSummary().triggerReason == Recorder::TriggerReason::sampleHold,
                      "qualified hold retains the sample-hold reason") && pass;

        pass = expect(recorder.rearm(), "sample-hold recorder rearms") && pass;
        for (int block = 0; block < 8; ++block)
        {
            for (int channel = 0; channel < channels; ++channel)
                for (int sample = 0; sample < frames; ++sample)
                {
                    input.setSample(channel, sample, -0.000712029f);
                    delayStage.setSample(channel, sample, -0.000712029f);
                    output.setSample(channel, sample, -0.000712029f);
                }
            processBlockWithDelay(recorder, input, delayStage, output,
                                  static_cast<std::uint64_t>(block), frames);
        }
        pass = expect(recorder.getState() == Recorder::State::armed,
                      "rearm clears activity qualification so stable idle values do not retrigger") && pass;

        for (int sample = 0; sample < frames; ++sample)
        {
            const auto value = sample % 2 == 0 ? 0.02f : -0.02f;
            for (int channel = 0; channel < channels; ++channel)
            {
                input.setSample(channel, sample, value);
                delayStage.setSample(channel, sample, value);
                output.setSample(channel, sample, value);
            }
        }
        processBlockWithDelay(recorder, input, delayStage, output, 8, frames);
        const auto freshHeldValue = delayStage.getSample(0, frames - 1);
        auto freshSequence = std::uint64_t { 9 };
        for (int block = 0; block < 4 && recorder.getState() == Recorder::State::armed; ++block)
        {
            for (int sample = 0; sample < frames; ++sample)
            {
                const auto liveValue = sample % 2 == 0 ? 0.015f : -0.015f;
                for (int channel = 0; channel < channels; ++channel)
                {
                    input.setSample(channel, sample, liveValue);
                    delayStage.setSample(channel, sample, freshHeldValue);
                    output.setSample(channel, sample, liveValue);
                }
            }
            processBlockWithDelay(recorder, input, delayStage, output,
                                  freshSequence++, frames);
        }
        pass = expect(recorder.getState() == Recorder::State::triggered,
                      "rearm restores fresh activity-to-hold detection") && pass;
        pass = expect(recorder.sealPartialCaptureForShutdown(),
                      "rearmed sample-hold capture seals") && pass;
        const auto rearmedSummary = recorder.captureSummary();
        Recorder::BlockRecord rearmedHoldRecord;
        const auto delayStageIndex = static_cast<std::size_t>(Recorder::Stage::postDelay);
        pass = expect(rearmedSummary.triggerReason == Recorder::TriggerReason::sampleHold
                          && rearmedSummary.blockCount > 0
                          && recorder.copyCapturedBlock(rearmedSummary.blockCount - 1,
                                                       rearmedHoldRecord)
                          && rearmedHoldRecord.stages[delayStageIndex].sampleHoldChannels == 0b11u,
                      "rearm restores the sample-hold reason and both-channel evidence mask") && pass;
    }

    for (const auto rate : std::array<double, 4> { 44100.0, 48000.0, 88200.0, 96000.0 })
    {
        Recorder recorder;
        Recorder::Configuration configuration;
        configuration.sampleRate = rate;
        configuration.preparedMaximumFrames = 16;
        configuration.channels = channels;
        configuration.preRollSeconds = 3.0;
        configuration.postRollSeconds = 1.0;
        configuration.deadlineAutoTriggerRatio = 0.0;
        configuration.impossiblePeak = 64.0f;
        configuration.boundaryJumpAbsolute = 8.0f;
        configuration.isolatedSpikeAbsolute = 8.0f;
        configuration.sampleHoldRun = 0;
        pass = expect(recorder.prepare(configuration, makeMetadata()),
                      "sample-rate-scaled sample-hold recorder prepares") && pass;

        juce::AudioBuffer<float> input(channels, 16);
        juce::AudioBuffer<float> delayStage(channels, 16);
        juce::AudioBuffer<float> output(channels, 16);
        for (int sample = 0; sample < 8; ++sample)
        {
            const auto value = sample % 2 == 0 ? 0.02f : -0.02f;
            for (int channel = 0; channel < channels; ++channel)
            {
                input.setSample(channel, sample, value);
                delayStage.setSample(channel, sample, value);
                output.setSample(channel, sample, value);
            }
        }
        processBlockWithDelay(recorder, input, delayStage, output, 0, 8);

        const auto heldValue = delayStage.getSample(0, 7);
        const auto expectedHoldSamples = static_cast<int>(std::ceil(rate * (32.0 / 48000.0)));
        for (int heldSample = 1; heldSample <= expectedHoldSamples; ++heldSample)
        {
            const auto liveValue = heldSample % 2 == 0 ? 0.015f : -0.015f;
            for (int channel = 0; channel < channels; ++channel)
            {
                input.setSample(channel, 0, liveValue);
                delayStage.setSample(channel, 0, heldValue);
                output.setSample(channel, 0, liveValue);
            }
            processBlockWithDelay(recorder, input, delayStage, output,
                                  static_cast<std::uint64_t>(heldSample), 1);
            if (heldSample < expectedHoldSamples)
            {
                pass = expect(recorder.getState() == Recorder::State::armed,
                              "sample-hold duration does not shorten at higher sample rates") && pass;
            }
        }
        pass = expect(recorder.getState() == Recorder::State::triggered,
                      "sample-hold duration remains constant across supported sample rates") && pass;
        pass = expect(recorder.sealPartialCaptureForShutdown(),
                      "sample-rate-scaled sample-hold capture seals") && pass;
        pass = expect(recorder.captureSummary().triggerReason == Recorder::TriggerReason::sampleHold,
                      "sample-rate-scaled hold retains the sample-hold reason") && pass;
    }

    {
        Recorder recorder;
        pass = expect(prepareRecorder(recorder, blockSize),
                      "sample-hold severity recorder prepares") && pass;
        juce::AudioBuffer<float> input(channels, blockSize);
        juce::AudioBuffer<float> delayStage(channels, blockSize);
        juce::AudioBuffer<float> output(channels, blockSize);
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto value = static_cast<float>(0.02 * std::sin(2.0 * pi * 307.0
                * static_cast<double>(sample + 1) / sampleRate));
            for (int channel = 0; channel < channels; ++channel)
            {
                input.setSample(channel, sample, value);
                delayStage.setSample(channel, sample, value);
                output.setSample(channel, sample, value);
            }
        }
        processBlockWithDelay(recorder, input, delayStage, output, 0, blockSize);

        const auto heldValue = delayStage.getSample(0, blockSize - 1);
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto value = static_cast<float>(0.02 * std::sin(2.0 * pi * 307.0
                * static_cast<double>(blockSize + sample + 1) / sampleRate));
            for (int channel = 0; channel < channels; ++channel)
            {
                input.setSample(channel, sample, value);
                delayStage.setSample(channel, sample, heldValue);
                output.setSample(channel, sample, value);
            }
        }
        output.setSample(0, 7, std::numeric_limits<float>::quiet_NaN());
        processBlockWithDelay(recorder, input, delayStage, output, 1, blockSize);
        pass = expect(recorder.sealPartialCaptureForShutdown(),
                      "sample-hold severity capture seals") && pass;
        pass = expect(recorder.captureSummary().triggerReason == Recorder::TriggerReason::nonFinite,
                      "a later same-callback nonfinite anomaly outranks an earlier stage sample-hold candidate") && pass;
        Recorder::BlockRecord anomalyRecord;
        const auto summary = recorder.captureSummary();
        pass = expect(summary.blockCount > 0
                          && recorder.copyCapturedBlock(summary.blockCount - 1, anomalyRecord)
                          && anomalyRecord.firstAnomaly == Recorder::TriggerReason::sampleHold
                          && anomalyRecord.dominantAnomaly == Recorder::TriggerReason::nonFinite,
                      "first_anomaly retains the first detector hit while trigger authority uses the dominant candidate") && pass;
    }

    {
        Recorder recorder;
        pass = expect(prepareRecorder(recorder, blockSize),
                      "automatic-priority order recorder prepares") && pass;
        juce::AudioBuffer<float> input(channels, blockSize);
        juce::AudioBuffer<float> delayStage(channels, blockSize);
        juce::AudioBuffer<float> anomalyStage(channels, blockSize);
        juce::AudioBuffer<float> output(channels, blockSize);
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto value = sample % 2 == 0 ? 0.02f : -0.02f;
            for (int channel = 0; channel < channels; ++channel)
            {
                input.setSample(channel, sample, value);
                delayStage.setSample(channel, sample, value);
                anomalyStage.setSample(channel, sample, value);
                output.setSample(channel, sample, value);
            }
        }
        processBlockWithDelay(recorder, input, delayStage, output, 0, blockSize);

        const auto heldValue = delayStage.getSample(0, blockSize - 1);
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto liveValue = sample % 2 == 0 ? 0.015f : -0.015f;
            for (int channel = 0; channel < channels; ++channel)
            {
                input.setSample(channel, sample, liveValue);
                delayStage.setSample(channel, sample, heldValue);
                anomalyStage.setSample(channel, sample, liveValue);
                output.setSample(channel, sample, liveValue);
            }
        }
        anomalyStage.setSample(0, 3, std::numeric_limits<float>::quiet_NaN());
        auto context = makeContext(1, blockSize);
        context.preparedMaximumFrames = blockSize;
        audioScopeActive = true;
        recorder.beginBlock(input, context);
        recorder.recordStage(Recorder::Stage::postAi, anomalyStage, blockSize);
        recorder.recordStage(Recorder::Stage::postDelay, delayStage, blockSize);
        recorder.endBlock(output, channels);
        audioScopeActive = false;
        pass = expect(recorder.sealPartialCaptureForShutdown(),
                      "automatic-priority order capture seals") && pass;
        const auto summary = recorder.captureSummary();
        Recorder::BlockRecord anomalyRecord;
        const auto delayStageIndex = static_cast<std::size_t>(Recorder::Stage::postDelay);
        pass = expect(summary.triggerReason == Recorder::TriggerReason::nonFinite
                          && summary.blockCount > 0
                          && recorder.copyCapturedBlock(summary.blockCount - 1, anomalyRecord)
                          && anomalyRecord.firstAnomaly == Recorder::TriggerReason::nonFinite
                          && anomalyRecord.dominantAnomaly == Recorder::TriggerReason::nonFinite
                          && anomalyRecord.stages[delayStageIndex].sampleHoldChannels != 0,
                      "a later lower-priority hold cannot replace an earlier nonfinite dominant anomaly") && pass;
    }

    {
        Recorder recorder;
        pass = expect(prepareRecorder(recorder, blockSize),
                      "in-flight explicit-trigger recorder prepares") && pass;
        juce::AudioBuffer<float> input(channels, blockSize);
        juce::AudioBuffer<float> output(channels, blockSize);
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto value = sample % 2 == 0 ? 0.01f : -0.01f;
            for (int channel = 0; channel < channels; ++channel)
            {
                input.setSample(channel, sample, value);
                output.setSample(channel, sample, value);
            }
        }
        auto context = makeContext(0, blockSize);
        context.preparedMaximumFrames = blockSize;
        audioScopeActive = true;
        recorder.beginBlock(input, context);
        audioScopeActive = false;
        recorder.requestTrigger(Recorder::TriggerReason::manual,
                                Recorder::Operation::powerToggle, 0x1234u);
        output.setSample(0, 7, std::numeric_limits<float>::quiet_NaN());
        audioScopeActive = true;
        recorder.endBlock(output, channels);
        audioScopeActive = false;
        pass = expect(recorder.getState() == Recorder::State::triggered,
                      "in-flight Power trigger activates before shutdown sealing") && pass;
        pass = expect(recorder.sealPartialCaptureForShutdown(),
                      "in-flight explicit-trigger capture seals") && pass;
        const auto summary = recorder.captureSummary();
        pass = expect(summary.triggerReason == Recorder::TriggerReason::manual
                          && summary.triggerOperation == Recorder::Operation::powerToggle
                          && summary.triggerOperationRevision == 0x1234u
                          && summary.triggerAbsoluteSample == 0,
                      "a published Power trigger remains capture authority when the same callback also reports an anomaly") && pass;
        Recorder::BlockRecord anomalyRecord;
        pass = expect(summary.blockCount > 0
                          && recorder.copyCapturedBlock(summary.blockCount - 1, anomalyRecord)
                          && anomalyRecord.firstAnomaly == Recorder::TriggerReason::nonFinite
                          && anomalyRecord.dominantAnomaly == Recorder::TriggerReason::nonFinite,
                      "an automatic anomaly remains in block evidence when an explicit trigger owns the capture") && pass;
    }

    pass = expect(allocationsInAudioScope.load(std::memory_order_acquire) == 0,
                  "sample-hold qualification performs zero intercepted C++ new allocations") && pass;
    return pass;
}

bool runDeadlineTriggerSemanticsContract()
{
    constexpr auto deadlineFrames = 4096;
    constexpr auto deadlineSampleRate = 8000.0;
    const auto runCase = [] (double elapsedRatio,
                             bool nonRealtime,
                             Recorder::TriggerReason expectedReason,
                             const char* message)
    {
        Recorder recorder;
        Recorder::Configuration configuration;
        configuration.sampleRate = deadlineSampleRate;
        configuration.preparedMaximumFrames = deadlineFrames;
        configuration.channels = channels;
        configuration.preRollSeconds = 3.0;
        configuration.postRollSeconds = 2.0;
        configuration.deadlineAutoTriggerRatio = 0.92;
        configuration.deadlineTriggerGraceSeconds = 0.0;
        configuration.boundaryJumpAbsolute = 8.0f;
        configuration.isolatedSpikeAbsolute = 8.0f;
        configuration.sampleHoldRun = 4096;
        if (! recorder.prepare(configuration, makeMetadata()))
            return false;

        juce::AudioBuffer<float> input(channels, deadlineFrames);
        juce::AudioBuffer<float> output(channels, deadlineFrames);
        fillBlock(input, output, 0, deadlineFrames, false);
        auto context = makeContext(1, deadlineFrames);
        context.runtime.nonRealtimeRender = nonRealtime;
        const auto tickFrequency = juce::Time::getHighResolutionTicksPerSecond();
        const auto deadlineTicks = static_cast<std::uint64_t>(std::ceil(
            static_cast<double>(deadlineFrames) * static_cast<double>(tickFrequency)
                / deadlineSampleRate));
        const auto requestedElapsed = static_cast<std::uint64_t>(std::ceil(
            static_cast<double>(deadlineTicks) * elapsedRatio));
        const auto now = static_cast<std::uint64_t>(juce::Time::getHighResolutionTicks());
        context.callbackEntryTick = now > requestedElapsed ? now - requestedElapsed : 1;

        recorder.beginBlock(input, context);
        recorder.recordStage(Recorder::Stage::postAi, output, deadlineFrames);
        recorder.recordStage(Recorder::Stage::postSpaceSum, output, deadlineFrames);
        recorder.endBlock(output, channels);

        if (expectedReason == Recorder::TriggerReason::none)
            return expect(recorder.getState() == Recorder::State::armed, message);

        if (! expect(recorder.getState() == Recorder::State::triggered, message))
            return false;
        recorder.sealPartialCaptureForShutdown();
        return expect(recorder.captureSummary().triggerReason == expectedReason, message);
    };

    const auto runChunkedCase = [] (double hostElapsedRatio,
                                    bool nonRealtime,
                                    Recorder::TriggerReason expectedReason,
                                    const char* message)
    {
        constexpr int chunkFrames = deadlineFrames;
        constexpr int hostFrames = chunkFrames * 2;
        Recorder recorder;
        Recorder::Configuration configuration;
        configuration.sampleRate = deadlineSampleRate;
        configuration.preparedMaximumFrames = chunkFrames;
        configuration.channels = channels;
        configuration.preRollSeconds = 3.0;
        configuration.postRollSeconds = 2.0;
        configuration.deadlineAutoTriggerRatio = 0.92;
        configuration.deadlineTriggerGraceSeconds = 0.0;
        configuration.boundaryJumpAbsolute = 8.0f;
        configuration.isolatedSpikeAbsolute = 8.0f;
        configuration.sampleHoldRun = 4096;
        configuration.metricHistoryQuantumFrames = 16;
        if (! recorder.prepare(configuration, makeMetadata()))
            return false;

        juce::AudioBuffer<float> input(channels, chunkFrames);
        juce::AudioBuffer<float> output(channels, chunkFrames);
        fillBlock(input, output, 0, chunkFrames, false);
        const auto tickFrequency = juce::Time::getHighResolutionTicksPerSecond();
        const auto hostDeadlineTicks = static_cast<std::uint64_t>(std::ceil(
            static_cast<double>(hostFrames) * static_cast<double>(tickFrequency)
                / deadlineSampleRate));
        const auto requestedElapsed = static_cast<std::uint64_t>(std::ceil(
            static_cast<double>(hostDeadlineTicks) * hostElapsedRatio));
        const auto now = static_cast<std::uint64_t>(juce::Time::getHighResolutionTicks());
        const auto hostEntryTick = now > requestedElapsed ? now - requestedElapsed : 1;

        auto firstContext = makeContext(77, chunkFrames);
        firstContext.hostCallbackEntryTick = hostEntryTick;
        firstContext.callbackEntryTick = hostEntryTick;
        firstContext.hostActualFrames = hostFrames;
        firstContext.chunkOffsetFrames = 0;
        firstContext.chunkIndex = 0;
        firstContext.chunkCount = 2;
        firstContext.runtime.nonRealtimeRender = nonRealtime;
        recorder.beginBlock(input, firstContext);
        recorder.recordStage(Recorder::Stage::postAi, output, chunkFrames);
        recorder.recordStage(Recorder::Stage::postSpaceSum, output, chunkFrames);
        recorder.endBlock(output, channels);
        const auto firstChunkDidNotTrigger = recorder.getState() == Recorder::State::armed;

        auto finalContext = firstContext;
        finalContext.callbackEntryTick = static_cast<std::uint64_t>(
            juce::Time::getHighResolutionTicks());
        finalContext.chunkOffsetFrames = chunkFrames;
        finalContext.chunkIndex = 1;
        recorder.beginBlock(input, finalContext);
        recorder.recordStage(Recorder::Stage::postAi, output, chunkFrames);
        recorder.recordStage(Recorder::Stage::postSpaceSum, output, chunkFrames);
        recorder.endBlock(output, channels);

        const auto expectedState = expectedReason == Recorder::TriggerReason::none
            ? Recorder::State::armed
            : Recorder::State::triggered;
        const auto finalStateValid = recorder.getState() == expectedState;
        if (expectedReason == Recorder::TriggerReason::none)
        {
            recorder.requestTrigger(Recorder::TriggerReason::manual,
                                    Recorder::Operation::none, 0);
        }
        const auto sealed = recorder.sealPartialCaptureForShutdown();
        const auto summary = recorder.captureSummary();
        Recorder::BlockRecord firstRecord;
        Recorder::BlockRecord finalRecord;
        const auto copiedRecords = summary.blockCount == 2
            && recorder.copyCapturedBlock(0, firstRecord)
            && recorder.copyCapturedBlock(1, finalRecord);
        const auto firstChunkExceededOnlyItsLocalBudget = copiedRecords
            && firstRecord.callbackElapsedTicks > firstRecord.localDeadlineTicks
            && firstRecord.hostCallbackElapsedTicks == 0
            && firstRecord.hostDeadlineTicks == 0
            && firstRecord.firstAnomaly == Recorder::TriggerReason::none;
        const auto finalChunkOwnsHostDeadline = copiedRecords
            && finalRecord.context.callbackSequence == firstRecord.context.callbackSequence
            && finalRecord.context.hostCallbackEntryTick == firstRecord.context.hostCallbackEntryTick
            && finalRecord.context.chunkIndex == 1
            && finalRecord.context.chunkCount == 2
            && finalRecord.hostCallbackElapsedTicks > 0
            && finalRecord.hostDeadlineTicks == hostDeadlineTicks
            && finalRecord.firstAnomaly == expectedReason;
        const auto expectedCaptureReason = expectedReason == Recorder::TriggerReason::none
            ? Recorder::TriggerReason::manual
            : expectedReason;

        return expect(firstChunkDidNotTrigger,
                      "non-final internal chunk never owns the host deadline trigger")
            && expect(finalStateValid, message)
            && expect(sealed && copiedRecords,
                      "controlled chunked deadline capture retains exactly two chunks")
            && expect(firstChunkExceededOnlyItsLocalBudget,
                      "local chunk over-budget timing remains diagnostic-only")
            && expect(finalChunkOwnsHostDeadline,
                      "final chunk alone records and classifies the complete host callback deadline")
            && expect(summary.triggerReason == expectedCaptureReason, message);
    };

    auto pass = runCase(0.91, false, Recorder::TriggerReason::none,
                        "91 percent of deadline does not trigger");
    pass = runCase(0.93, false, Recorder::TriggerReason::callbackNearDeadline,
                   "93 percent of deadline is labelled near-deadline") && pass;
    pass = runCase(1.05, false, Recorder::TriggerReason::callbackOverBudget,
                   "deadline overrun is labelled over-budget") && pass;
    pass = runCase(1.05, true, Recorder::TriggerReason::none,
                   "offline render excludes deadline triggers") && pass;
    pass = runChunkedCase(0.91, false, Recorder::TriggerReason::none,
                          "chunked host callback at 91 percent does not trigger") && pass;
    pass = runChunkedCase(0.93, false, Recorder::TriggerReason::callbackNearDeadline,
                          "chunked host callback at 93 percent is labelled near-deadline") && pass;
    pass = runChunkedCase(1.05, false, Recorder::TriggerReason::callbackOverBudget,
                          "chunked host callback overrun is labelled over-budget") && pass;
    pass = runChunkedCase(1.05, true, Recorder::TriggerReason::none,
                          "offline chunked host callback excludes deadline triggers") && pass;
    return pass;
}

bool runSuddenSilenceRecoveryContract()
{
    Recorder recorder;
    Recorder::Configuration configuration;
    configuration.sampleRate = 8000.0;
    configuration.preparedMaximumFrames = blockSize;
    configuration.channels = channels;
    configuration.preRollSeconds = 3.0;
    configuration.postRollSeconds = 1.0;
    configuration.deadlineAutoTriggerRatio = 0.0;
    configuration.boundaryJumpAbsolute = 8.0f;
    configuration.isolatedSpikeAbsolute = 8.0f;
    configuration.sampleHoldRun = 32;
    if (! recorder.prepare(configuration, makeMetadata()))
        return false;

    juce::AudioBuffer<float> input(channels, blockSize);
    juce::AudioBuffer<float> output(channels, blockSize);
    std::uint64_t sequence = 0;
    std::uint64_t absoluteSample = 0;
    processDiagnosticBlock(recorder, input, output, sequence++, absoluteSample,
                           blockSize, false, 77);
    absoluteSample += blockSize;

    input.clear();
    output.clear();
    auto silenceContext = makeContext(sequence++, blockSize);
    silenceContext.runtime.parameterRevisionBegin = 77;
    silenceContext.runtime.parameterRevisionEnd = 77;
    recorder.beginBlock(input, silenceContext);
    recorder.recordStage(Recorder::Stage::postAi, output, blockSize);
    recorder.recordStage(Recorder::Stage::postSpaceSum, output, blockSize);
    recorder.endBlock(output, channels);
    absoluteSample += blockSize;

    auto pass = expect(recorder.getState() == Recorder::State::armed,
                       "silence onset remains a candidate until recovery");
    const auto recoveryStart = absoluteSample;
    processDiagnosticBlock(recorder, input, output, sequence++, absoluteSample,
                           blockSize, false, 77);
    absoluteSample += blockSize;
    pass = expect(recorder.getState() == Recorder::State::triggered,
                  "short silence followed by recovery triggers") && pass;

    const auto postBlocks = static_cast<int>(std::ceil(8000.0 * 1.05 / blockSize));
    for (int block = 0; block < postBlocks; ++block)
    {
        processDiagnosticBlock(recorder, input, output, sequence++, absoluteSample,
                               blockSize, false, 77);
        absoluteSample += blockSize;
    }

    const auto summary = recorder.captureSummary();
    pass = expect(summary.triggerReason == Recorder::TriggerReason::suddenSilence,
                  "recovered dropout retains sudden-silence reason") && pass;
    pass = expect(summary.triggerAbsoluteSample == recoveryStart,
                  "recovered dropout trigger is anchored at recovery") && pass;
    return pass;
}

bool runTriggeredActionRetentionContract()
{
    Recorder recorder;
    Recorder::Configuration configuration;
    configuration.sampleRate = 8000.0;
    configuration.preparedMaximumFrames = blockSize;
    configuration.channels = channels;
    configuration.preRollSeconds = 3.0;
    configuration.postRollSeconds = 1.0;
    configuration.deadlineAutoTriggerRatio = 0.0;
    if (! recorder.prepare(configuration, makeMetadata()))
        return false;

    juce::AudioBuffer<float> input(channels, blockSize);
    juce::AudioBuffer<float> output(channels, blockSize);
    std::uint64_t sequence = 0;
    std::uint64_t absoluteSample = 0;
    recorder.requestTrigger(Recorder::TriggerReason::manual,
                            Recorder::Operation::powerToggle, 1001);
    processDiagnosticBlock(recorder, input, output, sequence++, absoluteSample, blockSize);
    absoluteSample += blockSize;
    recorder.requestTrigger(Recorder::TriggerReason::manual,
                            Recorder::Operation::powerToggle, 1002);

    const auto postBlocks = static_cast<int>(std::ceil(8000.0 * 1.05 / blockSize));
    for (int block = 0; block < postBlocks; ++block)
    {
        processDiagnosticBlock(recorder, input, output, sequence++, absoluteSample, blockSize);
        absoluteSample += blockSize;
    }

    const auto summary = recorder.captureSummary();
    return expect(summary.triggerOperationRevision == 1001,
                  "first Power action remains trigger authority")
        && expect(summary.actionCount >= 2,
                  "Power actions during post-roll remain in action history");
}

bool runProcessorIntegrationContract()
{
    SuperVoxAudioProcessor processor;
    const auto layoutAccepted = processor.setBusesLayout(juce::AudioProcessor::BusesLayout {
        { juce::AudioChannelSet::stereo() },
        { juce::AudioChannelSet::stereo() }
    });
    if (! expect(layoutAccepted, "processor accepts stereo diagnostic layout"))
        return false;

    processor.prepareToPlay(sampleRate, blockSize);
    auto& recorder = processor.getAudioFlightRecorderForDiagnostics();
    bool pass = expect(recorder.getState() == Recorder::State::armed, "processor recorder arms in prepareToPlay");

    juce::AudioBuffer<float> block(channels, blockSize);
    juce::MidiBuffer midi;
    std::uint64_t absoluteSample = 0;
    const auto processBlock = [&]
    {
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto t = static_cast<double>(absoluteSample + static_cast<std::uint64_t>(sample)) / sampleRate;
            const auto value = static_cast<float>(0.04 * std::sin(2.0 * pi * 211.0 * t));
            block.setSample(0, sample, value);
            block.setSample(1, sample, value);
        }

        audioScopeActive = true;
        processor.processBlock(block, midi);
        audioScopeActive = false;
        absoluteSample += blockSize;
    };

    allocationsInAudioScope.store(0, std::memory_order_release);
    const auto prefillBlocks = static_cast<int>(std::ceil(sampleRate * 3.15 / blockSize));
    for (int blockIndex = 0; blockIndex < prefillBlocks; ++blockIndex)
        processBlock();

    processor.setPowerEnabled(false, true);
    const auto postBlocks = static_cast<int>(std::ceil(sampleRate * 1.60 / blockSize));
    for (int blockIndex = 0; blockIndex < postBlocks; ++blockIndex)
        processBlock();

    const auto summary = recorder.captureSummary();
    if (summary.triggerReason != Recorder::TriggerReason::manual)
        std::cerr << "processor trigger reason=" << static_cast<int>(summary.triggerReason) << '\n';
    pass = expect(recorder.getState() == Recorder::State::sealed, "processor capture seals after Power post-roll") && pass;
    pass = expect(summary.triggerReason == Recorder::TriggerReason::manual, "Power creates a manual evidence trigger") && pass;
    pass = expect(summary.triggerOperation == Recorder::Operation::powerToggle, "Power operation is retained by processor") && pass;
    pass = expect(allocationsInAudioScope.load(std::memory_order_acquire) == 0,
                  "real processor callback performs zero intercepted C++ new allocations") && pass;

    const auto requiredStages = Recorder::stageBit(Recorder::Stage::hostInput)
        | Recorder::stageBit(Recorder::Stage::postNormalizeInputGain)
        | Recorder::stageBit(Recorder::Stage::postSmartMicLevel)
        | Recorder::stageBit(Recorder::Stage::postAi)
        | Recorder::stageBit(Recorder::Stage::postMainEqComp)
        | Recorder::stageBit(Recorder::Stage::postAir)
        | Recorder::stageBit(Recorder::Stage::postTapeTube)
        | Recorder::stageBit(Recorder::Stage::postParallelBus)
        | Recorder::stageBit(Recorder::Stage::postDelay)
        | Recorder::stageBit(Recorder::Stage::postReverb)
        | Recorder::stageBit(Recorder::Stage::postSpaceSum)
        | Recorder::stageBit(Recorder::Stage::postClipLimiter)
        | Recorder::stageBit(Recorder::Stage::finalOutput);
    auto sawCompleteStageRecord = false;
    auto stableDisabledBlocks = 0;
    auto stableDisabledResetBlocks = 0;
    Recorder::BlockRecord record;
    for (std::uint64_t index = 0; index < summary.blockCount; ++index)
    {
        if (! recorder.copyCapturedBlock(index, record))
            continue;

        sawCompleteStageRecord = sawCompleteStageRecord
            || (record.stageMask & requiredStages) == requiredStages;
        if (record.context.callbackSequence >= 8
            && record.context.runtime.spaceAmount <= 0.001f)
        {
            ++stableDisabledBlocks;
            stableDisabledResetBlocks += record.work.resetCount > 0 ? 1 : 0;
        }
    }
    pass = expect(sawCompleteStageRecord, "processor records every required stage") && pass;
    pass = expect(stableDisabledBlocks > 0,
                  "processor evidence contains stable Space-disabled callbacks") && pass;
    pass = expect(stableDisabledResetBlocks == 0,
                  "stable Space-disabled callbacks do not reset delay/reverb state every block") && pass;

    processor.releaseResources();
    return pass;
}

bool runProcessorHostBypassAndNavigationContract()
{
    SuperVoxAudioProcessor processor;
    if (! expect(processor.setBusesLayout(juce::AudioProcessor::BusesLayout {
                    { juce::AudioChannelSet::stereo() },
                    { juce::AudioChannelSet::stereo() }
                }),
                "host-bypass probe accepts stereo layout"))
        return false;

    processor.prepareToPlay(8000.0, blockSize);
    auto& recorder = processor.getAudioFlightRecorderForDiagnostics();
    processor.noteDiagnosticEditorState(true, 1);
    processor.noteDiagnosticUiPage(2);
    processor.noteDiagnosticUiPage(2);
    processor.noteDiagnosticUiPage(1);

    auto* bypass = processor.getBypassParameter();
    if (! expect(bypass != nullptr, "host bypass parameter exists"))
        return false;
    bypass->setValueNotifyingHost(1.0f);

    juce::AudioBuffer<float> block(channels, blockSize);
    juce::MidiBuffer midi;
    std::uint64_t absoluteSample = 0;
    const auto postBlocks = static_cast<int>(std::ceil(8000.0 * 1.60 / blockSize));
    for (int blockIndex = 0; blockIndex < postBlocks; ++blockIndex)
    {
        for (int sample = 0; sample < blockSize; ++sample)
        {
            const auto t = static_cast<double>(absoluteSample + static_cast<std::uint64_t>(sample)) / 8000.0;
            const auto value = static_cast<float>(0.02 * std::sin(2.0 * pi * 173.0 * t));
            block.setSample(0, sample, value);
            block.setSample(1, sample, value);
        }
        processor.processBlock(block, midi);
        absoluteSample += blockSize;
    }

    const auto summary = recorder.captureSummary();
    auto navigationActions = 0;
    auto bypassOperations = 0;
    auto bypassParameterChanges = 0;
    Recorder::ActionRecord action;
    for (std::uint64_t index = 0; index < summary.actionCount; ++index)
    {
        if (! recorder.copyCapturedAction(index, action))
            continue;
        navigationActions += action.operation == Recorder::Operation::navigation ? 1 : 0;
        bypassOperations += action.operation == Recorder::Operation::hostBypassToggle ? 1 : 0;
        bypassParameterChanges += action.isParameterChange
            && action.parameterIdHash == 0xb213678au ? 1 : 0;
    }

    auto sawUi1AfterRoundTrip = false;
    Recorder::BlockRecord record;
    for (std::uint64_t index = 0; index < summary.blockCount; ++index)
    {
        if (recorder.copyCapturedBlock(index, record)
            && record.context.runtime.uiPage == 1
            && record.context.runtime.hostBypassed)
            sawUi1AfterRoundTrip = true;
    }

    const auto pass = expect(summary.triggerReason == Recorder::TriggerReason::manual,
                             "direct host bypass triggers a manual evidence capture")
        && expect(summary.triggerOperation == Recorder::Operation::hostBypassToggle,
                  "direct host bypass is trigger authority")
        && expect(bypassOperations == 1 && bypassParameterChanges == 1,
                  "direct host bypass records one semantic operation and parameter change")
        && expect(navigationActions == 2,
                  "UI1/UI2 round trip records only real page transitions")
        && expect(sawUi1AfterRoundTrip,
                  "block context reports UI1 and bypass state after round trip");
    processor.releaseResources();
    return pass;
}

bool runProcessorAsyncExportContract(const juce::File& exportRoot)
{
    bool pass = expect(exportRoot.findChildFiles(juce::File::findDirectories, false).isEmpty(),
                       "async export root starts empty");
    const auto isCompleteCapture = [] (const juce::File& directory)
    {
        return directory.getChildFile("input.wav").existsAsFile()
            && directory.getChildFile("output.wav").existsAsFile()
            && directory.getChildFile("blocks.csv").existsAsFile()
            && directory.getChildFile("stages.csv").existsAsFile()
            && directory.getChildFile("actions.csv").existsAsFile()
            && directory.getChildFile("metadata.json").existsAsFile();
    };
    const auto completeCaptureCount = [&]
    {
        auto complete = 0;
        for (const auto& directory : exportRoot.findChildFiles(
                 juce::File::findDirectories, false))
            complete += isCompleteCapture(directory) ? 1 : 0;
        return complete;
    };
    const auto waitForCaptureCount = [&] (int expected)
    {
        for (int attempt = 0; attempt < 500; ++attempt)
        {
            if (completeCaptureCount() >= expected)
                return true;
            juce::Thread::sleep(20);
        }
        return false;
    };
    const auto allStageGroupsAreComplete = [] (const juce::String& stageCsv,
                                                const juce::String& blockCsv)
    {
        const std::array<const char*, 13> stageNames {{
            "host_input", "normalize_input_gain", "smart_mic_level",
            "ai_frontend", "main_eq_comp", "air", "tape_tube",
            "parallel_bus", "delay", "reverb", "space_sum",
            "clip_limiter", "final_output"
        }};
        juce::StringArray blockLines;
        blockLines.addLines(blockCsv);
        juce::StringArray blockOrdinals;
        for (int lineIndex = 1; lineIndex < blockLines.size(); ++lineIndex)
        {
            juce::StringArray columns;
            columns.addTokens(blockLines[lineIndex], ",", {});
            if (! columns.isEmpty() && columns[0].isNotEmpty())
                blockOrdinals.add(columns[0]);
        }

        juce::StringArray lines;
        lines.addLines(stageCsv);
        juce::String currentOrdinal;
        auto stageMask = std::uint32_t { 0 };
        auto uniqueStageCount = 0;
        auto expectedGroupIndex = 0;
        const auto completeMask = (std::uint32_t { 1 } << stageNames.size()) - 1u;
        const auto finishGroup = [&]
        {
            if (currentOrdinal.isEmpty())
                return true;
            if (expectedGroupIndex >= blockOrdinals.size()
                || currentOrdinal != blockOrdinals[expectedGroupIndex]
                || stageMask != completeMask
                || uniqueStageCount != static_cast<int>(stageNames.size()))
                return false;
            ++expectedGroupIndex;
            return true;
        };
        for (int lineIndex = 1; lineIndex < lines.size(); ++lineIndex)
        {
            juce::StringArray columns;
            columns.addTokens(lines[lineIndex], ",", {});
            if (columns.size() < 3)
                continue;
            if (columns[0] != currentOrdinal)
            {
                if (! finishGroup())
                    return false;
                currentOrdinal = columns[0];
                stageMask = 0;
                uniqueStageCount = 0;
            }
            for (std::size_t stageIndex = 0; stageIndex < stageNames.size(); ++stageIndex)
            {
                if (columns[2] == stageNames[stageIndex])
                {
                    const auto bit = std::uint32_t { 1 } << stageIndex;
                    if ((stageMask & bit) != 0)
                        return false;
                    stageMask |= bit;
                    ++uniqueStageCount;
                }
            }
        }
        return finishGroup()
            && expectedGroupIndex > 0
            && expectedGroupIndex == blockOrdinals.size();
    };
    auto sawRearmedColdStartCapture = false;
    const auto validateAllCaptures = [&]
    {
        auto valid = true;
        for (const auto& directory : exportRoot.findChildFiles(
                 juce::File::findDirectories, false))
        {
            if (! isCompleteCapture(directory))
                continue;
            const auto stageCsv = directory.getChildFile("stages.csv").loadFileAsString();
            const auto blockCsv = directory.getChildFile("blocks.csv").loadFileAsString();
            const auto actionCsv = directory.getChildFile("actions.csv").loadFileAsString();
            const auto metadataJson = directory.getChildFile("metadata.json").loadFileAsString();
            const auto parsedMetadata = juce::JSON::parse(metadataJson);
            auto metadataBlockCountMatches = false;
            if (auto* object = parsedMetadata.getDynamicObject())
            {
                juce::StringArray blockLines;
                blockLines.addLines(blockCsv);
                auto blockRowCount = 0;
                for (int lineIndex = 1; lineIndex < blockLines.size(); ++lineIndex)
                    blockRowCount += blockLines[lineIndex].isNotEmpty() ? 1 : 0;
                metadataBlockCountMatches = object->getProperty("block_count")
                    .toString().getLargeIntValue() == blockRowCount;
                const auto revision = object->getProperty("trigger_operation_revision")
                    .toString().getLargeIntValue();
                if (revision == 3)
                {
                    const auto sampleCount = object->getProperty("sample_count")
                        .toString().getLargeIntValue();
                    const auto triggerSample = object->getProperty("trigger_absolute_sample")
                        .toString().getLargeIntValue();
                    const auto captureStart = object->getProperty("capture_start_absolute_sample")
                        .toString().getLargeIntValue();
                    sawRearmedColdStartCapture = captureStart == 0
                        && triggerSample <= blockSize * 2
                        && sampleCount >= static_cast<juce::int64>(sampleRate * 1.49)
                        && sampleCount < static_cast<juce::int64>(sampleRate * 2.0);
                }
            }
            valid = valid
                && allStageGroupsAreComplete(stageCsv, blockCsv)
                && metadataBlockCountMatches
                && blockCsv.contains("callback_sequence")
                && blockCsv.contains("host_frames")
                && blockCsv.contains("chunk_count")
                && blockCsv.contains("reverb_highcut")
                && blockCsv.contains("deadline_risk")
                && blockCsv.contains("non_realtime_render")
                && actionCsv.contains("power_toggle")
                && metadataJson.contains(SUPERVOX_SOURCE_COMMIT)
                && metadataJson.contains(SUPERVOX_WEBUI_ARCHIVE_HASH)
                && metadataJson.contains(SUPERVOX_BUILD_TYPE)
                && metadataJson.contains("deadline_auto_trigger_ratio")
                && ! metadataJson.contains("\"instance_id\": \"0\"");
        }
        return valid && sawRearmedColdStartCapture;
    };

    allocationsInAudioScope.store(0, std::memory_order_release);
    {
        SuperVoxAudioProcessor processor;
        pass = expect(processor.setBusesLayout(juce::AudioProcessor::BusesLayout {
                          { juce::AudioChannelSet::stereo() },
                          { juce::AudioChannelSet::stereo() }
                      }),
                      "async processor accepts stereo layout") && pass;
        processor.prepareToPlay(sampleRate, blockSize);

        juce::AudioBuffer<float> block(channels, blockSize);
        juce::MidiBuffer midi;
        std::uint64_t absoluteSample = 0;
        const auto feed = [&]
        {
            for (int sample = 0; sample < blockSize; ++sample)
            {
                const auto t = static_cast<double>(absoluteSample + static_cast<std::uint64_t>(sample)) / sampleRate;
                const auto value = static_cast<float>(0.03 * std::sin(2.0 * pi * 307.0 * t));
                block.setSample(0, sample, value);
                block.setSample(1, sample, value);
            }
            audioScopeActive = true;
            processor.processBlock(block, midi);
            audioScopeActive = false;
            absoluteSample += blockSize;
        };

        const auto prefillBlocks = static_cast<int>(std::ceil(sampleRate * 3.10 / blockSize));
        for (int blockIndex = 0; blockIndex < prefillBlocks; ++blockIndex)
            feed();
        processor.setPowerEnabled(false, true);
        const auto postBlocks = static_cast<int>(std::ceil(sampleRate * 1.60 / blockSize));
        for (int blockIndex = 0; blockIndex < postBlocks; ++blockIndex)
            feed();

        auto callbacksWhileSealed = 0;
        for (int attempt = 0; attempt < 1000; ++attempt)
        {
            const auto recorderState = processor.getAudioFlightRecorderForDiagnostics().getState();
            if (recorderState == Recorder::State::sealed)
            {
                feed();
                ++callbacksWhileSealed;
            }
            if (completeCaptureCount() >= 1
                && processor.getAudioFlightRecorderForDiagnostics().getState()
                    == Recorder::State::armed)
                break;
            juce::Thread::sleep(1);
        }
        pass = expect(callbacksWhileSealed > 0,
                      "real callbacks continue while the first capture exports") && pass;
        pass = expect(completeCaptureCount() >= 1,
                      "background thread exports first complete capture") && pass;
        pass = expect(processor.getAudioFlightRecorderForDiagnostics().getState() == Recorder::State::armed,
                      "background export rearms the recorder") && pass;

        feed();
        pass = expect(processor.getAudioFlightRecorderForDiagnostics().getState() == Recorder::State::armed,
                      "first callback after rearm has no stale trigger") && pass;
        processor.setPowerEnabled(true, true);
        for (int blockIndex = 0; blockIndex < postBlocks; ++blockIndex)
            feed();
        pass = expect(waitForCaptureCount(2),
                      "second trigger exports after rearm") && pass;
        processor.releaseResources();
    }

    {
        SuperVoxAudioProcessor processor;
        pass = expect(processor.setBusesLayout(juce::AudioProcessor::BusesLayout {
                          { juce::AudioChannelSet::stereo() },
                          { juce::AudioChannelSet::stereo() }
                      }),
                      "shutdown-flush processor accepts stereo layout") && pass;
        processor.prepareToPlay(sampleRate, blockSize);
        juce::AudioBuffer<float> block(channels, blockSize);
        block.clear();
        juce::MidiBuffer midi;
        processor.setPowerEnabled(false, true);
        audioScopeActive = true;
        processor.processBlock(block, midi);
        audioScopeActive = false;
        pass = expect(processor.getAudioFlightRecorderForDiagnostics().getState()
                          == Recorder::State::triggered,
                      "releaseResources capture is in partial post-roll") && pass;
        processor.releaseResources();
        pass = expect(waitForCaptureCount(3),
                      "releaseResources seals and exports partial post-roll") && pass;
    }

    {
        SuperVoxAudioProcessor processor;
        pass = expect(processor.setBusesLayout(juce::AudioProcessor::BusesLayout {
                          { juce::AudioChannelSet::stereo() },
                          { juce::AudioChannelSet::stereo() }
                      }),
                      "destructor-flush processor accepts stereo layout") && pass;
        processor.prepareToPlay(sampleRate, blockSize);
        juce::AudioBuffer<float> block(channels, blockSize);
        block.clear();
        juce::MidiBuffer midi;
        processor.setPowerEnabled(false, true);
        audioScopeActive = true;
        processor.processBlock(block, midi);
        audioScopeActive = false;
        pass = expect(processor.getAudioFlightRecorderForDiagnostics().getState()
                          == Recorder::State::triggered,
                      "destructor-flush capture is in partial post-roll") && pass;
    }

    pass = expect(waitForCaptureCount(4),
                  "processor destruction flushes a partial sealed capture") && pass;
    pass = expect(validateAllCaptures(),
                  "every fresh async capture has one complete 13-stage block and provenance") && pass;
    pass = expect(allocationsInAudioScope.load(std::memory_order_acquire) == 0,
                  "async processor callbacks perform zero intercepted C++ new allocations") && pass;
    return pass;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc == 2 && std::string(argv[1]) == "--processor-async-export")
    {
        const auto exportPath = juce::SystemStats::getEnvironmentVariable(
            "SUPERVOX_AUDIO_FLIGHT_RECORDER_DIR", {});
        if (exportPath.isEmpty())
        {
            std::cerr << "FAIL: async export path is missing\n";
            return 2;
        }

        const juce::File exportRoot(exportPath);
        const auto pass = runProcessorAsyncExportContract(exportRoot);
        std::cout << "audio_integrity_async_export=" << (pass ? "PASS" : "FAIL") << '\n';
        return pass ? 0 : 1;
    }

    const auto temporaryRoot = juce::SystemStats::getEnvironmentVariable(
        "SUPERVOX_AUDIO_INTEGRITY_TEST_TMP", {});
    if (temporaryRoot.isEmpty())
    {
        std::cerr << "FAIL: SUPERVOX_AUDIO_INTEGRITY_TEST_TMP must point to an external-drive temporary directory\n";
        return 2;
    }

    const auto exportRoot = juce::File(temporaryRoot)
        .getNonexistentChildFile("flight-recorder-probe", {}, false);
    if (! exportRoot.createDirectory())
    {
        std::cerr << "FAIL: unable to create probe export directory\n";
        return 2;
    }

    const auto declaredChannelPass = runHostInputDeclaredChannelContract();
    const auto monoIsolationPass = runProcessorMonoOutputOnlyChannelIsolationContract();
    const auto oversizeBlockPass = runProcessorOversizeBlockContract();
    const auto absoluteOversizePass = runProcessorAbsoluteOversizeChunkContract();
    const auto powerTransitionPass = runProcessorMidBlockPowerTransitionContract();
    const auto reverbDisablePass = runReverbDisableClearsFrozenDiffuserTailContract();
    const auto spaceTransitionRealtimePass = runSpaceDisableTransitionRealtimeContract();
    const auto tinyVariableBlockPass = runTinyVariableBlockRetentionContract();
    const auto manualPass = runManualCaptureContract(exportRoot);
    const auto automaticPass = runAutomaticTriggerContract();
    const auto sampleHoldPass = runSampleHoldQualificationContract();
    const auto deadlinePass = runDeadlineTriggerSemanticsContract();
    const auto silenceRecoveryPass = runSuddenSilenceRecoveryContract();
    const auto triggeredActionPass = runTriggeredActionRetentionContract();
    const auto processorPass = runProcessorIntegrationContract();
    const auto hostBypassPass = runProcessorHostBypassAndNavigationContract();
    const auto removed = exportRoot.deleteRecursively();
    const auto pass = declaredChannelPass && monoIsolationPass && oversizeBlockPass
        && absoluteOversizePass
        && powerTransitionPass
        && reverbDisablePass
        && spaceTransitionRealtimePass
        && tinyVariableBlockPass
        && manualPass && automaticPass && sampleHoldPass && deadlinePass && silenceRecoveryPass
        && triggeredActionPass && processorPass && hostBypassPass && removed;
    std::cout << "audio_integrity_flight_recorder=" << (pass ? "PASS" : "FAIL") << '\n';
    return pass ? 0 : 1;
}
