import { useEffect, useState } from "react"
import { sharedVisualFrameScheduler } from "./VisualFrameScheduler"

export {
  VisualFramePhase,
  type VisualFrameSubscriber as MotionFrameSubscriber,
} from "./VisualFrameScheduler"

// Compatibility name for existing visual components. This remains the one
// page-wide scheduler rather than creating a second animation clock.
export const sharedMotionClock = sharedVisualFrameScheduler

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
