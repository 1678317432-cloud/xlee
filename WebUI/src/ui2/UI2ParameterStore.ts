import type { ModeName } from "../types"
import {
  UI2ParameterSchema,
  type UI2ParameterDefinition,
  type UI2ParameterId,
  type UI2ParameterReading,
} from "./UI2ParameterSchema"

export type UI2NativeChoice = {
  value: number
  normalizedValue: number
  label: string
}

export type UI2NativeParameterMetadata = {
  parameterId: string
  name: string
  type: "boolean" | "choice" | "float" | "integer"
  min: number
  max: number
  interval: number
  skew: number
  defaultValue: number
  defaultNormalizedValue: number
  unit: string
  choiceCount: number
  automatable: boolean
  discrete: boolean
  numSteps: number
}

export type UI2FullSnapshot = {
  schemaVersion: 2
  source: "apvts" | "schema-defaults"
  revision: number
  mode: ModeName
  presetId: string
  values: Record<string, number>
  normalizedValues: Record<string, number>
  texts: Record<string, string>
  metadata: Record<string, UI2NativeParameterMetadata>
  choices: Record<string, UI2NativeChoice[]>
  hostBypassed: boolean
  canUndo: boolean
  canRedo: boolean
  tubeMode: "tubeMic" | "tubeCrush" | "invalid" | "off"
  routingOrder: number[]
}

export type UI2ParameterDeltaBatch = {
  revision: number
  values: Record<string, number>
  normalizedValues: Record<string, number>
  texts: Record<string, string>
  canUndo: boolean
  canRedo: boolean
}

export type UI2StoreSnapshot = {
  revision: number
  source: UI2FullSnapshot["source"]
  mode: ModeName
  presetId: string
  hostBypassed: boolean
  canUndo: boolean
  canRedo: boolean
  tubeMode: UI2FullSnapshot["tubeMode"]
  routingOrder: readonly number[]
}

type PendingEcho = {
  expectedNormalized: number
  revisionFence: number
}

const parameterIds = Object.keys(UI2ParameterSchema) as UI2ParameterId[]
const noop = () => undefined

// Development-browser preview only. Values are exported from the v2.003
// RangedAudioParameter defaults and locked by the Stage 3 contract probe.
// They never participate in writes; controls fail closed without Native.
const v2003PreviewDefaultNormalized: Record<UI2ParameterId, number> = {
  EQ_ENABLE: 1,
  EQ_SMART: 1,
  EQ_FREQUENCY: 0.623457730,
  EQ_GAIN: 0.625,
  EQ1_FREQ: 0.781965494,
  EQ2_FREQ: 0.930922627,
  EQ3_FREQ: 0.811059833,
  EQ4_FREQ: 0.950644493,
  EQ5_FREQ: 0.890454650,
  EQ1_GAIN: 0.591666698,
  EQ2_GAIN: 0.325000018,
  EQ3_GAIN: 0.450000018,
  EQ4_GAIN: 0.675000012,
  EQ5_GAIN: 0.625,
  COMP_ENABLE: 1,
  COMP_SMART: 1,
  COMP_THRESHOLD: 0.5,
  COMP_RATIO: 0.701309621,
  COMP_ATTACK: 0.550595105,
  COMP_RELEASE: 0.576080799,
  COMP_GAIN: 0.4375,
  AIR_EXCITER_ENABLE: 1,
  AIR_FREQ: 0.757495821,
  AIR_MIX: 0.789367795,
  SMART_EQ_MIX: 0.773518324,
  SMART_MIC_LEVEL_PROFILE: 0,
  COLOR_DRIVE: 0.675566614,
  CRUSH_AMOUNT: 0.607097447,
  TUBE_MOD1: 1,
  TUBE_MOD2: 0,
  PARALLEL_COMP_AMOUNT: 0.607097447,
  PARALLEL_COMP_ATTACK: 0.550595105,
  PARALLEL_COMP_RELEASE: 0.576080799,
  WIDENER_AMOUNT: 0.498246431,
  WIDE_RATE: 0.487440705,
  SPACE_AMOUNT: 0,
  SPACE_ROUTING: 0,
  DELAY_AMOUNT: 0,
  DELAY_SMART: 1,
  DELAY_BPM_SYNC: 0,
  DELAY_MODE: 0,
  DELAY_LEFT_MS: 0.396365345,
  DELAY_RIGHT_MS: 0.495318115,
  DELAY_LEFT_DIVISION: 0.166666672,
  DELAY_RIGHT_DIVISION: 0.333333343,
  DELAY_FEEDBACK: 0,
  REVERB_MIX: 0,
  REVERB_SMART: 1,
  REVERB_LENGTH: 0.690721631,
  REVERB_PREDELAY: 0.375,
  REVERB_HIGHCUT: 0.594029129,
  REVERB_LOWCUT: 0.826722980,
  REVERB_DAMP_HIGH: 0.385641515,
  REVERB_DAMP_LOW: 0.869096756,
  ROUTING_ORDER: 0,
  ROUTE_MODULE_0: 0,
  ROUTE_MODULE_1: 0.25,
  ROUTE_MODULE_2: 0.5,
  ROUTE_MODULE_3: 0.75,
  ROUTE_MODULE_4: 1,
  INPUT_GAIN_DB: 0.833333313,
  OUTPUT_GAIN_DB: 0.833333313,
  GLOBAL_INPUT_MUTE: 0,
}

export const UI2ApprovedDuplicateBindings = new Set<UI2ParameterId>([
  "SPACE_AMOUNT",
  "CRUSH_AMOUNT",
])

function clamp01(value: number) {
  return Math.max(0, Math.min(1, Number.isFinite(value) ? value : 0))
}

function fallbackInterval(definition: UI2ParameterDefinition) {
  if (
    definition.type === "boolean"
    || definition.type === "choice"
    || definition.type === "integer"
  )
    return 1
  if (definition.formatter === "amount") return 0.001
  if (definition.formatter === "frequency") return 1
  if (definition.formatter === "milliseconds") return definition.max > 200 ? 1 : 0.1
  if (definition.formatter === "seconds") return 0.01
  if (definition.formatter === "decibel" || definition.formatter === "ratio") return 0.1
  if (definition.formatter === "hertz") return 0.01
  return Math.max((definition.max - definition.min) / 100, Number.EPSILON)
}

function fallbackMetadata(parameterId: UI2ParameterId): UI2NativeParameterMetadata {
  const definition = UI2ParameterSchema[parameterId]
  return {
    parameterId,
    name: definition.labelEn,
    type: definition.type,
    min: definition.min,
    max: definition.max,
    interval: fallbackInterval({ ...definition, parameterId }),
    skew: 1,
    defaultValue: definition.defaultValue,
    defaultNormalizedValue: 0,
    unit: definition.unit,
    choiceCount: definition.choices?.length ?? 0,
    automatable: true,
    discrete: definition.type !== "float",
    numSteps: definition.choices?.length ?? 0,
  }
}

function makeFallbackSnapshot(mode: ModeName): UI2FullSnapshot {
  const values: Record<string, number> = {}
  const normalizedValues: Record<string, number> = {}
  const texts: Record<string, string> = {}
  const metadata: Record<string, UI2NativeParameterMetadata> = {}
  const choices: Record<string, UI2NativeChoice[]> = {}

  parameterIds.forEach((parameterId) => {
    const definition = UI2ParameterSchema[parameterId]
    const parameterMetadata = fallbackMetadata(parameterId)
    const previewNormalized = v2003PreviewDefaultNormalized[parameterId]
    values[parameterId] = definition.defaultValue
    normalizedValues[parameterId] = previewNormalized
    texts[parameterId] = String(definition.defaultValue)
    metadata[parameterId] = {
      ...parameterMetadata,
      defaultNormalizedValue: previewNormalized,
    }
    if (definition.choices)
      choices[parameterId] = definition.choices.map((choice) => ({
        value: choice.value,
        normalizedValue: Number.NaN,
        label: choice.labelEn,
      }))
  })

  return {
    schemaVersion: 2,
    source: "schema-defaults",
    revision: 0,
    mode,
    presetId: "",
    values,
    normalizedValues,
    texts,
    metadata,
    choices,
    hostBypassed: false,
    canUndo: false,
    canRedo: false,
    tubeMode: "tubeMic",
    routingOrder: [0, 1, 2, 3, 4],
  }
}

function sameReading(first: UI2ParameterReading, second: UI2ParameterReading) {
  return Math.abs(first.value - second.value) <= 1e-7
    && Math.abs(first.normalized - second.normalized) <= 1e-7
    && first.nativeText === second.nativeText
}

export class UI2ParameterStore {
  private readonly parameterListeners = new Map<
    UI2ParameterId,
    Set<() => void>
  >()
  private readonly listeners = new Set<() => void>()
  private readonly readings = new Map<UI2ParameterId, UI2ParameterReading>()
  private readonly metadata = new Map<
    UI2ParameterId,
    UI2NativeParameterMetadata
  >()
  private choices: Record<string, UI2NativeChoice[]> = {}
  private heldParameters = new Set<UI2ParameterId>()
  private pendingEchoes = new Map<UI2ParameterId, PendingEcho>()
  private lastAppliedRevisions = new Map<UI2ParameterId, number>()
  private snapshot: UI2StoreSnapshot

  constructor(mode: ModeName = "streamer") {
    const fallback = makeFallbackSnapshot(mode)
    parameterIds.forEach((parameterId) => {
      this.readings.set(parameterId, {
        value: fallback.values[parameterId],
        normalized: fallback.normalizedValues[parameterId],
        nativeText: fallback.texts[parameterId],
      })
      this.metadata.set(parameterId, fallback.metadata[parameterId])
      this.lastAppliedRevisions.set(parameterId, fallback.revision)
    })
    this.choices = fallback.choices
    this.snapshot = {
      revision: fallback.revision,
      source: fallback.source,
      mode: fallback.mode,
      presetId: fallback.presetId,
      hostBypassed: fallback.hostBypassed,
      canUndo: fallback.canUndo,
      canRedo: fallback.canRedo,
      tubeMode: fallback.tubeMode,
      routingOrder: fallback.routingOrder,
    }
  }

  getSnapshot = () => this.snapshot

  subscribe = (listener: () => void) => {
    this.listeners.add(listener)
    return () => this.listeners.delete(listener)
  }

  subscribeParameter(parameterId: UI2ParameterId, listener: () => void) {
    const listeners = this.parameterListeners.get(parameterId) ?? new Set()
    listeners.add(listener)
    this.parameterListeners.set(parameterId, listeners)
    return () => {
      listeners.delete(listener)
      if (listeners.size === 0) this.parameterListeners.delete(parameterId)
    }
  }

  getReading(parameterId: UI2ParameterId) {
    return this.readings.get(parameterId) ?? {
      value: UI2ParameterSchema[parameterId].defaultValue,
      normalized: 0,
      nativeText: "",
    }
  }

  getPlainValue(parameterId: UI2ParameterId) {
    return this.getReading(parameterId).value
  }

  getNormalizedValue(parameterId: UI2ParameterId) {
    return this.getReading(parameterId).normalized
  }

  getInteractionNormalizedValue(parameterId: UI2ParameterId) {
    return this.pendingEchoes.get(parameterId)?.expectedNormalized
      ?? this.getNormalizedValue(parameterId)
  }

  getMetadata(parameterId: UI2ParameterId) {
    return this.metadata.get(parameterId) ?? fallbackMetadata(parameterId)
  }

  getChoices(parameterId: UI2ParameterId) {
    return this.choices[parameterId] ?? []
  }

  beginLocalGesture(parameterId: UI2ParameterId) {
    this.heldParameters.add(parameterId)
    this.pendingEchoes.delete(parameterId)
  }

  endLocalGesture(
    parameterId: UI2ParameterId,
    expectedNormalized: number,
    revisionFence: number,
  ) {
    const safeExpected = clamp01(expectedNormalized)
    const safeFence = Number.isFinite(revisionFence)
      ? Math.max(0, Math.floor(revisionFence))
      : this.snapshot.revision
    const current = this.getNormalizedValue(parameterId)
    if (
      (this.lastAppliedRevisions.get(parameterId) ?? 0) > safeFence
      || Math.abs(current - safeExpected) <= 1e-6
    ) {
      this.releaseLocalGesture(parameterId)
      return
    }
    this.pendingEchoes.set(parameterId, {
      expectedNormalized: safeExpected,
      revisionFence: safeFence,
    })
  }

  releaseLocalGesture(parameterId: UI2ParameterId) {
    const wasHeld = this.heldParameters.delete(parameterId)
    this.pendingEchoes.delete(parameterId)
    if (wasHeld) this.notifyParameter(parameterId)
  }

  applyFullSnapshot(snapshot: UI2FullSnapshot) {
    if (
      snapshot.revision < this.snapshot.revision
      || (snapshot.revision === this.snapshot.revision
        && this.snapshot.source === "apvts")
    )
      return false

    if (snapshot.source === "apvts") {
      const complete = parameterIds.every((parameterId) =>
        Number.isFinite(snapshot.values[parameterId])
        && Number.isFinite(snapshot.normalizedValues[parameterId])
        && Boolean(snapshot.metadata[parameterId]),
      )
      if (!complete) return false
    }

    const changed: UI2ParameterId[] = []
    parameterIds.forEach((parameterId) => {
      const nativeMetadata = snapshot.metadata[parameterId]
      if (nativeMetadata) this.metadata.set(parameterId, nativeMetadata)
      const current = this.getReading(parameterId)
      const value = Number.isFinite(snapshot.values[parameterId])
        ? snapshot.values[parameterId]
        : current.value
      const normalized = Number.isFinite(snapshot.normalizedValues[parameterId])
        ? clamp01(snapshot.normalizedValues[parameterId])
        : current.normalized
      const nativeText = typeof snapshot.texts[parameterId] === "string"
        ? snapshot.texts[parameterId]
        : current.nativeText
      const next = { value, normalized, nativeText }
      if (!sameReading(current, next)) {
        this.readings.set(parameterId, next)
        changed.push(parameterId)
      }
      this.lastAppliedRevisions.set(parameterId, snapshot.revision)
    })

    this.choices = { ...this.choices, ...snapshot.choices }
    this.heldParameters.clear()
    this.pendingEchoes.clear()
    this.snapshot = {
      revision: snapshot.revision,
      source: snapshot.source,
      mode: snapshot.mode,
      presetId: snapshot.presetId,
      hostBypassed: snapshot.hostBypassed,
      canUndo: snapshot.canUndo,
      canRedo: snapshot.canRedo,
      tubeMode: snapshot.tubeMode,
      routingOrder: [...snapshot.routingOrder],
    }
    changed.forEach((parameterId) => this.notifyParameter(parameterId))
    this.notifyStore()
    return true
  }

  applyDeltaBatch(batch: UI2ParameterDeltaBatch) {
    if (batch.revision <= this.snapshot.revision) return false

    const changed: UI2ParameterId[] = []
    Object.entries(batch.values).forEach(([rawParameterId, rawValue]) => {
      if (!(rawParameterId in UI2ParameterSchema) || !Number.isFinite(rawValue))
        return
      const parameterId = rawParameterId as UI2ParameterId
      const current = this.getReading(parameterId)
      const normalizedValue = batch.normalizedValues[parameterId]
      if (!Number.isFinite(normalizedValue)) return
      const normalized = clamp01(normalizedValue)
      const nativeText = typeof batch.texts[parameterId] === "string"
        ? batch.texts[parameterId]
        : current.nativeText
      const next = { value: rawValue, normalized, nativeText }
      if (!sameReading(current, next)) {
        this.readings.set(parameterId, next)
        changed.push(parameterId)
      }
      this.lastAppliedRevisions.set(parameterId, batch.revision)

      const pendingEcho = this.pendingEchoes.get(parameterId)
      if (
        pendingEcho !== undefined
        && batch.revision > pendingEcho.revisionFence
      ) {
        // The first post-end value is authoritative: either the matching final
        // echo or a newer host-automation override.
        this.heldParameters.delete(parameterId)
        this.pendingEchoes.delete(parameterId)
      }
    })

    const tubeMic = this.getPlainValue("TUBE_MOD1") >= 0.5
    const tubeCrush = this.getPlainValue("TUBE_MOD2") >= 0.5
    const tubeMode = tubeMic === tubeCrush
      ? tubeMic ? "invalid" : "off"
      : tubeMic ? "tubeMic" : "tubeCrush"
    const routingOrder = [
      "ROUTE_MODULE_0",
      "ROUTE_MODULE_1",
      "ROUTE_MODULE_2",
      "ROUTE_MODULE_3",
      "ROUTE_MODULE_4",
    ].map((parameterId) =>
      Math.round(this.getPlainValue(parameterId as UI2ParameterId)),
    )

    this.snapshot = {
      ...this.snapshot,
      revision: batch.revision,
      source: "apvts",
      canUndo: batch.canUndo,
      canRedo: batch.canRedo,
      tubeMode,
      routingOrder,
    }
    changed.forEach((parameterId) => {
      if (!this.heldParameters.has(parameterId))
        this.notifyParameter(parameterId)
    })
    this.notifyStore()
    return true
  }

  private notifyParameter(parameterId: UI2ParameterId) {
    this.parameterListeners.get(parameterId)?.forEach((listener) => listener())
  }

  private notifyStore() {
    this.listeners.forEach((listener) => listener())
  }
}

export function isUI2ParameterId(value: string): value is UI2ParameterId {
  return value in UI2ParameterSchema
}

export const UI2ParameterStoreNoopSubscription = noop
