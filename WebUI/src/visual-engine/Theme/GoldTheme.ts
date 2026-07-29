import { glassCssTokens } from "../Glass/GlassTokens"
import type { VisualTheme } from "../types"

export const goldTheme = {
  name: "gold",
  primary: [1, 0.38, 0.015],
  secondary: [1, 0.66, 0.11],
  highlight: [1, 0.91, 0.63],
  idleGlow: 0.31,
  css: {
    ...glassCssTokens,
    "--accent": "#ff9d16",
    "--accent-hot": "#ffd58c",
    "--accent-soft": "#e77400",
    "--accent-rgb": "255, 157, 22",
    "--theme-text": "#fff6e9",
    "--theme-muted": "#d6c6ad",
    "--panel-base": "#000",
    "--panel-deep": "#000",
    "--panel-black": "#000",
    "--glass-fill": "rgba(5, 7, 10, 0.78)",
    "--glass-fill-strong": "rgba(6, 8, 11, 0.84)",
    "--glass-border": "rgba(255, 194, 105, 0.25)",
    "--glass-highlight": "rgba(255, 224, 176, 0.32)",
    "--shadow-color": "rgba(255, 130, 0, 0.32)",
    "--warm-neutral": "#fff3df",
    "--orb-light-color-rgb": "255, 177, 73",
  },
} satisfies VisualTheme
