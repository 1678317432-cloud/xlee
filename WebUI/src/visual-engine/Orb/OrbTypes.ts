import type { TextureDebugMode, VisualEnvelopeFrame, VisualTheme } from "../types"

export type OrbFrameState = {
  frame: VisualEnvelopeFrame
  theme: VisualTheme
  textureDebugMode: TextureDebugMode
  reducedMotion: boolean
}
