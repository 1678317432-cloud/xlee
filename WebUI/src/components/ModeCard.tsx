import { Mic } from "lucide-react"
import { motion } from "motion/react"
import { useEffect, useRef } from "react"
import type { PointerEvent as ReactPointerEvent } from "react"
import type { LocaleDictionary } from "../i18n"
import type { LanguageName, ThemeName } from "../types"
import { GlassPanel } from "../visual-engine/Glass/GlassPanel"
import {
  sharedMotionClock,
  VisualFramePhase,
} from "../visual-engine/Motion/MotionClock"

export function ModeCard({
  theme,
  locale,
  language,
}: {
  theme: ThemeName
  locale: LocaleDictionary
  language: LanguageName
}) {
  const blue = theme === "blue"
  const copy = blue ? locale.modeCard.blue : locale.modeCard.gold
  const frameRef = useRef<(() => void) | null>(null)
  const pointerRef = useRef<{ element: HTMLElement; x: number; y: number } | null>(null)

  useEffect(() => () => {
    frameRef.current?.()
    frameRef.current = null
  }, [])

  function updateSpotlight(event: ReactPointerEvent<HTMLDivElement>) {
    pointerRef.current = {
      element: event.currentTarget,
      x: event.clientX,
      y: event.clientY,
    }
    if (frameRef.current !== null) return

    let unsubscribe: () => void = () => undefined
    unsubscribe = sharedMotionClock.subscribe(() => {
      unsubscribe()
      const pending = pointerRef.current
      if (pending) {
        const bounds = pending.element.getBoundingClientRect()
        pending.element.style.setProperty("--spot-x", `${pending.x - bounds.left}px`)
        pending.element.style.setProperty("--spot-y", `${pending.y - bounds.top}px`)
      }
      frameRef.current = null
    }, VisualFramePhase.Css)
    frameRef.current = unsubscribe
  }

  function resetSpotlight(event: ReactPointerEvent<HTMLDivElement>) {
    event.currentTarget.style.setProperty("--spot-x", "50%")
    event.currentTarget.style.setProperty("--spot-y", "50%")
  }

  return (
    <motion.div
      initial={false}
      animate={{ opacity: 1, y: 0 }}
      transition={{ duration: 0.24 }}
      className="mode-card-wrap"
    >
      <GlassPanel
        className="mode-card"
        onPointerMove={updateSpotlight}
        onPointerLeave={resetSpotlight}
      >
        <div className="mode-card-icon">
          <Mic size={42} strokeWidth={1.5} />
        </div>
        <motion.div
          key={`${theme}-${language}`}
          className="mode-card-copy"
          initial={{ opacity: 0.45, x: blue ? -5 : 5 }}
          animate={{ opacity: 1, x: 0 }}
          transition={{ duration: 0.2, ease: [0.22, 1, 0.36, 1] }}
        >
          <div className="mode-card-title">
            <span>{copy.letter}</span>
            <strong>{copy.title}</strong>
            {copy.titleSecondary && <small>{copy.titleSecondary}</small>}
          </div>
          <div className="mode-card-description">
            <span>{copy.description}</span>
            {copy.descriptionSecondary && <small>{copy.descriptionSecondary}</small>}
          </div>
        </motion.div>
      </GlassPanel>
    </motion.div>
  )
}
