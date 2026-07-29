import type { WaveFlowTuning } from "./EnergyWave/WaveTypes"

export type VisualThemeName = "blue" | "gold"

export type VisualState = {
  theme: VisualThemeName
  goAmount: number
  audioLevel: number
  audioPeak: number
  powerOn: boolean
  muted: boolean
  reducedMotion: boolean
}

export type TextureDebugMode = "final" | "sharp-core" | "halo"
export type SignatureDemoName = "idle" | "soft" | "normal" | "loud"

export type VisualTheme = {
  name: VisualThemeName
  primary: [number, number, number]
  secondary: [number, number, number]
  highlight: [number, number, number]
  idleGlow: number
  css: Record<`--${string}`, string>
}

export type VisualEnvelopeFrame = {
  goAmount: number
  audioLevel: number
  flowActivity: number
  audioPeak: number
  power: number
  interaction: number
  tuning: WaveFlowTuning
  reactiveEnergy: number
  elapsedTime: number
  flowElapsedTime: number
  orbRotationPhase: number
  orbFlowPhase: number
  rotationSpeed: number
  rotationTarget: number
  rotationRatio: number
  idleBreath: number
}

export const signatureDemoLevels: Record<SignatureDemoName, number> = {
  idle: 0,
  soft: 0.24,
  normal: 0.56,
  loud: 0.88,
}

export function clampVisualValue(value: number) {
  return Math.max(0, Math.min(1, Number.isFinite(value) ? value : 0))
}
