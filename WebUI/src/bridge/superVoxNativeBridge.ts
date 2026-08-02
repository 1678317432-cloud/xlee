import type {
  LanguageName,
  ModeName,
  PresetOption,
  ProcessingModeName,
} from "../types"
import type {
  UI2FullSnapshot,
  UI2ParameterDeltaBatch,
} from "../ui2/UI2ParameterStore"
import { stabilityTelemetry } from "../stability/StabilityTelemetry"
import { diagnosticFeatures } from "../stability/DiagnosticFeatureSet"
import {
  sharedMotionClock,
  VisualFramePhase,
} from "../visual-engine/Motion/MotionClock"

type JuceBackend = {
  addEventListener: (eventId: string, listener: (payload: unknown) => void) => number
  removeEventListener: (eventId: string, listenerId: number) => void
  emitEvent: (eventId: string, payload: unknown) => void
}

type JuceWindow = Window & {
  __JUCE__?: {
    backend: JuceBackend
    initialisationData: {
      __juce__functions?: string[]
      __juce__registeredGlobalEventIds?: string[]
      supervoxParameterStreamVersion?: Array<number | string>
    }
  }
}

export type NativeParameterState = {
  goAmount: number
  inputTrim: number
  outputTrim: number
  spaceAmount: number
  muted: boolean
  language: LanguageName
  processingMode: ProcessingModeName
}

export type NativeMeterState = {
  inputRms: number
  inputPeak: number
  outputRms: number
  outputPeak: number
  inputRmsDb: number
  inputPeakDb: number
  outputRmsDb: number
  outputPeakDb: number
  audioLevel: number
  audioPeak: number
}

export type NativeTempoState = {
  bpm: number
  source: "host" | "tap" | "fallback"
  hostTempoValid: boolean
  tapEnabled: boolean
  revision: number
}

export type NativePresetActionResult = {
  supported: boolean
  success: boolean
  reason?: string
  message?: string
  canOverwrite?: boolean
  savedName?: string
  presetId?: string
  canUndo?: boolean
  canRedo?: boolean
}

export type NativeUiState = {
  mode: ModeName
  theme: "blue" | "gold"
  selectedPresetId: string
  presets: Record<ModeName, PresetOption[]>
  parameters: NativeParameterState
  parameterDefaults: {
    goAmount: number
    spaceAmount: number
  }
  powerOn: boolean
  powerSupported: boolean
  canUndo: boolean
  canRedo: boolean
  edition: "lite" | "standard" | "pro"
  revision: number
  ui2Snapshot?: UI2FullSnapshot
}

export type PresetUiSnapshot = {
  presetId: string
  mode: ModeName
  theme: "blue" | "gold"
  goAmount: number
  inputTrim: number
  outputTrim: number
  muted: boolean
  space: number
  processingMode: ProcessingModeName
  edition: "lite" | "standard" | "pro"
  locale: LanguageName
  canUndo: boolean
  canRedo: boolean
  revision: number
  ui2Snapshot?: UI2FullSnapshot
}

export type NativePresetApplyResult = {
  success: boolean
  snapshot?: PresetUiSnapshot
  presetLoadMs: number
  bridgeMessageCount: number
}

export type UI2GesturePayload = {
  parameterId: string
  gestureId: string
}

export type UI2ParameterUpdatePayload = UI2GesturePayload & {
  normalizedValue: number
  sequence: number
}

export type UI2ParameterStepPayload = UI2GesturePayload & {
  stepOffset: number
  sequence: number
}

export type UI2NativeResult = {
  success: boolean
  reason?: string
  value?: number
  normalizedValue?: number
  text?: string
  canUndo?: boolean
  canRedo?: boolean
  revision?: number
}

export type NativeRuntimeProvenance = {
  sourceCommit: string
  webUiBuildId: string
  embeddedArchiveHash: string
  embeddedArchiveHashShort: string
  buildType: string
  parameterContractVersion: string
}

export type NativeEditorResizeRequest = {
  phase: "begin" | "update" | "end"
  width?: number
  height?: number
}

export type NativeEditorResizeResult = {
  supported: boolean
  success: boolean
  width: number
  height: number
  minWidth: number
  minHeight: number
  maxWidth: number
  maxHeight: number
}

type NativeAction =
  | "power"
  | "undo"
  | "redo"
  | "navigate-next"
  | "learn-more"
  | "save-user-preset"
  | "open-preset-folder"
  | "diagnostic"

const nativeWindow = window as JuceWindow
type NativePriority = 0 | 1 | 2
type PendingNativeCall = {
  resolve: (value: unknown) => void
  startedAt: number
  name: string
  priority: NativePriority
}

type QueuedNativeCall = {
  name: string
  params: unknown[]
  priority: NativePriority
  key: string
  legacyLifecycleGeneration: number | null
  enqueuedAt: number
  resolve: Array<(value: unknown) => void>
}

const NATIVE_CALL_TIMEOUT_MS = 8000
const MAX_NONCRITICAL_PENDING_CALLS = 128
let promiseId = 0
const pending = new Map<number, PendingNativeCall>()
const criticalNativeQueue: QueuedNativeCall[] = []
const latestIntermediateNativeCalls = new Map<string, QueuedNativeCall>()
const latestTelemetryNativeCalls = new Map<string, QueuedNativeCall>()
let cancelNativeDispatchFrame: (() => void) | null = null
let completionListenerId: number | null = null
let completionListenerBackend: JuceBackend | null = null
let pendingSweepTimer = 0
type LegacyParameterWrite = {
  latestValue: number
  requiredGestureId: string | null
  version: number
  sentVersion: number
  scheduledCancel: (() => void) | null
  inFlight: Promise<boolean | undefined> | null
  lastResult: boolean | undefined
}
const legacyParameterWrites = new Map<string, LegacyParameterWrite>()
type LegacyStreamGesture = {
  latestValue: number | null
  lifecycleGeneration: number
  sequence: number
  ready: boolean
  closing: boolean
  beginPromise: Promise<boolean | undefined>
  endPromise: Promise<boolean> | null
}
const legacyStreamGestures = new Map<string, LegacyStreamGesture>()
let legacyGestureLifecycleGeneration = 0

function isDocumentHidden() {
  return document.visibilityState === "hidden"
}

function backend() {
  return nativeWindow.__JUCE__?.backend
}

function hasNativeFunction(name: string) {
  return nativeWindow.__JUCE__?.initialisationData.__juce__functions?.includes(name) ?? false
}

function hasNativeEventListener(name: string) {
  return nativeWindow.__JUCE__?.initialisationData
    .__juce__registeredGlobalEventIds?.includes(name) ?? false
}

function parameterStreamVersion() {
  const value = nativeWindow.__JUCE__?.initialisationData
    .supervoxParameterStreamVersion?.[0]
  const parsed = Number(value)
  return Number.isFinite(parsed) ? parsed : 0
}

function ui1ParameterStreamAvailable() {
  return Boolean(
    backend()
    && hasNativeEventListener("ui1ParameterGestureStream")
    && parameterStreamVersion() >= 1,
  )
}

function ui2ParameterStreamAvailable() {
  return Boolean(
    backend()
    && hasNativeEventListener("ui2ParameterGestureStream")
    && parameterStreamVersion() >= 1,
  )
}

function ensureCompletionListener() {
  const currentBackend = backend()
  if (!currentBackend) return
  if (
    completionListenerBackend === currentBackend
    && completionListenerId !== null
  )
    return

  if (completionListenerBackend && completionListenerId !== null)
    completionListenerBackend.removeEventListener(
      "__juce__complete",
      completionListenerId,
    )

  completionListenerId = currentBackend.addEventListener(
    "__juce__complete",
    (payload) => {
    const result = payload as { promiseId?: number; result?: unknown }
    if (typeof result.promiseId !== "number") return
    const completion = pending.get(result.promiseId)
    if (!completion) return
    pending.delete(result.promiseId)
    stabilityTelemetry.recordBridgeComplete(
      "js-to-native",
      completion.name,
      performance.now() - completion.startedAt,
    )
    completion.resolve(result.result)
    },
  )
  completionListenerBackend = currentBackend
}

function nativePriority(name: string, params: readonly unknown[]): NativePriority {
  if (name === "supervoxAction" && params[0] === "diagnostic") return 2
  if (name === "supervoxResizeEditor") {
    const request = params[0]
    return request && typeof request === "object"
      && (request as { phase?: unknown }).phase === "update"
      ? 1
      : 0
  }
  if (
    name === "ui2EndGesture"
    || name === "ui2BeginGesture"
    || name === "ui2DelayTap"
    || name === "ui2SetRoutingPermutation"
    || name === "ui2SetTubeMode"
    || name === "supervoxEndGesture"
    || name === "supervoxBeginGesture"
    || name === "supervoxSelectPreset"
    || name === "supervoxSwitchMode"
    || name === "supervoxAction"
  )
    return 0
  if (
    name === "ui2SetParameterNormalized"
    || name === "ui2StepParameter"
    || name === "supervoxSetParameter"
  )
    return 1
  return 0
}

function isLegacyGestureNativeCall(name: string) {
  return name === "supervoxBeginGesture"
    || name === "supervoxEndGesture"
    || name === "supervoxSetParameter"
}

function completePendingCall(
  resultId: number,
  value: unknown,
  dropped: boolean,
) {
  const completion = pending.get(resultId)
  if (!completion) return
  pending.delete(resultId)
  stabilityTelemetry.recordBridgeComplete(
    "js-to-native",
    completion.name,
    performance.now() - completion.startedAt,
  )
  if (dropped)
    stabilityTelemetry.recordBridgeDrop("js-to-native", completion.name)
  completion.resolve(value)
}

function schedulePendingSweep() {
  if (pendingSweepTimer || pending.size === 0) return
  pendingSweepTimer = window.setTimeout(() => {
    pendingSweepTimer = 0
    const now = performance.now()
    for (const [resultId, completion] of pending) {
      if (now - completion.startedAt >= NATIVE_CALL_TIMEOUT_MS)
        completePendingCall(resultId, undefined, true)
    }
    if (pending.size > 0) schedulePendingSweep()
  }, NATIVE_CALL_TIMEOUT_MS)
}

function makeRoomForNativeCall(priority: NativePriority) {
  if (pending.size < MAX_NONCRITICAL_PENDING_CALLS) return true
  const evictable = [...pending.entries()]
    .filter(([, call]) => call.priority > priority)
    .sort((first, second) => first[1].startedAt - second[1].startedAt)[0]
  if (evictable) {
    completePendingCall(evictable[0], undefined, true)
    return true
  }
  return priority === 0
}

function nativeCallKey(name: string, params: readonly unknown[]) {
  const first = params[0]
  if (typeof first === "string") return `${name}:${first}`
  if (first && typeof first === "object") {
    const parameterId = (first as { parameterId?: unknown }).parameterId
    if (typeof parameterId === "string") return `${name}:${parameterId}`
  }
  return name
}

function dropQueuedCall(call: QueuedNativeCall) {
  stabilityTelemetry.recordBridgeComplete(
    "js-to-native",
    call.name,
    performance.now() - call.enqueuedAt,
  )
  stabilityTelemetry.recordBridgeDrop("js-to-native", call.name)
  for (const resolve of call.resolve) resolve(undefined)
}

function dispatchNativeCall(call: QueuedNativeCall) {
  const currentBackend = backend()
  if (
    (call.legacyLifecycleGeneration !== null
      && call.legacyLifecycleGeneration !== legacyGestureLifecycleGeneration)
    ||
    !currentBackend
    || !hasNativeFunction(call.name)
    || !makeRoomForNativeCall(call.priority)
  ) {
    dropQueuedCall(call)
    return
  }

  ensureCompletionListener()
  const resultId = promiseId++
  pending.set(resultId, {
    resolve: (value) => {
      for (const resolve of call.resolve) resolve(value)
    },
    startedAt: call.enqueuedAt,
    name: call.name,
    priority: call.priority,
  })
  try {
    currentBackend.emitEvent("__juce__invoke", {
      name: call.name,
      params: call.params,
      resultId,
    })
  }
  catch {
    completePendingCall(resultId, undefined, true)
  }
  schedulePendingSweep()
}

function hasQueuedNativeCalls() {
  return criticalNativeQueue.length > 0
    || latestIntermediateNativeCalls.size > 0
    || latestTelemetryNativeCalls.size > 0
}

function scheduleNativeDispatch() {
  if (cancelNativeDispatchFrame || !hasQueuedNativeCalls()) return
  cancelNativeDispatchFrame = sharedMotionClock.scheduleOnce(
    VisualFramePhase.Bridge,
    "native-bridge-dispatch",
    () => {
      cancelNativeDispatchFrame = null

      for (const call of criticalNativeQueue.splice(0))
        dispatchNativeCall(call)

      const intermediate = latestIntermediateNativeCalls.entries().next().value
      if (intermediate) {
        latestIntermediateNativeCalls.delete(intermediate[0])
        dispatchNativeCall(intermediate[1])
      }

      const telemetry = latestTelemetryNativeCalls.entries().next().value
      if (telemetry) {
        latestTelemetryNativeCalls.delete(telemetry[0])
        dispatchNativeCall(telemetry[1])
      }

      scheduleNativeDispatch()
    },
  )
}

function enqueueNativeCall<T>(name: string, params: unknown[]) {
  const priority = nativePriority(name, params)
  const key = nativeCallKey(name, params)
  const lifecycleGeneration = isLegacyGestureNativeCall(name)
    ? legacyGestureLifecycleGeneration
    : null
  return new Promise<T | undefined>((resolve) => {
    const queue = priority === 1
      ? latestIntermediateNativeCalls
      : latestTelemetryNativeCalls
    let existing = priority === 0 ? undefined : queue.get(key)
    if (
      existing
      && existing.legacyLifecycleGeneration !== lifecycleGeneration
    ) {
      queue.delete(key)
      dropQueuedCall(existing)
      existing = undefined
    }
    if (existing) {
      existing.params = params
      existing.resolve.push((value) => resolve(value as T | undefined))
      stabilityTelemetry.recordBridgeMerge("js-to-native", name)
    }
    else {
      const call: QueuedNativeCall = {
        name,
        params,
        priority,
        key,
        legacyLifecycleGeneration: lifecycleGeneration,
        enqueuedAt: performance.now(),
        resolve: [(value) => resolve(value as T | undefined)],
      }
      stabilityTelemetry.recordBridgeStart("js-to-native", name)
      if (priority === 0) criticalNativeQueue.push(call)
      else queue.set(key, call)
    }
    scheduleNativeDispatch()
  })
}

function cancelPendingNativeCalls() {
  cancelNativeDispatchFrame?.()
  cancelNativeDispatchFrame = null
  for (const call of criticalNativeQueue.splice(0)) dropQueuedCall(call)
  for (const call of latestIntermediateNativeCalls.values()) dropQueuedCall(call)
  for (const call of latestTelemetryNativeCalls.values()) dropQueuedCall(call)
  latestIntermediateNativeCalls.clear()
  latestTelemetryNativeCalls.clear()
  if (pendingSweepTimer) {
    window.clearTimeout(pendingSweepTimer)
    pendingSweepTimer = 0
  }
  for (const resultId of [...pending.keys()])
    completePendingCall(resultId, undefined, true)
  if (completionListenerBackend && completionListenerId !== null) {
    completionListenerBackend.removeEventListener(
      "__juce__complete",
      completionListenerId,
    )
  }
  completionListenerBackend = null
  completionListenerId = null
  for (const write of legacyParameterWrites.values())
    write.scheduledCancel?.()
  legacyParameterWrites.clear()
}

function invokeNative<T>(name: string, ...params: unknown[]): Promise<T | undefined> {
  if (!backend() || !hasNativeFunction(name)) return Promise.resolve(undefined)
  return enqueueNativeCall<T>(name, params)
}

function subscribe<T>(eventId: string, listener: (payload: T) => void) {
  const currentBackend = backend()
  if (!currentBackend) return () => undefined

  const listenerId = currentBackend.addEventListener(
    eventId,
    (payload) => listener(payload as T),
  )
  return () => currentBackend.removeEventListener(eventId, listenerId)
}

class NativeEventChannel<T> {
  private readonly listeners = new Set<(payload: T) => void>()
  private nativeUnsubscribe: (() => void) | null = null
  private cancelDelivery: (() => void) | null = null
  private pendingPayload: T | null = null
  private pendingStartedAt = 0

  constructor(
    private readonly eventId: string,
    private readonly phase: VisualFramePhase,
    private readonly merge: (previous: T, next: T) => T,
  ) {}

  subscribe(listener: (payload: T) => void) {
    this.listeners.add(listener)
    if (!this.nativeUnsubscribe)
      this.nativeUnsubscribe = subscribe<T>(this.eventId, this.receive)
    return () => {
      this.listeners.delete(listener)
      if (this.listeners.size === 0) this.stop()
    }
  }

  clearPending() {
    this.cancelDelivery?.()
    this.cancelDelivery = null
    if (this.pendingPayload !== null) {
      stabilityTelemetry.recordBridgeDrop("native-to-js", this.eventId)
      stabilityTelemetry.recordBridgeComplete(
        "native-to-js",
        this.eventId,
        performance.now() - this.pendingStartedAt,
      )
    }
    this.pendingPayload = null
  }

  private readonly receive = (payload: T) => {
    const now = performance.now()
    stabilityTelemetry.recordBridgeStart("native-to-js", this.eventId)
    if (this.pendingPayload !== null) {
      this.pendingPayload = this.merge(this.pendingPayload, payload)
      stabilityTelemetry.recordBridgeMerge("native-to-js", this.eventId)
      stabilityTelemetry.recordBridgeComplete(
        "native-to-js",
        this.eventId,
        now - this.pendingStartedAt,
      )
      this.pendingStartedAt = now
    }
    else {
      this.pendingPayload = payload
      this.pendingStartedAt = now
    }

    if (this.cancelDelivery) return
    this.cancelDelivery = sharedMotionClock.scheduleOnce(
      this.phase,
      `native-event:${this.eventId}`,
      () => {
        this.cancelDelivery = null
        const latest = this.pendingPayload
        const startedAt = this.pendingStartedAt
        this.pendingPayload = null
        if (latest === null) return
        for (const target of [...this.listeners]) target(latest)
        stabilityTelemetry.recordBridgeComplete(
          "native-to-js",
          this.eventId,
          performance.now() - startedAt,
        )
      },
    )
  }

  private stop() {
    this.nativeUnsubscribe?.()
    this.nativeUnsubscribe = null
    this.clearPending()
  }
}

function mergeUI2DeltaBatch(
  previous: UI2ParameterDeltaBatch,
  next: UI2ParameterDeltaBatch,
): UI2ParameterDeltaBatch {
  if (next.revision < previous.revision) return previous
  return {
    revision: next.revision,
    values: { ...previous.values, ...next.values },
    normalizedValues: {
      ...previous.normalizedValues,
      ...next.normalizedValues,
    },
    texts: { ...previous.texts, ...next.texts },
    canUndo: next.canUndo,
    canRedo: next.canRedo,
  }
}

const stateEventChannel = new NativeEventChannel<NativeUiState>(
  "supervox-state",
  VisualFramePhase.Bridge,
  (_previous, next) => next,
)
const meterEventChannel = new NativeEventChannel<NativeMeterState>(
  "supervox-meters",
  VisualFramePhase.Meter,
  (_previous, next) => next,
)
const ui2DeltaEventChannel = new NativeEventChannel<UI2ParameterDeltaBatch>(
  "ui2ParameterDeltaBatch",
  VisualFramePhase.Bridge,
  mergeUI2DeltaBatch,
)
const ui2TempoEventChannel = new NativeEventChannel<NativeTempoState>(
  "ui2TempoState",
  VisualFramePhase.Bridge,
  (previous, next) => next.revision >= previous.revision ? next : previous,
)

function getLegacyParameterWrite(parameterId: string) {
  let write = legacyParameterWrites.get(parameterId)
  if (!write) {
    write = {
      latestValue: 0,
      requiredGestureId: null,
      version: 0,
      sentVersion: 0,
      scheduledCancel: null,
      inFlight: null,
      lastResult: undefined,
    }
    legacyParameterWrites.set(parameterId, write)
  }
  return write
}

async function pumpLegacyParameterWrite(
  parameterId: string,
  write: LegacyParameterWrite,
) {
  if (write.inFlight) return write.inFlight
  const targetVersion = write.version
  const targetValue = write.latestValue
  const requiredGestureId = write.requiredGestureId
  write.inFlight = requiredGestureId
    ? invokeNative<boolean>(
        "supervoxSetParameter",
        parameterId,
        targetValue,
        requiredGestureId,
      )
    : invokeNative<boolean>(
        "supervoxSetParameter",
        parameterId,
        targetValue,
      )
  const result = await write.inFlight
  write.inFlight = null
  write.sentVersion = targetVersion
  write.lastResult = result
  if (write.version !== targetVersion)
    scheduleLegacyParameterWrite(parameterId, write)
  return result
}

function scheduleLegacyParameterWrite(
  parameterId: string,
  write: LegacyParameterWrite,
) {
  if (write.scheduledCancel || write.inFlight) return
  let unsubscribe: () => void = () => undefined
  unsubscribe = sharedMotionClock.subscribe(
    () => {
      unsubscribe()
      if (write.scheduledCancel === unsubscribe)
        write.scheduledCancel = null
      void pumpLegacyParameterWrite(parameterId, write)
    },
    VisualFramePhase.Pointer,
  )
  write.scheduledCancel = unsubscribe
}

function queueLegacyParameterWrite(
  parameterId: string,
  normalizedValue: number,
  requiredGestureId: string | null = null,
) {
  const write = getLegacyParameterWrite(parameterId)
  const value = Math.max(0, Math.min(1, normalizedValue))
  if (write.version > write.sentVersion)
    stabilityTelemetry.recordBridgeMerge(
      "js-to-native",
      "supervoxSetParameter",
    )
  write.latestValue = value
  write.requiredGestureId = requiredGestureId
  write.version += 1
  scheduleLegacyParameterWrite(parameterId, write)
}

function emitLegacyParameterGestureStream(
  parameterId: string,
  gesture: LegacyStreamGesture,
) {
  const currentBackend = backend()
  if (!currentBackend || gesture.latestValue === null) return false

  const message = "ui1ParameterGestureStream"
  const startedAt = performance.now()
  stabilityTelemetry.recordBridgeStart("js-to-native", message)
  try {
    gesture.sequence += 1
    currentBackend.emitEvent(message, {
      parameterId,
      normalizedValue: gesture.latestValue,
      sequence: gesture.sequence,
    })
    stabilityTelemetry.recordBridgeComplete(
      "js-to-native",
      message,
      performance.now() - startedAt,
    )
    return true
  }
  catch {
    stabilityTelemetry.recordBridgeComplete(
      "js-to-native",
      message,
      performance.now() - startedAt,
    )
    stabilityTelemetry.recordBridgeDrop("js-to-native", message)
    return false
  }
}

function startLegacyStreamGesture(
  parameterId: string,
  previousEnd?: Promise<boolean>,
) {
  const lifecycleGeneration = legacyGestureLifecycleGeneration
  const beginPromise = (async () => {
    if (previousEnd) {
      const ended = await previousEnd.catch(() => false)
      if (ended !== true) return false
    }
    if (
      lifecycleGeneration !== legacyGestureLifecycleGeneration
      || isDocumentHidden()
    )
      return false
    return invokeNative<boolean>("supervoxBeginGesture", parameterId)
  })()
  const gesture: LegacyStreamGesture = {
    latestValue: null,
    lifecycleGeneration,
    sequence: 0,
    ready: false,
    closing: false,
    beginPromise,
    endPromise: null,
  }
  legacyStreamGestures.set(parameterId, gesture)
  void beginPromise.then((success) => {
    if (legacyStreamGestures.get(parameterId) !== gesture) return
    gesture.ready = success === true
    if (
      gesture.ready
      && !gesture.closing
      && gesture.latestValue !== null
      && !emitLegacyParameterGestureStream(parameterId, gesture)
    )
      queueLegacyParameterWrite(
        parameterId,
        gesture.latestValue,
        `ui1:${parameterId}`,
      )
  })
  return gesture
}

async function flushLegacyParameterWrite(parameterId: string) {
  const write = legacyParameterWrites.get(parameterId)
  if (!write) return undefined
  if (write.scheduledCancel) {
    write.scheduledCancel()
    write.scheduledCancel = null
  }
  while (write.inFlight || write.sentVersion !== write.version) {
    if (write.inFlight)
      await write.inFlight
    else
      await pumpLegacyParameterWrite(parameterId, write)
  }
  return write.lastResult
}

function invalidateLegacyGestureLifecycle() {
  legacyGestureLifecycleGeneration += 1
  for (const write of legacyParameterWrites.values())
    write.scheduledCancel?.()
  legacyParameterWrites.clear()
  legacyStreamGestures.clear()
}

document.addEventListener("visibilitychange", () => {
  if (isDocumentHidden()) invalidateLegacyGestureLifecycle()
})

window.addEventListener("pagehide", () => {
  invalidateLegacyGestureLifecycle()
  cancelPendingNativeCalls()
  stateEventChannel.clearPending()
  meterEventChannel.clearPending()
  ui2DeltaEventChannel.clearPending()
  ui2TempoEventChannel.clearPending()
})

export const superVoxNativeBridge = {
  get isAvailable() {
    return Boolean(backend() && hasNativeFunction("supervoxReady"))
  },

  get isUI2Available() {
    return Boolean(
      backend()
      && hasNativeFunction("ui2RequestSnapshot")
      && hasNativeFunction("ui2RequestTempoState")
      && hasNativeFunction("ui2DelayTap")
      && hasNativeFunction("ui2BeginGesture")
      && hasNativeFunction("ui2SetParameterNormalized")
      && hasNativeFunction("ui2StepParameter")
      && hasNativeFunction("ui2EndGesture")
      && hasNativeFunction("ui2SetTubeMode")
      && hasNativeFunction("ui2SetRoutingPermutation"),
    )
  },

  get isUI2ParameterStreamAvailable() {
    return ui2ParameterStreamAvailable()
  },

  get isUI1ParameterStreamAvailable() {
    return ui1ParameterStreamAvailable()
  },

  ready() {
    return invokeNative<NativeUiState>("supervoxReady")
  },

  runtimeProvenance() {
    return invokeNative<NativeRuntimeProvenance>("supervoxRuntimeProvenance")
  },

  get isEditorResizeAvailable() {
    return Boolean(backend() && hasNativeFunction("supervoxResizeEditor"))
  },

  resizeEditor(request: NativeEditorResizeRequest) {
    return invokeNative<NativeEditorResizeResult>("supervoxResizeEditor", request)
  },

  subscribeState(listener: (state: NativeUiState) => void) {
    return stateEventChannel.subscribe((state) => {
      if (diagnosticFeatures.nativeEchoEnabled) listener(state)
    })
  },

  subscribeMeters(listener: (meters: NativeMeterState) => void) {
    return meterEventChannel.subscribe(listener)
  },

  subscribeUI2ParameterDeltas(
    listener: (batch: UI2ParameterDeltaBatch) => void,
  ) {
    return ui2DeltaEventChannel.subscribe((batch) => {
      if (diagnosticFeatures.nativeEchoEnabled) listener(batch)
    })
  },

  requestUI2Snapshot() {
    return invokeNative<UI2FullSnapshot>("ui2RequestSnapshot")
  },

  requestUI2TempoState() {
    return invokeNative<NativeTempoState>("ui2RequestTempoState")
  },

  delayTap(sequence: number) {
    return invokeNative<NativeTempoState>("ui2DelayTap", { sequence })
  },

  subscribeUI2TempoState(listener: (state: NativeTempoState) => void) {
    return ui2TempoEventChannel.subscribe(listener)
  },

  beginUI2Gesture(payload: UI2GesturePayload) {
    return invokeNative<UI2NativeResult>("ui2BeginGesture", payload)
  },

  setUI2ParameterNormalized(payload: UI2ParameterUpdatePayload) {
    return invokeNative<UI2NativeResult>(
      "ui2SetParameterNormalized",
      {
        ...payload,
        normalizedValue: Math.max(0, Math.min(1, payload.normalizedValue)),
      },
    )
  },

  streamUI2ParameterNormalized(payload: UI2ParameterUpdatePayload) {
    const currentBackend = backend()
    if (!currentBackend || !ui2ParameterStreamAvailable()) return false

    const message = "ui2ParameterGestureStream"
    const startedAt = performance.now()
    stabilityTelemetry.recordBridgeStart("js-to-native", message)
    try {
      currentBackend.emitEvent("ui2ParameterGestureStream", {
        ...payload,
        normalizedValue: Math.max(0, Math.min(1, payload.normalizedValue)),
      })
      stabilityTelemetry.recordBridgeComplete(
        "js-to-native",
        message,
        performance.now() - startedAt,
      )
      return true
    }
    catch {
      stabilityTelemetry.recordBridgeComplete(
        "js-to-native",
        message,
        performance.now() - startedAt,
      )
      stabilityTelemetry.recordBridgeDrop("js-to-native", message)
      return false
    }
  },

  stepUI2Parameter(payload: UI2ParameterStepPayload) {
    return invokeNative<UI2NativeResult>(
      "ui2StepParameter",
      payload,
    )
  },

  endUI2Gesture(payload: UI2ParameterUpdatePayload) {
    return invokeNative<UI2NativeResult>(
      "ui2EndGesture",
      {
        ...payload,
        normalizedValue: Math.max(0, Math.min(1, payload.normalizedValue)),
      },
    )
  },

  setUI2TubeMode(mode: "tubeMic" | "tubeCrush") {
    return invokeNative<UI2NativeResult>("ui2SetTubeMode", { mode })
  },

  setUI2RoutingPermutation(order: readonly number[]) {
    return invokeNative<UI2NativeResult & { order?: number[] }>(
      "ui2SetRoutingPermutation",
      { order: [...order] },
    )
  },

  getPresetList(mode: ModeName) {
    return invokeNative<PresetOption[]>(
      "supervoxGetPresetList",
      mode === "music" ? 1 : 0,
    )
  },

  beginGesture(parameterId: string) {
    const existing = legacyStreamGestures.get(parameterId)
    if (existing && !existing.closing) return existing.beginPromise
    if (!ui1ParameterStreamAvailable())
      return invokeNative<boolean>("supervoxBeginGesture", parameterId)

    return startLegacyStreamGesture(
      parameterId,
      existing?.endPromise ?? undefined,
    ).beginPromise
  },

  setParameter(parameterId: string, normalizedValue: number) {
    const gesture = legacyStreamGestures.get(parameterId)
    if (gesture && ui1ParameterStreamAvailable()) {
      gesture.latestValue = Math.max(0, Math.min(1, normalizedValue))
      if (
        gesture.ready
        && !gesture.closing
        && !emitLegacyParameterGestureStream(parameterId, gesture)
      )
        queueLegacyParameterWrite(
          parameterId,
          gesture.latestValue,
          `ui1:${parameterId}`,
        )
      return
    }
    queueLegacyParameterWrite(parameterId, normalizedValue)
  },

  endGesture(parameterId: string) {
    const gesture = legacyStreamGestures.get(parameterId)
    if (gesture) {
      if (gesture.endPromise) return gesture.endPromise
      gesture.closing = true
      const endPromise = (async () => {
        try {
          const begun = await gesture.beginPromise
          await flushLegacyParameterWrite(parameterId)
          if (
            gesture.lifecycleGeneration !== legacyGestureLifecycleGeneration
            || isDocumentHidden()
          )
            return false
          const invokeEnd = () => begun && gesture.latestValue !== null
            ? invokeNative<boolean>(
                "supervoxEndGesture",
                parameterId,
                gesture.latestValue,
              )
            : invokeNative<boolean>("supervoxEndGesture", parameterId)
          let ended = await invokeEnd()
          if (
            ended !== true
            && gesture.lifecycleGeneration === legacyGestureLifecycleGeneration
            && !isDocumentHidden()
          )
            ended = await invokeEnd()
          return ended === true
        }
        finally {
          if (legacyStreamGestures.get(parameterId) === gesture)
            legacyStreamGestures.delete(parameterId)
        }
      })()
      gesture.endPromise = endPromise
      return endPromise
    }
    return flushLegacyParameterWrite(parameterId).then(() =>
      invokeNative<boolean>("supervoxEndGesture", parameterId),
    )
  },

  switchMode(mode: ModeName) {
    return invokeNative<boolean>("supervoxSwitchMode", mode === "music" ? 1 : 0)
  },

  selectPreset(presetId: string) {
    return invokeNative<NativePresetApplyResult>("supervoxSelectPreset", presetId)
  },

  saveUserPreset(name: string, allowOverwrite = false) {
    return invokeNative<NativePresetActionResult>(
      "supervoxAction",
      "save-user-preset",
      { name, allowOverwrite },
    )
  },

  openPresetFolder() {
    return invokeNative<NativePresetActionResult>(
      "supervoxAction",
      "open-preset-folder",
    )
  },

  performAction(action: NativeAction, value?: unknown) {
    return invokeNative<NativePresetActionResult>(
      "supervoxAction",
      action,
      value,
    )
  },

  reportUiPage(page: "ui1" | "ui2") {
    const currentBackend = backend()
    if (
      currentBackend
      && hasNativeEventListener("supervoxUiPageChanged")
    )
      currentBackend.emitEvent("supervoxUiPageChanged", page === "ui2" ? 2 : 1)
  },

  reportDiagnostic(message: string) {
    if (!stabilityTelemetry.enabled) return
    const currentBackend = backend()
    if (
      currentBackend
      && hasNativeEventListener("supervoxDiagnosticStream")
    ) {
      const eventName = "supervoxDiagnosticStream"
      const startedAt = performance.now()
      stabilityTelemetry.recordBridgeStart("js-to-native", eventName)
      try {
        currentBackend.emitEvent("supervoxDiagnosticStream", message)
        stabilityTelemetry.recordBridgeComplete(
          "js-to-native",
          eventName,
          performance.now() - startedAt,
        )
      }
      catch {
        stabilityTelemetry.recordBridgeComplete(
          "js-to-native",
          eventName,
          performance.now() - startedAt,
        )
        stabilityTelemetry.recordBridgeDrop("js-to-native", eventName)
      }
      return
    }
    void invokeNative("supervoxAction", "diagnostic", message)
  },
}
