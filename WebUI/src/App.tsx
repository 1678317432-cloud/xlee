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
  type WaveFlowTuning,
  type WaveFlowVariant,
} from "./components/signature/signatureState"
import { TopControlStrip } from "./components/TopControlStrip"
import {
  superVoxNativeBridge,
  type NativeMeterState,
  type NativeUiState,
} from "./bridge/superVoxNativeBridge"
import { findPreset, v2003PresetOptions } from "./data/v2003Presets"
import { v2003ParameterDefaults } from "./data/v2003Parameters"
import { getLocale } from "./i18n"
import type {
  EditionName,
  LanguageName,
  ModeName,
  ProcessingModeName,
  Stage1State,
  ThemeName,
} from "./types"

const DESIGN_WIDTH = 1920
const DESIGN_HEIGHT = 1080
const LANGUAGE_STORAGE_KEY = "supervox-ui1-language"
const WAVE_TUNING_CONTROLS: {
  key: keyof WaveFlowTuning
  min: number
  max: number
  step: number
}[] = [
  { key: "filamentCount", min: 12, max: 18, step: 1 },
  { key: "heroWidth", min: 2, max: 3.2, step: 0.05 },
  { key: "secondaryWidth", min: 0.8, max: 1.8, step: 0.05 },
  { key: "bundleSpread", min: 0.65, max: 1.35, step: 0.01 },
  { key: "macroAmplitude", min: 0.6, max: 1.55, step: 0.01 },
  { key: "microAmplitude", min: 0.35, max: 1.2, step: 0.01 },
  { key: "waveFrequency", min: 0.7, max: 1.35, step: 0.01 },
  { key: "flowSpeed", min: 0.45, max: 1.45, step: 0.01 },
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

  try {
    return window.localStorage.getItem(LANGUAGE_STORAGE_KEY) === "en" ? "en" : "cn"
  } catch {
    return "cn"
  }
}

function initialSpaceValue(): number {
  const queryValue = new URLSearchParams(window.location.search).get("space")
  if (queryValue === null) return v2003ParameterDefaults.spaceAmount
  const requested = Number(queryValue)
  return Number.isFinite(requested)
    ? Math.max(0, Math.min(1, requested))
    : v2003ParameterDefaults.spaceAmount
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

function initialPresetId(mode: ModeName): string {
  const requested = new URLSearchParams(window.location.search).get("preset")
  return requested && findPreset(mode, requested)
    ? requested
    : v2003PresetOptions[mode][0].id
}

function initialProcessingMode(mode: ModeName, presetId: string): ProcessingModeName {
  const search = new URLSearchParams(window.location.search)
  const requested = search.get("processing")
  if (requested === "ai-enhance" || requested === "low-latency") return requested
  if (search.get("ai") === "latency") return "low-latency"
  if (search.get("ai") === "enhance") return "ai-enhance"
  return findPreset(mode, presetId)?.processingMode ?? "ai-enhance"
}

function initialGoValue(): number {
  const queryValue = new URLSearchParams(window.location.search).get("go")
  if (queryValue === null) return v2003ParameterDefaults.goAmount
  const requested = Number(queryValue)
  return Number.isFinite(requested) ? Math.max(0, Math.min(1, requested)) : 0.7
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

function initialBooleanState(name: string, fallback: boolean): boolean {
  const requested = new URLSearchParams(window.location.search).get(name)
  if (requested === "1") return true
  if (requested === "0") return false
  return fallback
}

function initialState(theme: ThemeName): Stage1State {
  const mode = initialMode(theme)
  const selectedPresetId = initialPresetId(mode)
  const modeStates = {
    streamer: {
      selectedPresetId: v2003PresetOptions.streamer[0].id,
      processingMode: v2003PresetOptions.streamer[0].processingMode,
    },
    music: {
      selectedPresetId: v2003PresetOptions.music[0].id,
      processingMode: v2003PresetOptions.music[0].processingMode,
    },
  } satisfies Stage1State["modeStates"]

  modeStates[mode] = {
    selectedPresetId,
    processingMode: initialProcessingMode(mode, selectedPresetId),
  }

  return {
    theme: mode === "music" ? "gold" : "blue",
    mode,
    modeStates,
    language: initialLanguage(),
    power: initialBooleanState("power", true),
    muted: initialBooleanState("muted", true),
    input: 82,
    output: 84,
    goValue: initialGoValue(),
    spaceValue: initialSpaceValue(),
    edition: initialEdition(),
  }
}

export function App() {
  const viewportRef = useRef<HTMLDivElement>(null)
  const [state, setState] = useState<Stage1State>(() => initialState(initialTheme()))
  const [runtimePresetOptions, setRuntimePresetOptions] = useState(v2003PresetOptions)
  const theme = state.theme
  const undoHistory = useRef<Stage1State[]>([])
  const redoHistory = useRef<Stage1State[]>([])
  const [scale, setScale] = useState(1)
  const search = useMemo(() => new URLSearchParams(window.location.search), [])
  const [overlayVisible, setOverlayVisible] = useState(search.get("overlay") === "1")
  const [overlayOpacity, setOverlayOpacity] = useState(Number(search.get("overlayOpacity") ?? 50))
  const [signatureAudioLevel, setSignatureAudioLevel] = useState(initialSignatureAudioLevel)
  const [signatureAudioPeak, setSignatureAudioPeak] = useState(0)
  const [goInteractionState, setGoInteractionState] =
    useState<GoMacroInteractionState>("idle")
  const [waveFlowVariant, setWaveFlowVariant] =
    useState<WaveFlowVariant>(initialWaveFlowVariant)
  const [waveFlowTuning, setWaveFlowTuning] = useState<WaveFlowTuning>(
    () => ({ ...waveFlowPresets[initialWaveFlowVariant()] }),
  )
  const [crossSectionVisible, setCrossSectionVisible] = useState(search.get("crossSection") === "1")
  const signaturePeakTimerRef = useRef<number | null>(null)
  const [learnMoreUnavailable, setLearnMoreUnavailable] = useState(false)
  const clean = search.get("clean") === "1"
  const locale = getLocale(state.language)
  const activeModeState = state.modeStates[state.mode]
  const presetOptions = runtimePresetOptions[state.mode]
  const productLearnMoreUrl = (import.meta.env.VITE_SUPERVOX_PRODUCT_LEARN_MORE_URL ?? "").trim()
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
  const interactionLightBoost =
    goInteractionState === "active" ? 0.055 : goInteractionState === "hover" ? 0.026 : 0
  const orbLightIntensity = state.power
    ? 0.048 + state.goValue * 0.038 + interactionLightBoost
    : 0
  const productPanelLightingStyle = {
    "--orb-light-intensity": orbLightIntensity.toFixed(4),
    "--interaction-light-boost": interactionLightBoost.toFixed(4),
    "--orb-light-x": "50%",
    "--orb-light-y": "52%",
  } as CSSProperties

  function applyWaveFlowVariant(variant: WaveFlowVariant) {
    setWaveFlowVariant(variant)
    setWaveFlowTuning({ ...waveFlowPresets[variant] })
  }

  function updateWaveFlowTuning(key: keyof WaveFlowTuning, value: number) {
    setWaveFlowTuning((current) => ({ ...current, [key]: value }))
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

    const applyNativeState = (nativeState: NativeUiState) => {
      setRuntimePresetOptions(nativeState.presets)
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
          muted: nativeState.parameters.muted,
          input: nativeState.parameters.inputTrim * 100,
          output: nativeState.parameters.outputTrim * 100,
          goValue: nativeState.parameters.goAmount,
          spaceValue: nativeState.parameters.spaceAmount,
          edition: nativeState.edition,
        }
      })
    }
    const applyMeters = (meters: NativeMeterState) => {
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
    try {
      window.localStorage.setItem(LANGUAGE_STORAGE_KEY, state.language)
    } catch {
      // Storage can be unavailable in hardened host shells.
    }
  }, [state.language])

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
      }>).detail
      if (typeof detail.audioLevel === "number")
        setSignatureAudioLevel(clampSignatureValue(detail.audioLevel))
      if (typeof detail.peak === "number")
        setSignatureAudioPeak(clampSignatureValue(detail.peak))
      if (detail.variant && waveFlowPresets[detail.variant])
        applyWaveFlowVariant(detail.variant)
    }
    window.addEventListener("supervox-signature-demo", handleSignatureDemo)
    return () => window.removeEventListener("supervox-signature-demo", handleSignatureDemo)
  }, [])

  function updateState(patch: Partial<Stage1State>) {
    setState((current) => {
      const next = { ...current, ...patch }
      if (JSON.stringify(next) === JSON.stringify(current)) return current
      undoHistory.current = [...undoHistory.current.slice(-31), current]
      redoHistory.current = []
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
    const nextPower = !state.power
    updateState({ power: nextPower })
    void superVoxNativeBridge.performAction("power", nextPower)
  }

  function onUndo() {
    if (superVoxNativeBridge.isAvailable) {
      void superVoxNativeBridge.performAction("undo")
      return
    }
    setState((current) => {
      const previous = undoHistory.current.pop()
      if (!previous) return current
      redoHistory.current.push(current)
      return previous
    })
  }

  function onRedo() {
    if (superVoxNativeBridge.isAvailable) {
      void superVoxNativeBridge.performAction("redo")
      return
    }
    setState((current) => {
      const next = redoHistory.current.pop()
      if (!next) return current
      undoHistory.current.push(current)
      return next
    })
  }

  function changeTheme(nextTheme: ThemeName) {
    undoHistory.current = []
    redoHistory.current = []
    setState((current) => ({
      ...current,
      theme: nextTheme,
      mode: nextTheme === "gold" ? "music" : "streamer",
    }))
  }

  function changeMode(mode: ModeName) {
    const nextTheme = mode === "music" ? "gold" : "blue"
    updateState({ mode, theme: nextTheme })
    superVoxNativeBridge.switchMode(mode)
  }

  function changePreset(selectedPresetId: string) {
    const preset = presetOptions.find((option) => option.id === selectedPresetId)
    if (!preset) return

    updateState({
      modeStates: {
        ...state.modeStates,
        [state.mode]: {
          selectedPresetId,
          processingMode: preset.processingMode,
        },
      },
    })
    superVoxNativeBridge.selectPreset(selectedPresetId)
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
            className="product-panel"
            data-go-interaction-state={goInteractionState}
            style={productPanelLightingStyle}
          >
            <BorderBeam
              className="window-border-beam"
              size={132}
              duration={14}
              delay={0.8}
              initialOffset={7}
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
                onClick={onPowerToggle}
              />
              <IconButton label={locale.aria.undo} icon={Undo2} onClick={onUndo} />
              <IconButton label={locale.aria.redo} icon={Redo2} onClick={onRedo} />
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
              onProcessingModeChange={changeProcessingMode}
              onLanguageChange={changeLanguage}
              onNavigateNext={() => {
                void superVoxNativeBridge.performAction("navigate-next")
              }}
            />

            <SignatureVisualPlaceholder
              state={signatureVisualState}
              waveFlowTuning={waveFlowTuning}
              crossSectionVisible={crossSectionVisible}
              locale={locale}
              defaultGoAmount={v2003ParameterDefaults.goAmount}
              onGoAmountChange={changeGoValue}
              onInteractionStateChange={setGoInteractionState}
              onGoGestureStart={() => superVoxNativeBridge.beginGesture("GO_AMOUNT")}
              onGoGestureEnd={() => superVoxNativeBridge.endGesture("GO_AMOUNT")}
            />
            <ModeCard theme={theme} locale={locale} language={state.language} />
            <FooterConsole
              state={state}
              defaultSpaceValue={v2003ParameterDefaults.spaceAmount}
              locale={locale}
              learnMoreUnavailable={learnMoreUnavailable}
              productLearnMoreUrl={productLearnMoreUrl}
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
              onLearnMore={onLearnMore}
            />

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
              {locale.development.signature.go}{" "}
              {Number.isInteger(Math.round(state.goValue * 1000) / 10)
                ? (Math.round(state.goValue * 1000) / 10).toFixed(0)
                : (Math.round(state.goValue * 1000) / 10).toFixed(1)}
              %
              <input
                type="range"
                min="0"
                max="100"
                step="0.1"
                value={state.goValue * 100}
                data-go-development-slider="true"
                onChange={(event) => changeGoValue(Number(event.target.value) / 100)}
              />
            </label>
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
