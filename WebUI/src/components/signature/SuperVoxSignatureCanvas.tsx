import { Color, Mesh, Program, Renderer, Transform, Triangle, Vec2 } from "ogl"
import { useEffect, useRef, useState } from "react"
import {
  superVoxNativeBridge,
  type NativeMeterState,
} from "../../bridge/superVoxNativeBridge"
import { createWaveFlowGeometry } from "./waveFlowGeometry"
import {
  waveCoreFragmentShader,
  waveFlowVertexShader,
  waveHaloFragmentShader,
  wavePacketFragmentShader,
} from "./waveFlowShaders"
import { signatureFragmentShader, signatureVertexShader } from "./signatureShaders"
import {
  clampSignatureValue,
  envelopeStep,
  type SignatureVisualState,
  type TextureDebugMode,
  type WaveFlowTuning,
} from "./signatureState"
import { signatureThemes } from "./signatureTheme"

type SignatureRuntime = {
  wake: () => void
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

function smoothstep(edge0: number, edge1: number, value: number) {
  const normalized = Math.max(0, Math.min(1, (value - edge0) / (edge1 - edge0)))
  return normalized * normalized * (3 - 2 * normalized)
}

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

export function SuperVoxSignatureCanvas({
  state,
  waveFlowTuning,
  textureDebugMode,
  interactionAmount,
  onVisualEnvelopeChange,
}: {
  state: SignatureVisualState
  waveFlowTuning: WaveFlowTuning
  textureDebugMode: TextureDebugMode
  interactionAmount: number
  onVisualEnvelopeChange?: (audioLevel: number, audioPeak: number) => void
}) {
  const containerRef = useRef<HTMLDivElement>(null)
  const stateRef = useRef(state)
  const waveFlowTuningRef = useRef(waveFlowTuning)
  const textureDebugModeRef = useRef(textureDebugMode)
  const interactionAmountRef = useRef(interactionAmount)
  const envelopeCallbackRef = useRef(onVisualEnvelopeChange)
  const runtimeRef = useRef<SignatureRuntime | null>(null)
  const nativeAudioRef = useRef<{ level: number; peak: number } | null>(null)
  const [contextGeneration, setContextGeneration] = useState(0)

  useEffect(() => {
    stateRef.current = state
    runtimeRef.current?.wake()
  }, [state])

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
    if (!superVoxNativeBridge.isAvailable) return
    return superVoxNativeBridge.subscribeMeters((meters: NativeMeterState) => {
      nativeAudioRef.current = {
        level: clampSignatureValue(meters.audioLevel),
        peak: clampSignatureValue(meters.audioPeak),
      }
      runtimeRef.current?.wake()
    })
  }, [])

  useEffect(() => {
    const container = containerRef.current
    if (!container) return
    const host: HTMLDivElement = container

    const reducedMotionQuery = window.matchMedia("(prefers-reduced-motion: reduce)")
    let reducedMotion = reducedMotionQuery.matches
    let contextLost = false
    let intersecting = true
    let frameId = 0
    let running = false
    let lastFrameTime = performance.now()
    let elapsedTime = 0
    let flowElapsedTime = 0
    let orbRotationPhase = 0
    let orbFlowPhase = 0
    let smoothedGo = clampSignatureValue(stateRef.current.goAmount)
    let smoothedAudio = 0
    let smoothedFlowActivity = 0
    let smoothedPeak = 0
    let smoothedPower = stateRef.current.powerOn ? 1 : 0
    let smoothedInteraction = interactionAmountRef.current
    let smoothedTuning = { ...waveFlowTuningRef.current }
    let smoothedRotationSpeed =
      (0.21 + smoothedGo * 0.1) * (0.58 + smoothedGo * 0.18) * 1.07
    let smoothedOrbFlowSpeed =
      (0.16 + smoothedGo * 0.12) * (0.58 + smoothedGo * 0.18)
    let lastEnvelopeReport = 0
    let lastFrameDiagnosticsReport = 0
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
    canvas.className = "signature-canvas"
    canvas.dataset.signatureCanvas = "true"
    canvas.dataset.contextStatus = "ready"
    canvas.dataset.reducedMotion = reducedMotion ? "true" : "false"
    canvas.dataset.drawPasses = "4"
    canvas.dataset.webglContexts = "1"
    canvas.dataset.flowAlgorithm = "wave-filament-premium"
    canvas.setAttribute("aria-hidden", "true")
    gl.clearColor(0, 0, 0, 0)
    host.appendChild(canvas)

    const initialTheme = signatureThemes[stateRef.current.theme]
    const sharedFlowUniforms = {
      uCssResolution: { value: new Vec2(1, 1) },
      uThemeColor: { value: new Color(...initialTheme.primary) },
      uSecondaryColor: { value: new Color(...initialTheme.secondary) },
      uHighlightColor: { value: new Color(...initialTheme.highlight) },
      uTime: { value: 0 },
      uReactiveEnergy: { value: 0 },
      uTextureDebugMode: { value: 0 },
      uGoAmount: { value: smoothedGo },
      uAudioPeak: { value: 0 },
      uPower: { value: smoothedPower },
      uMuted: { value: stateRef.current.muted ? 1 : 0 },
      uFilamentCount: { value: smoothedTuning.filamentCount },
      uHeroWidth: { value: smoothedTuning.heroWidth },
      uSecondaryWidth: { value: smoothedTuning.secondaryWidth },
      uHaloRadius: { value: smoothedTuning.haloRadius },
      uFlowSpeed: { value: smoothedTuning.flowSpeed },
      uHaloOpacity: { value: smoothedTuning.haloOpacity },
      uPacketCount: { value: smoothedTuning.packetCount },
      uPacketSpeed: { value: smoothedTuning.packetSpeed },
      uCoreHaloRatio: { value: smoothedTuning.coreHaloRatio },
    }
    const flowGeometry = createWaveFlowGeometry(gl)
    const root = new Transform()
    const haloProgram = new Program(gl, {
      vertex: waveFlowVertexShader,
      fragment: waveHaloFragmentShader,
      uniforms: { ...sharedFlowUniforms, uPass: { value: 1 } },
      transparent: true,
      depthTest: false,
      depthWrite: false,
      cullFace: null,
    })
    const coreProgram = new Program(gl, {
      vertex: waveFlowVertexShader,
      fragment: waveCoreFragmentShader,
      uniforms: { ...sharedFlowUniforms, uPass: { value: 0 } },
      transparent: true,
      depthTest: false,
      depthWrite: false,
      cullFace: null,
    })
    const packetProgram = new Program(gl, {
      vertex: waveFlowVertexShader,
      fragment: wavePacketFragmentShader,
      uniforms: { ...sharedFlowUniforms, uPass: { value: 2 } },
      transparent: true,
      depthTest: false,
      depthWrite: false,
      cullFace: null,
    })
    new Mesh(gl, {
      geometry: flowGeometry.geometry,
      program: haloProgram,
      renderOrder: 10,
      frustumCulled: false,
    }).setParent(root)
    new Mesh(gl, {
      geometry: flowGeometry.geometry,
      program: coreProgram,
      renderOrder: 20,
      frustumCulled: false,
    }).setParent(root)
    new Mesh(gl, {
      geometry: flowGeometry.geometry,
      program: packetProgram,
      renderOrder: 30,
      frustumCulled: false,
    }).setParent(root)

    const orbUniforms = {
      uTime: { value: 0 },
      uResolution: { value: new Vec2(1, 1) },
      uThemeColor: sharedFlowUniforms.uThemeColor,
      uSecondaryColor: sharedFlowUniforms.uSecondaryColor,
      uHighlightColor: sharedFlowUniforms.uHighlightColor,
      uGoAmount: sharedFlowUniforms.uGoAmount,
      uAudioLevel: { value: 0 },
      uAudioPeak: sharedFlowUniforms.uAudioPeak,
      uOrbRotationPhase: { value: 0 },
      uOrbFlowPhase: { value: 0 },
      uGlow: { value: initialTheme.idleGlow },
      uPower: sharedFlowUniforms.uPower,
      uReducedMotion: { value: reducedMotion ? 1 : 0 },
      uTextureDebugMode: sharedFlowUniforms.uTextureDebugMode,
    }
    const orbProgram = new Program(gl, {
      vertex: signatureVertexShader,
      fragment: signatureFragmentShader,
      uniforms: orbUniforms,
      transparent: true,
      depthTest: false,
      depthWrite: false,
    })

    const programs = [
      ["wave-halo", haloProgram],
      ["wave-core", coreProgram],
      ["wave-packet", packetProgram],
      ["orb", orbProgram],
    ] as const
    for (const [name, program] of programs) {
      if (gl.getProgramParameter(program.program, gl.LINK_STATUS)) continue
      superVoxNativeBridge.reportDiagnostic(
        `webgl-program:${name}:${gl.getProgramInfoLog(program.program) || "link-failed"}`,
      )
    }
    new Mesh(gl, {
      geometry: new Triangle(gl),
      program: orbProgram,
      renderOrder: 40,
      frustumCulled: false,
    }).setParent(root)

    function resize() {
      const width = Math.max(1, host.clientWidth)
      const height = Math.max(1, host.clientHeight)
      const requestedDpr = Math.min(window.devicePixelRatio || 1, 2)
      const longestSide = Math.max(width, height) * requestedDpr
      const dpr = longestSide > 3840 ? (requestedDpr * 3840) / longestSide : requestedDpr
      renderer.dpr = dpr
      renderer.setSize(width, height)
      canvas.style.width = `${width}px`
      canvas.style.height = `${height}px`
      sharedFlowUniforms.uCssResolution.value.set(width, height)
      orbUniforms.uResolution.value.set(gl.canvas.width, gl.canvas.height)
      canvas.dataset.dpr = dpr.toFixed(2)
    }

    function shouldAnimate() {
      return !contextLost && intersecting && !document.hidden
    }

    function stop() {
      if (frameId) cancelAnimationFrame(frameId)
      frameId = 0
      running = false
      canvas.dataset.animating = "false"
    }

    function renderFrame(now: number) {
      if (!shouldAnimate()) {
        stop()
        return
      }

      const deltaSeconds = Math.min(0.05, Math.max(0, (now - lastFrameTime) / 1000))
      lastFrameTime = now
      const target = stateRef.current
      const targetPower = target.powerOn ? 1 : 0
      const nativeAudio = nativeAudioRef.current
      const sourceAudio = nativeAudio?.level ?? clampSignatureValue(target.audioLevel)
      const sourcePeak = nativeAudio?.peak ?? clampSignatureValue(target.audioPeak)
      const targetAudio = target.powerOn && !target.muted ? sourceAudio : 0
      const targetPeak = target.powerOn && !target.muted ? sourcePeak : 0

      smoothedGo = envelopeStep(smoothedGo, clampSignatureValue(target.goAmount), deltaSeconds, 0.18)
      smoothedAudio = envelopeStep(
        smoothedAudio,
        targetAudio,
        deltaSeconds,
        targetAudio > smoothedAudio ? 0.075 : 0.36,
      )
      smoothedFlowActivity = envelopeStep(
        smoothedFlowActivity,
        targetAudio,
        deltaSeconds,
        targetAudio > smoothedFlowActivity ? 0.14 : 0.48,
      )
      smoothedPeak = envelopeStep(
        smoothedPeak,
        targetPeak,
        deltaSeconds,
        targetPeak > smoothedPeak ? 0.035 : 0.34,
      )
      if (now - lastEnvelopeReport >= 33) {
        lastEnvelopeReport = now
        envelopeCallbackRef.current?.(smoothedAudio, smoothedPeak)
      }
      smoothedPower = envelopeStep(
        smoothedPower,
        targetPower,
        deltaSeconds,
        targetPower > smoothedPower ? 0.11 : 0.46,
      )
      const targetInteraction = clampSignatureValue(interactionAmountRef.current)
      smoothedInteraction = envelopeStep(
        smoothedInteraction,
        targetInteraction,
        deltaSeconds,
        targetInteraction > smoothedInteraction ? 0.08 : 0.2,
      )
      const tuningTarget = waveFlowTuningRef.current
      for (const key of WAVE_TUNING_KEYS) {
        smoothedTuning[key] = envelopeStep(
          smoothedTuning[key],
          tuningTarget[key],
          deltaSeconds,
          0.22,
        )
      }

      const motionScale = reducedMotion ? 0.48 : 1
      const reactiveEnergy = smoothstep(0.035, 0.22, smoothedAudio)
      const idleFlow = 0.11 + smoothedTuning.flowSpeed * 0.05
      const reactiveFlow = reactiveEnergy * (0.21 + smoothedTuning.flowSpeed * 0.16)
      const idlePhaseScale = 0.58 + smoothedGo * 0.18
      const idleRotationSpeed =
        (0.21 + smoothedGo * 0.1) * idlePhaseScale * 1.07 * motionScale
      const rotationRatio =
        1
        + smoothedFlowActivity * 0.31
        + smoothedFlowActivity * smoothedFlowActivity * 0.09
      const targetRotationSpeed = idleRotationSpeed * rotationRatio
      const idleOrbFlowSpeed =
        (0.16 + smoothedGo * 0.12) * idlePhaseScale * motionScale
      const targetOrbFlowSpeed = idleOrbFlowSpeed * (
        1 + smoothedFlowActivity * 0.72 + reactiveEnergy * 0.12
      )
      smoothedRotationSpeed = envelopeStep(
        smoothedRotationSpeed,
        targetRotationSpeed,
        deltaSeconds,
        targetRotationSpeed > smoothedRotationSpeed ? 0.24 : 0.6,
      )
      smoothedOrbFlowSpeed = envelopeStep(
        smoothedOrbFlowSpeed,
        targetOrbFlowSpeed,
        deltaSeconds,
        targetOrbFlowSpeed > smoothedOrbFlowSpeed ? 0.14 : 0.48,
      )
      elapsedTime += deltaSeconds * motionScale
      orbRotationPhase = (orbRotationPhase + deltaSeconds * smoothedRotationSpeed) % (Math.PI * 2)
      orbFlowPhase = (orbFlowPhase + deltaSeconds * smoothedOrbFlowSpeed) % 4096
      flowElapsedTime += deltaSeconds * (idleFlow + reactiveFlow) * motionScale
      const idleBreath = ambientIdleNoise(elapsedTime)
      const theme = signatureThemes[target.theme]

      sharedFlowUniforms.uThemeColor.value.set(...theme.primary)
      sharedFlowUniforms.uSecondaryColor.value.set(...theme.secondary)
      sharedFlowUniforms.uHighlightColor.value.set(...theme.highlight)
      sharedFlowUniforms.uTime.value = flowElapsedTime
      sharedFlowUniforms.uReactiveEnergy.value = reactiveEnergy
      const textureMode = textureDebugModeRef.current
      sharedFlowUniforms.uTextureDebugMode.value =
        textureMode === "sharp-core" ? 1 : textureMode === "halo" ? 2 : 0
      sharedFlowUniforms.uGoAmount.value = clampSignatureValue(
        smoothedGo + smoothedInteraction * 0.025,
      )
      sharedFlowUniforms.uAudioPeak.value = smoothedPeak
      sharedFlowUniforms.uPower.value = smoothedPower
      sharedFlowUniforms.uMuted.value = target.muted ? 1 : 0
      sharedFlowUniforms.uFilamentCount.value = smoothedTuning.filamentCount
      sharedFlowUniforms.uHeroWidth.value = smoothedTuning.heroWidth
      sharedFlowUniforms.uSecondaryWidth.value = smoothedTuning.secondaryWidth
      sharedFlowUniforms.uHaloRadius.value = smoothedTuning.haloRadius
      sharedFlowUniforms.uFlowSpeed.value = smoothedTuning.flowSpeed
      sharedFlowUniforms.uHaloOpacity.value = smoothedTuning.haloOpacity
      sharedFlowUniforms.uPacketCount.value = smoothedTuning.packetCount
      sharedFlowUniforms.uPacketSpeed.value = smoothedTuning.packetSpeed
      sharedFlowUniforms.uCoreHaloRatio.value = smoothedTuning.coreHaloRatio
      flowGeometry.update(flowElapsedTime, smoothedTuning, reactiveEnergy)

      orbUniforms.uTime.value = elapsedTime
      orbUniforms.uAudioLevel.value = smoothedFlowActivity
      orbUniforms.uOrbRotationPhase.value = orbRotationPhase
      orbUniforms.uOrbFlowPhase.value = orbFlowPhase
      orbUniforms.uGlow.value =
        theme.idleGlow
        + smoothedGo * 0.24
        + smoothedAudio * 0.34
        + smoothedPeak * 0.18
        + smoothedInteraction * 0.1
      orbUniforms.uReducedMotion.value = reducedMotion ? 1 : 0

      if (frameDiagnosticsEnabled && now - lastFrameDiagnosticsReport >= 250) {
        lastFrameDiagnosticsReport = now
        canvas.dataset.activeFilaments = Math.round(
          3 + reactiveEnergy * (smoothedTuning.filamentCount - 3),
        ).toString()
        canvas.dataset.coreHaloRatio = smoothedTuning.coreHaloRatio.toFixed(2)
        canvas.dataset.orbRotationSpeed = smoothedRotationSpeed.toFixed(4)
        canvas.dataset.orbRotationTarget = targetRotationSpeed.toFixed(4)
        canvas.dataset.orbRotationPhase = orbRotationPhase.toFixed(5)
        canvas.dataset.orbFlowPhase = orbFlowPhase.toFixed(5)
        canvas.dataset.orbTime = elapsedTime.toFixed(4)
        canvas.dataset.orbRotationRatio = (
          smoothedRotationSpeed / Math.max(0.0001, idleRotationSpeed)
        ).toFixed(4)
        canvas.dataset.orbFlowActivity = smoothedFlowActivity.toFixed(4)
        canvas.dataset.textureDebugMode = textureMode
        canvas.dataset.ambientIdle =
          reactiveEnergy < 0.01 && target.powerOn ? "true" : "false"
      }
      renderer.render({ scene: root })

      if (!target.powerOn && smoothedPower < 0.003) {
        stop()
        return
      }
      frameId = requestAnimationFrame(renderFrame)
    }

    function wake() {
      if (running || !shouldAnimate()) return
      running = true
      lastFrameTime = performance.now()
      canvas.dataset.animating = "true"
      frameId = requestAnimationFrame(renderFrame)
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
    const handleReducedMotionChange = (event: MediaQueryListEvent) => {
      reducedMotion = event.matches
      canvas.dataset.reducedMotion = reducedMotion ? "true" : "false"
      wake()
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
    reducedMotionQuery.addEventListener("change", handleReducedMotionChange)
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
      reducedMotionQuery.removeEventListener("change", handleReducedMotionChange)
      canvas.removeEventListener("webglcontextlost", handleContextLost)
      canvas.removeEventListener("webglcontextrestored", handleContextRestored)
      flowGeometry.geometry.remove()
      if (host.contains(canvas)) host.removeChild(canvas)
      gl.getExtension("WEBGL_lose_context")?.loseContext()
    }
  }, [contextGeneration])

  return <div className="signature-canvas-host" ref={containerRef} />
}
