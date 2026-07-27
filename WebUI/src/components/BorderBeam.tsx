/**
 * Adapted from Magic UI Border Beam.
 * Source: https://magicui.design/docs/components/border-beam
 * License: MIT
 * Changes: removed Tailwind/cn dependency and exposed a SuperVox-specific class.
 */
import type { CSSProperties } from "react"
import { motion, type MotionStyle, type Transition } from "motion/react"

export type BorderBeamProps = {
  size?: number
  duration?: number
  delay?: number
  colorFrom?: string
  colorTo?: string
  transition?: Transition
  reverse?: boolean
  initialOffset?: number
  borderWidth?: number
  className?: string
  style?: CSSProperties
}

export function BorderBeam({
  size = 90,
  delay = 0,
  duration = 9,
  colorFrom = "var(--accent-hot)",
  colorTo = "var(--accent-soft)",
  transition,
  reverse = false,
  initialOffset = 0,
  borderWidth = 1,
  className = "",
  style,
}: BorderBeamProps) {
  return (
    <div
      aria-hidden="true"
      className={`border-beam-mask ${className}`}
      style={{ "--border-beam-width": `${borderWidth}px` } as CSSProperties}
    >
      <motion.div
        className="border-beam-light"
        style={
          {
            width: size,
            "--beam-from": colorFrom,
            "--beam-to": colorTo,
            ...style,
          } as MotionStyle
        }
        initial={{ offsetDistance: `${initialOffset}%` }}
        animate={{
          offsetDistance: reverse
            ? [`${100 - initialOffset}%`, `${-initialOffset}%`]
            : [`${initialOffset}%`, `${100 + initialOffset}%`],
        }}
        transition={{
          repeat: Infinity,
          ease: "linear",
          duration,
          delay: -delay,
          ...transition,
        }}
      />
    </div>
  )
}
