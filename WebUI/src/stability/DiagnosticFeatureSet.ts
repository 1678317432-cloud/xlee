export type DiagnosticFeatureSet =
  | "black-shell-only"
  | "controls-only"
  | "visual-engine-only"
  | "no-meters"
  | "no-native-echo"
  | "ui1-only"
  | "ui2-only"
  | "full-production"

export type RuntimeHostKind =
  | "logic-au"
  | "standalone"
  | "obs-superbridge"
  | "other"

type DiagnosticWindow = Window & {
  __JUCE__?: {
    initialisationData?: {
      supervoxRuntimeDiagnostics?: boolean[]
      supervoxDiagnosticFeatureSet?: string[]
      supervoxRuntimeHostKind?: string[]
    }
  }
}

const supportedFeatureSets = new Set<DiagnosticFeatureSet>([
  "black-shell-only",
  "controls-only",
  "visual-engine-only",
  "no-meters",
  "no-native-echo",
  "ui1-only",
  "ui2-only",
  "full-production",
])

const supportedHostKinds = new Set<RuntimeHostKind>([
  "logic-au",
  "standalone",
  "obs-superbridge",
  "other",
])

const diagnosticWindow = window as DiagnosticWindow
const initialisationData = diagnosticWindow.__JUCE__?.initialisationData
const diagnosticsEnabled = Boolean(
  initialisationData?.supervoxRuntimeDiagnostics?.[0],
)
const browserFeature = import.meta.env.DEV
  ? new URLSearchParams(window.location.search).get("feature")
  : null
const nativeFeature = diagnosticsEnabled
  ? initialisationData?.supervoxDiagnosticFeatureSet?.[0]
  : null

function normaliseFeatureSet(value: string | null | undefined): DiagnosticFeatureSet {
  const normalised = value?.trim().toLowerCase() as DiagnosticFeatureSet
  return supportedFeatureSets.has(normalised) ? normalised : "full-production"
}

function normaliseHostKind(value: string | undefined): RuntimeHostKind {
  const normalised = value?.trim().toLowerCase() as RuntimeHostKind
  return supportedHostKinds.has(normalised) ? normalised : "other"
}

export const diagnosticFeatureSet = normaliseFeatureSet(
  browserFeature ?? nativeFeature,
)

export const runtimeHostKind = normaliseHostKind(
  initialisationData?.supervoxRuntimeHostKind?.[0],
)

export const diagnosticFeatures = Object.freeze({
  featureSet: diagnosticFeatureSet,
  blackShellOnly: diagnosticFeatureSet === "black-shell-only",
  controlsEnabled:
    diagnosticFeatureSet !== "black-shell-only"
    && diagnosticFeatureSet !== "visual-engine-only",
  visualEngineEnabled:
    diagnosticFeatureSet !== "black-shell-only"
    && diagnosticFeatureSet !== "controls-only",
  borderBeamEnabled:
    diagnosticFeatureSet !== "black-shell-only"
    && diagnosticFeatureSet !== "controls-only"
    && diagnosticFeatureSet !== "visual-engine-only",
  metersEnabled:
    diagnosticFeatureSet !== "black-shell-only"
    && diagnosticFeatureSet !== "no-meters",
  nativeEchoEnabled: diagnosticFeatureSet !== "no-native-echo",
  forcePage:
    diagnosticFeatureSet === "ui1-only"
      ? "ui1"
      : diagnosticFeatureSet === "ui2-only"
        ? "ui2"
        : null,
})
