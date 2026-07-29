import {
  Mesh,
  Program,
  Triangle,
  type OGLRenderingContext,
  type Transform,
  Vec2,
} from "ogl"
import type { WaveRenderer } from "../EnergyWave/WaveRenderer"
import type { VisualState, VisualTheme } from "../types"
import type { OrbFrameState } from "./OrbTypes"
import {
  signatureFragmentShader,
  signatureVertexShader,
} from "./OrbShader"

export function createOrbRenderer({
  gl,
  root,
  wave,
  theme,
  state,
}: {
  gl: OGLRenderingContext
  root: Transform
  wave: WaveRenderer
  theme: VisualTheme
  state: VisualState
}) {
  const uniforms = {
    uTime: { value: 0 },
    uResolution: { value: new Vec2(1, 1) },
    uThemeColor: wave.uniforms.uThemeColor,
    uSecondaryColor: wave.uniforms.uSecondaryColor,
    uHighlightColor: wave.uniforms.uHighlightColor,
    uGoAmount: wave.uniforms.uGoAmount,
    uAudioLevel: { value: 0 },
    uAudioPeak: wave.uniforms.uAudioPeak,
    uOrbRotationPhase: { value: 0 },
    uOrbFlowPhase: { value: 0 },
    uGlow: { value: theme.idleGlow },
    uPower: wave.uniforms.uPower,
    uReducedMotion: { value: state.reducedMotion ? 1 : 0 },
    uTextureDebugMode: wave.uniforms.uTextureDebugMode,
  }
  const program = new Program(gl, {
    vertex: signatureVertexShader,
    fragment: signatureFragmentShader,
    uniforms,
    transparent: true,
    depthTest: false,
    depthWrite: false,
  })

  new Mesh(gl, {
    geometry: new Triangle(gl),
    program,
    renderOrder: 40,
    frustumCulled: false,
  }).setParent(root)

  return { uniforms, program }
}

export type OrbRenderer = ReturnType<typeof createOrbRenderer>

export function updateOrbRenderer({
  renderer,
  frame,
  theme,
  textureDebugMode,
  reducedMotion,
}: {
  renderer: OrbRenderer
} & OrbFrameState) {
  renderer.uniforms.uTime.value = frame.elapsedTime
  renderer.uniforms.uAudioLevel.value = frame.flowActivity
  renderer.uniforms.uOrbRotationPhase.value = frame.orbRotationPhase
  renderer.uniforms.uOrbFlowPhase.value = frame.orbFlowPhase
  renderer.uniforms.uGlow.value =
    theme.idleGlow
    + frame.goAmount * 0.24
    + frame.audioLevel * 0.34
    + frame.audioPeak * 0.18
    + frame.interaction * 0.1
  renderer.uniforms.uReducedMotion.value = reducedMotion ? 1 : 0
  renderer.uniforms.uTextureDebugMode.value =
    textureDebugMode === "sharp-core" ? 1 : textureDebugMode === "halo" ? 2 : 0
}
