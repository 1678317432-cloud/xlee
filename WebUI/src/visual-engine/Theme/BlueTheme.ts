import { glassCssTokens } from "../Glass/GlassTokens"
import type { VisualTheme } from "../types"

export const blueTheme = {
  name: "blue",
  primary: [0.025, 0.38, 1],
  secondary: [0.18, 0.72, 1],
  highlight: [0.78, 0.94, 1],
  idleGlow: 0.34,
  css: {
    ...glassCssTokens,
    "--accent": "#1788ff",
    "--accent-hot": "#6cc1ff",
    "--accent-soft": "#0d68f4",
    "--accent-rgb": "23, 136, 255",
    "--theme-text": "#f3f8ff",
    "--theme-muted": "#b8c7dd",
    "--panel-base": "#000",
    "--panel-deep": "#000",
    "--panel-black": "#000",
    "--glass-fill": "rgba(5, 7, 10, 0.78)",
    "--glass-fill-strong": "rgba(6, 8, 11, 0.84)",
    "--glass-border": "rgba(133, 194, 255, 0.26)",
    "--glass-highlight": "rgba(190, 224, 255, 0.35)",
    "--shadow-color": "rgba(6, 108, 255, 0.37)",
    "--warm-neutral": "#eaf5ff",
    "--orb-light-color-rgb": "95, 184, 255",
  },
} satisfies VisualTheme
