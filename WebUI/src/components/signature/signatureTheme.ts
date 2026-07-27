import type { ThemeName } from "../../types"

export type SignatureTheme = {
  primary: [number, number, number]
  secondary: [number, number, number]
  highlight: [number, number, number]
  idleGlow: number
}

export const signatureThemes: Record<ThemeName, SignatureTheme> = {
  blue: {
    primary: [0.025, 0.38, 1],
    secondary: [0.18, 0.72, 1],
    highlight: [0.78, 0.94, 1],
    idleGlow: 0.34,
  },
  gold: {
    primary: [1, 0.38, 0.015],
    secondary: [1, 0.66, 0.11],
    highlight: [1, 0.91, 0.63],
    idleGlow: 0.31,
  },
}
