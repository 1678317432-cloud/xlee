# Super Vox

Brand: Super Audio  
Product definition: AI Live-Streamer Voice Optimizer / AI主播声音优化器  
Slogan: One Click. Better Voice.

Super Vox V1 is designed as a fool-proof voice upgrade for streamers. The first screen is the product: choose one of four broadcaster modes, press `AI Enhance`, and get a clearer, steadier, more professional voice.

## Day 1 Scope

- JUCE 8 CMake plugin scaffold.
- Standalone + VST3 + AU targets.
- Thread-safe APVTS parameter contract for Layer 1.
- Realtime-safe audio engine skeleton with smooth crossfades.
- Premium UI scaffold for the `AI Enhance` macro.
- V1 broadcaster preset set, RNNoise-ready AI frontend hook, and `SuperDSPBase` backend route.

## Build

```bash
cmake -S super-vox -B super-vox/Builds/Mac -DJUCE_DIR=/absolute/path/to/JUCE -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build super-vox/Builds/Mac --config Release
```

Primary deployment targets:

- macOS AU for Logic Pro on Apple Silicon.
- macOS VST3 for OBS Studio and other hosts.
- Windows VST3 once the Windows toolchain is configured.

## Layer 1 Controls

- `AI Enhance`: master one-click voice improvement.
- `Universal`: default all-purpose broadcaster voice.
- `Gaming`: more forward and intelligible over game audio.
- `Live Commerce`: stronger midrange and level control for selling.
- `Podcast`: warmer and thicker spoken voice.
- `Low Latency`: direct DSP route for stream safety.
- `Advanced`: future transition into Layer 2 routing matrix.
