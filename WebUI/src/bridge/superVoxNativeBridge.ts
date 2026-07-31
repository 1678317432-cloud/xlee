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
import { sharedMotionClock } from "../visual-engine/Motion/MotionClock"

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
type NativePriority = 0 | 1 | 2 | 3
type PendingNativeCall = {
  resolve: (value: unknown) => void
  startedAt: number
  name: string
  priority: NativePriority
}

const NATIVE_CALL_TIMEOUT_MS = 8000
const MAX_NONCRITICAL_PENDING_CALLS = 128
let promiseId = 0
const pending = new Map<number, PendingNativeCall>()
let completionListenerId: number | null = null
let completionListenerBackend: JuceBackend | null = null
let pendingSweepTimer = 0
type LegacyParameterWrite = {
  latestValue: number
  version: number
  sentVersion: number
  scheduledCancel: (() => void) | null
  inFlight: Promise<boolean | undefined> | null
  lastResult: boolean | undefined
}
const legacyParameterWrites = new Map<string, LegacyParameterWrite>()

function backend() {
  return nativeWindow.__JUCE__?.backend
}

function hasNativeFunction(name: string) {
  return nativeWindow.__JUCE__?.initialisationData.__juce__functions?.includes(name) ?? false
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

function nativePriority(name: string): NativePriority {
  if (
    name === "ui2EndGesture"
    || name === "ui2BeginGesture"
    || name === "ui2SetRoutingPermutation"
    || name === "ui2SetTubeMode"
    || name === "supervoxEndGesture"
    || name === "supervoxBeginGesture"
    || name === "supervoxSelectPreset"
    || name === "supervoxSwitchMode"
    || name === "supervoxResizeEditor"
    || name === "supervoxAction"
  )
    return 0
  if (
    name === "ui2SetParameterNormalized"
    || name === "ui2StepParameter"
    || name === "supervoxSetParameter"
  )
    return 1
  return 2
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

function cancelPendingNativeCalls() {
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
  const currentBackend = backend()
  if (!currentBackend || !hasNativeFunction(name)) return Promise.resolve(undefined)

  ensureCompletionListener()
  const priority = nativePriority(name)
  if (!makeRoomForNativeCall(priority)) {
    stabilityTelemetry.recordBridgeDrop("js-to-native", name)
    return Promise.resolve(undefined)
  }

  const resultId = promiseId++
  const startedAt = performance.now()
  stabilityTelemetry.recordBridgeStart("js-to-native", name)
  const result = new Promise<T | undefined>((resolve) => {
    pending.set(resultId, {
      resolve: (value) => resolve(value as T | undefined),
      startedAt,
      name,
      priority,
    })
  })
  try {
    currentBackend.emitEvent("__juce__invoke", { name, params, resultId })
  }
  catch {
    completePendingCall(resultId, undefined, true)
  }
  schedulePendingSweep()
  return result
}

function subscribe<T>(eventId: string, listener: (payload: T) => void) {
  const currentBackend = backend()
  if (!currentBackend) return () => undefined

  const listenerId = currentBackend.addEventListener(eventId, (payload) =>
  {
    stabilityTelemetry.recordBridgeStart("native-to-js", eventId)
    const startedAt = performance.now()
    listener(payload as T)
    stabilityTelemetry.recordBridgeComplete(
      "native-to-js",
      eventId,
      performance.now() - startedAt,
    )
  },
  )
  return () => currentBackend.removeEventListener(eventId, listenerId)
}

function getLegacyParameterWrite(parameterId: string) {
  let write = legacyParameterWrites.get(parameterId)
  if (!write) {
    write = {
      latestValue: 0,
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
  write.inFlight = invokeNative<boolean>(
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
  unsubscribe = sharedMotionClock.subscribe(() => {
    unsubscribe()
    if (write.scheduledCancel === unsubscribe)
      write.scheduledCancel = null
    void pumpLegacyParameterWrite(parameterId, write)
  })
  write.scheduledCancel = unsubscribe
}

function queueLegacyParameterWrite(parameterId: string, normalizedValue: number) {
  const write = getLegacyParameterWrite(parameterId)
  const value = Math.max(0, Math.min(1, normalizedValue))
  if (write.version > write.sentVersion)
    stabilityTelemetry.recordBridgeMerge(
      "js-to-native",
      "supervoxSetParameter",
    )
  write.latestValue = value
  write.version += 1
  scheduleLegacyParameterWrite(parameterId, write)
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

window.addEventListener("pagehide", cancelPendingNativeCalls)

export const superVoxNativeBridge = {
  get isAvailable() {
    return Boolean(backend() && hasNativeFunction("supervoxReady"))
  },

  get isUI2Available() {
    return Boolean(
      backend()
      && hasNativeFunction("ui2RequestSnapshot")
      && hasNativeFunction("ui2BeginGesture")
      && hasNativeFunction("ui2SetParameterNormalized")
      && hasNativeFunction("ui2StepParameter")
      && hasNativeFunction("ui2EndGesture")
      && hasNativeFunction("ui2SetTubeMode")
      && hasNativeFunction("ui2SetRoutingPermutation"),
    )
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
    return subscribe("supervox-state", (state: NativeUiState) => {
      if (diagnosticFeatures.nativeEchoEnabled) listener(state)
    })
  },

  subscribeMeters(listener: (meters: NativeMeterState) => void) {
    return subscribe("supervox-meters", listener)
  },

  subscribeUI2ParameterDeltas(
    listener: (batch: UI2ParameterDeltaBatch) => void,
  ) {
    return subscribe("ui2ParameterDeltaBatch", (batch: UI2ParameterDeltaBatch) => {
      if (diagnosticFeatures.nativeEchoEnabled) listener(batch)
    })
  },

  requestUI2Snapshot() {
    return invokeNative<UI2FullSnapshot>("ui2RequestSnapshot")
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
    return invokeNative<boolean>("supervoxBeginGesture", parameterId)
  },

  setParameter(parameterId: string, normalizedValue: number) {
    queueLegacyParameterWrite(parameterId, normalizedValue)
  },

  async endGesture(parameterId: string) {
    await flushLegacyParameterWrite(parameterId)
    return invokeNative<boolean>("supervoxEndGesture", parameterId)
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

  reportDiagnostic(message: string) {
    void invokeNative("supervoxAction", "diagnostic", message)
  },
}
