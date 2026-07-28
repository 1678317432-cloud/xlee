import type { ThemeName } from "../../types"

export type SignatureVisualState = {
  theme: ThemeName
  goAmount: number
  audioLevel: number
  audioPeak: number
  muted: boolean
  powerOn: boolean
}

export type SignatureDemoName = "idle" | "soft" | "normal" | "loud"
export type WaveFlowVariant = "wave-silk" | "wave-energy" | "wave-hybrid"
export type TextureDebugMode = "final" | "sharp-core" | "halo"

export type WaveFlowTuning = {
  filamentCount: number
  heroWidth: number
  secondaryWidth: number
  bundleSpread: number
  macroAmplitude: number
  microAmplitude: number
  waveFrequency: number
  flowSpeed: number
  haloRadius: number
  haloOpacity: number
  packetCount: number
  packetSpeed: number
  coreHaloRatio: number
}

export const waveFlowPresets: Record<WaveFlowVariant, WaveFlowTuning> = {
  "wave-silk": {
    filamentCount: 13,
    heroWidth: 2.15,
    secondaryWidth: 0.95,
    bundleSpread: 0.83,
    macroAmplitude: 0.92,
    microAmplitude: 0.58,
    waveFrequency: 0.86,
    flowSpeed: 0.7,
    haloRadius: 3.15,
    haloOpacity: 0.05,
    packetCount: 2,
    packetSpeed: 0.68,
    coreHaloRatio: 5.4,
  },
  "wave-energy": {
    filamentCount: 18,
    heroWidth: 3.24,
    secondaryWidth: 1.36,
    bundleSpread: 1.07,
    macroAmplitude: 1.61,
    microAmplitude: 1.06,
    waveFrequency: 1.29,
    flowSpeed: 1.41,
    haloRadius: 4.2,
    haloOpacity: 0.069,
    packetCount: 5,
    packetSpeed: 1.38,
    coreHaloRatio: 5.4,
  },
  "wave-hybrid": {
    filamentCount: 15,
    heroWidth: 2.5,
    secondaryWidth: 1.15,
    bundleSpread: 0.96,
    macroAmplitude: 1.08,
    microAmplitude: 0.72,
    waveFrequency: 0.98,
    flowSpeed: 0.94,
    haloRadius: 3.9,
    haloOpacity: 0.075,
    packetCount: 4,
    packetSpeed: 1,
    coreHaloRatio: 4.35,
  },
}

export const signatureDemoLevels: Record<SignatureDemoName, number> = {
  idle: 0,
  soft: 0.24,
  normal: 0.56,
  loud: 0.88,
}

export function clampSignatureValue(value: number) {
  return Math.max(0, Math.min(1, Number.isFinite(value) ? value : 0))
}

export function envelopeStep(current: number, target: number, deltaSeconds: number, timeSeconds: number) {
  const safeTime = Math.max(0.001, timeSeconds)
  const coefficient = 1 - Math.exp(-Math.max(0, deltaSeconds) / safeTime)
  return current + (target - current) * coefficient
}
