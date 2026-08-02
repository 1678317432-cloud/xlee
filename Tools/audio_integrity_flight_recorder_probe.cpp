#include "Diagnostics/AudioFlightRecorder.h"
#include "PluginProcessor.h"

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <new>
#include <string>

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
                      && blocksCsv.contains("123.5000")
                      && blocksCsv.contains("route_module_4"),
                  "block CSV persists full runtime and timing context") && pass;
    pass = expect(stagesCsv.contains("host_input") && stagesCsv.contains("stage,revision")
                      && stagesCsv.contains("max_repeat_run"),
                  "stage CSV persists diagnostic metrics") && pass;
    pass = expect(actionsCsv.contains("parameter") && actionsCsv.contains("1196572994"),
                  "action CSV persists parameter changes") && pass;
    pass = expect(metadataJson.contains("IEEE_FLOAT_32")
                      && metadataJson.contains("SuperVoxFlightRecorderProbe")
                      && metadataJson.contains("18364758544493064720")
                      && metadataJson.contains("reproduction_seed_known"),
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

bool runDeadlineTriggerSemanticsContract()
{
    constexpr auto deadlineFrames = 512;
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
        configuration.postRollSeconds = 1.0;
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

    auto pass = runCase(0.91, false, Recorder::TriggerReason::none,
                        "91 percent of deadline does not trigger");
    pass = runCase(0.93, false, Recorder::TriggerReason::callbackNearDeadline,
                   "93 percent of deadline is labelled near-deadline") && pass;
    pass = runCase(1.05, false, Recorder::TriggerReason::callbackOverBudget,
                   "deadline overrun is labelled over-budget") && pass;
    pass = runCase(1.05, true, Recorder::TriggerReason::none,
                   "offline render excludes deadline triggers") && pass;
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
    auto sawSpaceResetEvidence = false;
    Recorder::BlockRecord record;
    for (std::uint64_t index = 0; index < summary.blockCount; ++index)
    {
        if (! recorder.copyCapturedBlock(index, record))
            continue;

        sawCompleteStageRecord = sawCompleteStageRecord
            || (record.stageMask & requiredStages) == requiredStages;
        sawSpaceResetEvidence = sawSpaceResetEvidence
            || (record.work.resetCount > 0 && record.work.largeResetBytes > 0);
    }
    pass = expect(sawCompleteStageRecord, "processor records every required stage") && pass;
    pass = expect(sawSpaceResetEvidence, "diagnostics expose current Space-off reset storm without changing it") && pass;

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
    const auto tinyVariableBlockPass = runTinyVariableBlockRetentionContract();
    const auto manualPass = runManualCaptureContract(exportRoot);
    const auto automaticPass = runAutomaticTriggerContract();
    const auto deadlinePass = runDeadlineTriggerSemanticsContract();
    const auto silenceRecoveryPass = runSuddenSilenceRecoveryContract();
    const auto triggeredActionPass = runTriggeredActionRetentionContract();
    const auto processorPass = runProcessorIntegrationContract();
    const auto hostBypassPass = runProcessorHostBypassAndNavigationContract();
    const auto removed = exportRoot.deleteRecursively();
    const auto pass = declaredChannelPass && tinyVariableBlockPass
        && manualPass && automaticPass && deadlinePass && silenceRecoveryPass
        && triggeredActionPass && processorPass && hostBypassPass && removed;
    std::cout << "audio_integrity_flight_recorder=" << (pass ? "PASS" : "FAIL") << '\n';
    return pass ? 0 : 1;
}
