import { Power, Redo2, Undo2 } from "lucide-react"
import { MotionConfig } from "motion/react"
import { useEffect, useMemo, useRef, useState, type CSSProperties } from "react"
import { BorderBeam } from "./components/BorderBeam"
import { FooterConsole } from "./components/FooterConsole"
import type { GoMacroInteractionState } from "./components/GoMacroInteractionLayer"
import { IconButton } from "./components/IconButton"
import { ModeCard } from "./components/ModeCard"
import { ReferenceOverlay } from "./components/ReferenceOverlay"
import { SignatureVisualPlaceholder } from "./components/SignatureVisualPlaceholder"
import {
  clampSignatureValue,
  signatureDemoLevels,
  waveFlowPresets,
  type SignatureDemoName,
  type TextureDebugMode,
  type WaveFlowTuning,
  type WaveFlowVariant,
} from "./components/signature/signatureState"
import { TopControlStrip } from "./components/TopControlStrip"
import {
  superVoxNativeBridge,
  type NativeMeterState,
  type NativePresetActionResult,
  type NativeUiState,
} from "./bridge/superVoxNativeBridge"
import { getLocale } from "./i18n"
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
const emptyPresetOptions: Record<ModeName, PresetOption[]> = {
  streamer: [],
  music: [],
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
  return requested === "standard" || requested === "pro" ? requested : "lite"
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
  return clampSignatureValue(Number(queryValue))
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
  const viewportRef = useRef<HTMLDivElement>(null)
  const productPanelRef = useRef<HTMLDivElement>(null)
  const [state, setState] = useState<Stage1State>(() => initialState(initialTheme()))
  const [runtimePresetOptions, setRuntimePresetOptions] =
    useState<Record<ModeName, PresetOption[]>>(emptyPresetOptions)
  const [meterState, setMeterState] = useState<NativeMeterState>({
    inputRms: 0,
    inputPeak: 0,
    outputRms: 0,
    outputPeak: 0,
    inputRmsDb: -90,
    inputPeakDb: -90,
    outputRmsDb: -90,
    outputPeakDb: -90,
    audioLevel: 0,
    audioPeak: 0,
  })
  const [parameterDefaults, setParameterDefaults] = useState({
    goAmount: 0,
    spaceAmount: 0,
  })
  const theme = state.theme
  const [nativeCommands, setNativeCommands] = useState({
    powerSupported: !superVoxNativeBridge.isAvailable,
    canUndo: false,
    canRedo: false,
  })
  const [scale, setScale] = useState(1)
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
    }),
    [
      signatureAudioLevel,
      signatureAudioPeak,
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
    panel.dataset.audioLightingLevel = next.audioLevel.toFixed(3)
    panel.dataset.audioLightingPeak = next.audioPeak.toFixed(3)
  }

  function applyWaveFlowVariant(variant: WaveFlowVariant) {
    setWaveFlowVariant(variant)
    setWaveFlowTuning({ ...waveFlowPresets[variant] })
  }

  function updateWaveFlowTuning(key: keyof WaveFlowTuning, value: number) {
    setWaveFlowTuning((current) => ({ ...current, [key]: value }))
  }

  function applyNativeState(nativeState: NativeUiState) {
    setRuntimePresetOptions(nativeState.presets)
    setParameterDefaults(nativeState.parameterDefaults)
    setNativeCommands({
      powerSupported: nativeState.powerSupported,
      canUndo: nativeState.canUndo,
      canRedo: nativeState.canRedo,
    })
    setState((current) => {
      const mode = nativeState.mode
      const selectedPreset =
        nativeState.presets[mode].find(
          (preset) => preset.id === nativeState.selectedPresetId,
        ) ?? nativeState.presets[mode][0]
      const modeStates = {
        ...current.modeStates,
        [mode]: {
          selectedPresetId: selectedPreset?.id ?? current.modeStates[mode].selectedPresetId,
          processingMode: nativeState.parameters.processingMode,
        },
      }

      return {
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
    })
  }

  useEffect(() => {
    const viewport = viewportRef.current
    if (!viewport) return

    const update = () => {
      setScale(Math.min(viewport.clientWidth / DESIGN_WIDTH, viewport.clientHeight / DESIGN_HEIGHT))
    }

    update()
    const observer = new ResizeObserver(update)
    observer.observe(viewport)
    return () => observer.disconnect()
  }, [])

  useEffect(() => {
    if (!superVoxNativeBridge.isAvailable) return

    const applyMeters = (meters: NativeMeterState) => {
      setMeterState(meters)
      setSignatureAudioLevel(clampSignatureValue(meters.audioLevel))
      setSignatureAudioPeak(clampSignatureValue(meters.audioPeak))
    }

    const unsubscribeState = superVoxNativeBridge.subscribeState(applyNativeState)
    const unsubscribeMeters = superVoxNativeBridge.subscribeMeters(applyMeters)
    void superVoxNativeBridge.ready().then((nativeState) => {
      if (nativeState) applyNativeState(nativeState)
    })

    return () => {
      unsubscribeState()
      unsubscribeMeters()
    }
  }, [])

  useEffect(() => {
    if (!import.meta.env.DEV) return
    const handleMeterDemo = (event: Event) => {
      const detail = (event as CustomEvent<Partial<NativeMeterState>>).detail
      setMeterState((current) => ({ ...current, ...detail }))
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
        setSignatureAudioLevel(clampSignatureValue(detail.audioLevel))
      if (typeof detail.peak === "number")
        setSignatureAudioPeak(clampSignatureValue(detail.peak))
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
      const next = { ...current, ...patch }
      if (JSON.stringify(next) === JSON.stringify(current)) return current
      return next
    })
  }

  function changeGoValue(goValue: number) {
    const normalized = clampSignatureValue(goValue)
    setState((current) =>
      current.goValue === normalized ? current : { ...current, goValue: normalized },
    )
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

  function changeMode(mode: ModeName) {
    if (!superVoxNativeBridge.isAvailable) {
      const nextTheme = mode === "music" ? "gold" : "blue"
      updateState({ mode, theme: nextTheme })
      return
    }
    void superVoxNativeBridge.switchMode(mode).then(async (success) => {
      if (!success) return
      const nativeState = await superVoxNativeBridge.ready()
      if (nativeState) applyNativeState(nativeState)
    })
  }

  function changePreset(selectedPresetId: string) {
    const preset = presetOptions.find((option) => option.id === selectedPresetId)
    if (!preset) return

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
      return
    }
    void superVoxNativeBridge.selectPreset(selectedPresetId).then(async (success) => {
      if (!success) return
      const nativeState = await superVoxNativeBridge.ready()
      if (nativeState) applyNativeState(nativeState)
    })
  }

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
      <main
        className="app-shell"
        data-theme={theme}
        data-language={state.language}
        data-signature-audio-level={signatureAudioLevel.toFixed(2)}
      >
      <div className="stage-viewport" ref={viewportRef}>
        <div
          className="design-canvas"
          style={{
            width: DESIGN_WIDTH,
            height: DESIGN_HEIGHT,
            transform: `translate(-50%, -50%) scale(${scale})`,
          }}
        >
          <div
            ref={productPanelRef}
            className="product-panel"
            data-go-interaction-state={goInteractionState}
            data-lighting-theme={lightingState.theme}
            data-lighting-power={lightingState.powerOn ? "on" : "off"}
            data-lighting-muted={lightingState.muted ? "true" : "false"}
            style={productPanelLightingStyle}
          >
            <BorderBeam
              className="window-border-beam"
              size={170}
              duration={14}
              delay={0.8}
              initialOffset={7}
              borderWidth={1.56}
            />
            <header className="brand-header">
              <div className="brand-kicker">{locale.brand.kicker}</div>
              <h1>{locale.brand.name}</h1>
              <p key={state.language}>{locale.brand.tagline}</p>
            </header>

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
              onNavigateNext={() => {
                void superVoxNativeBridge.performAction("navigate-next")
              }}
            />

            <SignatureVisualPlaceholder
              state={signatureVisualState}
              waveFlowTuning={waveFlowTuning}
              textureDebugMode={textureDebugMode}
              crossSectionVisible={crossSectionVisible}
              locale={locale}
              defaultGoAmount={parameterDefaults.goAmount}
              onGoAmountChange={changeGoValue}
              onInteractionStateChange={setGoInteractionState}
              onVisualEnvelopeChange={applyVisualEnvelope}
              onGoGestureStart={() => superVoxNativeBridge.beginGesture("GO_AMOUNT")}
              onGoGestureEnd={() => superVoxNativeBridge.endGesture("GO_AMOUNT")}
            />
            <ModeCard theme={theme} locale={locale} language={state.language} />
            <FooterConsole
              state={state}
              defaultSpaceValue={parameterDefaults.spaceAmount}
              locale={locale}
              learnMoreUnavailable={learnMoreUnavailable}
              productLearnMoreUrl={productLearnMoreUrl}
              inputMeterDb={meterState.inputPeakDb}
              outputMeterDb={meterState.outputPeakDb}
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

            {verificationBuildId && (
              <div className="verification-build-badge" aria-label="UI verification build">
                UI1 Verify {verificationBuildId}
              </div>
            )}
          </div>
          <ReferenceOverlay
            theme={theme}
            visible={overlayVisible}
            opacity={overlayOpacity}
          />
        </div>
      </div>

      {!clean && import.meta.env.DEV && (
        <aside className="development-tools" aria-label={locale.development.title}>
          <strong>{locale.development.title}</strong>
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
    </MotionConfig>
  )
}
