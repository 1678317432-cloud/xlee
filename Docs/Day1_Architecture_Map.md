# Super Vox Day 1 Architecture Map

## Product Definition

Super Vox is an AI Live-Streamer Voice Optimizer, not an engineering plugin. Layer 1 must make the user feel an instant voice upgrade: press `AI Enhance`, sound more professional.

## Layer 1 UI

```mermaid
flowchart TD
    UI["Layer 1 UI: Fool-Proof Interface"]
    Preset["Voice Mode\nUniversal / Gaming / Live Commerce / Podcast"]
    Beast["Low-Latency Toggle"]
    Go["Central Macro\nAI Enhance"]
    Advanced["Advanced\nLayer 2 Matrix"]
    APVTS["APVTS\nLock-Free Parameter Contract"]

    UI --> Preset
    UI --> Beast
    UI --> Go
    UI --> Advanced
    Preset --> APVTS
    Beast --> APVTS
    Go --> APVTS
```

## Audio Routing

```mermaid
flowchart LR
    Input["Input"]
    Snapshot["Realtime State Snapshot\natomic reads only"]
    Route{"Mode Route"}
    AI["Noise Reduction Path\nRNNoise-ready frontend\nno blocking on audio thread"]
    Beast["Low-Latency Path\ntraditional DSP only\nno AI FIFO"]
    Tone["Broadcast DSP\nEQ / Compression / Saturation / Limiter"]
    Fade["Click-Free Crossfade"]
    Output["Output"]

    Input --> Snapshot --> Route
    Route -->|"AI Enhance"| AI --> Tone
    Route -->|"Low Latency"| Beast --> Tone
    Tone --> Fade --> Output
```

## APVTS Parameter Contract

| Parameter ID | Type | Range | Realtime Meaning |
| --- | --- | --- | --- |
| `GO_AMOUNT` | float | 0..1 | AI Enhance amount. Smoothly crossfades dry to processed. |
| `MODE_SELECT` | choice | universal/gaming/live commerce/podcast | Selects the broadcaster target parameter set. |
| `BEAST_MODE` | bool | off/on | Bypasses AI/noise-reduction route and all AI FIFO buffering. |
| `advancedOpen` | bool | off/on | UI-only navigation flag for Layer 2 matrix. |

## Realtime Safety Rules

1. `processBlock()` must not allocate, lock, wait on AI, load files, or touch UI objects.
2. APVTS raw parameter pointers are cached during processor construction.
3. The audio thread reads raw parameter atomics and copies them into a tiny `RealtimeState`.
4. Route changes are handled by preallocated paths and short equal-power crossfades.
5. AI Enhance may use worker threads and FIFO buffers; Low Latency must physically skip them.
6. If AI data is late, stale, or missing, the route falls back to safe traditional DSP output.
7. Every audible macro movement must be smoothed to prevent stream-time clicks.

## Day 1 Deliverables

- Blank JUCE 8 plugin target.
- Layer 1 editor scaffold.
- APVTS parameter layout.
- Realtime state snapshot.
- Audio engine paths for AI Enhance and low-latency routes.
- No heavy AI integration yet.
