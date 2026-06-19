# Super Vox Ultimate Scaffold Architecture

## Product Definition

Super Vox is an AI主播声音优化器 / AI Live-Streamer Voice Optimizer. The user buys a persona upgrade, not a plugin parameter page.

Primary binary targets:

- AU for Logic Pro ARM64 on macOS.
- VST3 for OBS Studio on macOS and Windows.
- Standalone for demo and QA.

Layer 1 exposes only:

- `AI Enhance`
- `Universal`
- `Gaming`
- `Live Commerce`
- `Podcast`
- `Low Latency`
- `Advanced`

## Runtime Routing

```mermaid
flowchart TD
    Input["Audio Input"]
    APVTS["APVTS Atomic Snapshot"]
    Beast{"Low Latency?"}
    AI["AI Frontend\nRNNoise-ready noise reduction hook"]
    Quality{"Input Quality"}
    CleanFirst["Clean First\nSmart EQ -> Compressor"]
    DynamicsFirst["Dynamics First\nCompressor -> Smart EQ"]
    BeastDSP["Low-Latency Direct DSP\nno AI, no FIFO, no model thread"]
    SharedDSP["SuperDSPBase\nParallel Tube / De-Esser / Topology Swap / Tape / Parallel Matrix / Gold Clip / Limiter"]
    GoCrossfade["AI Enhance loudness-matched dry/wet crossfade"]
    Output["Audio Output"]

    Input --> APVTS --> Beast
    Beast -->|"yes"| BeastDSP --> SharedDSP
    Beast -->|"no"| AI --> Quality
    Quality -->|"poor"| CleanFirst --> SharedDSP
    Quality -->|"good"| DynamicsFirst --> SharedDSP
    SharedDSP --> GoCrossfade --> Output
```

## Implemented Files

- `Source/Core/SuperVoxPreset.h`: four V1 broadcaster modes and parameter snapshots.
- `Source/AI/AiFrontend.h/.cpp`: realtime-safe RNNoise-ready AI frontend placeholder.
- `Source/DSP/SuperDSPBase.h/.cpp`: traditional DSP backend scaffold.
- `Source/DSP/SuperVoxAudioEngine.h/.cpp`: route orchestration and GO dry/wet crossfade.
- `Source/Parameters/SuperVoxParameters.h/.cpp`: APVTS Layer 1 parameter contract.
- `Source/PluginEditor.h/.cpp`: minimal premium Layer 1 UI scaffold.

## Realtime Safety Contract

The audio thread:

- reads APVTS raw parameter atomics only;
- never locks;
- never allocates intentionally during `processBlock`;
- never waits for AI inference;
- physically bypasses the AI frontend when Low Latency is enabled;
- uses a smoothed dry/wet crossfade for `AI Enhance`.

AI Enhance mode currently contains a realtime-safe noise-reduction/AGC hook point. Real RNNoise integration must use preallocated state, no audio-thread allocation, and graceful fallback to traditional DSP if processing is unavailable.

## DSP Modules Inside `SuperDSPBase::process()`

Current scaffold order:

1. Parallel Tube Saturation Module:
   - heavy de-esser on wet path;
   - 100% wet tube drive;
   - internal smart EQ cleanup;
   - summed back into dry core.
2. Main branch de-esser:
   - bypassed in AI Super mode;
   - activated in Low Latency mode.
3. Dynamic topology swap:
   - poor input: Smart EQ -> Dual-stage compressor;
   - good input: Dual-stage compressor -> Smart EQ.
4. Smart EQ includes Manley-style passive curves, 800 Hz room cleanup, 16 kHz high-cut intent, and 27 kHz silk-air shelf intent.
5. Tape saturation.
6. Triple-path parallel sidechain matrix placeholder:
   - heavy de-esser at each path input;
   - parallel 1176 all-buttons-in path;
   - Haas/ADT placeholder path;
   - echo/reverb/tape-tail placeholder path;
   - hidden dry-core ducking.
7. Gold Clip crest control: +9 dB -> hard clip -> -9 dB.
8. RMS loudness matching and final -1.0 dBFS brickwall safety limiter.

## Next Engineering Steps

1. Replace placeholder EQ gain with real `juce::dsp::IIR::Filter` or `ProcessorDuplicator` bank.
2. Implement split-band de-esser detector around 5-8 kHz.
3. Implement real dual time-constant opto gain computer.
4. Replace placeholder Haas path with fractional delay + modulated pitch.
5. Add the real RNNoise processing bridge with preallocated state and no audio-thread allocation.
6. Add unit/audio tests for click-free GO switching and BEAST no-added-latency route.
