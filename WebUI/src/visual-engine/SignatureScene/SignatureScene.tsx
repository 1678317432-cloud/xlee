import { Renderer, Transform } from "ogl"
import { useEffect, useRef, useState } from "react"
import {
  superVoxNativeBridge,
  type NativeMeterState,
} from "../../bridge/superVoxNativeBridge"
import { diagnosticFeatures } from "../../stability/DiagnosticFeatureSet"
import {
  createWaveRenderer,
  updateWaveRenderer,
} from "../EnergyWave/WaveRenderer"
import type { WaveFlowTuning } from "../EnergyWave/WaveTypes"
import {
  motionTokens,
} from "../Motion/MotionTokens"
import {
  sharedMotionClock,
  VisualFramePhase,
} from "../Motion/MotionClock"
import { VisualEnvelope } from "../Motion/VisualEnvelope"
import {
  createOrbRenderer,
  updateOrbRenderer,
} from "../Orb/OrbRenderer"
import { visualThemes, useVisualState } from "../Theme/ThemeProvider"
import {
  clampVisualValue,
  type TextureDebugMode,
  type VisualState,
} from "../types"

type SignatureRuntime = {
  wake: () => void
}

let signatureRendererCreations = 0
let signatureShaderProgramCreations = 0

export function SignatureScene({
  waveFlowTuning,
  textureDebugMode,
  interactionAmount,
  goAmount,
  onVisualEnvelopeChange,
}: {
  waveFlowTuning: WaveFlowTuning
  textureDebugMode: TextureDebugMode
  interactionAmount: number
  goAmount: number
  onVisualEnvelopeChange?: (audioLevel: number, audioPeak: number) => void
}) {
  const state = useVisualState()
  const containerRef = useRef<HTMLDivElement>(null)
  const stateRef = useRef<VisualState>({ ...state, goAmount })
  const waveFlowTuningRef = useRef(waveFlowTuning)
  const textureDebugModeRef = useRef(textureDebugMode)
  const interactionAmountRef = useRef(interactionAmount)
  const envelopeCallbackRef = useRef(onVisualEnvelopeChange)
  const runtimeRef = useRef<SignatureRuntime | null>(null)
  const nativeAudioRef = useRef<{ level: number; peak: number } | null>(null)
  const [contextGeneration, setContextGeneration] = useState(0)

  useEffect(() => {
    stateRef.current = { ...state, goAmount }
    runtimeRef.current?.wake()
  }, [goAmount, state])

  useEffect(() => {
    waveFlowTuningRef.current = waveFlowTuning
    runtimeRef.current?.wake()
  }, [waveFlowTuning])

  useEffect(() => {
    textureDebugModeRef.current = textureDebugMode
    runtimeRef.current?.wake()
  }, [textureDebugMode])

  useEffect(() => {
    interactionAmountRef.current = interactionAmount
    runtimeRef.current?.wake()
  }, [interactionAmount])

  useEffect(() => {
    envelopeCallbackRef.current = onVisualEnvelopeChange
  }, [onVisualEnvelopeChange])

  useEffect(() => {
    if (!diagnosticFeatures.metersEnabled || !superVoxNativeBridge.isAvailable)
      return
    return superVoxNativeBridge.subscribeMeters((meters: NativeMeterState) => {
      nativeAudioRef.current = {
        level: clampVisualValue(meters.audioLevel),
        peak: clampVisualValue(meters.audioPeak),
      }
      runtimeRef.current?.wake()
    })
  }, [])

  useEffect(() => {
    const container = containerRef.current
    if (!container) return
    const host: HTMLDivElement = container

    let contextLost = false
    let intersecting = true
    let unsubscribeFrame: (() => void) | null = null
    let lastFrameTime = sharedMotionClock.now()
    let lastEnvelopeReport = 0
    let lastFrameDiagnosticsReport = 0
    const envelope = new VisualEnvelope(
      stateRef.current,
      waveFlowTuningRef.current,
      interactionAmountRef.current,
    )
    const frameDiagnosticsEnabled =
      import.meta.env.DEV
      && new URLSearchParams(window.location.search).has("diagnostics")

    let renderer: Renderer
    try {
      renderer = new Renderer({
        alpha: true,
        antialias: true,
        depth: false,
        webgl: 1,
        dpr: Math.min(window.devicePixelRatio || 1, 2),
        premultipliedAlpha: true,
      })
      signatureRendererCreations += 1
    } catch (error) {
      host.dataset.contextStatus = "unavailable"
      superVoxNativeBridge.reportDiagnostic(
        `webgl-context:${error instanceof Error ? error.message : String(error)}`,
      )
      return
    }

    const gl = renderer.gl
    renderer.getExtension("OES_standard_derivatives")
    const canvas = gl.canvas as HTMLCanvasElement
    const initialState = stateRef.current
    const initialTheme = visualThemes[initialState.theme]
    const root = new Transform()
    const wave = createWaveRenderer({
      gl,
      root,
      theme: initialTheme,
      tuning: waveFlowTuningRef.current,
      goAmount: clampVisualValue(initialState.goAmount),
      power: initialState.powerOn ? 1 : 0,
      muted: initialState.muted,
    })
    const orb = createOrbRenderer({
      gl,
      root,
      wave,
      theme: initialTheme,
      state: initialState,
    })

    canvas.className = "signature-canvas"
    canvas.dataset.signatureCanvas = "true"
    canvas.dataset.contextStatus = "ready"
    canvas.dataset.reducedMotion = initialState.reducedMotion ? "true" : "false"
    canvas.dataset.drawPasses = "4"
    canvas.dataset.webglContexts = "1"
    canvas.dataset.flowAlgorithm = "wave-filament-premium"
    canvas.setAttribute("aria-hidden", "true")
    gl.clearColor(0, 0, 0, 0)
    host.appendChild(canvas)

    const programs = [...wave.programs, ["orb", orb.program] as const]
    signatureShaderProgramCreations += programs.length
    canvas.dataset.rendererCreations = String(signatureRendererCreations)
    canvas.dataset.shaderProgramCreations =
      String(signatureShaderProgramCreations)
    for (const [name, program] of programs) {
      if (gl.getProgramParameter(program.program, gl.LINK_STATUS)) continue
      superVoxNativeBridge.reportDiagnostic(
        `webgl-program:${name}:${gl.getProgramInfoLog(program.program) || "link-failed"}`,
      )
    }

    function resize() {
      const width = Math.max(1, host.clientWidth)
      const height = Math.max(1, host.clientHeight)
      const requestedDpr = Math.min(window.devicePixelRatio || 1, 2)
      const longestSide = Math.max(width, height) * requestedDpr
      const dpr =
        longestSide > 3840
          ? (requestedDpr * 3840) / longestSide
          : requestedDpr
      renderer.dpr = dpr
      renderer.setSize(width, height)
      canvas.style.width = `${width}px`
      canvas.style.height = `${height}px`
      wave.uniforms.uCssResolution.value.set(width, height)
      orb.uniforms.uResolution.value.set(gl.canvas.width, gl.canvas.height)
      canvas.dataset.dpr = dpr.toFixed(2)
    }

    function shouldAnimate() {
      return !contextLost && intersecting && !document.hidden
    }

    function stop() {
      unsubscribeFrame?.()
      unsubscribeFrame = null
      canvas.dataset.animating = "false"
    }

    function renderFrame(now: number) {
      if (!shouldAnimate()) {
        stop()
        return
      }

      const deltaSeconds = Math.min(
        0.05,
        Math.max(0, (now - lastFrameTime) / 1000),
      )
      lastFrameTime = now
      const target = stateRef.current
      const nativeAudio = nativeAudioRef.current
      const sourceAudio =
        nativeAudio?.level ?? clampVisualValue(target.audioLevel)
      const sourcePeak =
        nativeAudio?.peak ?? clampVisualValue(target.audioPeak)
      const frame = envelope.step({
        deltaSeconds,
        state: target,
        tuning: waveFlowTuningRef.current,
        interaction: interactionAmountRef.current,
        audioLevel: sourceAudio,
        audioPeak: sourcePeak,
      })

      if (now - lastEnvelopeReport >= motionTokens.visualEnvelopeReportMs) {
        lastEnvelopeReport = now
        envelopeCallbackRef.current?.(frame.audioLevel, frame.audioPeak)
      }

      const theme = visualThemes[target.theme]
      const textureMode = textureDebugModeRef.current
      updateWaveRenderer({
        renderer: wave,
        frame,
        theme,
        textureDebugMode: textureMode,
        muted: target.muted,
      })
      updateOrbRenderer({
        renderer: orb,
        frame,
        theme,
        textureDebugMode: textureMode,
        reducedMotion: target.reducedMotion,
      })
      canvas.dataset.reducedMotion = target.reducedMotion ? "true" : "false"

      if (
        frameDiagnosticsEnabled
        && now - lastFrameDiagnosticsReport >= motionTokens.diagnosticsReportMs
      ) {
        lastFrameDiagnosticsReport = now
        canvas.dataset.activeFilaments = Math.round(
          3 + frame.reactiveEnergy * (frame.tuning.filamentCount - 3),
        ).toString()
        canvas.dataset.coreHaloRatio = frame.tuning.coreHaloRatio.toFixed(2)
        canvas.dataset.orbRotationSpeed = frame.rotationSpeed.toFixed(4)
        canvas.dataset.orbRotationTarget = frame.rotationTarget.toFixed(4)
        canvas.dataset.orbRotationPhase = frame.orbRotationPhase.toFixed(5)
        canvas.dataset.orbFlowPhase = frame.orbFlowPhase.toFixed(5)
        canvas.dataset.orbTime = frame.elapsedTime.toFixed(4)
        canvas.dataset.orbRotationRatio = frame.rotationRatio.toFixed(4)
        canvas.dataset.orbFlowActivity = frame.flowActivity.toFixed(4)
        canvas.dataset.textureDebugMode = textureMode
        canvas.dataset.ambientIdle =
          frame.reactiveEnergy < 0.01 && target.powerOn ? "true" : "false"
      }

      renderer.render({ scene: root })

      if (
        !target.powerOn
        && frame.power < motionTokens.powerStopThreshold
      ) {
        stop()
      }
    }

    function wake() {
      if (unsubscribeFrame || !shouldAnimate()) return
      lastFrameTime = sharedMotionClock.now()
      canvas.dataset.animating = "true"
      unsubscribeFrame = sharedMotionClock.subscribe(
        renderFrame,
        VisualFramePhase.Render,
      )
    }

    runtimeRef.current = { wake }

    const resizeObserver = new ResizeObserver(resize)
    resizeObserver.observe(host)
    const intersectionObserver = new IntersectionObserver(
      ([entry]) => {
        intersecting = entry.isIntersecting
        if (intersecting) wake()
        else stop()
      },
      { threshold: 0 },
    )
    intersectionObserver.observe(host)

    const handleVisibilityChange = () => {
      if (document.hidden) stop()
      else wake()
    }
    const handleContextLost = (event: Event) => {
      event.preventDefault()
      contextLost = true
      canvas.dataset.contextStatus = "lost"
      stop()
    }
    const handleContextRestored = () => {
      canvas.dataset.contextStatus = "restoring"
      setContextGeneration((generation) => generation + 1)
    }

    document.addEventListener("visibilitychange", handleVisibilityChange)
    canvas.addEventListener("webglcontextlost", handleContextLost)
    canvas.addEventListener("webglcontextrestored", handleContextRestored)
    resize()
    wake()

    return () => {
      runtimeRef.current = null
      stop()
      resizeObserver.disconnect()
      intersectionObserver.disconnect()
      document.removeEventListener("visibilitychange", handleVisibilityChange)
      canvas.removeEventListener("webglcontextlost", handleContextLost)
      canvas.removeEventListener("webglcontextrestored", handleContextRestored)
      wave.geometry.geometry.remove()
      if (host.contains(canvas))
        host.removeChild(canvas)
      gl.getExtension("WEBGL_lose_context")?.loseContext()
    }
  }, [contextGeneration])

  return <div className="signature-canvas-host" ref={containerRef} />
}
