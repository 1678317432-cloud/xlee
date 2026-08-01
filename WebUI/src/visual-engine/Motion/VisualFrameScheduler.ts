import { stabilityTelemetry } from "../../stability/StabilityTelemetry"

export type VisualFrameSubscriber = (now: number) => void

export enum VisualFramePhase {
  Pointer = 0,
  Bridge = 1,
  Meter = 2,
  Envelope = 3,
  Visual = 4,
  Css = 5,
  Render = 6,
}

const orderedPhases = [
  VisualFramePhase.Pointer,
  VisualFramePhase.Bridge,
  VisualFramePhase.Meter,
  VisualFramePhase.Envelope,
  VisualFramePhase.Visual,
  VisualFramePhase.Css,
  VisualFramePhase.Render,
] as const

type SchedulerWindow = Window & {
  __SUPERVOX_FRAME_SCHEDULER__?: {
    snapshot: () => {
      generation: number
      rafActive: boolean
      subscriberCount: number
      pendingJobCount: number
    }
  }
}

export class VisualFrameScheduler {
  private frameId = 0
  private generation = 1
  private readonly subscribers = new Map<
    VisualFramePhase,
    Set<VisualFrameSubscriber>
  >()
  private readonly oneShotJobs = new Map<
    VisualFramePhase,
    Map<string, VisualFrameSubscriber>
  >()
  private readonly subscriberScratch = new Map<
    VisualFramePhase,
    VisualFrameSubscriber[]
  >()
  private readonly oneShotScratch = new Map<
    VisualFramePhase,
    VisualFrameSubscriber[]
  >()

  constructor() {
    for (const phase of orderedPhases) {
      this.subscribers.set(phase, new Set())
      this.oneShotJobs.set(phase, new Map())
      this.subscriberScratch.set(phase, [])
      this.oneShotScratch.set(phase, [])
    }
    document.addEventListener("visibilitychange", this.handleVisibilityChange)
    window.addEventListener("pagehide", this.handlePageHide)
    window.addEventListener("pageshow", this.handlePageShow)
    if (stabilityTelemetry.enabled) {
      (window as SchedulerWindow).__SUPERVOX_FRAME_SCHEDULER__ = {
        snapshot: () => ({
          generation: this.generation,
          rafActive: this.frameId !== 0,
          subscriberCount: orderedPhases.reduce(
            (total, phase) => total + this.subscribers.get(phase)!.size,
            0,
          ),
          pendingJobCount: orderedPhases.reduce(
            (total, phase) => total + this.oneShotJobs.get(phase)!.size,
            0,
          ),
        }),
      }
    }
  }

  readonly subscribe = (
    subscriber: VisualFrameSubscriber,
    phase: VisualFramePhase = VisualFramePhase.Visual,
  ) => {
    this.subscribers.get(phase)!.add(subscriber)
    this.ensureRunning()
    return () => {
      this.subscribers.get(phase)!.delete(subscriber)
      if (!this.hasWork()) this.stop(false)
    }
  }

  readonly scheduleOnce = (
    phase: VisualFramePhase,
    key: string,
    subscriber: VisualFrameSubscriber,
  ) => {
    const jobs = this.oneShotJobs.get(phase)!
    jobs.set(key, subscriber)
    this.ensureRunning()
    return () => {
      if (jobs.get(key) === subscriber) jobs.delete(key)
      if (!this.hasWork()) this.stop(false)
    }
  }

  now() {
    return performance.now()
  }

  getGeneration() {
    return this.generation
  }

  private readonly handleVisibilityChange = () => {
    if (document.hidden) this.stop(true)
    else this.ensureRunning()
  }

  private readonly handlePageHide = () => this.stop(true)
  private readonly handlePageShow = () => this.ensureRunning()

  private readonly tick = (now: number, scheduledGeneration: number) => {
    this.frameId = 0
    if (scheduledGeneration !== this.generation || document.hidden) return

    stabilityTelemetry.recordFrame(now)
    for (const phase of orderedPhases) {
      const jobs = this.oneShotJobs.get(phase)!
      if (jobs.size > 0) {
        const currentJobs = this.oneShotScratch.get(phase)!
        currentJobs.length = 0
        for (const job of jobs.values()) currentJobs.push(job)
        jobs.clear()
        for (const job of currentJobs) job(now)
      }
      const currentSubscribers = this.subscriberScratch.get(phase)!
      currentSubscribers.length = 0
      for (const subscriber of this.subscribers.get(phase)!)
        currentSubscribers.push(subscriber)
      for (const subscriber of currentSubscribers)
        subscriber(now)
    }
    this.ensureRunning()
  }

  private ensureRunning() {
    if (this.frameId !== 0 || document.hidden || !this.hasWork()) return
    const scheduledGeneration = this.generation
    this.frameId = requestAnimationFrame((now) =>
      this.tick(now, scheduledGeneration))
  }

  private stop(invalidateGeneration: boolean) {
    if (this.frameId !== 0) cancelAnimationFrame(this.frameId)
    this.frameId = 0
    if (invalidateGeneration) this.generation += 1
  }

  private hasWork() {
    for (const phase of orderedPhases) {
      if (this.subscribers.get(phase)!.size > 0) return true
      if (this.oneShotJobs.get(phase)!.size > 0) return true
    }
    return false
  }
}

export const sharedVisualFrameScheduler = new VisualFrameScheduler()
