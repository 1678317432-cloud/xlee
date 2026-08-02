#pragma once

#ifndef SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER
#define SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER 0
#endif

#if SUPERVOX_ENABLE_AUDIO_FLIGHT_RECORDER

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <string_view>
#include <vector>

namespace supervox::diagnostics
{

class AudioFlightRecorder final
{
public:
    static constexpr std::size_t maxChannels = 8;
    static constexpr std::size_t recentActionCount = 8;
    static constexpr std::size_t actionHistoryCapacity = 65536;
    static constexpr std::uint32_t hostActivityTimelineCapacityFrames = 32768;

    enum class State : std::uint8_t
    {
        unprepared,
        armed,
        triggered,
        sealed,
        rearming
    };

    enum class HostKind : std::uint8_t
    {
        unknown,
        standalone,
        au,
        vst3,
        obsSuperBridge
    };

    enum class TriggerReason : std::uint8_t
    {
        none,
        manual,
        nonFinite,
        impossiblePeak,
        callbackNearDeadline,
        callbackOverBudget,
        invalidDimensions,
        parameterRevisionTear,
        blockBoundaryDiscontinuity,
        isolatedSpike,
        sampleHold,
        suddenSilence,
        channelMismatch,
        internalBoundsViolation,
        illegalDelayIndex,
        illegalInputChannelRead,
        processCrashSuspected
    };

    enum class Operation : std::uint8_t
    {
        none,
        powerToggle,
        hostBypassToggle,
        presetChange,
        modeChange,
        goGesture,
        spaceGesture,
        delayChange,
        tapTempo,
        routingChange,
        resize,
        navigation,
        editorOpen,
        editorClose
    };

    enum class Stage : std::uint8_t
    {
        hostInput,
        postNormalizeInputGain,
        postSmartMicLevel,
        postAi,
        postMainEqComp,
        postAir,
        postTapeTube,
        postParallelBus,
        postDelay,
        postReverb,
        postSpaceSum,
        postClipLimiter,
        finalOutput,
        count
    };

    enum class AudioStream : std::uint8_t
    {
        input,
        output
    };

    static constexpr std::uint32_t stageBit(Stage stage) noexcept
    {
        return 1u << static_cast<std::uint32_t>(stage);
    }

    struct Configuration
    {
        double sampleRate = 48000.0;
        std::uint32_t preparedMaximumFrames = 512;
        std::uint32_t channels = 2;
        double preRollSeconds = 4.0;
        double postRollSeconds = 1.5;
        double deadlineAutoTriggerRatio = 0.92;
        double deadlineTriggerGraceSeconds = 0.50;
        float impossiblePeak = 8.0f;
        float boundaryJumpAbsolute = 0.75f;
        float boundaryJumpToRmsRatio = 12.0f;
        float isolatedSpikeAbsolute = 0.35f;
        float isolatedSpikeToRmsRatio = 24.0f;
        std::uint32_t sampleHoldRun = 0;
        std::uint32_t sampleHoldActivityRun = 4;
        double sampleHoldMinimumSeconds = 32.0 / 48000.0;
        double sampleHoldActivityMaximumSeconds = 0.25;
        float sampleHoldMinimumMagnitude = 1.0e-6f;
        float sampleHoldMinimumDelta = 1.0e-7f;
        std::uint32_t metricHistoryQuantumFrames = 16;
        double transientRecoveryMaximumSeconds = 0.25;
        float channelMismatchQuietRms = 1.0e-7f;
        float channelMismatchSignalRms = 1.0e-3f;
        float channelRecoveryMaximumRatio = 4.0f;
    };

    struct StaticMetadata
    {
        std::array<char, 48> sourceCommit {};
        std::array<char, 80> webUiArchiveSha256 {};
        std::array<char, 32> buildType {};
        std::array<char, 64> hostExecutable {};
        HostKind host = HostKind::unknown;
        std::uint64_t instanceId = 0;
        std::uint64_t randomSeed = 0;
        bool randomSeedKnown = false;
    };

    struct RuntimeSnapshot
    {
        std::uint64_t parameterRevisionBegin = 0;
        std::uint64_t parameterRevisionEnd = 0;
        float goAmount = 0.0f;
        float spaceAmount = 0.0f;
        float delayAmount = 0.0f;
        float reverbMix = 0.0f;
        float effectiveTempoBpm = 120.0f;
        float hostTempoBpm = 120.0f;
        float tapTempoBpm = 120.0f;
        float delayLeftMs = 0.0f;
        float delayRightMs = 0.0f;
        float delayFeedback = 0.0f;
        float reverbLengthSec = 0.0f;
        float reverbPredelayMs = 0.0f;
        float reverbHighCutHz = 0.0f;
        float reverbLowCutHz = 0.0f;
        float reverbDampHighHz = 0.0f;
        float reverbDampLowHz = 0.0f;
        std::array<char, 40> presetId {};
        std::uint32_t mode = 0;
        std::uint32_t presetIndex = 0;
        std::uint32_t tubeMode = 0;
        std::uint32_t routing = 0;
        std::uint32_t routingOrder = 0;
        std::array<std::uint32_t, 5> routeOrder { 0, 1, 2, 3, 4 };
        std::uint32_t delayMode = 0;
        std::uint32_t delayLeftDivision = 0;
        std::uint32_t delayRightDivision = 0;
        std::uint32_t aiCleanupProfile = 0;
        std::uint32_t editorGeneration = 0;
        std::uint32_t uiPage = 0;
        std::uint64_t userPresetNameHash = 0;
        bool powerOn = true;
        bool aiEnhanceParameter = false;
        bool aiProcessingActive = false;
        bool delayBpmSync = false;
        bool hostTempoAvailable = false;
        bool editorOpen = false;
        bool hostBypassed = false;
        bool nonRealtimeRender = false;
        bool userPresetActive = false;
    };

    struct BlockContext
    {
        RuntimeSnapshot runtime {};
        std::uint64_t callbackSequence = 0;
        std::uint64_t callbackEntryTick = 0;
        std::uint64_t hostCallbackEntryTick = 0;
        std::uint64_t callbackThreadId = 0;
        std::uint64_t obsInstanceId = 0;
        std::uint32_t actualFrames = 0;
        std::uint32_t hostActualFrames = 0;
        std::uint32_t chunkOffsetFrames = 0;
        std::uint32_t chunkIndex = 0;
        std::uint32_t chunkCount = 1;
        std::uint16_t inputChannels = 0;
        std::uint16_t outputChannels = 0;
        std::uint16_t bufferChannels = 0;
        std::uint16_t preparedMaximumFrames = 0;
    };

    struct StageMetrics
    {
        float peak = 0.0f;
        float rms = 0.0f;
        float dc = 0.0f;
        float maxStep = 0.0f;
        float boundaryStep = 0.0f;
        float peakToRms = 0.0f;
        float firstLeft = 0.0f;
        float firstRight = 0.0f;
        float lastLeft = 0.0f;
        float lastRight = 0.0f;
        float leftRms = 0.0f;
        float rightRms = 0.0f;
        float leftRightRmsDelta = 0.0f;
        std::uint64_t parameterRevision = 0;
        std::uint32_t nonFinite = 0;
        std::uint32_t subnormal = 0;
        std::uint32_t nearFullScale = 0;
        std::uint32_t zeroSamples = 0;
        std::uint32_t repeatedSamples = 0;
        std::uint32_t maxConsecutiveZero = 0;
        std::uint32_t maxConsecutiveRepeated = 0;
        std::uint32_t sampleHoldChannels = 0;
    };

    struct WorkCounters
    {
        std::uint64_t largeResetBytes = 0;
        std::uint64_t tailClearBytes = 0;
        std::uint32_t resetMask = 0;
        std::uint32_t resetCount = 0;
        std::uint32_t tailClearSamples = 0;
        std::uint32_t safeFrames = 0;
        std::uint32_t internalBoundsViolations = 0;
        std::uint32_t illegalDelayIndices = 0;
        bool oversizeBlock = false;
    };

    struct ActionRecord
    {
        std::uint64_t sequence = 0;
        std::uint64_t revision = 0;
        std::uint64_t tick = 0;
        Operation operation = Operation::none;
        std::uint32_t parameterIdHash = 0;
        float parameterValue = 0.0f;
        bool isParameterChange = false;
    };

    struct BlockRecord
    {
        BlockContext context {};
        WorkCounters work {};
        std::array<StageMetrics, static_cast<std::size_t>(Stage::count)> stages {};
        std::array<ActionRecord, recentActionCount> recentActions {};
        std::uint64_t ordinal = 0;
        std::uint64_t absoluteSampleStart = 0;
        std::uint64_t callbackStartTick = 0;
        std::uint64_t callbackEndTick = 0;
        std::uint64_t callbackElapsedTicks = 0;
        std::uint64_t callbackIntervalTicks = 0;
        std::uint64_t localDeadlineTicks = 0;
        std::uint64_t hostCallbackElapsedTicks = 0;
        std::uint64_t hostDeadlineTicks = 0;
        std::uint64_t storageSequence = 0;
        std::uint32_t stageMask = 0;
        TriggerReason firstAnomaly = TriggerReason::none;
        TriggerReason dominantAnomaly = TriggerReason::none;
    };

    struct CaptureSummary
    {
        StaticMetadata staticMetadata {};
        TriggerReason triggerReason = TriggerReason::none;
        Operation triggerOperation = Operation::none;
        std::uint64_t triggerOperationRevision = 0;
        std::uint64_t triggerTick = 0;
        std::uint64_t triggerAbsoluteSample = 0;
        std::uint64_t captureStartAbsoluteSample = 0;
        std::uint64_t captureEndAbsoluteSample = 0;
        std::uint64_t sampleCount = 0;
        std::uint64_t firstBlockOrdinal = 0;
        std::uint64_t blockCandidateCount = 0;
        std::uint64_t blockCount = 0;
        std::uint64_t actionFirstSequence = 0;
        std::uint64_t actionCount = 0;
        double sampleRate = 0.0;
        std::uint32_t channels = 0;
        bool actionHistoryTruncated = false;
    };

    struct ExportResult
    {
        bool ok = false;
        juce::String error;
    };

    template <std::size_t Size>
    static void copyFixedText(std::array<char, Size>& destination, std::string_view source) noexcept
    {
        destination.fill('\0');
        const auto count = std::min(source.size(), Size > 0 ? Size - 1 : 0);
        if (count > 0)
            std::memcpy(destination.data(), source.data(), count);
    }

    bool prepare(const Configuration& requested, const StaticMetadata& requestedMetadata)
    {
        state.store(State::unprepared, std::memory_order_release);
        armGeneration.fetch_add(1, std::memory_order_acq_rel);
        closeActionWritersAndWait();

        for (;;)
        {
            auto pending = pendingTriggerState.load(std::memory_order_acquire);
            if (pending == PendingTriggerState::writing)
            {
                juce::Thread::yield();
                continue;
            }
            if (pendingTriggerState.compare_exchange_weak(pending, PendingTriggerState::writing,
                                                          std::memory_order_acq_rel,
                                                          std::memory_order_acquire))
                break;
        }

        const auto failPrepare = [this]
        {
            pendingTriggerState.store(PendingTriggerState::empty, std::memory_order_release);
            return false;
        };

        configuration = requested;
        configuration.sampleRate = std::clamp(configuration.sampleRate, 8000.0, 384000.0);
        configuration.preparedMaximumFrames = std::clamp<std::uint32_t>(configuration.preparedMaximumFrames, 1, 32768);
        configuration.channels = std::clamp<std::uint32_t>(configuration.channels, 1, static_cast<std::uint32_t>(maxChannels));
        configuration.preRollSeconds = std::clamp(configuration.preRollSeconds, 3.0, 5.0);
        configuration.postRollSeconds = std::clamp(configuration.postRollSeconds, 1.0, 2.0);
        configuration.deadlineAutoTriggerRatio = std::clamp(configuration.deadlineAutoTriggerRatio, 0.0, 2.0);
        configuration.deadlineTriggerGraceSeconds = std::clamp(configuration.deadlineTriggerGraceSeconds, 0.0, 5.0);
        configuration.impossiblePeak = std::clamp(configuration.impossiblePeak, 1.0f, 64.0f);
        configuration.boundaryJumpAbsolute = std::clamp(configuration.boundaryJumpAbsolute, 0.05f, 8.0f);
        configuration.boundaryJumpToRmsRatio = std::clamp(configuration.boundaryJumpToRmsRatio, 2.0f, 128.0f);
        configuration.isolatedSpikeAbsolute = std::clamp(configuration.isolatedSpikeAbsolute, 0.05f, 8.0f);
        configuration.isolatedSpikeToRmsRatio = std::clamp(configuration.isolatedSpikeToRmsRatio, 2.0f, 256.0f);
        configuration.sampleHoldMinimumSeconds = std::clamp(
            configuration.sampleHoldMinimumSeconds, 0.0001, 0.10);
        if (configuration.sampleHoldRun == 0)
        {
            configuration.sampleHoldRun = static_cast<std::uint32_t>(std::ceil(
                configuration.sampleRate * configuration.sampleHoldMinimumSeconds));
        }
        configuration.sampleHoldRun = std::clamp<std::uint32_t>(configuration.sampleHoldRun, 4, 38400);
        configuration.sampleHoldActivityRun = std::clamp<std::uint32_t>(
            configuration.sampleHoldActivityRun, 2, 64);
        configuration.sampleHoldActivityMaximumSeconds = std::clamp(
            configuration.sampleHoldActivityMaximumSeconds, 0.01, 2.0);
        configuration.sampleHoldMinimumMagnitude = std::clamp(
            configuration.sampleHoldMinimumMagnitude, 0.0f, 0.10f);
        configuration.sampleHoldMinimumDelta = std::clamp(
            configuration.sampleHoldMinimumDelta, 0.0f, 0.10f);
        configuration.metricHistoryQuantumFrames = std::clamp<std::uint32_t>(configuration.metricHistoryQuantumFrames, 1, 256);
        configuration.transientRecoveryMaximumSeconds = std::clamp(
            configuration.transientRecoveryMaximumSeconds, 0.01, 1.0);
        configuration.channelMismatchQuietRms = std::clamp(
            configuration.channelMismatchQuietRms, 0.0f, 0.01f);
        configuration.channelMismatchSignalRms = std::clamp(
            configuration.channelMismatchSignalRms, 1.0e-6f, 1.0f);
        configuration.channelRecoveryMaximumRatio = std::clamp(
            configuration.channelRecoveryMaximumRatio, 1.0f, 64.0f);

        const auto historySeconds = configuration.preRollSeconds + configuration.postRollSeconds;
        const auto requestedAudioSamples = static_cast<std::uint64_t>(std::ceil(configuration.sampleRate * historySeconds));
        const auto guardSamples = static_cast<std::uint64_t>(configuration.preparedMaximumFrames) * 2u;
        audioCapacitySamples = requestedAudioSamples + guardSamples;
        preRollSamples = static_cast<std::uint64_t>(std::ceil(configuration.sampleRate * configuration.preRollSeconds));
        postRollSamples = static_cast<std::uint64_t>(std::ceil(configuration.sampleRate * configuration.postRollSeconds));
        deadlineTriggerGraceSamples = static_cast<std::uint64_t>(
            std::ceil(configuration.sampleRate * configuration.deadlineTriggerGraceSeconds));
        sampleHoldActivityMaximumSamples = static_cast<std::uint64_t>(std::ceil(
            configuration.sampleRate * configuration.sampleHoldActivityMaximumSeconds));

        if (audioCapacitySamples == 0
            || audioCapacitySamples > static_cast<std::uint64_t>(std::numeric_limits<std::size_t>::max() / configuration.channels))
            return failPrepare();

        const auto audioStorageCount = static_cast<std::size_t>(audioCapacitySamples)
            * static_cast<std::size_t>(configuration.channels);
        const auto metricRecords = audioCapacitySamples / configuration.metricHistoryQuantumFrames + 1024u;
        if (metricRecords == 0 || metricRecords > std::numeric_limits<std::size_t>::max())
            return failPrepare();

        try
        {
            inputAudio.assign(audioStorageCount, 0.0f);
            outputAudio.assign(audioStorageCount, 0.0f);
            blockRecords.assign(static_cast<std::size_t>(metricRecords), BlockRecord {});
            hostActivityTimeline.assign(
                static_cast<std::size_t>(configuration.channels)
                    * static_cast<std::size_t>(hostActivityTimelineCapacityFrames),
                0);
        }
        catch (...)
        {
            inputAudio.clear();
            outputAudio.clear();
            blockRecords.clear();
            hostActivityTimeline.clear();
            return failPrepare();
        }

        metadata = requestedMetadata;
        tickFrequency = juce::Time::getHighResolutionTicksPerSecond();
        if (tickFrequency <= 0)
            tickFrequency = 1000000000;
        (void) juce::Time::getHighResolutionTicks();

        for (auto& stageState : previousStageLast)
            stageState.fill(0.0f);
        for (auto& stageState : previousStageRms)
            stageState = 0.0f;
        for (auto& candidate : silenceCandidates)
            candidate = {};
        for (auto& candidate : channelMismatchCandidates)
            candidate = {};
        for (auto& stageState : previousStageZeroRun)
            stageState.fill(0);
        for (auto& stageState : previousStageRepeatRun)
            stageState.fill(0);
        for (auto& stageState : previousStageActivityRun)
            stageState.fill(0);
        for (auto& stageState : previousStageLastActivitySample)
            stageState.fill(0);
        hostInputActivityAtBlockStart.fill(0);
        for (auto& stageMasks : currentStageHostSourceMasks)
            stageMasks.fill(0);
        currentHostActivityTimelineFrames = 0;
        for (auto& action : actionSlots)
        {
            action.operation.store(Operation::none, std::memory_order_relaxed);
            action.revision.store(0, std::memory_order_relaxed);
            action.tick.store(0, std::memory_order_relaxed);
            action.parameterIdHash.store(0, std::memory_order_relaxed);
            action.parameterValueBits.store(0, std::memory_order_relaxed);
            action.isParameterChange.store(false, std::memory_order_relaxed);
            action.sequence.store(0, std::memory_order_relaxed);
        }

        totalSamplesWritten = 0;
        totalBlocksWritten = 0;
        totalMetricRecordsWritten = 0;
        nextMetricSample = 0;
        previousHostCallbackStartTick = 0;
        triggerAbsoluteSample = 0;
        captureStartAbsoluteSample = 0;
        captureEndAbsoluteSample = 0;
        capturedFirstBlockOrdinal = 0;
        triggerReason = TriggerReason::none;
        triggerOperation = Operation::none;
        triggerOperationRevision = 0;
        triggerTick = 0;
        currentBlockActive = false;
        currentFirstAutomaticTrigger = TriggerReason::none;
        currentAutomaticTrigger = TriggerReason::none;
        pendingTriggerReason = TriggerReason::none;
        pendingTriggerOperation = Operation::none;
        pendingTriggerRevision = 0;
        actionWriteSequence.store(0, std::memory_order_relaxed);
        pendingTriggerState.store(PendingTriggerState::empty, std::memory_order_release);
        openActionWriters();
        state.store(State::armed, std::memory_order_release);
        return true;
    }

    void attachParameterRevisionSource(const std::atomic<std::uint64_t>* revisionSource) noexcept
    {
        parameterRevisionSource = revisionSource;
    }

    State getState() const noexcept
    {
        return state.load(std::memory_order_acquire);
    }

    void noteOperation(Operation operation, std::uint64_t revision) noexcept
    {
        publishAction(operation, 0, 0.0f, false, revision);
    }

    void noteParameterChange(std::uint32_t parameterIdHash,
                             float value,
                             std::uint64_t revision) noexcept
    {
        publishAction(Operation::none, parameterIdHash, value, true, revision);
    }

    void requestTrigger(TriggerReason reason, Operation operation, std::uint64_t operationRevision) noexcept
    {
        if (reason == TriggerReason::none)
            return;

        const auto entryState = state.load(std::memory_order_acquire);
        if (entryState != State::armed && entryState != State::triggered)
            return;

        const auto requestedGeneration = armGeneration.load(std::memory_order_acquire);
        noteOperation(operation, operationRevision);
        if (state.load(std::memory_order_acquire) != State::armed
            || armGeneration.load(std::memory_order_acquire) != requestedGeneration)
            return;

        auto expected = PendingTriggerState::empty;
        if (pendingTriggerState.compare_exchange_strong(expected, PendingTriggerState::writing,
                                                        std::memory_order_acq_rel,
                                                        std::memory_order_relaxed))
        {
            if (state.load(std::memory_order_acquire) != State::armed
                || armGeneration.load(std::memory_order_acquire) != requestedGeneration)
            {
                pendingTriggerState.store(PendingTriggerState::empty, std::memory_order_release);
                return;
            }

            pendingTriggerReason = reason;
            pendingTriggerOperation = operation;
            pendingTriggerRevision = operationRevision;
            pendingTriggerState.store(PendingTriggerState::ready, std::memory_order_release);
        }
    }

    bool sealPartialCaptureForShutdown() noexcept
    {
        auto previousState = state.load(std::memory_order_acquire);
        for (;;)
        {
            if (previousState == State::sealed)
            {
                if (! state.compare_exchange_weak(previousState, State::rearming,
                                                   std::memory_order_acq_rel,
                                                   std::memory_order_acquire))
                    continue;
                closeActionWritersAndWait();
                state.store(State::sealed, std::memory_order_release);
                return true;
            }
            if (previousState == State::unprepared)
                return false;
            if (previousState == State::rearming)
            {
                juce::Thread::yield();
                previousState = state.load(std::memory_order_acquire);
                continue;
            }
            if (state.compare_exchange_weak(previousState, State::rearming,
                                            std::memory_order_acq_rel,
                                            std::memory_order_acquire))
                break;
        }

        armGeneration.fetch_add(1, std::memory_order_acq_rel);
        closeActionWritersAndWait();

        auto pending = pendingTriggerState.load(std::memory_order_acquire);
        for (;;)
        {
            if (pending == PendingTriggerState::writing)
            {
                juce::Thread::yield();
                pending = pendingTriggerState.load(std::memory_order_acquire);
                continue;
            }
            if (pendingTriggerState.compare_exchange_weak(
                    pending, PendingTriggerState::writing,
                    std::memory_order_acq_rel, std::memory_order_acquire))
                break;
        }

        auto shouldSeal = previousState == State::triggered;
        if (previousState == State::armed && pending == PendingTriggerState::ready)
        {
            triggerReason = pendingTriggerReason;
            triggerOperation = pendingTriggerOperation;
            triggerOperationRevision = pendingTriggerRevision;
            triggerTick = static_cast<std::uint64_t>(juce::Time::getHighResolutionTicks());
            triggerAbsoluteSample = totalSamplesWritten;
            shouldSeal = true;
        }

        pendingTriggerReason = TriggerReason::none;
        pendingTriggerOperation = Operation::none;
        pendingTriggerRevision = 0;
        pendingTriggerState.store(PendingTriggerState::empty, std::memory_order_release);

        if (shouldSeal)
        {
            sealCapture();
            return true;
        }

        state.store(State::unprepared, std::memory_order_release);
        return false;
    }

    void beginBlock(const juce::AudioBuffer<float>& input, const BlockContext& context) noexcept
    {
        const auto currentState = state.load(std::memory_order_acquire);
        currentBlockActive = currentState == State::armed || currentState == State::triggered;
        if (! currentBlockActive)
            return;

        currentRecord = {};
        currentRecord.ordinal = totalBlocksWritten;
        currentRecord.absoluteSampleStart = totalSamplesWritten;
        currentRecord.context = context;
        currentRecord.context.hostActualFrames = context.hostActualFrames > 0
            ? context.hostActualFrames
            : context.actualFrames;
        currentRecord.context.chunkCount = std::max<std::uint32_t>(1, context.chunkCount);
        currentRecord.context.chunkIndex = std::min(context.chunkIndex,
                                                    currentRecord.context.chunkCount - 1);
        currentRecord.callbackStartTick = context.callbackEntryTick != 0
            ? context.callbackEntryTick
            : static_cast<std::uint64_t>(juce::Time::getHighResolutionTicks());
        currentRecord.context.callbackEntryTick = currentRecord.callbackStartTick;
        const auto hostCallbackStartTick = context.hostCallbackEntryTick != 0
            ? context.hostCallbackEntryTick
            : currentRecord.callbackStartTick;
        currentRecord.context.hostCallbackEntryTick = hostCallbackStartTick;
        if (currentRecord.context.chunkIndex == 0)
        {
            currentRecord.callbackIntervalTicks = previousHostCallbackStartTick > 0
                && hostCallbackStartTick >= previousHostCallbackStartTick
                ? hostCallbackStartTick - previousHostCallbackStartTick
                : 0;
            previousHostCallbackStartTick = hostCallbackStartTick;
        }
        currentRecord.context.preparedMaximumFrames = static_cast<std::uint16_t>(
            std::min<std::uint32_t>(configuration.preparedMaximumFrames,
                                    std::numeric_limits<std::uint16_t>::max()));
        currentFrames = std::min<std::uint32_t>(context.actualFrames,
                                                static_cast<std::uint32_t>(std::max(0, input.getNumSamples())));
        currentRecord.context.actualFrames = currentFrames;
        currentFirstAutomaticTrigger = TriggerReason::none;
        currentAutomaticTrigger = TriggerReason::none;
        for (auto& stageMasks : currentStageHostSourceMasks)
            stageMasks.fill(0);
        const auto declaredHostChannels = std::min<std::uint32_t>(
            context.inputChannels, configuration.channels);
        const auto allDeclaredHostChannelsMask = declaredHostChannels == 0
            ? 0u
            : (1u << declaredHostChannels) - 1u;
        for (std::size_t stageIndex = 0;
             stageIndex < static_cast<std::size_t>(Stage::count);
             ++stageIndex)
        {
            const auto stage = static_cast<Stage>(stageIndex);
            const auto mayCrossfeed = stage == Stage::postTapeTube
                || stage == Stage::postParallelBus
                || stage == Stage::postDelay
                || stage == Stage::postReverb
                || stage == Stage::postSpaceSum
                || stage == Stage::postClipLimiter
                || stage == Stage::finalOutput;
            for (std::uint32_t channel = 0; channel < configuration.channels; ++channel)
            {
                auto& sourceMask = currentStageHostSourceMasks[stageIndex]
                    [static_cast<std::size_t>(channel)];
                if (declaredHostChannels == 1)
                    sourceMask = 1u;
                else if (mayCrossfeed)
                    sourceMask = allDeclaredHostChannelsMask;
                else if (channel < declaredHostChannels)
                    sourceMask = 1u << channel;
            }
        }

        currentHostActivityTimelineFrames = std::min<std::uint32_t>(
            currentFrames, hostActivityTimelineCapacityFrames);
        const auto hostStageIndex = static_cast<std::size_t>(Stage::hostInput);
        for (std::uint32_t channel = 0; channel < configuration.channels; ++channel)
        {
            const auto channelIndex = static_cast<std::size_t>(channel);
            hostInputActivityAtBlockStart[channelIndex]
                = previousStageLastActivitySample[hostStageIndex][channelIndex];
        }
        captureRecentActions(currentRecord.recentActions);

        if (context.actualFrames > static_cast<std::uint32_t>(std::max(0, input.getNumSamples()))
            || context.bufferChannels > input.getNumChannels()
            || context.inputChannels > context.bufferChannels)
        {
            promoteAutomaticTrigger(TriggerReason::invalidDimensions);
        }

        copyAudioToRing(inputAudio, input, context.inputChannels, currentFrames, totalSamplesWritten);
        recordStage(Stage::hostInput, input, static_cast<int>(currentFrames), context.inputChannels);
        consumePendingTrigger(totalSamplesWritten);
    }

    void setStageChannelHostSourceMask(Stage stage,
                                       std::uint32_t stageChannel,
                                       std::uint32_t hostSourceMask) noexcept
    {
        if (! currentBlockActive || stage >= Stage::count
            || stageChannel >= configuration.channels)
            return;

        const auto declaredHostChannels = std::min<std::uint32_t>(
            currentRecord.context.inputChannels, configuration.channels);
        const auto validMask = declaredHostChannels == 0
            ? 0u
            : (1u << declaredHostChannels) - 1u;
        currentStageHostSourceMasks[static_cast<std::size_t>(stage)]
            [static_cast<std::size_t>(stageChannel)] = hostSourceMask & validMask;
    }

    void setAllStageChannelHostSourceMask(std::uint32_t stageChannel,
                                          std::uint32_t hostSourceMask) noexcept
    {
        if (! currentBlockActive || stageChannel >= configuration.channels)
            return;

        const auto declaredHostChannels = std::min<std::uint32_t>(
            currentRecord.context.inputChannels, configuration.channels);
        const auto validMask = declaredHostChannels == 0
            ? 0u
            : (1u << declaredHostChannels) - 1u;
        const auto safeMask = hostSourceMask & validMask;
        for (auto& stageMasks : currentStageHostSourceMasks)
            stageMasks[static_cast<std::size_t>(stageChannel)] = safeMask;
    }

    void recordStage(Stage stage,
                     const juce::AudioBuffer<float>& buffer,
                     int requestedFrames,
                     int declaredChannels = -1) noexcept
    {
        if (! currentBlockActive || stage >= Stage::count)
            return;

        const auto frames = std::clamp(requestedFrames, 0, buffer.getNumSamples());
        const auto stageIndex = static_cast<std::size_t>(stage);
        auto metrics = calculateMetrics(buffer, frames, stageIndex, declaredChannels);
        metrics.parameterRevision = loadParameterRevision(
            currentRecord.context.runtime.parameterRevisionBegin);
        currentRecord.stages[stageIndex] = metrics;
        currentRecord.stageMask |= stageBit(stage);

        if (metrics.nonFinite > 0)
            promoteAutomaticTrigger(TriggerReason::nonFinite);
        if (metrics.peak > configuration.impossiblePeak)
            promoteAutomaticTrigger(TriggerReason::impossiblePeak);
        if (metrics.boundaryStep > configuration.boundaryJumpAbsolute
            && metrics.boundaryStep > metrics.rms * configuration.boundaryJumpToRmsRatio)
            promoteAutomaticTrigger(TriggerReason::blockBoundaryDiscontinuity);
        if (metrics.peak > configuration.isolatedSpikeAbsolute
            && metrics.peakToRms > configuration.isolatedSpikeToRmsRatio)
            promoteAutomaticTrigger(TriggerReason::isolatedSpike);
        if (metrics.sampleHoldChannels != 0 && currentRecord.context.runtime.powerOn)
            promoteAutomaticTrigger(TriggerReason::sampleHold);

        updateTransientDetectors(stage, metrics, static_cast<std::uint32_t>(frames));

        previousStageRms[stageIndex] = metrics.rms;
    }

    void annotateWork(const WorkCounters& work) noexcept
    {
        if (currentBlockActive)
        {
            currentRecord.work = work;
            if (work.illegalDelayIndices > 0)
                promoteAutomaticTrigger(TriggerReason::illegalDelayIndex);
            if (work.internalBoundsViolations > 0)
                promoteAutomaticTrigger(TriggerReason::internalBoundsViolation);
        }
    }

    void flagAnomaly(TriggerReason reason) noexcept
    {
        if (currentBlockActive && reason != TriggerReason::none)
            promoteAutomaticTrigger(reason);
    }

    void endBlock(const juce::AudioBuffer<float>& output, int outputChannels) noexcept
    {
        if (! currentBlockActive)
            return;

        const auto frames = std::min<std::uint32_t>(currentFrames,
                                                    static_cast<std::uint32_t>(std::max(0, output.getNumSamples())));
        recordStage(Stage::finalOutput, output, static_cast<int>(frames), outputChannels);
        copyAudioToRing(outputAudio, output, outputChannels, frames, totalSamplesWritten);
        currentRecord.context.runtime.parameterRevisionEnd = loadParameterRevision(
            currentRecord.context.runtime.parameterRevisionEnd);

        currentRecord.callbackEndTick = static_cast<std::uint64_t>(juce::Time::getHighResolutionTicks());
        currentRecord.callbackElapsedTicks = currentRecord.callbackEndTick >= currentRecord.callbackStartTick
            ? currentRecord.callbackEndTick - currentRecord.callbackStartTick
            : 0;
        currentRecord.localDeadlineTicks = static_cast<std::uint64_t>(
            std::ceil(static_cast<double>(frames) * static_cast<double>(tickFrequency) / configuration.sampleRate));
        const auto finalChunk = currentRecord.context.chunkIndex
            >= currentRecord.context.chunkCount - 1;
        if (finalChunk)
        {
            currentRecord.hostCallbackElapsedTicks = currentRecord.callbackEndTick
                    >= currentRecord.context.hostCallbackEntryTick
                ? currentRecord.callbackEndTick - currentRecord.context.hostCallbackEntryTick
                : 0;
            currentRecord.hostDeadlineTicks = static_cast<std::uint64_t>(std::ceil(
                static_cast<double>(currentRecord.context.hostActualFrames)
                * static_cast<double>(tickFrequency) / configuration.sampleRate));
        }

        if (currentRecord.context.runtime.parameterRevisionBegin
                != currentRecord.context.runtime.parameterRevisionEnd)
            promoteAutomaticTrigger(TriggerReason::parameterRevisionTear);

        if (! currentRecord.context.runtime.nonRealtimeRender
            && finalChunk
            && configuration.deadlineAutoTriggerRatio > 0.0
            && totalSamplesWritten + frames >= deadlineTriggerGraceSamples
            && currentRecord.hostDeadlineTicks > 0)
        {
            if (currentRecord.hostCallbackElapsedTicks > currentRecord.hostDeadlineTicks)
                promoteAutomaticTrigger(TriggerReason::callbackOverBudget);
            else if (static_cast<double>(currentRecord.hostCallbackElapsedTicks)
                         > static_cast<double>(currentRecord.hostDeadlineTicks)
                             * configuration.deadlineAutoTriggerRatio)
                promoteAutomaticTrigger(TriggerReason::callbackNearDeadline);
        }

        if (currentAutomaticTrigger != TriggerReason::none)
        {
            currentRecord.firstAnomaly = currentFirstAutomaticTrigger;
            currentRecord.dominantAnomaly = currentAutomaticTrigger;
            const auto hostAbsoluteSampleStart = currentRecord.absoluteSampleStart
                    >= currentRecord.context.chunkOffsetFrames
                ? currentRecord.absoluteSampleStart - currentRecord.context.chunkOffsetFrames
                : currentRecord.absoluteSampleStart;
            const auto anomalyAbsoluteSample = currentAutomaticTrigger == TriggerReason::callbackNearDeadline
                    || currentAutomaticTrigger == TriggerReason::callbackOverBudget
                ? hostAbsoluteSampleStart
                : currentRecord.absoluteSampleStart;
            activateAutomaticTriggerWithPendingArbitration(
                currentAutomaticTrigger, anomalyAbsoluteSample);
        }

        const auto triggered = state.load(std::memory_order_relaxed) == State::triggered;
        const auto forceMetricRecord = triggered
            && (currentRecord.absoluteSampleStart == triggerAbsoluteSample
                || totalSamplesWritten + frames >= triggerAbsoluteSample + postRollSamples);
        if (! blockRecords.empty()
            && (currentRecord.absoluteSampleStart >= nextMetricSample || forceMetricRecord))
        {
            currentRecord.storageSequence = totalMetricRecordsWritten;
            blockRecords[static_cast<std::size_t>(totalMetricRecordsWritten % blockRecords.size())] = currentRecord;
            ++totalMetricRecordsWritten;
            nextMetricSample = currentRecord.absoluteSampleStart + configuration.metricHistoryQuantumFrames;
        }

        ++totalBlocksWritten;
        totalSamplesWritten += frames;
        if (state.load(std::memory_order_relaxed) == State::triggered
            && totalSamplesWritten >= triggerAbsoluteSample + postRollSamples)
            sealCapture();

        currentBlockActive = false;
    }

    CaptureSummary captureSummary() const noexcept
    {
        CaptureSummary summary;
        if (state.load(std::memory_order_acquire) != State::sealed
            || actionWriterCount() != 0)
            return summary;

        summary.staticMetadata = metadata;
        summary.triggerReason = triggerReason;
        summary.triggerOperation = triggerOperation;
        summary.triggerOperationRevision = triggerOperationRevision;
        summary.triggerTick = triggerTick;
        summary.triggerAbsoluteSample = triggerAbsoluteSample;
        summary.captureStartAbsoluteSample = captureStartAbsoluteSample;
        summary.captureEndAbsoluteSample = captureEndAbsoluteSample;
        summary.sampleCount = captureEndAbsoluteSample > captureStartAbsoluteSample
            ? captureEndAbsoluteSample - captureStartAbsoluteSample
            : 0;
        summary.firstBlockOrdinal = capturedFirstBlockOrdinal;
        summary.blockCandidateCount = totalMetricRecordsWritten > capturedFirstBlockOrdinal
            ? totalMetricRecordsWritten - capturedFirstBlockOrdinal
            : 0;
        const auto candidateFirstBlock = summary.firstBlockOrdinal;
        const auto candidateBlockCount = summary.blockCandidateCount;
        auto lastValidBlock = std::uint64_t { 0 };
        BlockRecord block;
        for (std::uint64_t offset = 0; offset < candidateBlockCount; ++offset)
        {
            if (copyCapturedBlockByStorageSequence(
                    summary, candidateFirstBlock + offset, block))
            {
                if (summary.blockCount == 0)
                    summary.firstBlockOrdinal = candidateFirstBlock + offset;
                lastValidBlock = candidateFirstBlock + offset;
                ++summary.blockCount;
            }
        }
        summary.blockCandidateCount = summary.blockCount > 0
            ? lastValidBlock - summary.firstBlockOrdinal + 1
            : 0;

        const auto latestAction = actionWriteSequence.load(std::memory_order_acquire);
        const auto actionHistory = static_cast<std::uint64_t>(actionSlots.size());
        const auto oldestRetainedAction = latestAction > actionHistory ? latestAction - actionHistory + 1 : 1;
        const auto actionWindowTicks = static_cast<std::uint64_t>(std::max<std::int64_t>(1, tickFrequency)) * 2u;
        const auto actionWindowStart = triggerTick > actionWindowTicks
            ? triggerTick - actionWindowTicks
            : 0;
        auto firstAction = latestAction + 1;
        ActionRecord action;
        for (auto sequence = oldestRetainedAction; sequence <= latestAction; ++sequence)
        {
            if (copyAction(sequence, action)
                && action.tick >= actionWindowStart)
            {
                firstAction = sequence;
                break;
            }
        }
        if (oldestRetainedAction > 1)
        {
            ActionRecord oldestAction;
            summary.actionHistoryTruncated = ! copyAction(oldestRetainedAction, oldestAction)
                || oldestAction.tick > actionWindowStart;
        }
        summary.actionFirstSequence = firstAction;
        summary.actionCount = latestAction >= firstAction ? latestAction - firstAction + 1 : 0;
        summary.sampleRate = configuration.sampleRate;
        summary.channels = configuration.channels;
        return summary;
    }

    bool copyCapturedBlock(std::uint64_t chronologicalIndex, BlockRecord& destination) const noexcept
    {
        const auto summary = captureSummary();
        if (summary.sampleCount == 0 || chronologicalIndex >= summary.blockCount || blockRecords.empty())
            return false;

        return copyCapturedBlockByStorageSequence(
            summary, summary.firstBlockOrdinal + chronologicalIndex, destination);
    }

    bool copyCapturedAction(std::uint64_t chronologicalIndex,
                            ActionRecord& destination) const noexcept
    {
        const auto summary = captureSummary();
        if (chronologicalIndex >= summary.actionCount)
            return false;
        return copyAction(summary.actionFirstSequence + chronologicalIndex, destination);
    }

    float readCapturedSample(AudioStream stream,
                             std::uint32_t channel,
                             std::uint64_t chronologicalSample) const noexcept
    {
        const auto summary = captureSummary();
        if (summary.sampleCount == 0
            || channel >= configuration.channels
            || chronologicalSample >= summary.sampleCount
            || audioCapacitySamples == 0)
            return 0.0f;

        return readCapturedSampleFromSummary(stream, channel, chronologicalSample, summary);
    }

    ExportResult exportCapture(const juce::File& directory) const
    {
        ExportResult result;
        const auto summary = captureSummary();
        if (summary.sampleCount == 0)
        {
            result.error = "capture is not sealed";
            return result;
        }

        const auto createResult = directory.createDirectory();
        if (createResult.failed())
        {
            result.error = createResult.getErrorMessage();
            return result;
        }

        if (! writeWave(directory.getChildFile("input.wav"), AudioStream::input, summary, result.error)
            || ! writeWave(directory.getChildFile("output.wav"), AudioStream::output, summary, result.error)
            || ! writeCsv(directory.getChildFile("blocks.csv"), summary, result.error)
            || ! writeStageCsv(directory.getChildFile("stages.csv"), summary, result.error)
            || ! writeActionCsv(directory.getChildFile("actions.csv"), summary, result.error)
            || ! writeJson(directory.getChildFile("metadata.json"), summary, result.error))
            return result;

        result.ok = true;
        return result;
    }

    bool rearm() noexcept
    {
        auto pending = pendingTriggerState.load(std::memory_order_acquire);
        if (pending == PendingTriggerState::writing
            || ! pendingTriggerState.compare_exchange_strong(pending, PendingTriggerState::writing,
                                                              std::memory_order_acq_rel,
                                                              std::memory_order_acquire))
            return false;

        auto expected = State::sealed;
        if (! state.compare_exchange_strong(expected, State::rearming,
                                             std::memory_order_acq_rel,
                                             std::memory_order_acquire))
        {
            pendingTriggerState.store(PendingTriggerState::empty, std::memory_order_release);
            return false;
        }

        armGeneration.fetch_add(1, std::memory_order_acq_rel);
        closeActionWritersAndWait();

        for (auto& stageState : previousStageLast)
            stageState.fill(0.0f);
        for (auto& stageState : previousStageRms)
            stageState = 0.0f;
        for (auto& candidate : silenceCandidates)
            candidate = {};
        for (auto& candidate : channelMismatchCandidates)
            candidate = {};
        for (auto& stageState : previousStageZeroRun)
            stageState.fill(0);
        for (auto& stageState : previousStageRepeatRun)
            stageState.fill(0);
        for (auto& stageState : previousStageActivityRun)
            stageState.fill(0);
        for (auto& stageState : previousStageLastActivitySample)
            stageState.fill(0);
        std::fill(hostActivityTimeline.begin(), hostActivityTimeline.end(), 0);
        hostInputActivityAtBlockStart.fill(0);
        for (auto& stageMasks : currentStageHostSourceMasks)
            stageMasks.fill(0);
        currentHostActivityTimelineFrames = 0;

        triggerReason = TriggerReason::none;
        triggerOperation = Operation::none;
        triggerOperationRevision = 0;
        triggerTick = 0;
        triggerAbsoluteSample = 0;
        captureStartAbsoluteSample = 0;
        captureEndAbsoluteSample = 0;
        capturedFirstBlockOrdinal = 0;
        pendingTriggerReason = TriggerReason::none;
        pendingTriggerOperation = Operation::none;
        pendingTriggerRevision = 0;
        totalSamplesWritten = 0;
        totalBlocksWritten = 0;
        totalMetricRecordsWritten = 0;
        nextMetricSample = 0;
        previousHostCallbackStartTick = 0;
        currentRecord = {};
        currentFirstAutomaticTrigger = TriggerReason::none;
        currentAutomaticTrigger = TriggerReason::none;
        currentFrames = 0;
        currentBlockActive = false;
        actionWriteSequence.store(0, std::memory_order_relaxed);
        pendingTriggerState.store(PendingTriggerState::empty, std::memory_order_release);
        openActionWriters();
        state.store(State::armed, std::memory_order_release);
        return true;
    }

private:
    enum class PendingTriggerState : std::uint8_t
    {
        empty,
        writing,
        ready
    };

    struct AtomicActionSlot
    {
        std::atomic<std::uint64_t> sequence { 0 };
        std::atomic<std::uint64_t> revision { 0 };
        std::atomic<std::uint64_t> tick { 0 };
        std::atomic<Operation> operation { Operation::none };
        std::atomic<std::uint32_t> parameterIdHash { 0 };
        std::atomic<std::uint32_t> parameterValueBits { 0 };
        std::atomic<bool> isParameterChange { false };
    };

    struct TransientCandidate
    {
        std::uint64_t parameterRevision = 0;
        std::uint64_t startAbsoluteSample = 0;
        std::uint64_t accumulatedFrames = 0;
        bool active = false;
    };

    static_assert(std::atomic<State>::is_always_lock_free);
    static_assert(std::atomic<PendingTriggerState>::is_always_lock_free);
    static_assert(std::atomic<Operation>::is_always_lock_free);
    static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);

    static constexpr std::uint32_t actionWritersClosedBit = 0x80000000u;
    static constexpr std::uint32_t actionWriterCountMask = ~actionWritersClosedBit;

    bool acquireActionWriter() noexcept
    {
        auto gate = actionWriterGate.load(std::memory_order_acquire);
        for (;;)
        {
            if ((gate & actionWritersClosedBit) != 0
                || (gate & actionWriterCountMask) == actionWriterCountMask)
                return false;
            if (actionWriterGate.compare_exchange_weak(
                    gate, gate + 1u, std::memory_order_acq_rel, std::memory_order_acquire))
                return true;
        }
    }

    void releaseActionWriter() noexcept
    {
        actionWriterGate.fetch_sub(1u, std::memory_order_release);
    }

    void closeActionWriters() noexcept
    {
        actionWriterGate.fetch_or(actionWritersClosedBit, std::memory_order_acq_rel);
    }

    void closeActionWritersAndWait() noexcept
    {
        closeActionWriters();
        while (actionWriterCount() != 0)
            juce::Thread::yield();
    }

    void openActionWriters() noexcept
    {
        actionWriterGate.store(0, std::memory_order_release);
    }

    std::uint32_t actionWriterCount() const noexcept
    {
        return actionWriterGate.load(std::memory_order_acquire) & actionWriterCountMask;
    }

    static constexpr int triggerPriority(TriggerReason reason) noexcept
    {
        switch (reason)
        {
            case TriggerReason::none: return 0;
            case TriggerReason::manual: return 0;
            case TriggerReason::callbackNearDeadline: return 5;
            case TriggerReason::sampleHold: return 10;
            case TriggerReason::suddenSilence: return 20;
            case TriggerReason::channelMismatch: return 20;
            case TriggerReason::blockBoundaryDiscontinuity: return 30;
            case TriggerReason::isolatedSpike: return 35;
            case TriggerReason::callbackOverBudget: return 40;
            case TriggerReason::parameterRevisionTear: return 50;
            case TriggerReason::invalidDimensions: return 60;
            case TriggerReason::internalBoundsViolation: return 70;
            case TriggerReason::illegalDelayIndex: return 70;
            case TriggerReason::illegalInputChannelRead: return 70;
            case TriggerReason::impossiblePeak: return 80;
            case TriggerReason::nonFinite: return 90;
            case TriggerReason::processCrashSuspected: return 100;
        }
        return 0;
    }

    void promoteAutomaticTrigger(TriggerReason reason) noexcept
    {
        if (reason == TriggerReason::none || reason == TriggerReason::manual)
            return;
        if (currentFirstAutomaticTrigger == TriggerReason::none)
            currentFirstAutomaticTrigger = reason;
        if (triggerPriority(reason) > triggerPriority(currentAutomaticTrigger))
            currentAutomaticTrigger = reason;
    }

    void updateTransientDetectors(Stage stage,
                                  const StageMetrics& metrics,
                                  std::uint32_t frames) noexcept
    {
        const auto stageIndex = static_cast<std::size_t>(stage);
        const auto maximumFrames = static_cast<std::uint64_t>(std::ceil(
            configuration.sampleRate * configuration.transientRecoveryMaximumSeconds));
        const auto revisionStable = [&metrics] (const TransientCandidate& candidate)
        {
            return candidate.parameterRevision == metrics.parameterRevision;
        };

        if (stage == Stage::hostInput || stage == Stage::finalOutput)
        {
            auto& candidate = silenceCandidates[stageIndex];
            if (candidate.active)
            {
                candidate.accumulatedFrames += frames;
                if (metrics.rms > 1.0e-4f)
                {
                    if (candidate.accumulatedFrames <= maximumFrames
                        && revisionStable(candidate)
                        && currentRecord.context.runtime.powerOn)
                        promoteAutomaticTrigger(TriggerReason::suddenSilence);
                    candidate = {};
                }
                else if (candidate.accumulatedFrames > maximumFrames
                         || ! revisionStable(candidate)
                         || ! currentRecord.context.runtime.powerOn)
                {
                    candidate = {};
                }
            }

            if (! candidate.active
                && metrics.maxConsecutiveZero >= configuration.sampleHoldRun
                && previousStageRms[stageIndex] > 1.0e-4f
                && currentRecord.context.runtime.powerOn)
            {
                candidate.parameterRevision = metrics.parameterRevision;
                candidate.startAbsoluteSample = currentRecord.absoluteSampleStart;
                candidate.accumulatedFrames = frames;
                candidate.active = true;
            }
        }

        if (stage != Stage::finalOutput || currentRecord.context.outputChannels < 2)
            return;

        const auto quiet = configuration.channelMismatchQuietRms;
        const auto signal = configuration.channelMismatchSignalRms;
        const auto minimumChannel = std::min(metrics.leftRms, metrics.rightRms);
        const auto maximumChannel = std::max(metrics.leftRms, metrics.rightRms);
        const auto mismatched = minimumChannel <= quiet && maximumChannel >= signal;
        const auto recovered = minimumChannel >= signal
            && maximumChannel <= minimumChannel * configuration.channelRecoveryMaximumRatio;
        auto& candidate = channelMismatchCandidates[stageIndex];
        if (candidate.active)
        {
            candidate.accumulatedFrames += frames;
            if (recovered)
            {
                if (candidate.accumulatedFrames <= maximumFrames
                    && revisionStable(candidate)
                    && currentRecord.context.runtime.powerOn)
                    promoteAutomaticTrigger(TriggerReason::channelMismatch);
                candidate = {};
            }
            else if (candidate.accumulatedFrames > maximumFrames
                     || ! revisionStable(candidate)
                     || ! currentRecord.context.runtime.powerOn)
            {
                candidate = {};
            }
        }

        if (! candidate.active && mismatched && currentRecord.context.runtime.powerOn)
        {
            candidate.parameterRevision = metrics.parameterRevision;
            candidate.startAbsoluteSample = currentRecord.absoluteSampleStart;
            candidate.accumulatedFrames = frames;
            candidate.active = true;
        }
    }

    void publishAction(Operation operation,
                       std::uint32_t parameterIdHash,
                       float parameterValue,
                       bool isParameterChange,
                       std::uint64_t revision) noexcept
    {
        if (! acquireActionWriter())
            return;

        const auto currentState = state.load(std::memory_order_acquire);
        if (currentState != State::armed && currentState != State::triggered)
        {
            releaseActionWriter();
            return;
        }

        const auto sequence = actionWriteSequence.fetch_add(1, std::memory_order_relaxed) + 1;
        auto& slot = actionSlots[static_cast<std::size_t>((sequence - 1) % actionSlots.size())];
        slot.sequence.store(0, std::memory_order_release);
        slot.operation.store(operation, std::memory_order_relaxed);
        slot.revision.store(revision, std::memory_order_relaxed);
        slot.tick.store(static_cast<std::uint64_t>(juce::Time::getHighResolutionTicks()), std::memory_order_relaxed);
        slot.parameterIdHash.store(parameterIdHash, std::memory_order_relaxed);
        slot.parameterValueBits.store(std::bit_cast<std::uint32_t>(parameterValue), std::memory_order_relaxed);
        slot.isParameterChange.store(isParameterChange, std::memory_order_relaxed);
        slot.sequence.store(sequence, std::memory_order_release);
        releaseActionWriter();
    }

    static const char* triggerName(TriggerReason reason) noexcept
    {
        switch (reason)
        {
            case TriggerReason::none: return "none";
            case TriggerReason::manual: return "manual";
            case TriggerReason::nonFinite: return "nonfinite";
            case TriggerReason::impossiblePeak: return "impossible_peak";
            case TriggerReason::callbackNearDeadline: return "callback_near_deadline";
            case TriggerReason::callbackOverBudget: return "callback_over_budget";
            case TriggerReason::invalidDimensions: return "invalid_dimensions";
            case TriggerReason::parameterRevisionTear: return "parameter_revision_tear";
            case TriggerReason::blockBoundaryDiscontinuity: return "block_boundary_discontinuity";
            case TriggerReason::isolatedSpike: return "isolated_spike";
            case TriggerReason::sampleHold: return "sample_hold";
            case TriggerReason::suddenSilence: return "sudden_silence";
            case TriggerReason::channelMismatch: return "channel_mismatch";
            case TriggerReason::internalBoundsViolation: return "internal_bounds_violation";
            case TriggerReason::illegalDelayIndex: return "illegal_delay_index";
            case TriggerReason::illegalInputChannelRead: return "illegal_input_channel_read";
            case TriggerReason::processCrashSuspected: return "process_crash_suspected";
        }
        return "unknown";
    }

    static const char* stageName(Stage stage) noexcept
    {
        switch (stage)
        {
            case Stage::hostInput: return "host_input";
            case Stage::postNormalizeInputGain: return "normalize_input_gain";
            case Stage::postSmartMicLevel: return "smart_mic_level";
            case Stage::postAi: return "ai_frontend";
            case Stage::postMainEqComp: return "main_eq_comp";
            case Stage::postAir: return "air";
            case Stage::postTapeTube: return "tape_tube";
            case Stage::postParallelBus: return "parallel_bus";
            case Stage::postDelay: return "delay";
            case Stage::postReverb: return "reverb";
            case Stage::postSpaceSum: return "space_sum";
            case Stage::postClipLimiter: return "clip_limiter";
            case Stage::finalOutput: return "final_output";
            case Stage::count: break;
        }
        return "unknown";
    }

    std::uint64_t loadParameterRevision(std::uint64_t fallback) const noexcept
    {
        return parameterRevisionSource != nullptr
            ? parameterRevisionSource->load(std::memory_order_acquire)
            : fallback;
    }

    static const char* operationName(Operation operation) noexcept
    {
        switch (operation)
        {
            case Operation::none: return "none";
            case Operation::powerToggle: return "power_toggle";
            case Operation::hostBypassToggle: return "host_bypass_toggle";
            case Operation::presetChange: return "preset_change";
            case Operation::modeChange: return "mode_change";
            case Operation::goGesture: return "go_gesture";
            case Operation::spaceGesture: return "space_gesture";
            case Operation::delayChange: return "delay_change";
            case Operation::tapTempo: return "tap_tempo";
            case Operation::routingChange: return "routing_change";
            case Operation::resize: return "resize";
            case Operation::navigation: return "navigation";
            case Operation::editorOpen: return "editor_open";
            case Operation::editorClose: return "editor_close";
        }
        return "unknown";
    }

    bool consumePendingTrigger(std::uint64_t absoluteSample) noexcept
    {
        auto expected = PendingTriggerState::ready;
        if (! pendingTriggerState.compare_exchange_strong(
                expected, PendingTriggerState::writing,
                std::memory_order_acq_rel, std::memory_order_acquire))
            return false;

        const auto reason = pendingTriggerReason;
        const auto operation = pendingTriggerOperation;
        const auto revision = pendingTriggerRevision;
        const auto activated = activateTrigger(reason, operation, revision, absoluteSample);
        if (! activated
            && state.load(std::memory_order_acquire) == State::rearming)
        {
            pendingTriggerState.store(PendingTriggerState::ready, std::memory_order_release);
            return false;
        }
        pendingTriggerReason = TriggerReason::none;
        pendingTriggerOperation = Operation::none;
        pendingTriggerRevision = 0;
        pendingTriggerState.store(PendingTriggerState::empty, std::memory_order_release);
        return activated;
    }

    void activateAutomaticTriggerWithPendingArbitration(
        TriggerReason reason, std::uint64_t absoluteSample) noexcept
    {
        if (state.load(std::memory_order_acquire) != State::armed)
            return;

        auto pending = pendingTriggerState.load(std::memory_order_acquire);
        if (pending == PendingTriggerState::ready)
        {
            consumePendingTrigger(absoluteSample);
            return;
        }
        if (pending == PendingTriggerState::writing)
            return;

        auto expected = PendingTriggerState::empty;
        if (! pendingTriggerState.compare_exchange_strong(
                expected, PendingTriggerState::writing,
                std::memory_order_acq_rel, std::memory_order_acquire))
        {
            if (expected == PendingTriggerState::ready)
                consumePendingTrigger(absoluteSample);
            return;
        }

        if (activateTrigger(reason, Operation::none, 0, absoluteSample))
        {
            pendingTriggerState.store(PendingTriggerState::empty, std::memory_order_release);
            return;
        }

        if (state.load(std::memory_order_acquire) == State::rearming)
        {
            pendingTriggerReason = reason;
            pendingTriggerOperation = Operation::none;
            pendingTriggerRevision = 0;
            pendingTriggerState.store(PendingTriggerState::ready, std::memory_order_release);
            return;
        }

        pendingTriggerState.store(PendingTriggerState::empty, std::memory_order_release);
    }

    bool activateTrigger(TriggerReason reason,
                         Operation operation,
                         std::uint64_t revision,
                         std::uint64_t absoluteSample) noexcept
    {
        auto expected = State::armed;
        if (! state.compare_exchange_strong(expected, State::triggered,
                                             std::memory_order_acq_rel,
                                             std::memory_order_relaxed))
            return false;

        triggerReason = reason;
        triggerOperation = operation;
        triggerOperationRevision = revision;
        triggerTick = static_cast<std::uint64_t>(juce::Time::getHighResolutionTicks());
        triggerAbsoluteSample = absoluteSample;
        return true;
    }

    void sealCapture() noexcept
    {
        captureEndAbsoluteSample = std::min(totalSamplesWritten, triggerAbsoluteSample + postRollSamples);
        const auto desiredStart = triggerAbsoluteSample > preRollSamples
            ? triggerAbsoluteSample - preRollSamples
            : 0;
        const auto oldestRetained = totalSamplesWritten > audioCapacitySamples
            ? totalSamplesWritten - audioCapacitySamples
            : 0;
        captureStartAbsoluteSample = std::max(desiredStart, oldestRetained);

        const auto blockHistory = static_cast<std::uint64_t>(blockRecords.size());
        capturedFirstBlockOrdinal = totalMetricRecordsWritten > blockHistory
            ? totalMetricRecordsWritten - blockHistory
            : 0;
        closeActionWriters();
        state.store(State::sealed, std::memory_order_release);
    }

    void captureRecentActions(std::array<ActionRecord, recentActionCount>& destination) const noexcept
    {
        const auto latest = actionWriteSequence.load(std::memory_order_acquire);
        for (std::size_t outputIndex = 0; outputIndex < destination.size(); ++outputIndex)
        {
            const auto reverseOffset = destination.size() - 1 - outputIndex;
            if (latest <= reverseOffset)
                continue;

            const auto sequence = latest - reverseOffset;
            const auto& slot = actionSlots[static_cast<std::size_t>((sequence - 1) % actionSlots.size())];
            if (slot.sequence.load(std::memory_order_acquire) != sequence)
                continue;

            destination[outputIndex].sequence = sequence;
            destination[outputIndex].revision = slot.revision.load(std::memory_order_relaxed);
            destination[outputIndex].tick = slot.tick.load(std::memory_order_relaxed);
            destination[outputIndex].operation = slot.operation.load(std::memory_order_relaxed);
            destination[outputIndex].parameterIdHash = slot.parameterIdHash.load(std::memory_order_relaxed);
            destination[outputIndex].parameterValue = std::bit_cast<float>(
                slot.parameterValueBits.load(std::memory_order_relaxed));
            destination[outputIndex].isParameterChange = slot.isParameterChange.load(std::memory_order_relaxed);
            if (slot.sequence.load(std::memory_order_acquire) != sequence)
                destination[outputIndex] = {};
        }
    }

    bool copyAction(std::uint64_t sequence, ActionRecord& destination) const noexcept
    {
        if (sequence == 0)
            return false;

        const auto& slot = actionSlots[static_cast<std::size_t>((sequence - 1) % actionSlots.size())];
        if (slot.sequence.load(std::memory_order_acquire) != sequence)
            return false;

        ActionRecord action;
        action.sequence = sequence;
        action.revision = slot.revision.load(std::memory_order_relaxed);
        action.tick = slot.tick.load(std::memory_order_relaxed);
        action.operation = slot.operation.load(std::memory_order_relaxed);
        action.parameterIdHash = slot.parameterIdHash.load(std::memory_order_relaxed);
        action.parameterValue = std::bit_cast<float>(slot.parameterValueBits.load(std::memory_order_relaxed));
        action.isParameterChange = slot.isParameterChange.load(std::memory_order_relaxed);
        if (slot.sequence.load(std::memory_order_acquire) != sequence)
            return false;

        destination = action;
        return true;
    }

    StageMetrics calculateMetrics(const juce::AudioBuffer<float>& buffer,
                                  int frames,
                                  std::size_t stageIndex,
                                  int declaredChannels) noexcept
    {
        StageMetrics metrics;
        const auto availableChannels = declaredChannels >= 0
            ? std::min(buffer.getNumChannels(), declaredChannels)
            : buffer.getNumChannels();
        const auto channels = std::min<int>(availableChannels, static_cast<int>(configuration.channels));
        if (frames <= 0 || channels <= 0)
            return metrics;

        double squareSum = 0.0;
        double valueSum = 0.0;
        double leftSquareSum = 0.0;
        double rightSquareSum = 0.0;
        std::uint64_t finiteSamples = 0;
        const auto hostStageIndex = static_cast<std::size_t>(Stage::hostInput);
        const auto isHostInputStage = stageIndex == hostStageIndex;

        for (int channel = 0; channel < channels; ++channel)
        {
            const auto channelIndex = static_cast<std::size_t>(channel);
            const auto* samples = buffer.getReadPointer(channel);
            auto previous = previousStageLast[stageIndex][channelIndex];
            auto zeroRun = previousStageZeroRun[stageIndex][channelIndex];
            auto repeatRun = previousStageRepeatRun[stageIndex][channelIndex];
            auto activityRun = previousStageActivityRun[stageIndex][channelIndex];
            auto lastActivitySample = previousStageLastActivitySample[stageIndex][channelIndex];
            auto* hostTimelineForChannel = isHostInputStage
                    && ! hostActivityTimeline.empty()
                ? hostActivityTimeline.data()
                    + channelIndex * static_cast<std::size_t>(hostActivityTimelineCapacityFrames)
                : nullptr;
            for (int sample = 0; sample < frames; ++sample)
            {
                const auto raw = samples[sample];
                if (hostTimelineForChannel != nullptr
                    && sample < static_cast<int>(currentHostActivityTimelineFrames))
                {
                    hostTimelineForChannel[static_cast<std::size_t>(sample)] = lastActivitySample;
                }
                if (! std::isfinite(raw))
                {
                    ++metrics.nonFinite;
                    previous = 0.0f;
                    zeroRun = 0;
                    repeatRun = 0;
                    activityRun = 0;
                    lastActivitySample = 0;
                    if (hostTimelineForChannel != nullptr
                        && sample < static_cast<int>(currentHostActivityTimelineFrames))
                    {
                        hostTimelineForChannel[static_cast<std::size_t>(sample)] = 0;
                    }
                    continue;
                }

                const auto magnitude = std::abs(raw);
                const auto step = std::abs(raw - previous);
                const auto previousMagnitude = std::abs(previous);
                const auto sampleOneBased = currentRecord.absoluteSampleStart
                    + static_cast<std::uint64_t>(sample) + 1u;
                metrics.peak = std::max(metrics.peak, magnitude);
                metrics.maxStep = std::max(metrics.maxStep, step);
                if (sample == 0)
                    metrics.boundaryStep = std::max(metrics.boundaryStep, step);
                if (std::fpclassify(raw) == FP_SUBNORMAL)
                    ++metrics.subnormal;
                if (magnitude >= 0.999f)
                    ++metrics.nearFullScale;
                if (raw == 0.0f)
                {
                    ++metrics.zeroSamples;
                    ++zeroRun;
                    metrics.maxConsecutiveZero = std::max(metrics.maxConsecutiveZero, zeroRun);
                }
                else
                {
                    zeroRun = 0;
                }

                const auto eligibleNonzero = magnitude > configuration.sampleHoldMinimumMagnitude;
                const auto bitwiseRepeated = std::bit_cast<std::uint32_t>(raw)
                    == std::bit_cast<std::uint32_t>(previous);
                if (eligibleNonzero && bitwiseRepeated)
                {
                    ++metrics.repeatedSamples;
                    if (repeatRun < std::numeric_limits<std::uint32_t>::max())
                        ++repeatRun;
                    metrics.maxConsecutiveRepeated = std::max(metrics.maxConsecutiveRepeated, repeatRun);
                    activityRun = 0;

                    const auto stageActivityRecent = lastActivitySample != 0
                        && sampleOneBased >= lastActivitySample
                        && sampleOneBased - lastActivitySample <= sampleHoldActivityMaximumSamples;
                    auto hostActivityRecent = false;
                    auto hostSourceMask = currentStageHostSourceMasks[stageIndex][channelIndex];
                    for (std::uint32_t hostChannel = 0;
                         hostChannel < configuration.channels && hostSourceMask != 0;
                         ++hostChannel)
                    {
                        const auto hostChannelBit = 1u << hostChannel;
                        if ((hostSourceMask & hostChannelBit) == 0)
                            continue;
                        hostSourceMask &= ~hostChannelBit;
                        const auto hostChannelIndex = static_cast<std::size_t>(hostChannel);
                        const auto hostActivitySample
                            = sample < static_cast<int>(currentHostActivityTimelineFrames)
                                && ! hostActivityTimeline.empty()
                            ? hostActivityTimeline[
                                hostChannelIndex
                                    * static_cast<std::size_t>(hostActivityTimelineCapacityFrames)
                                + static_cast<std::size_t>(sample)]
                            : hostInputActivityAtBlockStart[hostChannelIndex];
                        if (hostActivitySample != 0
                            && sampleOneBased >= hostActivitySample
                            && sampleOneBased - hostActivitySample
                                <= sampleHoldActivityMaximumSamples)
                        {
                            hostActivityRecent = true;
                            break;
                        }
                    }
                    if (repeatRun >= configuration.sampleHoldRun
                        && stageActivityRecent
                        && hostActivityRecent)
                    {
                        metrics.sampleHoldChannels |= static_cast<std::uint32_t>(1u << channel);
                    }
                }
                else
                {
                    repeatRun = 0;
                    const auto meaningfulChange = eligibleNonzero
                        && previousMagnitude > configuration.sampleHoldMinimumMagnitude
                        && step > configuration.sampleHoldMinimumDelta;
                    if (meaningfulChange)
                    {
                        if (activityRun < std::numeric_limits<std::uint32_t>::max())
                            ++activityRun;
                        if (activityRun >= configuration.sampleHoldActivityRun)
                        {
                            lastActivitySample = sampleOneBased;
                        }
                    }
                    else
                    {
                        activityRun = 0;
                        if (! eligibleNonzero)
                            lastActivitySample = 0;
                    }
                }

                if (hostTimelineForChannel != nullptr
                    && sample < static_cast<int>(currentHostActivityTimelineFrames))
                {
                    hostTimelineForChannel[static_cast<std::size_t>(sample)] = lastActivitySample;
                }

                const auto value = static_cast<double>(raw);
                squareSum += value * value;
                valueSum += value;
                if (channel == 0)
                    leftSquareSum += value * value;
                else if (channel == 1)
                    rightSquareSum += value * value;
                ++finiteSamples;
                previous = raw;
            }

            previousStageLast[stageIndex][channelIndex] = previous;
            previousStageZeroRun[stageIndex][channelIndex] = zeroRun;
            previousStageRepeatRun[stageIndex][channelIndex] = repeatRun;
            previousStageActivityRun[stageIndex][channelIndex] = activityRun;
            previousStageLastActivitySample[stageIndex][channelIndex] = lastActivitySample;
        }

        metrics.firstLeft = buffer.getSample(0, 0);
        metrics.lastLeft = buffer.getSample(0, frames - 1);
        metrics.firstRight = channels > 1 ? buffer.getSample(1, 0) : metrics.firstLeft;
        metrics.lastRight = channels > 1 ? buffer.getSample(1, frames - 1) : metrics.lastLeft;
        metrics.rms = static_cast<float>(std::sqrt(squareSum / static_cast<double>(std::max<std::uint64_t>(1, finiteSamples))));
        metrics.dc = static_cast<float>(valueSum / static_cast<double>(std::max<std::uint64_t>(1, finiteSamples)));
        metrics.leftRms = static_cast<float>(std::sqrt(leftSquareSum / static_cast<double>(frames)));
        metrics.rightRms = channels > 1
            ? static_cast<float>(std::sqrt(rightSquareSum / static_cast<double>(frames)))
            : metrics.leftRms;
        metrics.leftRightRmsDelta = std::abs(metrics.leftRms - metrics.rightRms);
        metrics.peakToRms = metrics.rms > 1.0e-12f
            ? metrics.peak / metrics.rms
            : (metrics.peak > 0.0f ? std::numeric_limits<float>::infinity() : 0.0f);
        return metrics;
    }

    void copyAudioToRing(std::vector<float>& destination,
                         const juce::AudioBuffer<float>& source,
                         int declaredChannels,
                         std::uint32_t frames,
                         std::uint64_t absoluteStart) noexcept
    {
        if (frames == 0 || audioCapacitySamples == 0)
            return;

        const auto retainedFrames = std::min<std::uint64_t>(frames, audioCapacitySamples);
        const auto sourceOffset = static_cast<std::uint64_t>(frames) - retainedFrames;
        const auto retainedAbsoluteStart = absoluteStart + sourceOffset;
        const auto ringStart = retainedAbsoluteStart % audioCapacitySamples;
        const auto firstCount = std::min<std::uint64_t>(retainedFrames, audioCapacitySamples - ringStart);
        const auto secondCount = retainedFrames - firstCount;
        const auto readableChannels = std::clamp(declaredChannels, 0, source.getNumChannels());
        for (std::uint32_t channel = 0; channel < configuration.channels; ++channel)
        {
            auto* target = destination.data()
                + static_cast<std::size_t>(channel) * static_cast<std::size_t>(audioCapacitySamples);
            if (static_cast<int>(channel) < readableChannels)
            {
                const auto* input = source.getReadPointer(static_cast<int>(channel)) + sourceOffset;
                std::memcpy(target + static_cast<std::size_t>(ringStart), input,
                            static_cast<std::size_t>(firstCount) * sizeof(float));
                if (secondCount > 0)
                    std::memcpy(target, input + firstCount,
                                static_cast<std::size_t>(secondCount) * sizeof(float));
            }
            else
            {
                std::fill_n(target + static_cast<std::size_t>(ringStart),
                            static_cast<std::size_t>(firstCount), 0.0f);
                if (secondCount > 0)
                    std::fill_n(target, static_cast<std::size_t>(secondCount), 0.0f);
            }
        }
    }

    bool copyCapturedBlockByStorageSequence(const CaptureSummary& summary,
                                            std::uint64_t storageSequence,
                                            BlockRecord& destination) const noexcept
    {
        if (blockRecords.empty())
            return false;

        const auto& record = blockRecords[static_cast<std::size_t>(storageSequence % blockRecords.size())];
        if (record.storageSequence != storageSequence)
            return false;

        const auto recordEnd = record.absoluteSampleStart + record.context.actualFrames;
        if (recordEnd <= summary.captureStartAbsoluteSample
            || record.absoluteSampleStart >= summary.captureEndAbsoluteSample)
            return false;

        destination = record;
        return true;
    }

    float readCapturedSampleFromSummary(AudioStream stream,
                                        std::uint32_t channel,
                                        std::uint64_t chronologicalSample,
                                        const CaptureSummary& summary) const noexcept
    {
        if (channel >= summary.channels
            || chronologicalSample >= summary.sampleCount
            || audioCapacitySamples == 0)
            return 0.0f;

        const auto absoluteSample = summary.captureStartAbsoluteSample + chronologicalSample;
        const auto ringSample = absoluteSample % audioCapacitySamples;
        const auto storageIndex = static_cast<std::size_t>(channel)
            * static_cast<std::size_t>(audioCapacitySamples)
            + static_cast<std::size_t>(ringSample);
        const auto& storage = stream == AudioStream::input ? inputAudio : outputAudio;
        return storageIndex < storage.size() ? storage[storageIndex] : 0.0f;
    }

    bool writeWave(const juce::File& file,
                   AudioStream stream,
                   const CaptureSummary& summary,
                   juce::String& error) const
    {
        file.deleteFile();
        auto output = file.createOutputStream();
        if (output == nullptr)
        {
            error = "failed to create " + file.getFullPathName();
            return false;
        }

        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> writer(
            wav.createWriterFor(output.release(), summary.sampleRate,
                                summary.channels, 32, {}, 0));
        if (writer == nullptr)
        {
            error = "failed to create WAV writer";
            return false;
        }

        constexpr int chunkFrames = 4096;
        juce::AudioBuffer<float> chunk(static_cast<int>(summary.channels), chunkFrames);
        for (std::uint64_t position = 0; position < summary.sampleCount; position += chunkFrames)
        {
            const auto frames = static_cast<int>(std::min<std::uint64_t>(chunkFrames, summary.sampleCount - position));
            for (std::uint32_t channel = 0; channel < summary.channels; ++channel)
            {
                auto* target = chunk.getWritePointer(static_cast<int>(channel));
                for (int sample = 0; sample < frames; ++sample)
                    target[sample] = readCapturedSampleFromSummary(
                        stream, channel, position + static_cast<std::uint64_t>(sample), summary);
            }
            if (! writer->writeFromAudioSampleBuffer(chunk, 0, frames))
            {
                error = "failed while writing " + file.getFileName();
                return false;
            }
        }
        return true;
    }

    bool writeCsv(const juce::File& file,
                  const CaptureSummary& summary,
                  juce::String& error) const
    {
        file.deleteFile();
        auto output = file.createOutputStream();
        if (output == nullptr)
        {
            error = "failed to create blocks.csv";
            return false;
        }

        output->writeText(
            "ordinal,storage_sequence,callback_sequence,absolute_sample,frames,host_frames,chunk_offset,chunk_index,chunk_count,host_exceeds_prepare_hint,prepared_max_frames,input_channels,output_channels,buffer_channels,callback_thread_id,obs_instance_id,host_callback_start_tick,chunk_start_tick,callback_interval_ticks,chunk_elapsed_ticks,chunk_deadline_ticks,host_elapsed_ticks,host_deadline_ticks,deadline_risk,deadline_miss,non_realtime_render,stage_mask,first_anomaly,reset_mask,reset_count,reset_bytes,tail_clear_samples,tail_clear_bytes,safe_frames,internal_capacity_exceeded,internal_bounds_violations,illegal_delay_indices,revision_begin,revision_end,power,host_bypassed,ai_enhance_parameter,ai_processing_active,ai_cleanup_profile,mode,preset_index,preset_id,user_preset_active,user_preset_name_hash,go,space,delay,reverb,effective_bpm,host_bpm,tap_bpm,host_tempo_available,delay_sync,delay_mode,delay_left_division,delay_right_division,delay_left_ms,delay_right_ms,delay_feedback,reverb_length,reverb_predelay,reverb_highcut,reverb_lowcut,reverb_damp_high,reverb_damp_low,tube_mode,space_routing,routing_order,route_module_0,route_module_1,route_module_2,route_module_3,route_module_4,editor_open,editor_generation,ui_page,dominant_anomaly\n",
            false, false, "\n");
        BlockRecord record;
        for (std::uint64_t offset = 0; offset < summary.blockCandidateCount; ++offset)
        {
            if (! copyCapturedBlockByStorageSequence(
                    summary, summary.firstBlockOrdinal + offset, record))
                continue;

            juce::String line;
            line << juce::String(record.ordinal) << ','
                 << juce::String(record.storageSequence) << ','
                 << juce::String(record.context.callbackSequence) << ','
                 << juce::String(record.absoluteSampleStart) << ','
                 << juce::String(record.context.actualFrames) << ','
                 << juce::String(record.context.hostActualFrames) << ','
                 << juce::String(record.context.chunkOffsetFrames) << ','
                 << juce::String(record.context.chunkIndex) << ','
                 << juce::String(record.context.chunkCount) << ','
                 << (record.context.hostActualFrames > record.context.preparedMaximumFrames ? "1" : "0") << ','
                 << juce::String(record.context.preparedMaximumFrames) << ','
                 << juce::String(record.context.inputChannels) << ','
                 << juce::String(record.context.outputChannels) << ','
                 << juce::String(record.context.bufferChannels) << ','
                 << juce::String(record.context.callbackThreadId) << ','
                 << juce::String(record.context.obsInstanceId) << ','
                 << juce::String(record.context.hostCallbackEntryTick) << ','
                 << juce::String(record.callbackStartTick) << ','
                 << juce::String(record.callbackIntervalTicks) << ','
                 << juce::String(record.callbackElapsedTicks) << ','
                 << juce::String(record.localDeadlineTicks) << ','
                 << juce::String(record.hostCallbackElapsedTicks) << ','
                 << juce::String(record.hostDeadlineTicks) << ','
                 << (! record.context.runtime.nonRealtimeRender
                         && configuration.deadlineAutoTriggerRatio > 0.0
                         && record.hostDeadlineTicks > 0
                         && static_cast<double>(record.hostCallbackElapsedTicks)
                             > static_cast<double>(record.hostDeadlineTicks)
                                 * configuration.deadlineAutoTriggerRatio ? "1" : "0") << ','
                 << (! record.context.runtime.nonRealtimeRender
                         && record.hostDeadlineTicks > 0
                         && record.hostCallbackElapsedTicks > record.hostDeadlineTicks ? "1" : "0") << ','
                 << (record.context.runtime.nonRealtimeRender ? "1" : "0") << ','
                 << juce::String(record.stageMask) << ','
                 << triggerName(record.firstAnomaly) << ','
                 << juce::String(record.work.resetMask) << ','
                 << juce::String(record.work.resetCount) << ','
                 << juce::String(record.work.largeResetBytes) << ','
                 << juce::String(record.work.tailClearSamples) << ','
                 << juce::String(record.work.tailClearBytes) << ','
                 << juce::String(record.work.safeFrames) << ','
                 << (record.work.oversizeBlock ? "1" : "0") << ','
                 << juce::String(record.work.internalBoundsViolations) << ','
                 << juce::String(record.work.illegalDelayIndices) << ','
                 << juce::String(record.context.runtime.parameterRevisionBegin) << ','
                 << juce::String(record.context.runtime.parameterRevisionEnd) << ','
                 << (record.context.runtime.powerOn ? "1" : "0") << ','
                 << (record.context.runtime.hostBypassed ? "1" : "0") << ','
                 << (record.context.runtime.aiEnhanceParameter ? "1" : "0") << ','
                 << (record.context.runtime.aiProcessingActive ? "1" : "0") << ','
                 << juce::String(record.context.runtime.aiCleanupProfile) << ','
                 << juce::String(record.context.runtime.mode) << ','
                 << juce::String(record.context.runtime.presetIndex) << ','
                 << juce::String::fromUTF8(record.context.runtime.presetId.data()) << ','
                 << (record.context.runtime.userPresetActive ? "1" : "0") << ','
                 << juce::String(record.context.runtime.userPresetNameHash) << ','
                 << juce::String(record.context.runtime.goAmount, 8) << ','
                 << juce::String(record.context.runtime.spaceAmount, 8) << ','
                 << juce::String(record.context.runtime.delayAmount, 8) << ','
                 << juce::String(record.context.runtime.reverbMix, 8) << ','
                 << juce::String(record.context.runtime.effectiveTempoBpm, 4) << ','
                 << juce::String(record.context.runtime.hostTempoBpm, 4) << ','
                 << juce::String(record.context.runtime.tapTempoBpm, 4) << ','
                 << (record.context.runtime.hostTempoAvailable ? "1" : "0") << ','
                 << (record.context.runtime.delayBpmSync ? "1" : "0") << ','
                 << juce::String(record.context.runtime.delayMode) << ','
                 << juce::String(record.context.runtime.delayLeftDivision) << ','
                 << juce::String(record.context.runtime.delayRightDivision) << ','
                 << juce::String(record.context.runtime.delayLeftMs, 5) << ','
                 << juce::String(record.context.runtime.delayRightMs, 5) << ','
                 << juce::String(record.context.runtime.delayFeedback, 8) << ','
                 << juce::String(record.context.runtime.reverbLengthSec, 5) << ','
                 << juce::String(record.context.runtime.reverbPredelayMs, 5) << ','
                 << juce::String(record.context.runtime.reverbHighCutHz, 3) << ','
                 << juce::String(record.context.runtime.reverbLowCutHz, 3) << ','
                 << juce::String(record.context.runtime.reverbDampHighHz, 3) << ','
                 << juce::String(record.context.runtime.reverbDampLowHz, 3) << ','
                 << juce::String(record.context.runtime.tubeMode) << ','
                 << juce::String(record.context.runtime.routing) << ','
                 << juce::String(record.context.runtime.routingOrder) << ','
                 << juce::String(record.context.runtime.routeOrder[0]) << ','
                 << juce::String(record.context.runtime.routeOrder[1]) << ','
                 << juce::String(record.context.runtime.routeOrder[2]) << ','
                 << juce::String(record.context.runtime.routeOrder[3]) << ','
                 << juce::String(record.context.runtime.routeOrder[4]) << ','
                 << (record.context.runtime.editorOpen ? "1" : "0") << ','
                 << juce::String(record.context.runtime.editorGeneration) << ','
                 << juce::String(record.context.runtime.uiPage) << ','
                 << triggerName(record.dominantAnomaly) << '\n';
            output->writeText(line, false, false, "\n");
        }
        output->flush();
        if (output->getStatus().failed())
        {
            error = output->getStatus().getErrorMessage();
            return false;
        }
        return true;
    }

    bool writeStageCsv(const juce::File& file,
                       const CaptureSummary& summary,
                       juce::String& error) const
    {
        file.deleteFile();
        auto output = file.createOutputStream();
        if (output == nullptr)
        {
            error = "failed to create stages.csv";
            return false;
        }

        output->writeText(
            "ordinal,absolute_sample,stage,revision,peak,rms,dc,max_step,boundary_step,peak_to_rms,first_left,first_right,last_left,last_right,left_rms,right_rms,left_right_rms_delta,nonfinite,subnormal,near_full_scale,zero_samples,repeated_samples,max_zero_run,max_repeat_run,sample_hold_channels\n",
            false, false, "\n");
        BlockRecord record;
        for (std::uint64_t offset = 0; offset < summary.blockCandidateCount; ++offset)
        {
            if (! copyCapturedBlockByStorageSequence(
                    summary, summary.firstBlockOrdinal + offset, record))
                continue;

            for (std::size_t stageIndex = 0; stageIndex < static_cast<std::size_t>(Stage::count); ++stageIndex)
            {
                const auto stage = static_cast<Stage>(stageIndex);
                if ((record.stageMask & stageBit(stage)) == 0)
                    continue;

                const auto& metrics = record.stages[stageIndex];
                juce::String line;
                line << juce::String(record.ordinal) << ','
                     << juce::String(record.absoluteSampleStart) << ','
                     << stageName(stage) << ','
                     << juce::String(metrics.parameterRevision) << ','
                     << juce::String(metrics.peak, 9) << ','
                     << juce::String(metrics.rms, 9) << ','
                     << juce::String(metrics.dc, 9) << ','
                     << juce::String(metrics.maxStep, 9) << ','
                     << juce::String(metrics.boundaryStep, 9) << ','
                     << juce::String(metrics.peakToRms, 9) << ','
                     << juce::String(metrics.firstLeft, 9) << ','
                     << juce::String(metrics.firstRight, 9) << ','
                     << juce::String(metrics.lastLeft, 9) << ','
                     << juce::String(metrics.lastRight, 9) << ','
                     << juce::String(metrics.leftRms, 9) << ','
                     << juce::String(metrics.rightRms, 9) << ','
                     << juce::String(metrics.leftRightRmsDelta, 9) << ','
                     << juce::String(metrics.nonFinite) << ','
                     << juce::String(metrics.subnormal) << ','
                     << juce::String(metrics.nearFullScale) << ','
                     << juce::String(metrics.zeroSamples) << ','
                     << juce::String(metrics.repeatedSamples) << ','
                     << juce::String(metrics.maxConsecutiveZero) << ','
                     << juce::String(metrics.maxConsecutiveRepeated) << ','
                     << juce::String(metrics.sampleHoldChannels) << '\n';
                output->writeText(line, false, false, "\n");
            }
        }

        output->flush();
        if (output->getStatus().failed())
        {
            error = output->getStatus().getErrorMessage();
            return false;
        }
        return true;
    }

    bool writeActionCsv(const juce::File& file,
                        const CaptureSummary& summary,
                        juce::String& error) const
    {
        file.deleteFile();
        auto output = file.createOutputStream();
        if (output == nullptr)
        {
            error = "failed to create actions.csv";
            return false;
        }

        output->writeText(
            "sequence,tick,relative_to_trigger_ms,kind,operation,parameter_id_hash,parameter_value,revision\n",
            false, false, "\n");
        for (std::uint64_t offset = 0; offset < summary.actionCount; ++offset)
        {
            ActionRecord action;
            if (! copyAction(summary.actionFirstSequence + offset, action))
                continue;

            const auto relativeTicks = static_cast<std::int64_t>(action.tick)
                - static_cast<std::int64_t>(summary.triggerTick);
            const auto relativeMs = 1000.0 * static_cast<double>(relativeTicks)
                / static_cast<double>(std::max<std::int64_t>(1, tickFrequency));
            juce::String line;
            line << juce::String(action.sequence) << ','
                 << juce::String(action.tick) << ','
                 << juce::String(relativeMs, 6) << ','
                 << (action.isParameterChange ? "parameter" : "operation") << ','
                 << operationName(action.operation) << ','
                 << juce::String(action.parameterIdHash) << ','
                 << juce::String(action.parameterValue, 9) << ','
                 << juce::String(action.revision) << '\n';
            output->writeText(line, false, false, "\n");
        }

        output->flush();
        if (output->getStatus().failed())
        {
            error = output->getStatus().getErrorMessage();
            return false;
        }
        return true;
    }

    bool writeJson(const juce::File& file,
                   const CaptureSummary& summary,
                   juce::String& error) const
    {
        auto* object = new juce::DynamicObject();
        object->setProperty("diagnostic_schema_version", 2);
        object->setProperty("source_commit", juce::String::fromUTF8(summary.staticMetadata.sourceCommit.data()));
        object->setProperty("webui_archive_sha256", juce::String::fromUTF8(summary.staticMetadata.webUiArchiveSha256.data()));
        object->setProperty("build_type", juce::String::fromUTF8(summary.staticMetadata.buildType.data()));
        object->setProperty("host_executable", juce::String::fromUTF8(summary.staticMetadata.hostExecutable.data()));
        object->setProperty("host", static_cast<int>(summary.staticMetadata.host));
        object->setProperty("instance_id", juce::String(summary.staticMetadata.instanceId));
        object->setProperty("reproduction_seed", juce::String(summary.staticMetadata.randomSeed));
        object->setProperty("reproduction_seed_known", summary.staticMetadata.randomSeedKnown);
        object->setProperty("trigger_reason", triggerName(summary.triggerReason));
        object->setProperty("trigger_operation", operationName(summary.triggerOperation));
        object->setProperty("trigger_operation_revision", juce::String(summary.triggerOperationRevision));
        object->setProperty("trigger_tick", juce::String(summary.triggerTick));
        object->setProperty("sample_rate", summary.sampleRate);
        object->setProperty("channels", static_cast<int>(summary.channels));
        object->setProperty("prepared_maximum_frames", static_cast<int>(configuration.preparedMaximumFrames));
        object->setProperty("pre_roll_seconds", configuration.preRollSeconds);
        object->setProperty("post_roll_seconds", configuration.postRollSeconds);
        object->setProperty("deadline_auto_trigger_ratio", configuration.deadlineAutoTriggerRatio);
        object->setProperty("deadline_trigger_grace_seconds", configuration.deadlineTriggerGraceSeconds);
        object->setProperty("sample_hold_run", static_cast<int>(configuration.sampleHoldRun));
        object->setProperty("sample_hold_activity_run", static_cast<int>(configuration.sampleHoldActivityRun));
        object->setProperty("sample_hold_activity_maximum_seconds", configuration.sampleHoldActivityMaximumSeconds);
        object->setProperty("sample_hold_minimum_magnitude", configuration.sampleHoldMinimumMagnitude);
        object->setProperty("sample_hold_minimum_delta", configuration.sampleHoldMinimumDelta);
        object->setProperty("host_activity_timeline_capacity_frames",
                            static_cast<int>(hostActivityTimelineCapacityFrames));
        object->setProperty("metric_history_quantum_frames", static_cast<int>(configuration.metricHistoryQuantumFrames));
        object->setProperty("stage_count", static_cast<int>(Stage::count));
        object->setProperty("wav_encoding", "IEEE_FLOAT_32");
        object->setProperty("sample_count", juce::String(summary.sampleCount));
        object->setProperty("block_count", juce::String(summary.blockCount));
        object->setProperty("block_candidate_count", juce::String(summary.blockCandidateCount));
        object->setProperty("action_count", juce::String(summary.actionCount));
        object->setProperty("action_history_truncated", summary.actionHistoryTruncated);
        object->setProperty("trigger_absolute_sample", juce::String(summary.triggerAbsoluteSample));
        object->setProperty("capture_start_absolute_sample", juce::String(summary.captureStartAbsoluteSample));
        object->setProperty("capture_end_absolute_sample", juce::String(summary.captureEndAbsoluteSample));

        const auto json = juce::JSON::toString(juce::var(object), true);
        if (! file.replaceWithText(json))
        {
            error = "failed to write metadata.json";
            return false;
        }
        return true;
    }

    Configuration configuration {};
    StaticMetadata metadata {};
    std::vector<float> inputAudio;
    std::vector<float> outputAudio;
    std::vector<BlockRecord> blockRecords;
    std::vector<std::uint64_t> hostActivityTimeline;
    std::array<std::array<float, maxChannels>, static_cast<std::size_t>(Stage::count)> previousStageLast {};
    std::array<float, static_cast<std::size_t>(Stage::count)> previousStageRms {};
    std::array<std::array<std::uint32_t, maxChannels>, static_cast<std::size_t>(Stage::count)> previousStageZeroRun {};
    std::array<std::array<std::uint32_t, maxChannels>, static_cast<std::size_t>(Stage::count)> previousStageRepeatRun {};
    std::array<std::array<std::uint32_t, maxChannels>, static_cast<std::size_t>(Stage::count)> previousStageActivityRun {};
    std::array<std::array<std::uint64_t, maxChannels>, static_cast<std::size_t>(Stage::count)> previousStageLastActivitySample {};
    std::array<std::uint64_t, maxChannels> hostInputActivityAtBlockStart {};
    std::array<std::array<std::uint32_t, maxChannels>,
               static_cast<std::size_t>(Stage::count)> currentStageHostSourceMasks {};
    std::array<TransientCandidate, static_cast<std::size_t>(Stage::count)> silenceCandidates {};
    std::array<TransientCandidate, static_cast<std::size_t>(Stage::count)> channelMismatchCandidates {};
    std::array<AtomicActionSlot, actionHistoryCapacity> actionSlots {};
    std::atomic<State> state { State::unprepared };
    std::atomic<PendingTriggerState> pendingTriggerState { PendingTriggerState::empty };
    TriggerReason pendingTriggerReason = TriggerReason::none;
    Operation pendingTriggerOperation = Operation::none;
    std::uint64_t pendingTriggerRevision = 0;
    std::atomic<std::uint64_t> actionWriteSequence { 0 };
    std::atomic<std::uint32_t> actionWriterGate { actionWritersClosedBit };
    std::atomic<std::uint64_t> armGeneration { 0 };
    const std::atomic<std::uint64_t>* parameterRevisionSource = nullptr;
    std::uint64_t audioCapacitySamples = 0;
    std::uint64_t preRollSamples = 0;
    std::uint64_t postRollSamples = 0;
    std::uint64_t deadlineTriggerGraceSamples = 0;
    std::uint64_t sampleHoldActivityMaximumSamples = 0;
    std::uint64_t totalSamplesWritten = 0;
    std::uint64_t totalBlocksWritten = 0;
    std::uint64_t totalMetricRecordsWritten = 0;
    std::uint64_t nextMetricSample = 0;
    std::uint64_t previousHostCallbackStartTick = 0;
    std::uint64_t triggerAbsoluteSample = 0;
    std::uint64_t captureStartAbsoluteSample = 0;
    std::uint64_t captureEndAbsoluteSample = 0;
    std::uint64_t capturedFirstBlockOrdinal = 0;
    std::int64_t tickFrequency = 1000000000;
    std::uint64_t triggerTick = 0;
    TriggerReason triggerReason = TriggerReason::none;
    Operation triggerOperation = Operation::none;
    std::uint64_t triggerOperationRevision = 0;
    BlockRecord currentRecord {};
    TriggerReason currentFirstAutomaticTrigger = TriggerReason::none;
    TriggerReason currentAutomaticTrigger = TriggerReason::none;
    std::uint32_t currentFrames = 0;
    std::uint32_t currentHostActivityTimelineFrames = 0;
    bool currentBlockActive = false;
};

} // namespace supervox::diagnostics

#endif
