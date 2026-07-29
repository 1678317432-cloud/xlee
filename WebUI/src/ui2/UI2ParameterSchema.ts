import type { LanguageName, ModeName } from "../types"

export type UI2ParameterType = "boolean" | "choice" | "float" | "integer"
export type UI2ParameterModule =
  | "air"
  | "compressor"
  | "delay"
  | "eq"
  | "global"
  | "parallel"
  | "reverb"
  | "routing"
  | "smart"
  | "space"
  | "tape"
  | "tube"

export type UI2ParameterFormatter =
  | "amount"
  | "boolean"
  | "choice"
  | "decibel"
  | "frequency"
  | "hertz"
  | "integer"
  | "milliseconds"
  | "ratio"
  | "seconds"

export type UI2Choice = {
  value: number
  labelZh: string
  labelEn: string
}

export type UI2ParameterDefinition = {
  parameterId: string
  labelZh: string
  labelEn: string
  type: UI2ParameterType
  min: number
  max: number
  defaultValue: number
  unit: string
  formatter: UI2ParameterFormatter
  module: UI2ParameterModule
  enabledState: string | null
  presetSaved: true
  readOnlyStage: boolean
  choices?: readonly UI2Choice[]
}

const booleanChoices = [
  { value: 0, labelZh: "关", labelEn: "Off" },
  { value: 1, labelZh: "开", labelEn: "On" },
] as const

const definition = (
  input: Omit<UI2ParameterDefinition, "parameterId" | "presetSaved" | "readOnlyStage">,
): Omit<UI2ParameterDefinition, "parameterId"> => ({
  ...input,
  presetSaved: true,
  readOnlyStage: true,
})

const routingDefinition = (
  input: Omit<UI2ParameterDefinition, "parameterId" | "presetSaved" | "readOnlyStage">,
): Omit<UI2ParameterDefinition, "parameterId"> => ({
  ...input,
  presetSaved: true,
  readOnlyStage: false,
})

export const UI2ParameterSchema = {
  EQ_ENABLE: definition({
    labelZh: "均衡", labelEn: "EQ", type: "boolean", min: 0, max: 1,
    defaultValue: 1, unit: "", formatter: "boolean", module: "eq",
    enabledState: null, choices: booleanChoices,
  }),
  EQ_SMART: definition({
    labelZh: "智能均衡", labelEn: "Smart EQ", type: "boolean", min: 0, max: 1,
    defaultValue: 1, unit: "", formatter: "boolean", module: "eq",
    enabledState: "EQ_ENABLE", choices: booleanChoices,
  }),
  EQ_FREQUENCY: definition({
    labelZh: "旧版焦点频率", labelEn: "Legacy Focus Frequency", type: "float",
    min: 120, max: 12000, defaultValue: 3200, unit: "Hz", formatter: "frequency",
    module: "eq", enabledState: "EQ_ENABLE",
  }),
  EQ_GAIN: definition({
    labelZh: "旧版焦点增益", labelEn: "Legacy Focus Gain", type: "float",
    min: -12, max: 12, defaultValue: 3, unit: "dB", formatter: "decibel",
    module: "eq", enabledState: "EQ_ENABLE",
  }),
  EQ1_FREQ: definition({
    labelZh: "频段 1", labelEn: "Band 1", type: "float", min: 70, max: 260,
    defaultValue: 180, unit: "Hz", formatter: "frequency", module: "eq",
    enabledState: "EQ_ENABLE",
  }),
  EQ2_FREQ: definition({
    labelZh: "频段 2", labelEn: "Band 2", type: "float", min: 220, max: 900,
    defaultValue: 800, unit: "Hz", formatter: "frequency", module: "eq",
    enabledState: "EQ_ENABLE",
  }),
  EQ3_FREQ: definition({
    labelZh: "频段 3", labelEn: "Band 3", type: "float", min: 650, max: 2800,
    defaultValue: 2000, unit: "Hz", formatter: "frequency", module: "eq",
    enabledState: "EQ_ENABLE",
  }),
  EQ4_FREQ: definition({
    labelZh: "频段 4", labelEn: "Band 4", type: "float", min: 1800, max: 6500,
    defaultValue: 6000, unit: "Hz", formatter: "frequency", module: "eq",
    enabledState: "EQ_ENABLE",
  }),
  EQ5_FREQ: definition({
    labelZh: "频段 5", labelEn: "Band 5", type: "float", min: 5200, max: 14000,
    defaultValue: 12000, unit: "Hz", formatter: "frequency", module: "eq",
    enabledState: "EQ_ENABLE",
  }),
  EQ1_GAIN: definition({
    labelZh: "增益 1", labelEn: "Gain 1", type: "float", min: -12, max: 12,
    defaultValue: 2.2, unit: "dB", formatter: "decibel", module: "eq",
    enabledState: "EQ_ENABLE",
  }),
  EQ2_GAIN: definition({
    labelZh: "增益 2", labelEn: "Gain 2", type: "float", min: -12, max: 12,
    defaultValue: -4.2, unit: "dB", formatter: "decibel", module: "eq",
    enabledState: "EQ_ENABLE",
  }),
  EQ3_GAIN: definition({
    labelZh: "增益 3", labelEn: "Gain 3", type: "float", min: -12, max: 12,
    defaultValue: -1.2, unit: "dB", formatter: "decibel", module: "eq",
    enabledState: "EQ_ENABLE",
  }),
  EQ4_GAIN: definition({
    labelZh: "增益 4", labelEn: "Gain 4", type: "float", min: -12, max: 12,
    defaultValue: 4.2, unit: "dB", formatter: "decibel", module: "eq",
    enabledState: "EQ_ENABLE",
  }),
  EQ5_GAIN: definition({
    labelZh: "增益 5", labelEn: "Gain 5", type: "float", min: -12, max: 12,
    defaultValue: 3, unit: "dB", formatter: "decibel", module: "eq",
    enabledState: "EQ_ENABLE",
  }),
  COMP_ENABLE: definition({
    labelZh: "压缩", labelEn: "Compressor", type: "boolean", min: 0, max: 1,
    defaultValue: 1, unit: "", formatter: "boolean", module: "compressor",
    enabledState: null, choices: booleanChoices,
  }),
  COMP_SMART: definition({
    labelZh: "智能压缩", labelEn: "Smart Comp", type: "boolean", min: 0, max: 1,
    defaultValue: 1, unit: "", formatter: "boolean", module: "compressor",
    enabledState: "COMP_ENABLE", choices: booleanChoices,
  }),
  COMP_THRESHOLD: definition({
    labelZh: "阈值", labelEn: "Threshold", type: "float", min: -48, max: 0,
    defaultValue: -24, unit: "dB", formatter: "decibel", module: "compressor",
    enabledState: "COMP_ENABLE",
  }),
  COMP_RATIO: definition({
    labelZh: "压缩比", labelEn: "Ratio", type: "float", min: 1, max: 12,
    defaultValue: 6, unit: ":1", formatter: "ratio", module: "compressor",
    enabledState: "COMP_ENABLE",
  }),
  COMP_ATTACK: definition({
    labelZh: "启动", labelEn: "Attack", type: "float", min: 0.5, max: 80,
    defaultValue: 19.7, unit: "ms", formatter: "milliseconds", module: "compressor",
    enabledState: "COMP_ENABLE",
  }),
  COMP_RELEASE: definition({
    labelZh: "释放", labelEn: "Release", type: "float", min: 20, max: 800,
    defaultValue: 249, unit: "ms", formatter: "milliseconds", module: "compressor",
    enabledState: "COMP_ENABLE",
  }),
  COMP_GAIN: definition({
    labelZh: "补偿", labelEn: "Makeup", type: "float", min: 0, max: 16,
    defaultValue: 7, unit: "dB", formatter: "decibel", module: "compressor",
    enabledState: "COMP_ENABLE",
  }),
  AIR_EXCITER_ENABLE: definition({
    labelZh: "空气激励", labelEn: "Air Exciter", type: "boolean", min: 0, max: 1,
    defaultValue: 1, unit: "", formatter: "boolean", module: "air",
    enabledState: null, choices: booleanChoices,
  }),
  AIR_FREQ: definition({
    labelZh: "空气频率", labelEn: "Air Frequency", type: "float", min: 4500,
    max: 18000, defaultValue: 11000, unit: "Hz", formatter: "frequency",
    module: "air", enabledState: "AIR_EXCITER_ENABLE",
  }),
  AIR_MIX: definition({
    labelZh: "空气量", labelEn: "Air Mix", type: "float", min: 0, max: 1,
    defaultValue: 0.72, unit: "%", formatter: "amount", module: "air",
    enabledState: "AIR_EXCITER_ENABLE",
  }),
  SMART_EQ_MIX: definition({
    labelZh: "智能修正", labelEn: "Smart Correction", type: "float", min: 0,
    max: 1, defaultValue: 0.7, unit: "%", formatter: "amount", module: "smart",
    enabledState: null,
  }),
  SMART_MIC_LEVEL_PROFILE: definition({
    labelZh: "智能麦克风", labelEn: "Smart Mic", type: "choice", min: 0, max: 4,
    defaultValue: 0, unit: "", formatter: "choice", module: "smart",
    enabledState: null,
    choices: [
      { value: 0, labelZh: "关闭", labelEn: "Off" },
      { value: 1, labelZh: "轻度", labelEn: "Light" },
      { value: 2, labelZh: "适中", labelEn: "Moderate" },
      { value: 3, labelZh: "降噪安全", labelEn: "Noise Safe" },
      { value: 4, labelZh: "音乐安全", labelEn: "Music Safety" },
    ],
  }),
  COLOR_DRIVE: definition({
    labelZh: "磁带染色", labelEn: "Magnetic Tape", type: "float", min: 0, max: 1,
    defaultValue: 0.58, unit: "%", formatter: "amount", module: "tape",
    enabledState: null,
  }),
  CRUSH_AMOUNT: definition({
    labelZh: "电子管量", labelEn: "Tube Amount", type: "float", min: 0, max: 1,
    defaultValue: 0.5, unit: "%", formatter: "amount", module: "tube",
    enabledState: null,
  }),
  TUBE_MOD1: definition({
    labelZh: "电子管麦克风", labelEn: "Tube Mic", type: "boolean", min: 0, max: 1,
    defaultValue: 1, unit: "", formatter: "boolean", module: "tube",
    enabledState: null, choices: booleanChoices,
  }),
  TUBE_MOD2: definition({
    labelZh: "电子管压碎", labelEn: "Tube Crush", type: "boolean", min: 0, max: 1,
    defaultValue: 0, unit: "", formatter: "boolean", module: "tube",
    enabledState: null, choices: booleanChoices,
  }),
  PARALLEL_COMP_AMOUNT: definition({
    labelZh: "并行压缩", labelEn: "Parallel Comp", type: "float", min: 0, max: 1,
    defaultValue: 0.5, unit: "%", formatter: "amount", module: "parallel",
    enabledState: null,
  }),
  PARALLEL_COMP_ATTACK: definition({
    labelZh: "并行启动", labelEn: "Parallel Attack", type: "float", min: 0.5,
    max: 80, defaultValue: 19.7, unit: "ms", formatter: "milliseconds",
    module: "parallel", enabledState: null,
  }),
  PARALLEL_COMP_RELEASE: definition({
    labelZh: "并行释放", labelEn: "Parallel Release", type: "float", min: 20,
    max: 800, defaultValue: 249, unit: "ms", formatter: "milliseconds",
    module: "parallel", enabledState: null,
  }),
  WIDENER_AMOUNT: definition({
    labelZh: "立体声宽度", labelEn: "Stereo Width", type: "float", min: 0, max: 1,
    defaultValue: 0.38, unit: "%", formatter: "amount", module: "parallel",
    enabledState: null,
  }),
  WIDE_RATE: definition({
    labelZh: "宽度速率", labelEn: "Width Rate", type: "float", min: 0.05, max: 4,
    defaultValue: 0.85, unit: "Hz", formatter: "hertz", module: "parallel",
    enabledState: null,
  }),
  SPACE_AMOUNT: definition({
    labelZh: "空间宏控", labelEn: "Space Macro", type: "float", min: 0, max: 1,
    defaultValue: 0, unit: "%", formatter: "amount", module: "space",
    enabledState: null,
  }),
  SPACE_ROUTING: definition({
    labelZh: "空间路由", labelEn: "Space Routing", type: "choice", min: 0, max: 1,
    defaultValue: 0, unit: "", formatter: "choice", module: "space",
    enabledState: null,
    choices: [
      { value: 0, labelZh: "延迟 → 混响", labelEn: "Delay → Reverb" },
      { value: 1, labelZh: "混响 → 延迟", labelEn: "Reverb → Delay" },
    ],
  }),
  DELAY_AMOUNT: definition({
    labelZh: "延迟量", labelEn: "Delay Mix", type: "float", min: 0, max: 1,
    defaultValue: 0, unit: "%", formatter: "amount", module: "delay",
    enabledState: null,
  }),
  DELAY_SMART: definition({
    labelZh: "智能延迟", labelEn: "Smart Delay", type: "boolean", min: 0, max: 1,
    defaultValue: 1, unit: "", formatter: "boolean", module: "delay",
    enabledState: null, choices: booleanChoices,
  }),
  DELAY_BPM_SYNC: definition({
    labelZh: "BPM 同步", labelEn: "BPM Sync", type: "boolean", min: 0, max: 1,
    defaultValue: 0, unit: "", formatter: "boolean", module: "delay",
    enabledState: null, choices: booleanChoices,
  }),
  DELAY_MODE: definition({
    labelZh: "延迟模式", labelEn: "Delay Mode", type: "choice", min: 0, max: 2,
    defaultValue: 0, unit: "", formatter: "choice", module: "delay",
    enabledState: null,
    choices: [
      { value: 0, labelZh: "乒乓延迟", labelEn: "Ping Pong" },
      { value: 1, labelZh: "磁带立体声", labelEn: "Tape Stereo" },
      { value: 2, labelZh: "单声道", labelEn: "Mono" },
    ],
  }),
  DELAY_LEFT_MS: definition({
    labelZh: "左延迟", labelEn: "Left Delay", type: "float", min: 35, max: 850,
    defaultValue: 125, unit: "ms", formatter: "milliseconds", module: "delay",
    enabledState: null,
  }),
  DELAY_RIGHT_MS: definition({
    labelZh: "右延迟", labelEn: "Right Delay", type: "float", min: 35, max: 850,
    defaultValue: 188, unit: "ms", formatter: "milliseconds", module: "delay",
    enabledState: null,
  }),
  DELAY_LEFT_DIVISION: definition({
    labelZh: "左节拍", labelEn: "Left Division", type: "choice", min: 0, max: 6,
    defaultValue: 1, unit: "", formatter: "choice", module: "delay",
    enabledState: null,
    choices: ["1/4", "1/8", "1/8D", "1/8T", "1/16", "1/16D", "1/16T"].map(
      (label, value) => ({ value, labelZh: label, labelEn: label }),
    ),
  }),
  DELAY_RIGHT_DIVISION: definition({
    labelZh: "右节拍", labelEn: "Right Division", type: "choice", min: 0, max: 6,
    defaultValue: 2, unit: "", formatter: "choice", module: "delay",
    enabledState: null,
    choices: ["1/4", "1/8", "1/8D", "1/8T", "1/16", "1/16D", "1/16T"].map(
      (label, value) => ({ value, labelZh: label, labelEn: label }),
    ),
  }),
  DELAY_FEEDBACK: definition({
    labelZh: "反馈", labelEn: "Feedback", type: "float", min: 0, max: 0.78,
    defaultValue: 0, unit: "%", formatter: "amount", module: "delay",
    enabledState: null,
  }),
  REVERB_MIX: definition({
    labelZh: "混响量", labelEn: "Reverb Mix", type: "float", min: 0, max: 1,
    defaultValue: 0, unit: "%", formatter: "amount", module: "reverb",
    enabledState: null,
  }),
  REVERB_SMART: definition({
    labelZh: "智能混响", labelEn: "Smart Reverb", type: "boolean", min: 0, max: 1,
    defaultValue: 1, unit: "", formatter: "boolean", module: "reverb",
    enabledState: null, choices: booleanChoices,
  }),
  REVERB_LENGTH: definition({
    labelZh: "混响时长", labelEn: "Decay", type: "float", min: 0.15, max: 5,
    defaultValue: 3.5, unit: "s", formatter: "seconds", module: "reverb",
    enabledState: null,
  }),
  REVERB_PREDELAY: definition({
    labelZh: "预延迟", labelEn: "Pre-delay", type: "float", min: 0, max: 160,
    defaultValue: 60, unit: "ms", formatter: "milliseconds", module: "reverb",
    enabledState: null,
  }),
  REVERB_HIGHCUT: definition({
    labelZh: "高切", labelEn: "High Cut", type: "float", min: 2500, max: 18000,
    defaultValue: 6000, unit: "Hz", formatter: "frequency", module: "reverb",
    enabledState: null,
  }),
  REVERB_LOWCUT: definition({
    labelZh: "低切", labelEn: "Low Cut", type: "float", min: 40, max: 1200,
    defaultValue: 800, unit: "Hz", formatter: "frequency", module: "reverb",
    enabledState: null,
  }),
  REVERB_DAMP_HIGH: definition({
    labelZh: "高频阻尼", labelEn: "High Damping", type: "float", min: 1500,
    max: 16000, defaultValue: 3000, unit: "Hz", formatter: "frequency",
    module: "reverb", enabledState: null,
  }),
  REVERB_DAMP_LOW: definition({
    labelZh: "低频阻尼", labelEn: "Low Damping", type: "float", min: 80,
    max: 1200, defaultValue: 900, unit: "Hz", formatter: "frequency",
    module: "reverb", enabledState: null,
  }),
  ROUTING_ORDER: routingDefinition({
    labelZh: "主路由", labelEn: "Main Routing", type: "choice", min: 0, max: 1,
    defaultValue: 0, unit: "", formatter: "choice", module: "routing",
    enabledState: null,
    choices: [
      { value: 0, labelZh: "均衡 → 压缩", labelEn: "EQ → Comp" },
      { value: 1, labelZh: "压缩 → 均衡", labelEn: "Comp → EQ" },
    ],
  }),
  ROUTE_MODULE_0: routingDefinition({
    labelZh: "路由 1", labelEn: "Route 1", type: "integer", min: 0, max: 4,
    defaultValue: 0, unit: "", formatter: "integer", module: "routing",
    enabledState: null,
  }),
  ROUTE_MODULE_1: routingDefinition({
    labelZh: "路由 2", labelEn: "Route 2", type: "integer", min: 0, max: 4,
    defaultValue: 1, unit: "", formatter: "integer", module: "routing",
    enabledState: null,
  }),
  ROUTE_MODULE_2: routingDefinition({
    labelZh: "路由 3", labelEn: "Route 3", type: "integer", min: 0, max: 4,
    defaultValue: 2, unit: "", formatter: "integer", module: "routing",
    enabledState: null,
  }),
  ROUTE_MODULE_3: routingDefinition({
    labelZh: "路由 4", labelEn: "Route 4", type: "integer", min: 0, max: 4,
    defaultValue: 3, unit: "", formatter: "integer", module: "routing",
    enabledState: null,
  }),
  ROUTE_MODULE_4: routingDefinition({
    labelZh: "路由 5", labelEn: "Route 5", type: "integer", min: 0, max: 4,
    defaultValue: 4, unit: "", formatter: "integer", module: "routing",
    enabledState: null,
  }),
  INPUT_GAIN_DB: definition({
    labelZh: "输入", labelEn: "Input", type: "float", min: -60, max: 12,
    defaultValue: 0, unit: "dB", formatter: "decibel", module: "global",
    enabledState: null,
  }),
  OUTPUT_GAIN_DB: definition({
    labelZh: "输出", labelEn: "Output", type: "float", min: -60, max: 12,
    defaultValue: 0, unit: "dB", formatter: "decibel", module: "global",
    enabledState: null,
  }),
  GLOBAL_INPUT_MUTE: definition({
    labelZh: "全局静音", labelEn: "Global Mute", type: "boolean", min: 0, max: 1,
    defaultValue: 0, unit: "", formatter: "boolean", module: "global",
    enabledState: null, choices: booleanChoices,
  }),
} satisfies Record<string, Omit<UI2ParameterDefinition, "parameterId">>

export type UI2ParameterId = keyof typeof UI2ParameterSchema

export type UI2ParameterReading = {
  value: number
  normalized: number
}

export type UI2ParameterSnapshot = {
  schemaVersion: 1
  source: "apvts" | "schema-defaults"
  revision: number
  mode: ModeName
  presetId: string
  eq: {
    enabled: UI2ParameterReading
    smart: UI2ParameterReading
    legacyFrequency: UI2ParameterReading
    legacyGain: UI2ParameterReading
    frequencies: UI2ParameterReading[]
    gains: UI2ParameterReading[]
  }
  compressor: {
    enabled: UI2ParameterReading
    smart: UI2ParameterReading
    threshold: UI2ParameterReading
    ratio: UI2ParameterReading
    attack: UI2ParameterReading
    release: UI2ParameterReading
    gain: UI2ParameterReading
  }
  air: {
    enabled: UI2ParameterReading
    frequency: UI2ParameterReading
    mix: UI2ParameterReading
  }
  smart: {
    eqMix: UI2ParameterReading
    micProfile: UI2ParameterReading
  }
  tape: {
    drive: UI2ParameterReading
  }
  tube: {
    amount: UI2ParameterReading
    mic: UI2ParameterReading
    crush: UI2ParameterReading
  }
  parallel: {
    compression: UI2ParameterReading
    compressionAttack: UI2ParameterReading
    compressionRelease: UI2ParameterReading
    width: UI2ParameterReading
    widthRate: UI2ParameterReading
    space: UI2ParameterReading
    tube: UI2ParameterReading
  }
  space: {
    amount: UI2ParameterReading
    routing: UI2ParameterReading
  }
  delay: {
    amount: UI2ParameterReading
    smart: UI2ParameterReading
    bpmSync: UI2ParameterReading
    mode: UI2ParameterReading
    leftMs: UI2ParameterReading
    rightMs: UI2ParameterReading
    leftDivision: UI2ParameterReading
    rightDivision: UI2ParameterReading
    feedback: UI2ParameterReading
  }
  reverb: {
    mix: UI2ParameterReading
    smart: UI2ParameterReading
    length: UI2ParameterReading
    predelay: UI2ParameterReading
    highCut: UI2ParameterReading
    lowCut: UI2ParameterReading
    dampHigh: UI2ParameterReading
    dampLow: UI2ParameterReading
  }
  routing: {
    order: UI2ParameterReading
    modules: UI2ParameterReading[]
  }
  output: {
    inputGain: UI2ParameterReading
    outputGain: UI2ParameterReading
    muted: UI2ParameterReading
  }
}

export function getUI2ParameterDefinition(parameterId: UI2ParameterId) {
  const definitionValue = UI2ParameterSchema[parameterId]
  return { ...definitionValue, parameterId } satisfies UI2ParameterDefinition
}

export function getUI2ParameterLabel(
  parameterId: UI2ParameterId,
  language: LanguageName,
) {
  const schema = UI2ParameterSchema[parameterId]
  return language === "cn" ? schema.labelZh : schema.labelEn
}

export function formatUI2Parameter(
  parameterId: UI2ParameterId,
  value: number,
  language: LanguageName,
): { value: string; unit: string } {
  const schema = UI2ParameterSchema[parameterId]
  const safeValue = Number.isFinite(value) ? value : schema.defaultValue
  if (schema.formatter === "choice" || schema.formatter === "boolean") {
    const choice = schema.choices?.find(
      (item) => item.value === Math.round(safeValue),
    )
    return {
      value: choice
        ? language === "cn" ? choice.labelZh : choice.labelEn
        : Math.round(safeValue).toString(),
      unit: "",
    }
  }
  if (schema.formatter === "amount")
    return { value: Math.round(safeValue * 100).toString(), unit: "%" }
  if (schema.formatter === "frequency") {
    if (Math.abs(safeValue) >= 1000)
      return {
        value: (safeValue / 1000).toFixed(safeValue >= 10000 ? 1 : 2),
        unit: "kHz",
      }
    return { value: Math.round(safeValue).toString(), unit: "Hz" }
  }
  if (schema.formatter === "decibel")
    return { value: safeValue.toFixed(1), unit: "dB" }
  if (schema.formatter === "milliseconds")
    return { value: safeValue >= 100 ? Math.round(safeValue).toString() : safeValue.toFixed(1), unit: "ms" }
  if (schema.formatter === "seconds")
    return { value: safeValue.toFixed(2), unit: "s" }
  if (schema.formatter === "ratio")
    return { value: safeValue.toFixed(1), unit: ":1" }
  if (schema.formatter === "hertz")
    return { value: safeValue.toFixed(2), unit: "Hz" }
  return { value: Math.round(safeValue).toString(), unit: schema.unit }
}

function defaultReading(parameterId: UI2ParameterId): UI2ParameterReading {
  const schema = UI2ParameterSchema[parameterId]
  const span = schema.max - schema.min
  return {
    value: schema.defaultValue,
    normalized: span > 0 ? (schema.defaultValue - schema.min) / span : 0,
  }
}

export function createDefaultUI2Snapshot(
  mode: ModeName = "streamer",
): UI2ParameterSnapshot {
  return {
    schemaVersion: 1,
    source: "schema-defaults",
    revision: 0,
    mode,
    presetId: "",
    eq: {
      enabled: defaultReading("EQ_ENABLE"),
      smart: defaultReading("EQ_SMART"),
      legacyFrequency: defaultReading("EQ_FREQUENCY"),
      legacyGain: defaultReading("EQ_GAIN"),
      frequencies: [
        defaultReading("EQ1_FREQ"), defaultReading("EQ2_FREQ"),
        defaultReading("EQ3_FREQ"), defaultReading("EQ4_FREQ"),
        defaultReading("EQ5_FREQ"),
      ],
      gains: [
        defaultReading("EQ1_GAIN"), defaultReading("EQ2_GAIN"),
        defaultReading("EQ3_GAIN"), defaultReading("EQ4_GAIN"),
        defaultReading("EQ5_GAIN"),
      ],
    },
    compressor: {
      enabled: defaultReading("COMP_ENABLE"),
      smart: defaultReading("COMP_SMART"),
      threshold: defaultReading("COMP_THRESHOLD"),
      ratio: defaultReading("COMP_RATIO"),
      attack: defaultReading("COMP_ATTACK"),
      release: defaultReading("COMP_RELEASE"),
      gain: defaultReading("COMP_GAIN"),
    },
    air: {
      enabled: defaultReading("AIR_EXCITER_ENABLE"),
      frequency: defaultReading("AIR_FREQ"),
      mix: defaultReading("AIR_MIX"),
    },
    smart: {
      eqMix: defaultReading("SMART_EQ_MIX"),
      micProfile: defaultReading("SMART_MIC_LEVEL_PROFILE"),
    },
    tape: { drive: defaultReading("COLOR_DRIVE") },
    tube: {
      amount: defaultReading("CRUSH_AMOUNT"),
      mic: defaultReading("TUBE_MOD1"),
      crush: defaultReading("TUBE_MOD2"),
    },
    parallel: {
      compression: defaultReading("PARALLEL_COMP_AMOUNT"),
      compressionAttack: defaultReading("PARALLEL_COMP_ATTACK"),
      compressionRelease: defaultReading("PARALLEL_COMP_RELEASE"),
      width: defaultReading("WIDENER_AMOUNT"),
      widthRate: defaultReading("WIDE_RATE"),
      space: defaultReading("SPACE_AMOUNT"),
      tube: defaultReading("CRUSH_AMOUNT"),
    },
    space: {
      amount: defaultReading("SPACE_AMOUNT"),
      routing: defaultReading("SPACE_ROUTING"),
    },
    delay: {
      amount: defaultReading("DELAY_AMOUNT"),
      smart: defaultReading("DELAY_SMART"),
      bpmSync: defaultReading("DELAY_BPM_SYNC"),
      mode: defaultReading("DELAY_MODE"),
      leftMs: defaultReading("DELAY_LEFT_MS"),
      rightMs: defaultReading("DELAY_RIGHT_MS"),
      leftDivision: defaultReading("DELAY_LEFT_DIVISION"),
      rightDivision: defaultReading("DELAY_RIGHT_DIVISION"),
      feedback: defaultReading("DELAY_FEEDBACK"),
    },
    reverb: {
      mix: defaultReading("REVERB_MIX"),
      smart: defaultReading("REVERB_SMART"),
      length: defaultReading("REVERB_LENGTH"),
      predelay: defaultReading("REVERB_PREDELAY"),
      highCut: defaultReading("REVERB_HIGHCUT"),
      lowCut: defaultReading("REVERB_LOWCUT"),
      dampHigh: defaultReading("REVERB_DAMP_HIGH"),
      dampLow: defaultReading("REVERB_DAMP_LOW"),
    },
    routing: {
      order: defaultReading("ROUTING_ORDER"),
      modules: [
        defaultReading("ROUTE_MODULE_0"), defaultReading("ROUTE_MODULE_1"),
        defaultReading("ROUTE_MODULE_2"), defaultReading("ROUTE_MODULE_3"),
        defaultReading("ROUTE_MODULE_4"),
      ],
    },
    output: {
      inputGain: defaultReading("INPUT_GAIN_DB"),
      outputGain: defaultReading("OUTPUT_GAIN_DB"),
      muted: defaultReading("GLOBAL_INPUT_MUTE"),
    },
  }
}
