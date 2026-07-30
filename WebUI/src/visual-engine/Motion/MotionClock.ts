import { useEffect, useState } from "react"
import { stabilityTelemetry } from "../../stability/StabilityTelemetry"

export type MotionFrameSubscriber = (now: number) => void

class MotionClock {
  private frameId = 0
  private readonly subscribers = new Set<MotionFrameSubscriber>()

  readonly subscribe = (subscriber: MotionFrameSubscriber) => {
    this.subscribers.add(subscriber)
    this.ensureRunning()
    return () => {
      this.subscribers.delete(subscriber)
      if (this.subscribers.size === 0)
        this.stop()
    }
  }

  now() {
    return performance.now()
  }

  private readonly tick = (now: number) => {
    this.frameId = 0
    stabilityTelemetry.recordFrame(now)
    for (const subscriber of [...this.subscribers])
      subscriber(now)
    this.ensureRunning()
  }

  private ensureRunning() {
    if (this.frameId !== 0 || this.subscribers.size === 0) return
    this.frameId = requestAnimationFrame(this.tick)
  }

  private stop() {
    if (this.frameId !== 0)
      cancelAnimationFrame(this.frameId)
    this.frameId = 0
  }
}

export const sharedMotionClock = new MotionClock()

export function useReducedMotionPreference() {
  const [reducedMotion, setReducedMotion] = useState(
    () => window.matchMedia("(prefers-reduced-motion: reduce)").matches,
  )

  useEffect(() => {
    const query = window.matchMedia("(prefers-reduced-motion: reduce)")
    const update = () => setReducedMotion(query.matches)
    query.addEventListener("change", update)
    update()
    return () => query.removeEventListener("change", update)
  }, [])

  return reducedMotion
}
