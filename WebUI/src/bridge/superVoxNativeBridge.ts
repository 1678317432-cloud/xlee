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
let promiseId = 0
const pending = new Map<
  number,
  { resolve: (value: unknown) => void; reject: (reason?: unknown) => void }
>()
let completionListenerInstalled = false

function backend() {
  return nativeWindow.__JUCE__?.backend
}

function hasNativeFunction(name: string) {
  return nativeWindow.__JUCE__?.initialisationData.__juce__functions?.includes(name) ?? false
}

function ensureCompletionListener() {
  const currentBackend = backend()
  if (!currentBackend || completionListenerInstalled) return

  currentBackend.addEventListener("__juce__complete", (payload) => {
    const result = payload as { promiseId?: number; result?: unknown }
    if (typeof result.promiseId !== "number") return
    const completion = pending.get(result.promiseId)
    if (!completion) return
    pending.delete(result.promiseId)
    completion.resolve(result.result)
  })
  completionListenerInstalled = true
}

function invokeNative<T>(name: string, ...params: unknown[]): Promise<T | undefined> {
  const currentBackend = backend()
  if (!currentBackend || !hasNativeFunction(name)) return Promise.resolve(undefined)

  ensureCompletionListener()
  const resultId = promiseId++
  const result = new Promise<T>((resolve, reject) => {
    pending.set(resultId, {
      resolve: (value) => resolve(value as T),
      reject,
    })
  })
  currentBackend.emitEvent("__juce__invoke", { name, params, resultId })
  return result
}

function subscribe<T>(eventId: string, listener: (payload: T) => void) {
  const currentBackend = backend()
  if (!currentBackend) return () => undefined

  const listenerId = currentBackend.addEventListener(eventId, (payload) =>
    listener(payload as T),
  )
  return () => currentBackend.removeEventListener(eventId, listenerId)
}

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

  subscribeState(listener: (state: NativeUiState) => void) {
    return subscribe("supervox-state", listener)
  },

  subscribeMeters(listener: (meters: NativeMeterState) => void) {
    return subscribe("supervox-meters", listener)
  },

  subscribeUI2ParameterDeltas(
    listener: (batch: UI2ParameterDeltaBatch) => void,
  ) {
    return subscribe("ui2ParameterDeltaBatch", listener)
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
    return invokeNative<boolean>(
      "supervoxSetParameter",
      parameterId,
      Math.max(0, Math.min(1, normalizedValue)),
    )
  },

  endGesture(parameterId: string) {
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
