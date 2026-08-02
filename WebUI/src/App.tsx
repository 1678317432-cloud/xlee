import { Power, Redo2, Undo2 } from "lucide-react"
import { MotionConfig } from "motion/react"
import {
  lazy,
  Suspense,
  useCallback,
  useEffect,
  useLayoutEffect,
  useMemo,
  useRef,
  useState,
  type CSSProperties,
  type SetStateAction,
} from "react"
import { FooterConsole } from "./components/FooterConsole"
import type { GoMacroInteractionState } from "./components/GoMacroInteractionLayer"
import { IconButton } from "./components/IconButton"
import { ModeCard } from "./components/ModeCard"
import { ReferenceOverlay } from "./components/ReferenceOverlay"
import { SignatureVisualPlaceholder } from "./components/SignatureVisualPlaceholder"
import {
  clampVisualValue,
  signatureDemoLevels,
  type SignatureDemoName,
  type TextureDebugMode,
} from "./visual-engine/types"
import {
  waveFlowPresets,
  type WaveFlowTuning,
  type WaveFlowVariant,
} from "./visual-engine/EnergyWave/WaveTypes"
import { BorderBeam } from "./visual-engine/BorderBeam/BorderBeam"
import {
  sharedMotionClock,
  useReducedMotionPreference,
  VisualFramePhase,
} from "./visual-engine/Motion/MotionClock"
import { ThemeProvider } from "./visual-engine/Theme/ThemeProvider"
import { TopControlStrip } from "./components/TopControlStrip"
import {
  superVoxNativeBridge,
  type NativeMeterState,
  type NativePresetActionResult,
  type NativeRuntimeProvenance,
  type NativeUiState,
  type PresetUiSnapshot,
} from "./bridge/superVoxNativeBridge"
import { getLocale } from "./i18n"
import { formatUI2Parameter } from "./ui2/UI2ParameterSchema"
import {
  UI2ParameterStore,
  type UI2ParameterDeltaBatch,
} from "./ui2/UI2ParameterStore"
import {
  getHostViewportState,
  installHostViewportState,
} from "./layout/HostViewportState"
import { stabilityTelemetry } from "./stability/StabilityTelemetry"
import {
  diagnosticFeatures,
  runtimeHostKind,
} from "./stability/DiagnosticFeatureSet"
import { goAmountStore } from "./state/GoAmountStore"
import type {
  EditionName,
  LanguageName,
  ModeName,
  PresetOption,
  ProcessingModeName,
  Stage1State,
  ThemeName,
  UiLightingState,
} from "./types"

const DESIGN_WIDTH = 1920
const DESIGN_HEIGHT = 1080
const VISUAL_DIAGNOSTICS_ENABLED =
  (import.meta.env.DEV
    && new URLSearchParams(window.location.search).has("diagnostics"))
  || (stabilityTelemetry.enabled && superVoxNativeBridge.isAvailable)
const SOURCE_COMMIT = (import.meta.env.VITE_SUPERVOX_SOURCE_COMMIT ?? "unreported").trim()
const WEB_UI_BUILD_ID =
  (import.meta.env.VITE_SUPERVOX_WEBUI_BUILD_ID ?? "unreported").trim()
const WEB_BUILD_TYPE =
  (import.meta.env.VITE_SUPERVOX_BUILD_TYPE ?? "production").trim()
const PARAMETER_CONTRACT_VERSION =
  (import.meta.env.VITE_SUPERVOX_PARAMETER_CONTRACT_VERSION
    ?? "v2.003-apvts-68").trim()
let proPanelModulePromise: ReturnType<typeof importProPanelModule> | null = null

function importProPanelModule() {
  return import("./ui2/ProPanelShell")
}

function preloadProPanelModule() {
  proPanelModulePromise ??= importProPanelModule()
  return proPanelModulePromise
}

const LazyProPanelShell = lazy(async () => {
  const module = await preloadProPanelModule()
  return { default: module.ProPanelShell }
})
const emptyPresetOptions: Record<ModeName, PresetOption[]> = {
  streamer: [],
  music: [],
}

type UiStore = {
  stage: Stage1State
  presets: Record<ModeName, PresetOption[]>
  parameterDefaults: {
    goAmount: number
    spaceAmount: number
  }
  nativeCommands: {
    powerSupported: boolean
    canUndo: boolean
    canRedo: boolean
  }
  revision: number
}

type AppPage = "ui1" | "ui2"

type EditorResizeGesture = {
  pointerId: number
  startX: number
  startY: number
  startWidth: number
  startHeight: number
  pending: { width: number; height: number } | null
  frameCancel: (() => void) | null
  inFlight: Promise<void> | null
  closing: boolean
}

function NativeEditorResizeHandle() {
  const gestureRef = useRef<EditorResizeGesture | null>(null)
  const nativeWindowOwnsResize = runtimeHostKind === "standalone"
    || runtimeHostKind === "obs-superbridge"
  const [resizeAvailable, setResizeAvailable] = useState(
    () => !nativeWindowOwnsResize && superVoxNativeBridge.isEditorResizeAvailable,
  )

  useEffect(() => {
    if (nativeWindowOwnsResize || resizeAvailable) return

    let checks = 0
    const intervalId = window.setInterval(() => {
      checks += 1
      if (superVoxNativeBridge.isEditorResizeAvailable) {
        window.clearInterval(intervalId)
        setResizeAvailable(true)
      }
      else if (checks >= 40) {
        window.clearInterval(intervalId)
      }
    }, 50)
    return () => window.clearInterval(intervalId)
  }, [nativeWindowOwnsResize, resizeAvailable])

  const pump = (gesture: EditorResizeGesture) => {
    if (gesture.inFlight || !gesture.pending || gesture.closing) return
    const target = gesture.pending
    gesture.pending = null
    let request: Promise<void>
    request = superVoxNativeBridge.resizeEditor({
      phase: "update",
      ...target,
    }).then(() => undefined).finally(() => {
      if (gesture.inFlight === request) gesture.inFlight = null
      if (gesture.pending && !gesture.closing) pump(gesture)
    })
    gesture.inFlight = request
  }

  const schedule = (gesture: EditorResizeGesture) => {
    if (gesture.frameCancel) return
    let unsubscribe: () => void = () => undefined
    unsubscribe = sharedMotionClock.subscribe(
      () => {
        unsubscribe()
        if (gesture.frameCancel === unsubscribe) gesture.frameCancel = null
        pump(gesture)
      },
      VisualFramePhase.Pointer,
    )
    gesture.frameCancel = unsubscribe
  }

  const finish = async (gesture: EditorResizeGesture) => {
    if (gesture.closing) return
    gesture.closing = true
    gesture.frameCancel?.()
    gesture.frameCancel = null
    if (gesture.inFlight) await gesture.inFlight
    if (gesture.pending) {
      const target = gesture.pending
      gesture.pending = null
      await superVoxNativeBridge.resizeEditor({ phase: "update", ...target })
    }
    await superVoxNativeBridge.resizeEditor({ phase: "end" })
    if (gestureRef.current === gesture) gestureRef.current = null
  }

  if (nativeWindowOwnsResize || !resizeAvailable) return null

  return (
    <div
      data-native-editor-resize-handle="true"
      aria-hidden="true"
      style={{
        position: "fixed",
        right: 0,
        bottom: 0,
        width: 30,
        height: 30,
        zIndex: 2147483647,
        cursor: "nwse-resize",
        touchAction: "none",
        userSelect: "none",
        background: "transparent",
      }}
      onPointerDown={(event) => {
        if (event.button !== 0 || gestureRef.current) return
        event.preventDefault()
        event.stopPropagation()
        const gesture: EditorResizeGesture = {
          pointerId: event.pointerId,
          startX: event.screenX,
          startY: event.screenY,
          startWidth: window.innerWidth,
          startHeight: window.innerHeight,
          pending: null,
          frameCancel: null,
          inFlight: null,
          closing: false,
        }
        gestureRef.current = gesture
        event.currentTarget.setPointerCapture(event.pointerId)
        void superVoxNativeBridge.resizeEditor({ phase: "begin" })
      }}
      onPointerMove={(event) => {
        const gesture = gestureRef.current
        if (!gesture || gesture.pointerId !== event.pointerId) return
        event.preventDefault()
        const deltaX = event.screenX - gesture.startX
        const deltaY = event.screenY - gesture.startY
        const designAspect = 1180 / 664
        const widthFromX = gesture.startWidth + deltaX
        const widthFromY = (gesture.startHeight + deltaY) * designAspect
        const width = Math.abs(deltaX) >= Math.abs(deltaY * designAspect)
          ? widthFromX
          : widthFromY
        gesture.pending = { width, height: width / designAspect }
        schedule(gesture)
      }}
      onPointerUp={(event) => {
        const gesture = gestureRef.current
        if (!gesture || gesture.pointerId !== event.pointerId) return
        if (event.currentTarget.hasPointerCapture(event.pointerId))
          event.currentTarget.releasePointerCapture(event.pointerId)
        void finish(gesture)
      }}
      onPointerCancel={(event) => {
        const gesture = gestureRef.current
        if (gesture?.pointerId === event.pointerId) void finish(gesture)
      }}
    />
  )
}

function DevelopmentRuntimeReadout({
  parameterStore,
  nativeAvailable,
}: {
  parameterStore: UI2ParameterStore
  nativeAvailable: boolean
}) {
  const revisionRef = useRef<HTMLSpanElement>(null)
  const sourceRef = useRef<HTMLSpanElement>(null)
  const fpsRef = useRef<HTMLSpanElement>(null)
  const contextRef = useRef<HTMLSpanElement>(null)

  useEffect(() => {
    let frames = 0
    let previousReport = sharedMotionClock.now()
    return sharedMotionClock.subscribe((now) => {
      frames += 1
      if (now - previousReport < 1000) return
      const elapsed = Math.max(1, now - previousReport)
      const snapshot = parameterStore.getSnapshot()
      const canvas = document.querySelector<HTMLCanvasElement>(
        ".signature-canvas",
      )
      if (revisionRef.current)
        revisionRef.current.textContent = `Snapshot r${snapshot.revision}`
      if (sourceRef.current) sourceRef.current.textContent = snapshot.source
      if (fpsRef.current)
        fpsRef.current.textContent = `${(frames * 1000 / elapsed).toFixed(1)} FPS`
      if (contextRef.current) {
        contextRef.current.textContent =
          `${Number(canvas?.dataset.webglContexts ?? 0)} WebGL`
      }
      frames = 0
      previousReport = now
    }, VisualFramePhase.Css)
  }, [parameterStore])

  const snapshot = parameterStore.getSnapshot()
  return (
    <div className="development-runtime-readout">
      <span ref={revisionRef}>Snapshot r{snapshot.revision}</span>
      <span ref={sourceRef}>{snapshot.source}</span>
      <span>{nativeAvailable ? "Native" : "Browser"}</span>
      <span ref={fpsRef}>0.0 FPS</span>
      <span ref={contextRef}>0 WebGL</span>
    </div>
  )
}

type HostVisualProfile = {
  sourceCommit: string
  viewport: { width: number; height: number }
  visualViewport: { width: number; height: number; scale: number } | null
  devicePixelRatio: number
  designScale: number
  designCanvas: { width: number; height: number }
  canvasCss: { width: number; height: number } | null
  canvasBacking: { width: number; height: number } | null
  reducedMotion: boolean
  colorGamut: "p3" | "srgb"
  dynamicRange: "high" | "standard"
  fontFamily: string
  fontSize: string
  webViewBackend: "juce-native-webview" | "browser"
  webGlRenderer: string
  locale: LanguageName
  theme: ThemeName
  footerFlowPhase: number | null
  capturedAt: number
}
const WAVE_TUNING_CONTROLS: {
  key: keyof WaveFlowTuning
  min: number
  max: number
  step: number
}[] = [
  { key: "filamentCount", min: 12, max: 18, step: 1 },
  { key: "heroWidth", min: 2, max: 3.6, step: 0.05 },
  { key: "secondaryWidth", min: 0.8, max: 1.8, step: 0.05 },
  { key: "bundleSpread", min: 0.65, max: 1.35, step: 0.01 },
  { key: "macroAmplitude", min: 0.6, max: 1.8, step: 0.01 },
  { key: "microAmplitude", min: 0.35, max: 1.2, step: 0.01 },
  { key: "waveFrequency", min: 0.7, max: 1.45, step: 0.01 },
  { key: "flowSpeed", min: 0.45, max: 1.55, step: 0.01 },
  { key: "haloRadius", min: 3, max: 6, step: 0.1 },
  { key: "haloOpacity", min: 0.05, max: 0.14, step: 0.002 },
  { key: "packetCount", min: 1, max: 8, step: 1 },
  { key: "packetSpeed", min: 0.45, max: 1.55, step: 0.01 },
  { key: "coreHaloRatio", min: 3, max: 6.5, step: 0.05 },
]

function initialTheme(): ThemeName {
  return new URLSearchParams(window.location.search).get("theme") === "gold" ? "gold" : "blue"
}

function initialLanguage(): LanguageName {
  const queryLanguage = new URLSearchParams(window.location.search).get("lang")
  if (queryLanguage === "en" || queryLanguage === "cn") return queryLanguage
  return "cn"
}

function initialEdition(): EditionName {
  const requested = new URLSearchParams(window.location.search).get("edition")
  return requested === "lite" || requested === "standard" ? requested : "pro"
}

function initialMode(theme: ThemeName): ModeName {
  const requested = new URLSearchParams(window.location.search).get("mode")
  if (requested === "streamer" || requested === "music") return requested
  return theme === "gold" ? "music" : "streamer"
}

function initialGoValue(): number {
  const queryValue = new URLSearchParams(window.location.search).get("go")
  if (queryValue === null) return 0
  const requested = Number(queryValue)
  return Number.isFinite(requested) ? Math.max(0, Math.min(1, requested)) : 0
}

function initialSignatureAudioLevel(): number {
  const queryValue = new URLSearchParams(window.location.search).get("audio")
  if (queryValue === null) return 0
  return clampVisualValue(Number(queryValue))
}

function initialWaveFlowVariant(): WaveFlowVariant {
  const requested = new URLSearchParams(window.location.search).get("band")
  if (requested === "wave-silk" || requested === "wave-hybrid") return requested
  return "wave-energy"
}

function initialTextureDebugMode(): TextureDebugMode {
  if (!import.meta.env.DEV) return "final"
  const requested = new URLSearchParams(window.location.search).get("textureDebug")
  if (requested === "sharp-core" || requested === "halo") return requested
  return "final"
}

function initialBooleanState(name: string, fallback: boolean): boolean {
  const requested = new URLSearchParams(window.location.search).get(name)
  if (requested === "1") return true
  if (requested === "0") return false
  return fallback
}

function initialPage(): AppPage {
  if (diagnosticFeatures.forcePage) return diagnosticFeatures.forcePage
  return new URLSearchParams(window.location.search).get("page") === "ui2"
    ? "ui2"
    : "ui1"
}

function initialHostScalePreview(): 1 | 1.25 | 1.5 {
  const value = Number(new URLSearchParams(window.location.search).get("hostScale"))
  return value === 1.25 || value === 1.5 ? value : 1
}

function initialState(theme: ThemeName): Stage1State {
  const mode = initialMode(theme)
  const modeStates = {
    streamer: {
      selectedPresetId: "",
      processingMode: "ai-enhance",
    },
    music: {
      selectedPresetId: "",
      processingMode: "ai-enhance",
    },
  } satisfies Stage1State["modeStates"]

  return {
    theme: mode === "music" ? "gold" : "blue",
    mode,
    modeStates,
    language: initialLanguage(),
    power: initialBooleanState("power", true),
    muted: false,
    input: 0,
    output: 0,
    goValue: initialGoValue(),
    spaceValue: 0,
    edition: initialEdition(),
  }
}

export function App() {
  stabilityTelemetry.recordRender("UI1/App")
  const viewportRef = useRef<HTMLDivElement>(null)
  const designCanvasRef = useRef<HTMLDivElement>(null)
  const productPanelRef = useRef<HTMLDivElement>(null)
  const renderCountRef = useRef(0)
  const commitCountRef = useRef(0)
  const presetMetricsRef = useRef({
    presetLoadMs: 0,
    bridgeMessageCount: 0,
    authoritativeCommits: 0,
  })
  const hostProfileSignatureRef = useRef("")
  const acceptedRevisionRef = useRef(0)
  const presetRequestRef = useRef(0)
  const ui2ParameterStore = useMemo(
    () => new UI2ParameterStore(initialMode(initialTheme())),
    [],
  )
  renderCountRef.current += 1
  const [page, setPage] = useState<AppPage>(initialPage)
  const [ui2Prepared, setUi2Prepared] = useState(() => initialPage() === "ui2")
  const ui2ReadyRef = useRef(false)
  const pendingPageRef = useRef<AppPage | null>(null)
  const pageTransitionFrameRef = useRef<(() => void) | null>(null)
  const goGestureActiveRef = useRef(false)
  const goGestureGenerationRef = useRef(0)
  const [overlayRoot, setOverlayRoot] = useState<HTMLDivElement | null>(null)
  const [hostScalePreview, setHostScalePreview] =
    useState<1 | 1.25 | 1.5>(initialHostScalePreview)
  const [uiStore, setUiStore] = useState<UiStore>(() => ({
    stage: initialState(initialTheme()),
    presets: emptyPresetOptions,
    parameterDefaults: {
      goAmount: 0,
      spaceAmount: 0,
    },
    nativeCommands: {
      powerSupported: !superVoxNativeBridge.isAvailable,
      canUndo: false,
      canRedo: false,
    },
    revision: 0,
  }))
  useEffect(() => {
    superVoxNativeBridge.reportUiPage(page)
  }, [page])
  const state = uiStore.stage
  const runtimePresetOptions = uiStore.presets
  const parameterDefaults = uiStore.parameterDefaults
  const nativeCommands = uiStore.nativeCommands
  function setState(action: SetStateAction<Stage1State>) {
    setUiStore((current) => {
      const nextStage = typeof action === "function"
        ? action(current.stage)
        : action
      return nextStage === current.stage
        ? current
        : { ...current, stage: nextStage }
    })
  }
  const theme = state.theme
  const reducedMotion = useReducedMotionPreference()
  const search = useMemo(() => new URLSearchParams(window.location.search), [])
  const [overlayVisible, setOverlayVisible] = useState(search.get("overlay") === "1")
  const [overlayOpacity, setOverlayOpacity] = useState(Number(search.get("overlayOpacity") ?? 50))
  const [signatureAudioLevel, setSignatureAudioLevel] = useState(initialSignatureAudioLevel)
  const [signatureAudioPeak, setSignatureAudioPeak] = useState(0)
  const [goInteractionState, setGoInteractionState] =
    useState<GoMacroInteractionState>("idle")
  const [spaceInteractionState, setSpaceInteractionState] =
    useState<GoMacroInteractionState>("idle")
  const [waveFlowVariant, setWaveFlowVariant] =
    useState<WaveFlowVariant>(initialWaveFlowVariant)
  const [waveFlowTuning, setWaveFlowTuning] = useState<WaveFlowTuning>(
    () => ({ ...waveFlowPresets[initialWaveFlowVariant()] }),
  )
  const [textureDebugMode, setTextureDebugMode] =
    useState<TextureDebugMode>(initialTextureDebugMode)
  const [crossSectionVisible, setCrossSectionVisible] = useState(search.get("crossSection") === "1")
  const signaturePeakTimerRef = useRef<number | null>(null)
  const [learnMoreUnavailable, setLearnMoreUnavailable] = useState(false)
  const clean = search.get("clean") === "1"
  const locale = getLocale(state.language)
  const activeModeState = state.modeStates[state.mode]
  const presetOptions = runtimePresetOptions[state.mode]
  const selectedPreset = presetOptions.find(
    (option) => option.id === activeModeState.selectedPresetId,
  )
  const productLearnMoreUrl = (import.meta.env.VITE_SUPERVOX_PRODUCT_LEARN_MORE_URL ?? "").trim()
  const verificationBuildId = (import.meta.env.VITE_SUPERVOX_VERIFY_ID ?? "").trim()
  const signatureVisualState = useMemo(
    () => ({
      theme,
      goAmount: state.goValue,
      audioLevel: signatureAudioLevel,
      audioPeak: signatureAudioPeak,
      muted: state.muted,
      powerOn: state.power,
      reducedMotion,
    }),
    [
      signatureAudioLevel,
      signatureAudioPeak,
      reducedMotion,
      state.goValue,
      state.muted,
      state.power,
      theme,
    ],
  )
  const goLightBoost =
    goInteractionState === "active" ? 0.055 : goInteractionState === "hover" ? 0.026 : 0
  const spaceLightBoost =
    spaceInteractionState === "active" ? 0.026 : spaceInteractionState === "hover" ? 0.012 : 0
  const interactionLightBoost = goLightBoost + spaceLightBoost
  const orbLightIntensity = state.power
    ? 0.048 + state.goValue * 0.038 + interactionLightBoost
    : 0
  const productPanelLightingStyle = {
    "--orb-light-intensity": orbLightIntensity.toFixed(4),
    "--interaction-light-boost": interactionLightBoost.toFixed(4),
    "--orb-light-x": "50%",
    "--orb-light-y": "52%",
  } as CSSProperties
  const lightingState = useMemo<UiLightingState>(() => ({
    theme,
    orbEnergy: orbLightIntensity,
    audioLevel: signatureAudioLevel,
    audioPeak: signatureAudioPeak,
    goAmount: state.goValue,
    interactionBoost: interactionLightBoost,
    powerOn: state.power,
    muted: state.muted,
  }), [
    interactionLightBoost,
    orbLightIntensity,
    signatureAudioLevel,
    signatureAudioPeak,
    state.goValue,
    state.muted,
    state.power,
    theme,
  ])
  const lightingStateRef = useRef(lightingState)
  lightingStateRef.current = lightingState

  function applyVisualEnvelope(audioLevel: number, audioPeak: number) {
    const panel = productPanelRef.current
    if (!panel) return
    const source = lightingStateRef.current
    const mutedScale = source.muted ? 0.82 : 1
    const next: UiLightingState = {
      ...source,
      audioLevel,
      audioPeak,
      orbEnergy: source.powerOn
        ? (0.046
          + source.goAmount * 0.036
          + audioLevel * 0.084
          + audioPeak * 0.048
          + source.interactionBoost) * mutedScale
        : 0,
    }
    lightingStateRef.current = next
    panel.style.setProperty("--orb-light-intensity", next.orbEnergy.toFixed(4))
    panel.style.setProperty("--audio-light-level", next.audioLevel.toFixed(4))
    panel.style.setProperty("--audio-light-peak", next.audioPeak.toFixed(4))
    if (VISUAL_DIAGNOSTICS_ENABLED) {
      panel.dataset.audioLightingLevel = next.audioLevel.toFixed(3)
      panel.dataset.audioLightingPeak = next.audioPeak.toFixed(3)
    }
  }

  function applyWaveFlowVariant(variant: WaveFlowVariant) {
    setWaveFlowVariant(variant)
    setWaveFlowTuning({ ...waveFlowPresets[variant] })
  }

  function updateWaveFlowTuning(key: keyof WaveFlowTuning, value: number) {
    setWaveFlowTuning((current) => ({ ...current, [key]: value }))
  }

  function applyNativeState(nativeState: NativeUiState) {
    const revision = Number.isFinite(nativeState.revision)
      ? nativeState.revision
      : acceptedRevisionRef.current + 1
    if (revision > 0 && revision <= acceptedRevisionRef.current)
      return
    acceptedRevisionRef.current = revision
    if (nativeState.ui2Snapshot)
      ui2ParameterStore.applyFullSnapshot(nativeState.ui2Snapshot)
    goAmountStore.set(nativeState.parameters.goAmount)

    setUiStore((currentStore) => {
      if (revision > 0 && revision <= currentStore.revision)
        return currentStore

      const current = currentStore.stage
      const mode = nativeState.mode
      const selectedPreset = nativeState.presets[mode].find(
        (preset) => preset.id === nativeState.selectedPresetId,
      )
      const modeStates = {
        ...current.modeStates,
        [mode]: {
          selectedPresetId:
            selectedPreset?.id ?? current.modeStates[mode].selectedPresetId,
          processingMode: nativeState.parameters.processingMode,
        },
      }

      const nextStage: Stage1State = {
        ...current,
        mode,
        theme: nativeState.theme,
        modeStates,
        language: nativeState.parameters.language,
        power: nativeState.powerOn,
        muted: nativeState.parameters.muted,
        input: nativeState.parameters.inputTrim * 100,
        output: nativeState.parameters.outputTrim * 100,
        goValue: nativeState.parameters.goAmount,
        spaceValue: nativeState.parameters.spaceAmount,
        edition: nativeState.edition,
      }
      return {
        stage: nextStage,
        presets: nativeState.presets,
        parameterDefaults: nativeState.parameterDefaults,
        nativeCommands: {
          powerSupported: nativeState.powerSupported,
          canUndo: nativeState.canUndo,
          canRedo: nativeState.canRedo,
        },
        revision,
      }
    })
  }

  function applyPresetSnapshot(snapshot: PresetUiSnapshot) {
    if (snapshot.revision <= acceptedRevisionRef.current)
      return
    acceptedRevisionRef.current = snapshot.revision
    presetMetricsRef.current.authoritativeCommits += 1
    if (snapshot.ui2Snapshot)
      ui2ParameterStore.applyFullSnapshot(snapshot.ui2Snapshot)
    goAmountStore.set(snapshot.goAmount)

    setUiStore((currentStore) => {
      if (snapshot.revision <= currentStore.revision)
        return currentStore

      const current = currentStore.stage
      const modeStates = {
        ...current.modeStates,
        [snapshot.mode]: {
          selectedPresetId: snapshot.presetId,
          processingMode: snapshot.processingMode,
        },
      }
      return {
        ...currentStore,
        stage: {
          ...current,
          mode: snapshot.mode,
          theme: snapshot.theme,
          modeStates,
          language: snapshot.locale,
          muted: snapshot.muted,
          input: snapshot.inputTrim * 100,
          output: snapshot.outputTrim * 100,
          goValue: snapshot.goAmount,
          spaceValue: snapshot.space,
          edition: snapshot.edition,
        },
        nativeCommands: {
          ...currentStore.nativeCommands,
          canUndo: snapshot.canUndo,
          canRedo: snapshot.canRedo,
        },
        revision: snapshot.revision,
      }
    })
  }

  function applyUI2ParameterDelta(batch: UI2ParameterDeltaBatch) {
    if (!ui2ParameterStore.applyDeltaBatch(batch)) return
    acceptedRevisionRef.current = Math.max(
      acceptedRevisionRef.current,
      batch.revision,
    )
    if (Number.isFinite(batch.values.GO_AMOUNT) && !goGestureActiveRef.current) {
      goAmountStore.set(batch.values.GO_AMOUNT)
      const lighting = lightingStateRef.current
      lightingStateRef.current = { ...lighting, goAmount: batch.values.GO_AMOUNT }
    }

    setUiStore((currentStore) => {
      if (batch.revision <= currentStore.revision) return currentStore
      const values = batch.values
      const normalized = batch.normalizedValues
      const current = currentStore.stage
      let nextStage = current
      const patch: Partial<Stage1State> = {}

      if (Number.isFinite(normalized.INPUT_GAIN_DB))
        patch.input = normalized.INPUT_GAIN_DB * 100
      if (Number.isFinite(normalized.OUTPUT_GAIN_DB))
        patch.output = normalized.OUTPUT_GAIN_DB * 100
      if (Number.isFinite(values.SPACE_AMOUNT))
        patch.spaceValue = values.SPACE_AMOUNT
      if (Number.isFinite(values.GLOBAL_INPUT_MUTE))
        patch.muted = values.GLOBAL_INPUT_MUTE >= 0.5
      if (Number.isFinite(values.LANGUAGE_CN))
        patch.language = values.LANGUAGE_CN >= 0.5 ? "cn" : "en"
      if (Number.isFinite(values.BEAST_MODE)) {
        patch.modeStates = {
          ...current.modeStates,
          [current.mode]: {
            ...current.modeStates[current.mode],
            processingMode: values.BEAST_MODE >= 0.5
              ? "low-latency"
              : "ai-enhance",
          },
        }
      }
      if (Object.keys(patch).length > 0)
        nextStage = { ...current, ...patch }

      const commandStateChanged =
        currentStore.nativeCommands.canUndo !== batch.canUndo
        || currentStore.nativeCommands.canRedo !== batch.canRedo
      if (nextStage === current && !commandStateChanged)
        return currentStore

      return {
        ...currentStore,
        stage: nextStage,
        nativeCommands: {
          ...currentStore.nativeCommands,
          canUndo: batch.canUndo,
          canRedo: batch.canRedo,
        },
        revision: batch.revision,
      }
    })
  }

  useLayoutEffect(() => {
    const viewport = viewportRef.current
    const canvas = designCanvasRef.current
    if (!viewport || !canvas) return
    return installHostViewportState({
      viewport,
      canvas,
      designWidth: DESIGN_WIDTH,
      designHeight: DESIGN_HEIGHT,
    })
  }, [])

  useEffect(() => {
    if (!stabilityTelemetry.enabled || !superVoxNativeBridge.isAvailable)
      return

    stabilityTelemetry.reset()
    const report = () => {
      const snapshot = stabilityTelemetry.snapshot()
      stabilityTelemetry.reset()
      superVoxNativeBridge.reportDiagnostic(
        `host-stability:${runtimeHostKind}:${diagnosticFeatures.featureSet}:`
          + JSON.stringify(snapshot),
      )
    }
    const intervalId = window.setInterval(report, 5000)
    return () => window.clearInterval(intervalId)
  }, [])

  useEffect(() => {
    if (
      ui2Prepared
      || diagnosticFeatures.blackShellOnly
      || !diagnosticFeatures.controlsEnabled
      || diagnosticFeatures.forcePage === "ui1"
    )
      return

    let frameCount = 0
    let unsubscribeFrame: (() => void) | null = null
    let idleId = 0
    let timeoutId = 0
    let cancelled = false
    const idleWindow = window as Window & {
      requestIdleCallback?: (
        callback: () => void,
        options?: { timeout: number },
      ) => number
      cancelIdleCallback?: (id: number) => void
    }
    const prepare = () => {
      if (!cancelled) void preloadProPanelModule()
    }

    unsubscribeFrame = sharedMotionClock.subscribe(() => {
      frameCount += 1
      if (frameCount < 2) return
      unsubscribeFrame?.()
      unsubscribeFrame = null
      if (idleWindow.requestIdleCallback) {
        idleId = idleWindow.requestIdleCallback(prepare, { timeout: 1200 })
        return
      }
      timeoutId = window.setTimeout(prepare, 80)
    }, VisualFramePhase.Css)

    return () => {
      cancelled = true
      unsubscribeFrame?.()
      if (idleId) idleWindow.cancelIdleCallback?.(idleId)
      if (timeoutId) window.clearTimeout(timeoutId)
    }
  }, [ui2Prepared])

  useEffect(
    () => () => {
      pageTransitionFrameRef.current?.()
      pageTransitionFrameRef.current = null
    },
    [],
  )

  useLayoutEffect(() => {
    const inactivePage = productPanelRef.current?.querySelector<HTMLElement>(
      `.ui-page-layer[data-page-active="false"]`,
    )
    const focusedElement = document.activeElement
    if (
      inactivePage
      && focusedElement instanceof HTMLElement
      && inactivePage.contains(focusedElement)
    )
      focusedElement.blur()
  }, [page])

  useEffect(() => {
    if (!VISUAL_DIAGNOSTICS_ENABLED) return
    const viewport = viewportRef.current
    const productPanel = productPanelRef.current
    if (!viewport || !productPanel) return

    let cancelFrame: (() => void) | null = null
    let timeoutId = 0

    const captureProfile = () => {
      if (cancelFrame !== null) return
      cancelFrame = sharedMotionClock.subscribe(() => {
        cancelFrame?.()
        cancelFrame = null
        const signatureCanvas =
          productPanel.querySelector<HTMLCanvasElement>(".signature-canvas")
        const footerFlow =
          productPanel.querySelector<SVGSVGElement>(".footer-border-flow")
        const textStyle = getComputedStyle(productPanel)
        const visualViewport = window.visualViewport
        let webGlRenderer = "unavailable"

        if (signatureCanvas) {
          const context = signatureCanvas.getContext("webgl")
          if (context) {
            const rendererInfo = context.getExtension("WEBGL_debug_renderer_info")
            webGlRenderer = rendererInfo
              ? String(context.getParameter(rendererInfo.UNMASKED_RENDERER_WEBGL))
              : String(context.getParameter(context.RENDERER))
          }
        }

        const viewportState = getHostViewportState()
        const profile: HostVisualProfile = {
          sourceCommit: SOURCE_COMMIT,
          viewport: {
            width: window.innerWidth,
            height: window.innerHeight,
          },
          visualViewport: visualViewport
            ? {
                width: visualViewport.width,
                height: visualViewport.height,
                scale: visualViewport.scale,
              }
            : null,
          devicePixelRatio: window.devicePixelRatio || 1,
          designScale: viewportState.scale,
          designCanvas: {
            width: DESIGN_WIDTH,
            height: DESIGN_HEIGHT,
          },
          canvasCss: signatureCanvas
            ? {
                width: signatureCanvas.clientWidth,
                height: signatureCanvas.clientHeight,
              }
            : null,
          canvasBacking: signatureCanvas
            ? {
                width: signatureCanvas.width,
                height: signatureCanvas.height,
              }
            : null,
          reducedMotion: window.matchMedia("(prefers-reduced-motion: reduce)").matches,
          colorGamut: window.matchMedia("(color-gamut: p3)").matches ? "p3" : "srgb",
          dynamicRange: window.matchMedia("(dynamic-range: high)").matches
            ? "high"
            : "standard",
          fontFamily: textStyle.fontFamily,
          fontSize: textStyle.fontSize,
          webViewBackend: superVoxNativeBridge.isAvailable
            ? "juce-native-webview"
            : "browser",
          webGlRenderer,
          locale: state.language,
          theme,
          footerFlowPhase: footerFlow?.dataset.flowPhase
            ? Number(footerFlow.dataset.flowPhase)
            : null,
          capturedAt: performance.now(),
        }

        const profileWindow = window as Window & {
          __SUPERVOX_HOST_VISUAL_PROFILE__?: HostVisualProfile
        }
        profileWindow.__SUPERVOX_HOST_VISUAL_PROFILE__ = profile
        productPanel.dataset.hostProfileReady = "true"
        productPanel.dataset.hostDpr = profile.devicePixelRatio.toFixed(2)
        productPanel.dataset.hostScale = profile.designScale.toFixed(5)
        productPanel.dataset.hostReducedMotion = profile.reducedMotion ? "true" : "false"
        productPanel.dataset.hostWebview = profile.webViewBackend

        const signature = JSON.stringify(profile)
        if (signature !== hostProfileSignatureRef.current) {
          hostProfileSignatureRef.current = signature
          if (superVoxNativeBridge.isAvailable)
            superVoxNativeBridge.reportDiagnostic(`host-visual-profile:${signature}`)
        }
      }, VisualFramePhase.Css)
    }

    const observer = new ResizeObserver(captureProfile)
    observer.observe(viewport)
    window.visualViewport?.addEventListener("resize", captureProfile)
    timeoutId = window.setTimeout(captureProfile, 320)

    return () => {
      cancelFrame?.()
      if (timeoutId) window.clearTimeout(timeoutId)
      observer.disconnect()
      window.visualViewport?.removeEventListener("resize", captureProfile)
    }
  }, [state.language, theme])

  useEffect(() => {
    if (!superVoxNativeBridge.isAvailable) return

    const unsubscribeState = superVoxNativeBridge.subscribeState(applyNativeState)
    const unsubscribeUI2 = superVoxNativeBridge.subscribeUI2ParameterDeltas(
      applyUI2ParameterDelta,
    )
    void superVoxNativeBridge.ready().then((nativeState) => {
      if (nativeState) applyNativeState(nativeState)
    })

    return () => {
      unsubscribeState()
      unsubscribeUI2()
    }
  }, [])

  useEffect(() => {
    const webProvenance: NativeRuntimeProvenance = {
      sourceCommit: SOURCE_COMMIT,
      webUiBuildId: WEB_UI_BUILD_ID,
      embeddedArchiveHash: "browser-not-embedded",
      embeddedArchiveHashShort: "browser",
      buildType: WEB_BUILD_TYPE,
      parameterContractVersion: PARAMETER_CONTRACT_VERSION,
    }
    const runtimeWindow = window as Window & {
      __SUPERVOX_RUNTIME_PROVENANCE__?: NativeRuntimeProvenance
    }
    runtimeWindow.__SUPERVOX_RUNTIME_PROVENANCE__ = webProvenance

    if (!superVoxNativeBridge.isAvailable) return
    void superVoxNativeBridge.runtimeProvenance().then((nativeProvenance) => {
      if (!nativeProvenance) return
      runtimeWindow.__SUPERVOX_RUNTIME_PROVENANCE__ = {
        ...webProvenance,
        ...nativeProvenance,
      }
    })
  }, [])

  useEffect(() => {
    if (!import.meta.env.DEV) return
    const handleMeterDemo = (event: Event) => {
      const detail = (event as CustomEvent<Partial<NativeMeterState>>).detail
      if (typeof detail.audioLevel === "number")
        setSignatureAudioLevel(clampVisualValue(detail.audioLevel))
      if (typeof detail.audioPeak === "number")
        setSignatureAudioPeak(clampVisualValue(detail.audioPeak))
    }
    const handleNativeStateDemo = (event: Event) => {
      const detail = (event as CustomEvent<NativeUiState>).detail
      applyNativeState(detail)
    }
    window.addEventListener("supervox-meter-demo", handleMeterDemo)
    window.addEventListener("supervox-native-state-demo", handleNativeStateDemo)
    return () => {
      window.removeEventListener("supervox-meter-demo", handleMeterDemo)
      window.removeEventListener("supervox-native-state-demo", handleNativeStateDemo)
    }
  }, [])

  useEffect(() => {
    document.title = locale.metadata.documentTitle
    document.documentElement.lang = locale.metadata.htmlLanguage
  }, [locale])

  useEffect(() => {
    if (!VISUAL_DIAGNOSTICS_ENABLED) return
    commitCountRef.current += 1
    const panel = productPanelRef.current
    if (!panel) return
    panel.dataset.appRenderCount = String(renderCountRef.current)
    panel.dataset.appCommitCount = String(commitCountRef.current)
    panel.dataset.uiRevision = String(uiStore.revision)
    panel.dataset.presetLoadMs = presetMetricsRef.current.presetLoadMs.toFixed(3)
    panel.dataset.presetBridgeMessages =
      String(presetMetricsRef.current.bridgeMessageCount)
    panel.dataset.presetAuthoritativeCommits =
      String(presetMetricsRef.current.authoritativeCommits)
  })

  useEffect(() => {
    return () => {
      if (signaturePeakTimerRef.current !== null)
        window.clearTimeout(signaturePeakTimerRef.current)
    }
  }, [])

  useEffect(() => {
    if (!import.meta.env.DEV) return
    const handleSignatureDemo = (event: Event) => {
      const detail = (event as CustomEvent<{
        audioLevel?: number
        peak?: number
        variant?: WaveFlowVariant
        textureDebug?: TextureDebugMode
      }>).detail
      if (typeof detail.audioLevel === "number")
        setSignatureAudioLevel(clampVisualValue(detail.audioLevel))
      if (typeof detail.peak === "number")
        setSignatureAudioPeak(clampVisualValue(detail.peak))
      if (detail.variant && waveFlowPresets[detail.variant])
        applyWaveFlowVariant(detail.variant)
      if (
        detail.textureDebug === "final"
        || detail.textureDebug === "sharp-core"
        || detail.textureDebug === "halo"
      )
        setTextureDebugMode(detail.textureDebug)
    }
    window.addEventListener("supervox-signature-demo", handleSignatureDemo)
    return () => window.removeEventListener("supervox-signature-demo", handleSignatureDemo)
  }, [])

  function updateState(patch: Partial<Stage1State>) {
    setState((current) => {
      for (const key in patch) {
        const typedKey = key as keyof Stage1State
        if (!Object.is(current[typedKey], patch[typedKey]))
          return { ...current, ...patch }
      }
      return current
    })
  }

  function changeGoValue(goValue: number) {
    const normalized = clampVisualValue(goValue)
    goAmountStore.set(normalized)
    const lighting = lightingStateRef.current
    lightingStateRef.current = { ...lighting, goAmount: normalized }
    superVoxNativeBridge.setParameter("GO_AMOUNT", normalized)
  }

  function onPowerToggle() {
    if (superVoxNativeBridge.isAvailable) {
      if (!nativeCommands.powerSupported) return
      void superVoxNativeBridge.performAction("power", !state.power)
      return
    }
    const nextPower = !state.power
    updateState({ power: nextPower })
  }

  function onUndo() {
    if (superVoxNativeBridge.isAvailable) {
      if (!nativeCommands.canUndo) return
      void superVoxNativeBridge.performAction("undo").then(async () => {
        const nativeState = await superVoxNativeBridge.ready()
        if (nativeState) applyNativeState(nativeState)
      })
      return
    }
  }

  function onRedo() {
    if (superVoxNativeBridge.isAvailable) {
      if (!nativeCommands.canRedo) return
      void superVoxNativeBridge.performAction("redo").then(async () => {
        const nativeState = await superVoxNativeBridge.ready()
        if (nativeState) applyNativeState(nativeState)
      })
      return
    }
  }

  function changeTheme(nextTheme: ThemeName) {
    setState((current) => ({
      ...current,
      theme: nextTheme,
      mode: nextTheme === "gold" ? "music" : "streamer",
    }))
  }

  async function changeMode(mode: ModeName) {
    if (!superVoxNativeBridge.isAvailable) {
      const nextTheme = mode === "music" ? "gold" : "blue"
      updateState({ mode, theme: nextTheme })
      return true
    }
    try {
      const success = await superVoxNativeBridge.switchMode(mode)
      if (!success) return false
      const nativeState = await superVoxNativeBridge.ready()
      if (!nativeState) return false
      applyNativeState(nativeState)
      return true
    }
    catch {
      return false
    }
  }

  async function changePreset(selectedPresetId: string) {
    const preset = presetOptions.find((option) => option.id === selectedPresetId)
    if (!preset) return false

    if (!superVoxNativeBridge.isAvailable) {
      updateState({
        modeStates: {
          ...state.modeStates,
          [state.mode]: {
            ...activeModeState,
            selectedPresetId,
          },
        },
      })
      return true
    }
    const panel = productPanelRef.current
    const requestId = ++presetRequestRef.current
    if (panel) {
      panel.dataset.presetPending = "true"
      panel.dataset.pendingPresetId = selectedPresetId
    }
    try {
      const result = await superVoxNativeBridge.selectPreset(selectedPresetId)
      if (requestId !== presetRequestRef.current) return false
      if (!result?.success || !result.snapshot) return false
      presetMetricsRef.current.presetLoadMs = result.presetLoadMs
      presetMetricsRef.current.bridgeMessageCount = result.bridgeMessageCount
      applyPresetSnapshot(result.snapshot)
      return true
    }
    catch {
      return false
    }
    finally {
      if (panel && requestId === presetRequestRef.current) {
        panel.dataset.presetPending = "false"
        delete panel.dataset.pendingPresetId
      }
    }
  }

  const handleUi2Ready = useCallback(() => {
    ui2ReadyRef.current = true
    if (pendingPageRef.current !== "ui2") return
    pageTransitionFrameRef.current?.()
    let unsubscribe: () => void = () => undefined
    unsubscribe = sharedMotionClock.subscribe(() => {
      unsubscribe()
      if (pageTransitionFrameRef.current === unsubscribe)
        pageTransitionFrameRef.current = null
      if (pendingPageRef.current !== "ui2") return
      pendingPageRef.current = null
      setPage("ui2")
    }, VisualFramePhase.Css)
    pageTransitionFrameRef.current = unsubscribe
  }, [])
  const navigateToPage = useCallback((nextPage: AppPage) => {
    if (diagnosticFeatures.forcePage) return
    if (nextPage === "ui1") {
      pendingPageRef.current = null
      pageTransitionFrameRef.current?.()
      pageTransitionFrameRef.current = null
      setPage("ui1")
      return
    }
    if (ui2ReadyRef.current) {
      setPage("ui2")
      return
    }
    pendingPageRef.current = "ui2"
    setUi2Prepared(true)
  }, [])
  const navigateToUi1 = useCallback(
    () => navigateToPage("ui1"),
    [navigateToPage],
  )
  const navigateToUi2 = useCallback(
    () => navigateToPage("ui2"),
    [navigateToPage],
  )

  async function saveUserPreset(
    name: string,
    allowOverwrite: boolean,
  ): Promise<NativePresetActionResult> {
    if (!superVoxNativeBridge.isAvailable)
      return { supported: false, success: false, reason: "bridge_unavailable" }
    const result = await superVoxNativeBridge.saveUserPreset(name, allowOverwrite)
    if (!result)
      return { supported: false, success: false, reason: "bridge_unavailable" }
    if (result.success) {
      const nativeState = await superVoxNativeBridge.ready()
      if (nativeState) applyNativeState(nativeState)
    }
    return result
  }

  async function openPresetFolder(): Promise<NativePresetActionResult> {
    if (!superVoxNativeBridge.isAvailable)
      return { supported: false, success: false, reason: "bridge_unavailable" }
    return await superVoxNativeBridge.openPresetFolder()
      ?? { supported: false, success: false, reason: "bridge_unavailable" }
  }

  function changeProcessingMode(processingMode: ProcessingModeName) {
    updateState({
      modeStates: {
        ...state.modeStates,
        [state.mode]: {
          ...activeModeState,
          processingMode,
        },
      },
    })
    superVoxNativeBridge.beginGesture("BEAST_MODE")
    superVoxNativeBridge.setParameter(
      "BEAST_MODE",
      processingMode === "low-latency" ? 1 : 0,
    )
    superVoxNativeBridge.endGesture("BEAST_MODE")
  }

  function changeLanguage(language: LanguageName) {
    setLearnMoreUnavailable(false)
    updateState({ language })
    superVoxNativeBridge.beginGesture("LANGUAGE_CN")
    superVoxNativeBridge.setParameter("LANGUAGE_CN", language === "cn" ? 1 : 0)
    superVoxNativeBridge.endGesture("LANGUAGE_CN")
  }

  function onLearnMore() {
    if (superVoxNativeBridge.isAvailable) {
      void superVoxNativeBridge.performAction("learn-more")
      return
    }
    if (!productLearnMoreUrl) {
      setLearnMoreUnavailable(true)
      return
    }

    setLearnMoreUnavailable(false)
    window.open(productLearnMoreUrl, "_blank", "noopener,noreferrer")
  }

  function triggerSignaturePeak() {
    if (signaturePeakTimerRef.current !== null)
      window.clearTimeout(signaturePeakTimerRef.current)
    setSignatureAudioPeak(1)
    signaturePeakTimerRef.current = window.setTimeout(() => {
      setSignatureAudioPeak(0)
      signaturePeakTimerRef.current = null
    }, 72)
  }

  function applySignatureDemo(demo: SignatureDemoName) {
    setSignatureAudioLevel(signatureDemoLevels[demo])
    setSignatureAudioPeak(0)
    updateState({ power: true, muted: false })
    if (demo !== "idle") triggerSignaturePeak()
  }

  return (
    <MotionConfig reducedMotion="user">
      <ThemeProvider state={signatureVisualState}>
      <NativeEditorResizeHandle />
      <main
        className="app-shell"
        data-theme={theme}
        data-language={state.language}
        data-app-page={page}
        data-host-scale-preview={hostScalePreview}
        data-signature-audio-level={signatureAudioLevel.toFixed(2)}
      >
      <div className="stage-viewport" ref={viewportRef}>
        <div
          ref={designCanvasRef}
          className="design-canvas"
        >
          <div
            ref={productPanelRef}
            className={`product-panel ${page === "ui2" ? "product-panel--ui2" : ""}`}
            data-app-page={page}
            data-go-interaction-state={goInteractionState}
            data-lighting-theme={lightingState.theme}
            data-lighting-power={lightingState.powerOn ? "on" : "off"}
            data-lighting-muted={lightingState.muted ? "true" : "false"}
            style={productPanelLightingStyle}
          >
            {diagnosticFeatures.borderBeamEnabled && (
              <BorderBeam
                className="window-border-beam"
                size={170}
                duration={14}
                delay={0.8}
                initialOffset={7}
                borderWidth={2.3}
              />
            )}
            {diagnosticFeatures.controlsEnabled && (
              <header className="brand-header">
                <div className="brand-kicker">{locale.brand.kicker}</div>
                <h1>{locale.brand.name}</h1>
                <p key={state.language}>{locale.brand.tagline}</p>
              </header>
            )}

            {diagnosticFeatures.controlsEnabled && (
            <div className="corner-controls">
              <IconButton
                label={locale.aria.power}
                icon={Power}
                size="power"
                active={state.power}
                disabled={superVoxNativeBridge.isAvailable && !nativeCommands.powerSupported}
                onClick={onPowerToggle}
              />
              <IconButton
                label={locale.aria.undo}
                icon={Undo2}
                disabled={!nativeCommands.canUndo}
                onClick={onUndo}
              />
              <IconButton
                label={locale.aria.redo}
                icon={Redo2}
                disabled={!nativeCommands.canRedo}
                onClick={onRedo}
              />
            </div>
            )}

            {diagnosticFeatures.controlsEnabled && (
            <div
              className="ui-page-layer ui-page-layer--ui1"
              data-page-active={page === "ui1" ? "true" : "false"}
              aria-hidden={page !== "ui1"}
              inert={page !== "ui1"}
            >
              <TopControlStrip
                state={state}
                theme={theme}
                locale={locale}
                selectedPresetId={activeModeState.selectedPresetId}
                presetOptions={presetOptions}
                processingMode={activeModeState.processingMode}
                onModeChange={changeMode}
                onPresetChange={changePreset}
                onSavePreset={saveUserPreset}
                onOpenPresetFolder={openPresetFolder}
                onProcessingModeChange={changeProcessingMode}
                onLanguageChange={changeLanguage}
                onNavigateNext={navigateToUi2}
                overlayRoot={overlayRoot}
                active={page === "ui1"}
              />
              <ModeCard theme={theme} locale={locale} language={state.language} />
              <FooterConsole
                state={state}
                defaultSpaceValue={parameterDefaults.spaceAmount}
                locale={locale}
                learnMoreUnavailable={learnMoreUnavailable}
                productLearnMoreUrl={productLearnMoreUrl}
                overlayRoot={overlayRoot}
                active={page === "ui1"}
                onInputChange={(input) => {
                  updateState({ input })
                  superVoxNativeBridge.setParameter("INPUT_GAIN_DB", input / 100)
                }}
                onOutputChange={(output) => {
                  updateState({ output })
                  superVoxNativeBridge.setParameter("OUTPUT_GAIN_DB", output / 100)
                }}
                onMutedChange={(muted) => {
                  updateState({ muted })
                  superVoxNativeBridge.setParameter("GLOBAL_INPUT_MUTE", muted ? 1 : 0)
                }}
                onSpaceChange={(spaceValue) => {
                  updateState({ spaceValue })
                  superVoxNativeBridge.setParameter("SPACE_AMOUNT", spaceValue)
                }}
                onInputGestureStart={() => superVoxNativeBridge.beginGesture("INPUT_GAIN_DB")}
                onInputGestureEnd={() => superVoxNativeBridge.endGesture("INPUT_GAIN_DB")}
                onOutputGestureStart={() => superVoxNativeBridge.beginGesture("OUTPUT_GAIN_DB")}
                onOutputGestureEnd={() => superVoxNativeBridge.endGesture("OUTPUT_GAIN_DB")}
                onMuteGestureStart={() => superVoxNativeBridge.beginGesture("GLOBAL_INPUT_MUTE")}
                onMuteGestureEnd={() => superVoxNativeBridge.endGesture("GLOBAL_INPUT_MUTE")}
                onSpaceGestureStart={() => superVoxNativeBridge.beginGesture("SPACE_AMOUNT")}
                onSpaceGestureEnd={() => superVoxNativeBridge.endGesture("SPACE_AMOUNT")}
                onSpaceInteractionChange={setSpaceInteractionState}
                onLearnMore={onLearnMore}
              />
            </div>
            )}

            {diagnosticFeatures.visualEngineEnabled && (
            <SignatureVisualPlaceholder
              interfaceMode={diagnosticFeatures.controlsEnabled ? page : "ui2"}
              waveFlowTuning={waveFlowTuning}
              textureDebugMode={textureDebugMode}
              crossSectionVisible={crossSectionVisible}
              locale={locale}
              defaultGoAmount={parameterDefaults.goAmount}
              onGoAmountChange={changeGoValue}
              onInteractionStateChange={setGoInteractionState}
              onVisualEnvelopeChange={applyVisualEnvelope}
              onGoGestureStart={() => {
                goGestureGenerationRef.current += 1
                goGestureActiveRef.current = true
                void superVoxNativeBridge.beginGesture("GO_AMOUNT")
              }}
              onGoGestureEnd={() => {
                const generation = goGestureGenerationRef.current
                void superVoxNativeBridge.endGesture("GO_AMOUNT").then(async () => {
                  if (goGestureGenerationRef.current !== generation) return
                  goGestureActiveRef.current = false
                  const nativeState = await superVoxNativeBridge.ready()
                  if (
                    goGestureGenerationRef.current === generation
                    && !goGestureActiveRef.current
                    && nativeState
                  )
                    applyNativeState(nativeState)
                }).catch(() => {
                  if (goGestureGenerationRef.current === generation)
                    goGestureActiveRef.current = false
                })
              }}
            />
            )}
            {diagnosticFeatures.controlsEnabled && ui2Prepared && (
              <div
                className="ui-page-layer ui-page-layer--ui2"
                data-page-active={page === "ui2" ? "true" : "false"}
                aria-hidden={page !== "ui2"}
                inert={page !== "ui2"}
              >
                <Suspense fallback={null}>
                  <LazyProPanelShell
                    locale={locale}
                    language={state.language}
                    mode={state.mode}
                    selectedPreset={selectedPreset}
                    processingMode={activeModeState.processingMode}
                    theme={theme}
                    parameterStore={ui2ParameterStore}
                    nativeBridgeAvailable={superVoxNativeBridge.isUI2Available}
                    onBack={navigateToUi1}
                    onReady={handleUi2Ready}
                  />
                </Suspense>
              </div>
            )}

            {diagnosticFeatures.controlsEnabled && verificationBuildId && (
              <div className="verification-build-badge" aria-label="UI verification build">
                UI1 Verify {verificationBuildId}
              </div>
            )}
          </div>
          <div
            ref={setOverlayRoot}
            id="supervox-overlay-root"
            className="overlay-root"
            data-theme={theme}
            aria-live="off"
          />
          {page === "ui1" && (
            <ReferenceOverlay
              theme={theme}
              visible={overlayVisible}
              opacity={overlayOpacity}
            />
          )}
        </div>
      </div>

      {!clean && import.meta.env.DEV && (
        <aside className="development-tools" aria-label={locale.development.title}>
          <strong>{locale.development.title}</strong>
          <div className="development-row">
            <button
              type="button"
              className={page === "ui1" ? "is-selected" : ""}
              onClick={() => navigateToPage("ui1")}
            >
              UI1
            </button>
            <button
              type="button"
              className={page === "ui2" ? "is-selected" : ""}
              onClick={() => navigateToPage("ui2")}
            >
              UI2
            </button>
          </div>
          <div className="development-row">
            <button
              type="button"
              className={state.language === "cn" ? "is-selected" : ""}
              onClick={() => changeLanguage("cn")}
            >
              中文
            </button>
            <button
              type="button"
              className={state.language === "en" ? "is-selected" : ""}
              onClick={() => changeLanguage("en")}
            >
              English
            </button>
          </div>
          <label>
            Host Scale
            <select
              value={hostScalePreview}
              onChange={(event) => {
                const next = Number(event.target.value)
                setHostScalePreview(next === 1.25 || next === 1.5 ? next : 1)
              }}
            >
              <option value={1}>100%</option>
              <option value={1.25}>125%</option>
              <option value={1.5}>150%</option>
            </select>
          </label>
          <DevelopmentRuntimeReadout
            parameterStore={ui2ParameterStore}
            nativeAvailable={superVoxNativeBridge.isAvailable}
          />
          <details className="development-legacy-eq">
            <summary>Legacy Focus Parameters</summary>
            <span>
              {formatUI2Parameter(
                "EQ_FREQUENCY",
                ui2ParameterStore.getPlainValue("EQ_FREQUENCY"),
                state.language,
              ).value} kHz
            </span>
            <span>
              {formatUI2Parameter(
                "EQ_GAIN",
                ui2ParameterStore.getPlainValue("EQ_GAIN"),
                state.language,
              ).value} dB
            </span>
          </details>
          <div className="development-row">
            <button
              type="button"
              className={theme === "blue" ? "is-selected" : ""}
              onClick={() => changeTheme("blue")}
            >
              {locale.development.blue}
            </button>
            <button
              type="button"
              className={theme === "gold" ? "is-selected" : ""}
              onClick={() => changeTheme("gold")}
            >
              {locale.development.gold}
            </button>
          </div>
          <label>
            <input
              type="checkbox"
              checked={overlayVisible}
              onChange={(event) => setOverlayVisible(event.target.checked)}
            />
            {locale.development.referenceOverlay}
          </label>
          <label>
            {locale.development.opacity} {overlayOpacity}%
            <input
              type="range"
              min="0"
              max="100"
              value={overlayOpacity}
              onChange={(event) => setOverlayOpacity(Number(event.target.value))}
            />
          </label>
          <label>
            {locale.development.edition}
            <select
              value={state.edition}
              onChange={(event) => updateState({ edition: event.target.value as EditionName })}
            >
              {(Object.keys(locale.edition.badges) as EditionName[]).map((edition) => (
                <option value={edition} key={edition}>
                  {locale.edition.badges[edition]}
                </option>
              ))}
            </select>
          </label>
          <div className="development-signature">
            <b>{locale.development.signature.title}</b>
            <div className="development-band-variants" role="group" aria-label={locale.development.signature.variant}>
              {(["wave-silk", "wave-energy", "wave-hybrid"] as WaveFlowVariant[]).map((variant) => (
                <button
                  type="button"
                  key={variant}
                  className={waveFlowVariant === variant ? "is-selected" : ""}
                  onClick={() => applyWaveFlowVariant(variant)}
                >
                  {locale.development.signature.variants[variant]}
                </button>
              ))}
            </div>
            <div className="development-band-variants" role="group" aria-label="Texture Debug">
              {([
                ["sharp-core", "Sharp Core Only"],
                ["halo", "Halo Only"],
                ["final", "Final Composite"],
              ] as const).map(([mode, label]) => (
                <button
                  type="button"
                  key={mode}
                  className={textureDebugMode === mode ? "is-selected" : ""}
                  onClick={() => setTextureDebugMode(mode)}
                >
                  {label}
                </button>
              ))}
            </div>
            <label>
              <input
                type="checkbox"
                checked={crossSectionVisible}
                onChange={(event) => setCrossSectionVisible(event.target.checked)}
              />
              {locale.development.signature.crossSection}
            </label>
            <div className="development-wave-tuning">
              {WAVE_TUNING_CONTROLS.map((control) => (
                <label key={control.key}>
                  <span>
                    {locale.development.signature.tuning[control.key]}{" "}
                    {waveFlowTuning[control.key].toFixed(control.step >= 1 ? 0 : 2)}
                  </span>
                  <input
                    type="range"
                    data-wave-tuning-control={control.key}
                    min={control.min}
                    max={control.max}
                    step={control.step}
                    value={waveFlowTuning[control.key]}
                    onChange={(event) =>
                      updateWaveFlowTuning(control.key, Number(event.target.value))
                    }
                  />
                </label>
              ))}
            </div>
            <label>
              {locale.development.signature.audio} {Math.round(signatureAudioLevel * 100)}%
              <input
                type="range"
                min="0"
                max="100"
                value={Math.round(signatureAudioLevel * 100)}
                onChange={(event) => setSignatureAudioLevel(Number(event.target.value) / 100)}
              />
            </label>
            <div className="development-row">
              <button type="button" onClick={triggerSignaturePeak}>
                {locale.development.signature.peak}
              </button>
              <button
                type="button"
                className={state.power ? "is-selected" : ""}
                onClick={onPowerToggle}
              >
                {locale.development.signature.power}
              </button>
              <button
                type="button"
                className={state.muted ? "is-selected" : ""}
                onClick={() => updateState({ muted: !state.muted })}
              >
                {locale.development.signature.mute}
              </button>
            </div>
            <div className="development-demo-grid">
              {(Object.keys(signatureDemoLevels) as SignatureDemoName[]).map((demo) => (
                <button type="button" key={demo} onClick={() => applySignatureDemo(demo)}>
                  {locale.development.signature.demos[demo]}
                </button>
              ))}
            </div>
          </div>
        </aside>
      )}
      </main>
      </ThemeProvider>
    </MotionConfig>
  )
}
