type BridgeDirection = "js-to-native" | "native-to-js"

type BridgeMeasurement = {
  direction: BridgeDirection
  message: string
  count: number
  dropped: number
  merged: number
  totalWaitMs: number
  maxWaitMs: number
}

type ReactMeasurement = {
  renders: number
  commits: number
  totalCommitMs: number
  maxCommitMs: number
}

type MemoryInfo = {
  usedJSHeapSize?: number
  totalJSHeapSize?: number
  jsHeapSizeLimit?: number
}

export type StabilityTelemetrySnapshot = {
  enabled: boolean
  frame: {
    measuredRefreshRate: number
    frameBudgetMs: number
    sampleCount: number
    p50Ms: number
    p90Ms: number
    p95Ms: number
    p99Ms: number
    maxMs: number
    missedFrameCount: number
    consecutiveMissedFrames: number
    maxConsecutiveMissedFrames: number
    doubleBudgetFrames: number
    over50msFrames: number
    longAnimationFrames: number
  }
  react: Record<string, ReactMeasurement>
  bridge: {
    pending: number
    maxPending: number
    pendingGestures: number
    messages: Record<string, BridgeMeasurement>
  }
  web: {
    domNodeCount: number
    gcCount: number
    gcPauseMs: number
    longTaskCount: number
    webGlContexts: number
    rendererCreations: number
    shaderProgramCreations: number
    memory: MemoryInfo
  }
}

type PerformanceWithMemory = Performance & {
  memory?: MemoryInfo
}

type TelemetryWindow = Window & {
  __JUCE__?: {
    initialisationData?: {
      supervoxRuntimeDiagnostics?: boolean[]
    }
  }
  __SUPERVOX_STABILITY_TELEMETRY__?: {
    snapshot: () => StabilityTelemetrySnapshot
    reset: () => void
  }
}

const MAX_FRAME_SAMPLES = 7200

function percentile(sorted: readonly number[], amount: number) {
  if (sorted.length === 0) return 0
  const index = Math.min(
    sorted.length - 1,
    Math.max(0, Math.ceil(sorted.length * amount) - 1),
  )
  return sorted[index]
}

class StabilityTelemetry {
  get enabled() {
    return import.meta.env.DEV || Boolean(
      (window as TelemetryWindow).__JUCE__?.initialisationData
        ?.supervoxRuntimeDiagnostics?.[0],
    )
  }

  private frameSamples: number[] = []
  private refreshSamples: number[] = []
  private lastFrameAt = 0
  private missedFrames = 0
  private consecutiveMissedFrames = 0
  private maxConsecutiveMissedFrames = 0
  private doubleBudgetFrames = 0
  private over50msFrames = 0
  private longAnimationFrames = 0
  private longTaskCount = 0
  private gcCount = 0
  private gcPauseMs = 0
  private bridgePending = 0
  private bridgeMaxPending = 0
  private pendingGestures = 0
  private readonly bridgeMeasurements = new Map<string, BridgeMeasurement>()
  private readonly reactMeasurements = new Map<string, ReactMeasurement>()
  private observers: PerformanceObserver[] = []

  install() {
    if (!this.enabled) return
    const telemetryWindow = window as TelemetryWindow
    telemetryWindow.__SUPERVOX_STABILITY_TELEMETRY__ = {
      snapshot: () => this.snapshot(),
      reset: () => this.reset(),
    }
    this.installPerformanceObservers()
  }

  recordFrame(now: number) {
    if (!this.enabled) return
    if (this.lastFrameAt > 0) {
      const duration = now - this.lastFrameAt
      if (duration > 0 && duration < 1000) {
        this.frameSamples.push(duration)
        if (this.frameSamples.length > MAX_FRAME_SAMPLES)
          this.frameSamples.shift()
        if (this.refreshSamples.length < 240 && duration < 40)
          this.refreshSamples.push(duration)

        const budget = this.frameBudget()
        if (duration > budget * 1.5) {
          this.missedFrames += 1
          this.consecutiveMissedFrames += 1
          this.maxConsecutiveMissedFrames = Math.max(
            this.maxConsecutiveMissedFrames,
            this.consecutiveMissedFrames,
          )
        }
        else {
          this.consecutiveMissedFrames = 0
        }
        if (duration > budget * 2) this.doubleBudgetFrames += 1
        if (duration > 50) this.over50msFrames += 1
      }
    }
    this.lastFrameAt = now
  }

  recordRender(component: string) {
    if (!this.enabled) return
    const measurement = this.reactMeasurement(component)
    measurement.renders += 1
  }

  recordCommit(component: string, durationMs: number) {
    if (!this.enabled || !Number.isFinite(durationMs)) return
    const measurement = this.reactMeasurement(component)
    measurement.commits += 1
    measurement.totalCommitMs += durationMs
    measurement.maxCommitMs = Math.max(measurement.maxCommitMs, durationMs)
  }

  recordBridgeStart(direction: BridgeDirection, message: string) {
    if (!this.enabled) return
    const measurement = this.bridgeMeasurement(direction, message)
    measurement.count += 1
    if (direction === "js-to-native") {
      this.bridgePending += 1
      this.bridgeMaxPending = Math.max(this.bridgeMaxPending, this.bridgePending)
    }
  }

  recordBridgeComplete(
    direction: BridgeDirection,
    message: string,
    waitMs: number,
  ) {
    if (!this.enabled) return
    const measurement = this.bridgeMeasurement(direction, message)
    const safeWait = Number.isFinite(waitMs) ? Math.max(0, waitMs) : 0
    measurement.totalWaitMs += safeWait
    measurement.maxWaitMs = Math.max(measurement.maxWaitMs, safeWait)
    if (direction === "js-to-native")
      this.bridgePending = Math.max(0, this.bridgePending - 1)
  }

  recordBridgeDrop(direction: BridgeDirection, message: string) {
    if (!this.enabled) return
    this.bridgeMeasurement(direction, message).dropped += 1
  }

  recordBridgeMerge(direction: BridgeDirection, message: string) {
    if (!this.enabled) return
    this.bridgeMeasurement(direction, message).merged += 1
  }

  setPendingGestures(count: number) {
    if (!this.enabled) return
    this.pendingGestures = Math.max(0, Math.round(count))
  }

  snapshot(): StabilityTelemetrySnapshot {
    const sortedFrames = [...this.frameSamples].sort((a, b) => a - b)
    const budget = this.frameBudget()
    const panel = document.querySelector<HTMLElement>(".product-panel")
    const canvas = panel?.querySelector<HTMLCanvasElement>(".signature-canvas")
    const memory = (performance as PerformanceWithMemory).memory ?? {}
    return {
      enabled: this.enabled,
      frame: {
        measuredRefreshRate: budget > 0 ? 1000 / budget : 0,
        frameBudgetMs: budget,
        sampleCount: sortedFrames.length,
        p50Ms: percentile(sortedFrames, 0.5),
        p90Ms: percentile(sortedFrames, 0.9),
        p95Ms: percentile(sortedFrames, 0.95),
        p99Ms: percentile(sortedFrames, 0.99),
        maxMs: sortedFrames.at(-1) ?? 0,
        missedFrameCount: this.missedFrames,
        consecutiveMissedFrames: this.consecutiveMissedFrames,
        maxConsecutiveMissedFrames: this.maxConsecutiveMissedFrames,
        doubleBudgetFrames: this.doubleBudgetFrames,
        over50msFrames: this.over50msFrames,
        longAnimationFrames: this.longAnimationFrames,
      },
      react: Object.fromEntries(this.reactMeasurements),
      bridge: {
        pending: this.bridgePending,
        maxPending: this.bridgeMaxPending,
        pendingGestures: this.pendingGestures,
        messages: Object.fromEntries(this.bridgeMeasurements),
      },
      web: {
        domNodeCount: document.getElementsByTagName("*").length,
        gcCount: this.gcCount,
        gcPauseMs: this.gcPauseMs,
        longTaskCount: this.longTaskCount,
        webGlContexts: Number(canvas?.dataset.webglContexts ?? 0),
        rendererCreations: Number(canvas?.dataset.rendererCreations ?? 0),
        shaderProgramCreations:
          Number(canvas?.dataset.shaderProgramCreations ?? 0),
        memory,
      },
    }
  }

  reset() {
    if (!this.enabled) return
    this.frameSamples = []
    this.refreshSamples = []
    this.lastFrameAt = 0
    this.missedFrames = 0
    this.consecutiveMissedFrames = 0
    this.maxConsecutiveMissedFrames = 0
    this.doubleBudgetFrames = 0
    this.over50msFrames = 0
    this.longAnimationFrames = 0
    this.longTaskCount = 0
    this.gcCount = 0
    this.gcPauseMs = 0
    this.bridgePending = 0
    this.bridgeMaxPending = 0
    this.pendingGestures = 0
    this.bridgeMeasurements.clear()
    this.reactMeasurements.clear()
  }

  private frameBudget() {
    if (this.refreshSamples.length === 0) return 1000 / 60
    const sorted = [...this.refreshSamples].sort((a, b) => a - b)
    return percentile(sorted, 0.5)
  }

  private bridgeMeasurement(
    direction: BridgeDirection,
    message: string,
  ) {
    const key = `${direction}:${message}`
    let measurement = this.bridgeMeasurements.get(key)
    if (!measurement) {
      measurement = {
        direction,
        message,
        count: 0,
        dropped: 0,
        merged: 0,
        totalWaitMs: 0,
        maxWaitMs: 0,
      }
      this.bridgeMeasurements.set(key, measurement)
    }
    return measurement
  }

  private reactMeasurement(component: string) {
    let measurement = this.reactMeasurements.get(component)
    if (!measurement) {
      measurement = {
        renders: 0,
        commits: 0,
        totalCommitMs: 0,
        maxCommitMs: 0,
      }
      this.reactMeasurements.set(component, measurement)
    }
    return measurement
  }

  private installPerformanceObservers() {
    const supported = PerformanceObserver.supportedEntryTypes
    if (supported.includes("long-animation-frame")) {
      const observer = new PerformanceObserver((list) => {
        this.longAnimationFrames += list.getEntries().length
      })
      observer.observe({ type: "long-animation-frame", buffered: true })
      this.observers.push(observer)
    }
    if (supported.includes("longtask")) {
      const observer = new PerformanceObserver((list) => {
        this.longTaskCount += list.getEntries().length
      })
      observer.observe({ type: "longtask", buffered: true })
      this.observers.push(observer)
    }
    if (supported.includes("gc")) {
      const observer = new PerformanceObserver((list) => {
        const entries = list.getEntries()
        this.gcCount += entries.length
        entries.forEach((entry) => {
          this.gcPauseMs += entry.duration
        })
      })
      observer.observe({ type: "gc", buffered: true })
      this.observers.push(observer)
    }
  }
}

export const stabilityTelemetry = new StabilityTelemetry()
