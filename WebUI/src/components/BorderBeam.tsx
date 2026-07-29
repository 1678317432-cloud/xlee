/**
 * Adapted from Magic UI Border Beam.
 * Source: https://magicui.design/docs/components/border-beam
 * License: MIT
 * Changes: removed Tailwind/cn dependency and exposed a SuperVox-specific class.
 */
import { useEffect, useRef, type CSSProperties } from "react"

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
  const footerPathRef = useRef<SVGSVGElement>(null)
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

  useEffect(() => {
    if (variant !== "footer-path") return

    const root = footerPathRef.current
    if (!root) return

    const layers = Array.from(
      root.querySelectorAll<SVGRectElement>(".footer-border-flow__layer"),
    )
    const reducedMotionQuery = window.matchMedia("(prefers-reduced-motion: reduce)")
    const direction = reverse ? -1 : 1
    const safeDuration = Math.max(1, duration)
    let phase = (
      initialOffset / 100
      + direction * delay / safeDuration
      + 10
    ) % 1
    let previousTime = performance.now()
    let frameId = 0

    const applyPhase = () => {
      const dashOffset = -phase * 1000
      for (const layer of layers)
        layer.style.strokeDashoffset = dashOffset.toFixed(3)
      root.dataset.flowPhase = phase.toFixed(5)
    }

    const animate = (now: number) => {
      const deltaSeconds = Math.min(0.25, Math.max(0, (now - previousTime) / 1000))
      previousTime = now
      phase = (phase + direction * deltaSeconds / safeDuration + 1) % 1
      applyPhase()
      frameId = requestAnimationFrame(animate)
    }

    const syncMotionPreference = () => {
      if (frameId) cancelAnimationFrame(frameId)
      frameId = 0
      previousTime = performance.now()
      root.dataset.flowClock = reducedMotionQuery.matches ? "static" : "raf"
      applyPhase()
      if (!reducedMotionQuery.matches)
        frameId = requestAnimationFrame(animate)
    }

    reducedMotionQuery.addEventListener("change", syncMotionPreference)
    syncMotionPreference()

    return () => {
      if (frameId) cancelAnimationFrame(frameId)
      reducedMotionQuery.removeEventListener("change", syncMotionPreference)
    }
  }, [delay, duration, initialOffset, reverse, variant])

  if (variant === "footer-path") {
    return (
      <svg
        ref={footerPathRef}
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
