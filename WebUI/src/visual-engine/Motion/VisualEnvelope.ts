import type { WaveFlowTuning } from "../EnergyWave/WaveTypes"
import {
  clampVisualValue,
  type VisualEnvelopeFrame,
  type VisualState,
} from "../types"
import { motionTokens } from "./MotionTokens"

const WAVE_TUNING_KEYS: readonly (keyof WaveFlowTuning)[] = [
  "filamentCount",
  "heroWidth",
  "secondaryWidth",
  "bundleSpread",
  "macroAmplitude",
  "microAmplitude",
  "waveFrequency",
  "flowSpeed",
  "haloRadius",
  "haloOpacity",
  "packetCount",
  "packetSpeed",
  "coreHaloRatio",
]

export function envelopeStep(
  current: number,
  target: number,
  deltaSeconds: number,
  timeSeconds: number,
) {
  const safeTime = Math.max(0.001, timeSeconds)
  const coefficient = 1 - Math.exp(-Math.max(0, deltaSeconds) / safeTime)
  return current + (target - current) * coefficient
}

export function smoothstep(edge0: number, edge1: number, value: number) {
  const normalized = Math.max(0, Math.min(1, (value - edge0) / (edge1 - edge0)))
  return normalized * normalized * (3 - 2 * normalized)
}

function valueNoise(time: number) {
  const index = Math.floor(time)
  const fraction = time - index
  const smoothFraction = fraction * fraction * (3 - 2 * fraction)
  const hash = (value: number) => {
    const noise = Math.sin(value * 127.1 + 311.7) * 43758.5453123
    return (noise - Math.floor(noise)) * 2 - 1
  }
  return hash(index) + (hash(index + 1) - hash(index)) * smoothFraction
}

function ambientIdleNoise(time: number) {
  const primary = valueNoise(time / 11.7)
  const secondary = valueNoise(time / 23.9 + 17.3)
  return Math.max(0, Math.min(1, 0.5 + primary * 0.32 + secondary * 0.18))
}

export class VisualEnvelope {
  private smoothedGo: number
  private smoothedAudio = 0
  private smoothedFlowActivity = 0
  private smoothedPeak = 0
  private smoothedPower: number
  private smoothedInteraction: number
  private smoothedTuning: WaveFlowTuning
  private smoothedRotationSpeed: number
  private smoothedOrbFlowSpeed: number
  private elapsedTime = 0
  private flowElapsedTime = 0
  private orbRotationPhase = 0
  private orbFlowPhase = 0

  constructor(
    initialState: VisualState,
    initialTuning: WaveFlowTuning,
    initialInteraction: number,
  ) {
    this.smoothedGo = clampVisualValue(initialState.goAmount)
    this.smoothedPower = initialState.powerOn ? 1 : 0
    this.smoothedInteraction = initialInteraction
    this.smoothedTuning = { ...initialTuning }
    this.smoothedRotationSpeed =
      (0.21 + this.smoothedGo * 0.1) * (0.58 + this.smoothedGo * 0.18) * 1.07
    this.smoothedOrbFlowSpeed =
      (0.16 + this.smoothedGo * 0.12) * (0.58 + this.smoothedGo * 0.18)
  }

  step({
    deltaSeconds,
    state,
    tuning,
    interaction,
    audioLevel,
    audioPeak,
  }: {
    deltaSeconds: number
    state: VisualState
    tuning: WaveFlowTuning
    interaction: number
    audioLevel?: number
    audioPeak?: number
  }): VisualEnvelopeFrame {
    const targetPower = state.powerOn ? 1 : 0
    const targetAudio =
      state.powerOn && !state.muted
        ? clampVisualValue(audioLevel ?? state.audioLevel)
        : 0
    const targetPeak =
      state.powerOn && !state.muted
        ? clampVisualValue(audioPeak ?? state.audioPeak)
        : 0

    this.smoothedGo = envelopeStep(
      this.smoothedGo,
      clampVisualValue(state.goAmount),
      deltaSeconds,
      motionTokens.goSmoothingSeconds,
    )
    this.smoothedAudio = envelopeStep(
      this.smoothedAudio,
      targetAudio,
      deltaSeconds,
      targetAudio > this.smoothedAudio
        ? motionTokens.audioAttackSeconds
        : motionTokens.audioReleaseSeconds,
    )
    this.smoothedFlowActivity = envelopeStep(
      this.smoothedFlowActivity,
      targetAudio,
      deltaSeconds,
      targetAudio > this.smoothedFlowActivity
        ? motionTokens.flowAttackSeconds
        : motionTokens.flowReleaseSeconds,
    )
    this.smoothedPeak = envelopeStep(
      this.smoothedPeak,
      targetPeak,
      deltaSeconds,
      targetPeak > this.smoothedPeak
        ? motionTokens.peakAttackSeconds
        : motionTokens.peakReleaseSeconds,
    )
    this.smoothedPower = envelopeStep(
      this.smoothedPower,
      targetPower,
      deltaSeconds,
      targetPower > this.smoothedPower
        ? motionTokens.powerAttackSeconds
        : motionTokens.powerReleaseSeconds,
    )
    const targetInteraction = clampVisualValue(interaction)
    this.smoothedInteraction = envelopeStep(
      this.smoothedInteraction,
      targetInteraction,
      deltaSeconds,
      targetInteraction > this.smoothedInteraction
        ? motionTokens.interactionAttackSeconds
        : motionTokens.interactionReleaseSeconds,
    )
    for (const key of WAVE_TUNING_KEYS) {
      this.smoothedTuning[key] = envelopeStep(
        this.smoothedTuning[key],
        tuning[key],
        deltaSeconds,
        motionTokens.tuningSmoothingSeconds,
      )
    }

    const motionScale = state.reducedMotion
      ? motionTokens.reducedMotionScale
      : 1
    const reactiveEnergy = smoothstep(0.035, 0.22, this.smoothedAudio)
    const idleFlow = 0.11 + this.smoothedTuning.flowSpeed * 0.05
    const reactiveFlow =
      reactiveEnergy * (0.21 + this.smoothedTuning.flowSpeed * 0.16)
    const idlePhaseScale = 0.58 + this.smoothedGo * 0.18
    const idleRotationSpeed =
      (0.21 + this.smoothedGo * 0.1) * idlePhaseScale * 1.07 * motionScale
    const rotationRatio =
      1
      + this.smoothedFlowActivity * 0.31
      + this.smoothedFlowActivity * this.smoothedFlowActivity * 0.09
    const targetRotationSpeed = idleRotationSpeed * rotationRatio
    const idleOrbFlowSpeed =
      (0.16 + this.smoothedGo * 0.12) * idlePhaseScale * motionScale
    const targetOrbFlowSpeed = idleOrbFlowSpeed * (
      1 + this.smoothedFlowActivity * 0.72 + reactiveEnergy * 0.12
    )
    this.smoothedRotationSpeed = envelopeStep(
      this.smoothedRotationSpeed,
      targetRotationSpeed,
      deltaSeconds,
      targetRotationSpeed > this.smoothedRotationSpeed
        ? motionTokens.rotationAttackSeconds
        : motionTokens.rotationReleaseSeconds,
    )
    this.smoothedOrbFlowSpeed = envelopeStep(
      this.smoothedOrbFlowSpeed,
      targetOrbFlowSpeed,
      deltaSeconds,
      targetOrbFlowSpeed > this.smoothedOrbFlowSpeed
        ? motionTokens.orbFlowAttackSeconds
        : motionTokens.orbFlowReleaseSeconds,
    )

    this.elapsedTime += deltaSeconds * motionScale
    this.orbRotationPhase = (
      this.orbRotationPhase + deltaSeconds * this.smoothedRotationSpeed
    ) % (Math.PI * 2)
    this.orbFlowPhase = (
      this.orbFlowPhase + deltaSeconds * this.smoothedOrbFlowSpeed
    ) % 4096
    this.flowElapsedTime += deltaSeconds * (idleFlow + reactiveFlow) * motionScale

    return {
      goAmount: this.smoothedGo,
      audioLevel: this.smoothedAudio,
      flowActivity: this.smoothedFlowActivity,
      audioPeak: this.smoothedPeak,
      power: this.smoothedPower,
      interaction: this.smoothedInteraction,
      tuning: this.smoothedTuning,
      reactiveEnergy,
      elapsedTime: this.elapsedTime,
      flowElapsedTime: this.flowElapsedTime,
      orbRotationPhase: this.orbRotationPhase,
      orbFlowPhase: this.orbFlowPhase,
      rotationSpeed: this.smoothedRotationSpeed,
      rotationTarget: targetRotationSpeed,
      rotationRatio:
        this.smoothedRotationSpeed / Math.max(0.0001, idleRotationSpeed),
      idleBreath: ambientIdleNoise(this.elapsedTime),
    }
  }
}
