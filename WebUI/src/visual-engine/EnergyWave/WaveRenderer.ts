import {
  Color,
  Mesh,
  Program,
  type OGLRenderingContext,
  type Transform,
  Vec2,
} from "ogl"
import { clampVisualValue, type TextureDebugMode, type VisualEnvelopeFrame, type VisualTheme } from "../types"
import { createWaveFlowGeometry } from "./WaveGeometry"
import {
  waveCoreFragmentShader,
  waveFlowVertexShader,
  waveHaloFragmentShader,
  wavePacketFragmentShader,
} from "./WaveShader"
import type { WaveFlowTuning } from "./WaveTypes"

export function createWaveRenderer({
  gl,
  root,
  theme,
  tuning,
  goAmount,
  power,
  muted,
}: {
  gl: OGLRenderingContext
  root: Transform
  theme: VisualTheme
  tuning: WaveFlowTuning
  goAmount: number
  power: number
  muted: boolean
}) {
  const uniforms = {
    uCssResolution: { value: new Vec2(1, 1) },
    uThemeColor: { value: new Color(...theme.primary) },
    uSecondaryColor: { value: new Color(...theme.secondary) },
    uHighlightColor: { value: new Color(...theme.highlight) },
    uTime: { value: 0 },
    uReactiveEnergy: { value: 0 },
    uTextureDebugMode: { value: 0 },
    uGoAmount: { value: goAmount },
    uAudioPeak: { value: 0 },
    uPower: { value: power },
    uMuted: { value: muted ? 1 : 0 },
    uFilamentCount: { value: tuning.filamentCount },
    uHeroWidth: { value: tuning.heroWidth },
    uSecondaryWidth: { value: tuning.secondaryWidth },
    uHaloRadius: { value: tuning.haloRadius },
    uFlowSpeed: { value: tuning.flowSpeed },
    uHaloOpacity: { value: tuning.haloOpacity },
    uPacketCount: { value: tuning.packetCount },
    uPacketSpeed: { value: tuning.packetSpeed },
    uCoreHaloRatio: { value: tuning.coreHaloRatio },
  }
  const geometry = createWaveFlowGeometry(gl)
  const haloProgram = new Program(gl, {
    vertex: waveFlowVertexShader,
    fragment: waveHaloFragmentShader,
    uniforms: { ...uniforms, uPass: { value: 1 } },
    transparent: true,
    depthTest: false,
    depthWrite: false,
    cullFace: null,
  })
  const coreProgram = new Program(gl, {
    vertex: waveFlowVertexShader,
    fragment: waveCoreFragmentShader,
    uniforms: { ...uniforms, uPass: { value: 0 } },
    transparent: true,
    depthTest: false,
    depthWrite: false,
    cullFace: null,
  })
  const packetProgram = new Program(gl, {
    vertex: waveFlowVertexShader,
    fragment: wavePacketFragmentShader,
    uniforms: { ...uniforms, uPass: { value: 2 } },
    transparent: true,
    depthTest: false,
    depthWrite: false,
    cullFace: null,
  })

  new Mesh(gl, {
    geometry: geometry.geometry,
    program: haloProgram,
    renderOrder: 10,
    frustumCulled: false,
  }).setParent(root)
  new Mesh(gl, {
    geometry: geometry.geometry,
    program: coreProgram,
    renderOrder: 20,
    frustumCulled: false,
  }).setParent(root)
  new Mesh(gl, {
    geometry: geometry.geometry,
    program: packetProgram,
    renderOrder: 30,
    frustumCulled: false,
  }).setParent(root)

  return {
    uniforms,
    geometry,
    programs: [
      ["wave-halo", haloProgram],
      ["wave-core", coreProgram],
      ["wave-packet", packetProgram],
    ] as const,
  }
}

export type WaveRenderer = ReturnType<typeof createWaveRenderer>

export function updateWaveRenderer({
  renderer,
  frame,
  theme,
  textureDebugMode,
  muted,
}: {
  renderer: WaveRenderer
  frame: VisualEnvelopeFrame
  theme: VisualTheme
  textureDebugMode: TextureDebugMode
  muted: boolean
}) {
  const { uniforms } = renderer
  uniforms.uThemeColor.value.set(...theme.primary)
  uniforms.uSecondaryColor.value.set(...theme.secondary)
  uniforms.uHighlightColor.value.set(...theme.highlight)
  uniforms.uTime.value = frame.flowElapsedTime
  uniforms.uReactiveEnergy.value = frame.reactiveEnergy
  uniforms.uTextureDebugMode.value =
    textureDebugMode === "sharp-core" ? 1 : textureDebugMode === "halo" ? 2 : 0
  uniforms.uGoAmount.value = clampVisualValue(
    frame.goAmount + frame.interaction * 0.025,
  )
  uniforms.uAudioPeak.value = frame.audioPeak
  uniforms.uPower.value = frame.power
  uniforms.uMuted.value = muted ? 1 : 0
  uniforms.uFilamentCount.value = frame.tuning.filamentCount
  uniforms.uHeroWidth.value = frame.tuning.heroWidth
  uniforms.uSecondaryWidth.value = frame.tuning.secondaryWidth
  uniforms.uHaloRadius.value = frame.tuning.haloRadius
  uniforms.uFlowSpeed.value = frame.tuning.flowSpeed
  uniforms.uHaloOpacity.value = frame.tuning.haloOpacity
  uniforms.uPacketCount.value = frame.tuning.packetCount
  uniforms.uPacketSpeed.value = frame.tuning.packetSpeed
  uniforms.uCoreHaloRatio.value = frame.tuning.coreHaloRatio
  renderer.geometry.update(
    frame.flowElapsedTime,
    frame.tuning,
    frame.reactiveEnergy,
  )
}
