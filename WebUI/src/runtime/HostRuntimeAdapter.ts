export type RuntimeHostKind =
  | "logic-au"
  | "standalone"
  | "obs-superbridge"
  | "other"

export type HostRuntimeProfile = Readonly<{
  hostKind: RuntimeHostKind
  nativeEditorWidth: number
  nativeEditorHeight: number
  devicePixelRatio: number
  hostScaleFactor: number
  measuredRefreshRate: number
  visible: boolean
  focused: boolean
  audioDeviceStatus: string
  parentWindowHandle: string
  safeAreaTop: number
  safeAreaRight: number
  safeAreaBottom: number
  safeAreaLeft: number
  resizeCapability: boolean
}>

type RuntimeWindow = Window & {
  __JUCE__?: {
    initialisationData?: {
      supervoxHostRuntimeProfile?: unknown[]
      supervoxRuntimeHostKind?: string[]
    }
  }
}

const supportedHostKinds = new Set<RuntimeHostKind>([
  "logic-au",
  "standalone",
  "obs-superbridge",
  "other",
])

function normaliseHostKind(value: unknown): RuntimeHostKind {
  const normalised = typeof value === "string"
    ? value.trim().toLowerCase() as RuntimeHostKind
    : "other"
  return supportedHostKinds.has(normalised) ? normalised : "other"
}

function finiteNumber(value: unknown, fallback: number): number {
  return typeof value === "number" && Number.isFinite(value) ? value : fallback
}

function booleanValue(value: unknown, fallback = false): boolean {
  return typeof value === "boolean" ? value : fallback
}

const initialisationData = (window as RuntimeWindow).__JUCE__?.initialisationData
const rawProfile = initialisationData?.supervoxHostRuntimeProfile?.[0]
const profile = rawProfile !== null && typeof rawProfile === "object"
  ? rawProfile as Record<string, unknown>
  : {}
const fallbackHostKind = initialisationData?.supervoxRuntimeHostKind?.[0]

export const hostRuntimeProfile: HostRuntimeProfile = Object.freeze({
  hostKind: normaliseHostKind(profile.hostKind ?? fallbackHostKind),
  nativeEditorWidth: finiteNumber(profile.nativeEditorWidth, window.innerWidth),
  nativeEditorHeight: finiteNumber(profile.nativeEditorHeight, window.innerHeight),
  devicePixelRatio: finiteNumber(profile.devicePixelRatio, window.devicePixelRatio || 1),
  hostScaleFactor: finiteNumber(profile.hostScaleFactor, 1),
  measuredRefreshRate: finiteNumber(profile.measuredRefreshRate, 0),
  visible: booleanValue(profile.visible, document.visibilityState === "visible"),
  focused: booleanValue(profile.focused, document.hasFocus()),
  audioDeviceStatus: typeof profile.audioDeviceStatus === "string"
    ? profile.audioDeviceStatus
    : "",
  parentWindowHandle: typeof profile.parentWindowHandle === "string"
    ? profile.parentWindowHandle
    : "0",
  safeAreaTop: finiteNumber(profile.safeAreaTop, 0),
  safeAreaRight: finiteNumber(profile.safeAreaRight, 0),
  safeAreaBottom: finiteNumber(profile.safeAreaBottom, 0),
  safeAreaLeft: finiteNumber(profile.safeAreaLeft, 0),
  resizeCapability: booleanValue(profile.resizeCapability),
})

export const runtimeHostKind = hostRuntimeProfile.hostKind
