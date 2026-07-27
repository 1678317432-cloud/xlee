# Third-Party Components

Only the components actually used by Stage 1 are listed.

## React / React DOM

- Source: https://github.com/facebook/react
- Version: 19.2.8
- License: MIT
- Use: UI rendering.

## Radix Primitives

- Source: https://github.com/radix-ui/primitives
- Packages:
  - `@radix-ui/react-select` 2.3.7
  - `@radix-ui/react-toggle-group` 1.1.19
  - `@radix-ui/react-slider` 1.4.7
  - `@radix-ui/react-switch` 1.3.7
- License: MIT
- Use: Select, language segmented control, level sliders, mute switch.
- Modification: visual styling is provided by SuperVox CSS; primitive behavior is unchanged.

## Motion

- Source: https://github.com/motiondivision/motion
- Version: 12.42.2
- License: MIT
- Use: restrained hover/press transitions and Border Beam motion.

## Magic UI Border Beam

- Source: https://magicui.design/docs/components/border-beam
- Repository: https://github.com/magicuidesign/magicui
- License: MIT
- Local file: `src/components/BorderBeam.tsx`
- Modification: removed Tailwind and `cn`; retained the offset-path beam approach; exposed CSS variables.

## Lucide React

- Source: https://github.com/lucide-icons/lucide
- Version: 1.27.0
- License: ISC
- Use: Power, Undo, Redo, microphone, settings, mute, arrows and control icons.

## Toolchain

- Vite 8.1.5, MIT
- TypeScript 7.0.2, Apache-2.0
- `@vitejs/plugin-react` 6.0.4, MIT
- `@types/node` 26.1.1, MIT (development types only)

No CDN, telemetry, remote font, remote image or runtime network dependency is used.
