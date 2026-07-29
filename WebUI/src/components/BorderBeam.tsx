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
  variant?: "mask" | "footer-path"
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
  variant = "mask",
  className = "",
  style,
}: BorderBeamProps) {
  const beamStyle = {
    "--border-beam-width": `${borderWidth}px`,
    "--border-beam-duration": `${duration}s`,
    "--border-beam-delay": `${-delay}s`,
    "--border-beam-start": `${initialOffset * 3.6}deg`,
    "--beam-from": colorFrom,
    "--beam-to": colorTo,
    "--beam-size": `${size}px`,
    ...style,
  } as CSSProperties

  if (variant === "footer-path") {
    return (
      <svg
        aria-hidden="true"
        className={`footer-border-flow ${className}`}
        data-reverse={reverse ? "true" : "false"}
        viewBox="0 0 1822 211"
        preserveAspectRatio="none"
        style={beamStyle}
      >
        <rect
          className="footer-border-flow__layer footer-border-flow__diffuse"
          x="2"
          y="2"
          width="1818"
          height="207"
          rx="36"
          ry="36"
          pathLength="1000"
        />
        <rect
          className="footer-border-flow__layer footer-border-flow__core"
          x="2"
          y="2"
          width="1818"
          height="207"
          rx="36"
          ry="36"
          pathLength="1000"
        />
        <rect
          className="footer-border-flow__layer footer-border-flow__reflection"
          x="3.5"
          y="3.5"
          width="1815"
          height="204"
          rx="34.5"
          ry="34.5"
          pathLength="1000"
        />
      </svg>
    )
  }

  return (
    <div
      aria-hidden="true"
      className={`border-beam-mask ${className}`}
      data-reverse={reverse ? "true" : "false"}
      style={beamStyle}
    >
      <div className="border-beam-light border-beam-light--diffuse" />
      <div className="border-beam-light border-beam-light--core" />
      <div className="border-beam-light border-beam-light--reflection" />
    </div>
  )
}
