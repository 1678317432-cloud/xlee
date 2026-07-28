/**
 * Adapted from Magic UI Border Beam.
 * Source: https://magicui.design/docs/components/border-beam
 * License: MIT
 * Changes: removed Tailwind/cn dependency and exposed a SuperVox-specific class.
 */
import type { CSSProperties } from "react"

export type BorderBeamProps = {
  size?: number
  duration?: number
  delay?: number
  colorFrom?: string
  colorTo?: string
  transition?: unknown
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
      data-reverse={reverse ? "true" : "false"}
      style={{
        "--border-beam-width": `${borderWidth}px`,
        "--border-beam-duration": `${duration}s`,
        "--border-beam-delay": `${-delay}s`,
        "--border-beam-start": `${initialOffset * 3.6}deg`,
        "--beam-from": colorFrom,
        "--beam-to": colorTo,
        "--beam-size": `${size}px`,
        ...style,
      } as CSSProperties}
    >
      <div className="border-beam-light border-beam-light--diffuse" />
      <div className="border-beam-light border-beam-light--core" />
      <div className="border-beam-light border-beam-light--reflection" />
    </div>
  )
}
