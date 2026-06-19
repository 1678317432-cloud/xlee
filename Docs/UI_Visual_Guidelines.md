# Super Vox UI Visual Guidelines

Brand: Super Audio  
Product: Super Vox

## Visual Direction

Super Vox should feel:

- Minimal
- Premium
- Liquid glass
- Apple Vision Pro inspired
- Futuristic but clean
- Centered around an audio-energy core
- Responsive to the selected mode and audio energy

Mode atmosphere:

- Blue: Streamer, clean vocal, and low-latency direction
- Gold: Music, warmth, and premium vocal direction

## UI1 Rules

- Keep the current UI1 workflow.
- Keep GO as the visual and interaction center.
- Add an independent Space control.
- Add premium IN and OUT level displays.
- Keep all interactive controls as real JUCE components.
- Do not flatten buttons, sliders, knobs, meters, or selectors into static images.
- Preserve readability and clear interaction while introducing liquid-glass surfaces.

## UI2 Rules

- Use the DSP Matrix reference image as the layout direction.
- Make modules cleaner, more readable, and more organized.
- Prevent clipping and overlap at the default window size.
- Keep every control as a real JUCE component.
- Preserve the relationship between visible controls and APVTS parameters.
- Treat presets as visible UI2 parameter snapshots, not hidden algorithms.

## Rendering Philosophy

AI-generated assets may provide:

- Backgrounds
- GO orb artwork
- Wave overlays
- Particle overlays
- Glass texture references

JUCE code remains responsible for:

- Buttons
- Combo boxes
- Sliders
- Knobs
- Labels
- Meters
- Parameter binding
- Animation
- Scaling
- Interaction

Image assets are visual layers and references. They must not replace accessible,
interactive JUCE controls or become required for DSP operation.

## Transparency Requirements

Some current PNG references are RGB images without a real alpha channel. Their
checkerboard pattern is baked into the image and is not transparency.

Until clean alpha-cut assets are available:

- Use files in `Resources/UIConcept/` only as visual and layout references.
- Use background images only as full-background references.
- Do not place checkerboard images over the live plugin UI.
- Do not perform automatic background removal in runtime UI code.

The following production overlays still require PNG assets with genuine alpha
transparency:

- GO orb overlay
- Wave overlay
- Particle overlay
- Glass texture overlay

These assets should either be generated as clean transparent PNG files or
provided by the designer before live UI integration.

## Asset Organization

- `Resources/UIConcept/`: full-interface concept and layout references
- `Resources/UI/Blue/`: Streamer and clean-mode visual assets
- `Resources/UI/Gold/`: Music and warm-mode visual assets
- `Resources/UI/Shared/`: future mode-independent visual assets

Missing optional image assets must never prevent the plugin from building or
running. Future code integration should use project resources such as BinaryData
and retain a JUCE vector-drawing fallback.

## Current Reference Note

The following three files currently originate from the same combined blue/gold
UI1 and UI2 concept image:

- `ui1_ui2_blue_gold_reference.png`
- `ui1_main_blue_reference.png`
- `ui2_matrix_blue_reference.png`

They are separate reference entry points for the future UI implementation.
Before the final UI refactor, replace the UI1 and UI2 entry files with dedicated
cropped or independently authored references.
