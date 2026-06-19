# Super Vox Thread Memory For New Codex

Use this as a compact memory handoff. Do not read old Codex threads.

## Why This File Exists

Older Super Vox Codex threads became too large and started failing with `413 Payload Too Large`, especially after an `imagegen` result embedded a huge base64 image payload in thread history.

Do not continue these threads:

- `019eb8fd-e529-7741-976e-f6513b6c52fa` - old automation thread, hit 413.
- `019eba95-fa9a-7090-9a53-3c0ad802cc2d` - became too heavy after imagegen, renamed as unsafe to continue.

Continue only from local project files.

## Project

- Project path: `/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/super-vox`
- Product: Super Vox
- Brand: Super Audio
- Positioning: AI live-streamer voice optimizer, not a generic AI vocal plugin.
- Promise: One Click. Better Voice.

## Required Files To Read First

Inside the project:

- `Docs/CODEX_LOCAL_HANDOFF.md`
- `Docs/THREAD_MEMORY_FOR_NEW_CODEX.md`
- `AGENTS.md`
- `SuperVox_Master_Spec.md`

Then inspect current code directly, especially:

- `Source/PluginEditor.cpp`
- `Source/PluginEditor.h`

## Non-Negotiable Rules

- Do not read old Codex threads.
- Do not use `imagegen`.
- Do not paste or create base64 image payloads in chat.
- Do not paste long build logs.
- Do not change DSP, APVTS, presets, routing, or functional control count unless explicitly requested.
- Do not change functional layout now.
- Work from local files and screenshots only.
- Verify with Release build, `auval`, and Standalone launch.
- Do not hand-paint premium UI quality in JUCE when the target requires external image-layer quality.
- Build visual layers externally first, then integrate them into the plugin as compositor layers.
- Bad visual layers must be removed or disabled, not covered by adding more layers.
- If the available local skills/tools cannot reach the target quality, look for and install better GitHub skills/tools before continuing visual production.

## Iron Rule: External Visual Assets First

This is a user-stated hard rule for the visual replacement phase:

- Do not directly paint, tune, or improvise premium visual material inside plugin code.
- Do not keep tweaking glass, GO orb, meters, buttons, background waves, or module texture by changing JUCE drawing code first.
- Build every visual module externally first: core GO sphere, glass panels, mode rail, meters, buttons, background wave field, Layer 2 cards, knobs, and any motion/lighting.
- Make the external module detailed enough on its own, including material, lighting, transparency, scale, and animation frames where needed.
- Only after the external asset/module looks right, paste/integrate it into Super Vox as packaged resources.
- Plugin code should act as a host/compositor for finished visual assets while preserving existing controls, click areas, DSP, APVTS, routing, and layout.
- This rule overrides older notes that suggested solving the visual quality by drawing more material directly in `PluginEditor.cpp` or `Source/UI/*Chrome.cpp`.
- Current accepted direction uses the two full-scene generated layers in `Resources/UI/Phase3/*/scene_energy_*.png`, with real controls and text above them.
- Avoid re-enabling old RGB-to-alpha orb/wave extraction or hand-drawn liquid wave layers that make the UI yellow, foggy, gray, or doubled.

## Current Visual Direction

The full-scene visual layer direction was liked by the user. It made the plugin feel much closer to the target effect image.

User feedback on that version:

- "不错啊" / the direction is good.
- The core ball / center energy sphere is not aligned.
- Continue replacing and aligning step by step.

The current task is not to redesign the UI. The task is to align and tune the existing visual scene layer:

- Align generated scene-layer core ball with the real GO orb.
- Adjust scene-layer offset, scale, crop, opacity, and brightness.
- Keep real GO text/control above the visual layer.
- Avoid fake controls, fake text, fake arrows, fake labels, or baked UI widgets.
- Preserve all existing controls and their positions unless user explicitly asks otherwise.

## Important UI Agreements From The User

- 功能布局不要改了: do not change functional layout.
- Operation/click area must not be harmed.
- Do not shrink knobs just to fix readability.
- Do not borrow SuperBass material/glass/background.
- SuperBass can only be used as inspiration for GO/audio reactive flow logic, not visual style.
- Target visual should match the provided Super Vox effect images as closely as possible.
- The top preset/mode row should keep the clean long glass slot style if already present, but avoid dirty gray glass.
- Four top controls should stay equal length and centered if already implemented.

## Image / Asset Safety

Earlier PNG assets with no alpha produced checkerboard / fake transparency problems.

Rules:

- Real alpha assets may be live overlays.
- RGB/no-alpha assets are reference-only unless deliberately used as opaque background.
- Do not draw no-alpha checkerboard assets as overlays.
- Do not let fake-transparent images create white grid/checkerboard in live UI.

## Latest Reported Build State

Known from the heavy thread before it became unsafe:

- Build passed after visual scene-layer edits.
- `auval -v aufx SVox SuAu` passed.
- Directly running the Standalone binary worked better than `open` / AppleScript when window focus was unreliable.
- Standalone did show a real window and screenshots were possible.

Still verify again after any edit.

## Suggested Next Step

1. Open `Docs/CODEX_LOCAL_HANDOFF.md`.
2. Inspect current `PluginEditor.cpp/.h` scene-layer code.
3. Launch the current Standalone or inspect latest screenshot if available.
4. Adjust only scene-layer visual alignment:
   - core ball vertical/horizontal offset
   - scale
   - opacity
   - brightness
   - crop/framing
5. Build Release.
6. Run `auval -v aufx SVox SuAu`.
7. Launch Standalone by direct binary if `open` is unreliable.
8. Report only short results.

## Preferred Prompt To Continue

Continue Super Vox from local files only.

Project path:
`/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/super-vox`

Read:
`Docs/CODEX_LOCAL_HANDOFF.md`
`Docs/THREAD_MEMORY_FOR_NEW_CODEX.md`
`AGENTS.md`
`SuperVox_Master_Spec.md`

Task:
Only tune current scene-layer visual alignment for the GO core ball. Do not change functional layout, DSP, APVTS, presets, routing, or control count. Do not use imagegen. Do not paste long logs or base64. Build Release, run `auval -v aufx SVox SuAu`, launch Standalone, and report short results.
