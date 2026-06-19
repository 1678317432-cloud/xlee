# Codex Local Handoff

Purpose: keep Super Vox continuation local and small. Do not read old Codex threads or session files.

## Project

- Path: `/Users/warsx/Documents/Codex/2026-06-09/ok-obs-superbass-super-audio-super/super-vox`
- Product: Super Vox by Super Audio
- Positioning: AI live-streamer voice optimizer
- Core promise: One Click. Better Voice.

## Current Thread Problem

- Old automation thread `019eb8fd-e529-7741-976e-f6513b6c52fa` hit `413 Payload Too Large`.
- Do not continue that thread.
- Do not paste long build logs, old thread text, screenshots as text, or tool outputs into prompts.
- Thread `019eba95-fa9a-7090-9a53-3c0ad802cc2d` also became heavy after an `imagegen` result with a huge embedded image payload.
- If continuing that thread, send only very short prompts and make it read this local file.
- Do not run `imagegen` inside that thread again. Do not paste generated image base64 or long screenshot/tool output.

## Latest Known Build State

- Use the project-local CMake path recorded in `Builds/Mac/CMakeCache.txt` if `cmake` is not on PATH.
- Release clean build passed for Standalone, AU, and VST3 on 2026-06-12.
- `auval -v aufx SVox SuAu` passed on 2026-06-12.
- Standalone launched successfully from `Builds/Mac/SuperVox_artefacts/Standalone/Super Vox.app`.
- On 2026-06-13, thread `019eba95-fa9a-7090-9a53-3c0ad802cc2d` reported Build and `auval` passing after scene-layer / GO-core alignment edits.
- Directly running the Standalone binary worked better than `open` / AppleScript activation when screenshots had window-focus issues.
- On 2026-06-13, current continuation restored the accepted generated full-scene blue/gold visual layers, removed old GO orb/wave overlay paths from the live UI, and verified Release build plus `auval`.
- Latest local screenshot: `Docs/VisualHandoff/screenshots/supervox_scene_subtractive_orb_2026-06-13_1303.png`.

## Active UI Work To Continue

Priority 1: keep the project runnable.

- Build Release after each visual change.
- Run `auval -v aufx SVox SuAu`.
- Launch Standalone and verify it creates a visible window.

Priority 2: obey the external-asset-first iron rule.

- User explicitly corrected the workflow on 2026-06-13: all premium visual quality must be built outside the plugin first, then pasted/integrated.
- This applies to everything visual: GO core sphere, glass material, mode rail, Space card, Layer 2 card, meters, buttons, knobs, background wave field, UI2 module cards, lighting, transparency, and motion.
- Do not solve visual quality by directly editing JUCE paint code first.
- Do not keep tweaking `PluginEditor.cpp` or `Source/UI/*Chrome.cpp` to hand-paint material details as the primary path.
- First create external assets/modules with high-detail material and animation frames where needed.
- Only integrate finished external assets back into Super Vox resources after they look right.
- The plugin must remain a host/compositor for finished assets, preserving controls, click areas, DSP, APVTS, routing, presets, and layout.
- Do not keep adding layers over bad layers. If a visual layer is yellow, foggy, gray, fake, or lower quality than the target, remove/disable it.
- If local capabilities are not enough to produce target quality, find/install better GitHub skills or tools first, then continue.

Priority 3: finish the scene-layer visual alignment without changing functional layout.

- Recent good direction: full-scene visual layer made the UI much closer to the target.
- User liked the direction but said the core ball was not aligned.
- A follow-up edit moved the generated scene layer to align its core with the real GO orb.
- Continue by inspecting the latest screenshot and replacing visual modules with externally produced assets.
- Do not move controls, resize controls, change APVTS, DSP, presets, routing, or UI2 functional layout.
- Do not use more `imagegen`; use local external asset generation/rendering workflows and packaged resources.
- Current accepted scene approach: use `Resources/UI/Phase3/Blue/scene_energy_blue.png` and `Resources/UI/Phase3/Gold/scene_energy_gold.png` as full-scene visual layers; real controls and GO text remain above.
- Old RGB-to-alpha GO orb and wave overlays have been disabled/removed from the live path to avoid doubled balls, dirty gray centers, yellow wash, and fake transparency.

Priority 4: checkerboard / white grid safety.

- Audit image assets loaded or drawn by `Source/PluginEditor.cpp`.
- Only draw image overlays with a real alpha channel.
- RGB/no-alpha assets are reference-only and must not be drawn in live UI.
- Remove no-alpha checkerboard assets from background, wave, GO halo, glass, particle, and orb overlay paths.
- Restore a clean blue/gold JUCE-drawn background.
- Keep GO orb text: `GO !!!`, `Super Vox Macro`, percentage.

Priority 5: UI2 Space layout only if visual layer is stable.

- Give Space / Reverb / Delay more horizontal and vertical room.
- Compress UI2 IN / OUT / Output utility area.
- Preserve Phase 2 controls, APVTS attachments, and DSP behavior.
- Do not remove or add controls.

## Verification

- Build Release.
- Run `auval -v aufx SVox SuAu`.
- Launch Standalone and capture screenshots if possible.
- Report only short results, not long logs.
