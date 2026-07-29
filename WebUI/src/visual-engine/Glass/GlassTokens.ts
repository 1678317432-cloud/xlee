export const glassTokens = {
  surface: "rgba(5, 7, 10, 0.82)",
  surfaceRaised: "rgba(8, 10, 14, 0.9)",
  surfaceHover: "rgba(11, 14, 19, 0.92)",
  line: "rgba(255, 255, 255, 0.085)",
  innerLine: "rgba(255, 255, 255, 0.105)",
  innerShadow: "rgba(0, 0, 0, 0.58)",
  dropShadow: "rgba(0, 0, 0, 0.42)",
} as const

export const glassCssTokens = {
  "--glass-surface": glassTokens.surface,
  "--glass-surface-raised": glassTokens.surfaceRaised,
  "--glass-surface-hover": glassTokens.surfaceHover,
  "--glass-line": glassTokens.line,
  "--glass-inner-line": glassTokens.innerLine,
  "--glass-inner-shadow": glassTokens.innerShadow,
  "--glass-drop-shadow": glassTokens.dropShadow,
} as const
