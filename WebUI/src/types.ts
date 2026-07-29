import type { VisualThemeName } from "./visual-engine/types"

export type ThemeName = VisualThemeName
export type LanguageName = "cn" | "en"
export type EditionName = "lite" | "standard" | "pro"
export type ModeName = "streamer" | "music"
export type ProcessingModeName = "ai-enhance" | "low-latency"
export type PresetOption = {
  id: string
  displayNameCn: string
  displayNameEn: string
  descriptionCn: string
  descriptionEn: string
  mode: ModeName
  category: "normal" | "special" | "user"
  currentSelected: boolean
  source: "factory" | "user"
}

export type ModeUiState = {
  selectedPresetId: string
  processingMode: ProcessingModeName
}

export type Stage1State = {
  theme: ThemeName
  mode: ModeName
  modeStates: Record<ModeName, ModeUiState>
  language: LanguageName
  power: boolean
  muted: boolean
  input: number
  output: number
  goValue: number
  spaceValue: number
  edition: EditionName
}

export type UiLightingState = {
  theme: ThemeName
  orbEnergy: number
  audioLevel: number
  audioPeak: number
  goAmount: number
  interactionBoost: number
  powerOn: boolean
  muted: boolean
}
