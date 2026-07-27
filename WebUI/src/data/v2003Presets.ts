import type { ModeName, ProcessingModeName } from "../types"

export type PresetOption = {
  id: string
  displayNameCn: string
  displayNameEn: string
  processingMode: ProcessingModeName
  source?: "factory" | "user"
}

// Exact visible factory-preset metadata from v2.003-dsp-freeze:Source/Core/SuperVoxPreset.h.
export const v2003PresetOptions: Record<ModeName, readonly PresetOption[]> = {
  streamer: [
    { id: "streamer_live_ready", displayNameCn: "开播即用", displayNameEn: "Live Ready", processingMode: "ai-enhance" },
    { id: "streamer_pure_voice", displayNameCn: "原声主播", displayNameEn: "Pure Voice", processingMode: "ai-enhance" },
    { id: "streamer_radio_body", displayNameCn: "电台直播", displayNameEn: "Streamer 1", processingMode: "ai-enhance" },
    { id: "streamer_bright_cut", displayNameCn: "亮声穿透", displayNameEn: "Bright Cut", processingMode: "ai-enhance" },
    { id: "streamer_noise_safe", displayNameCn: "干净直播", displayNameEn: "Noise Safe", processingMode: "ai-enhance" },
    { id: "streamer_zero_lag_game", displayNameCn: "开黑低延迟", displayNameEn: "Game 1", processingMode: "low-latency" },
    { id: "streamer_fx_telephone", displayNameCn: "电话音", displayNameEn: "Telephone", processingMode: "ai-enhance" },
  ],
  music: [
    { id: "music_hit_vocal", displayNameCn: "热单主播", displayNameEn: "Hit Vocal", processingMode: "ai-enhance" },
    { id: "music_viral_pop", displayNameCn: "明媚甜嗓", displayNameEn: "Viral Pop", processingMode: "ai-enhance" },
    { id: "music_sweet_air", displayNameCn: "透亮空气", displayNameEn: "Sweet Air", processingMode: "ai-enhance" },
    { id: "music_close_emotion", displayNameCn: "贴脸主唱", displayNameEn: "Close Emotion", processingMode: "ai-enhance" },
    { id: "music_rap_forward", displayNameCn: "硬核说唱", displayNameEn: "Rap Forward", processingMode: "ai-enhance" },
    { id: "music_hype_shout", displayNameCn: "炸场喊麦", displayNameEn: "Hype Shout", processingMode: "ai-enhance" },
    { id: "music_wide_anthem", displayNameCn: "舞台主唱", displayNameEn: "Wide Anthem", processingMode: "ai-enhance" },
    { id: "music_vintage_glue", displayNameCn: "复古胶水", displayNameEn: "Vintage Glue", processingMode: "ai-enhance" },
  ],
}

export function findPreset(mode: ModeName, presetId: string) {
  return v2003PresetOptions[mode].find((preset) => preset.id === presetId)
}
