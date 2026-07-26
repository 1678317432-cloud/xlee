# Reproduce The Super Vox v2.003 Build

## Requirements

- macOS on Apple Silicon
- Apple Command Line Tools with Apple Clang
- CMake 3.22 or newer
- JUCE 8.0.8

JUCE may be placed at `External/JUCE` or passed explicitly with `JUCE_DIR`.

## Configure And Build

```bash
cmake -S . -B build-v2.003 \
  -DJUCE_DIR=/absolute/path/to/JUCE \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES=arm64

cmake --build build-v2.003 --config Release -j8
```

Expected products are generated below:

```text
build-v2.003/SuperVox_artefacts/Release/AU/Super Vox.component
build-v2.003/SuperVox_artefacts/Release/VST3/Super Vox.vst3
build-v2.003/SuperVox_artefacts/Release/Standalone/Super Vox.app
```

## AU Validation

Install the component in `/Library/Audio/Plug-Ins/Components/` or
`~/Library/Audio/Plug-Ins/Components/`, then run:

```bash
auval -v aufx SVox SuAu
codesign --verify --deep --strict "/path/to/Super Vox.component"
```

The build intentionally does not copy products into system plugin folders.
Installation is an explicit release/deployment step.
