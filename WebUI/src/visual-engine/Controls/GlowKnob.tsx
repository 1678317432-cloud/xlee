import type { CSSProperties } from "react"
import "./GlowKnob.css"

const GLOW_KNOB_START_ANGLE = -135
const GLOW_KNOB_END_ANGLE = 135
const GLOW_KNOB_SWEEP_ANGLE = GLOW_KNOB_END_ANGLE - GLOW_KNOB_START_ANGLE
export const GLOW_KNOB_VISUAL_ROTATION_OFFSET_DEG = -90
const GLOW_KNOB_ARC_PATH_PERCENT = 75
const GLOW_KNOB_CENTER = 62
const GLOW_KNOB_RING_RADIUS = 53
const GLOW_KNOB_POINTER_INNER_RADIUS = 25
const GLOW_KNOB_POINTER_OUTER_RADIUS = 43

function clampGlowKnobValue(value: number) {
  return Math.max(0, Math.min(1, value))
}

function polarPoint(angle: number, radius: number) {
  const radians = angle * Math.PI / 180
  return {
    x: GLOW_KNOB_CENTER + Math.cos(radians) * radius,
    y: GLOW_KNOB_CENTER + Math.sin(radians) * radius,
  }
}

export function glowKnobGeometry(value: number) {
  const normalized = clampGlowKnobValue(value)
  const baseAngle = GLOW_KNOB_START_ANGLE + normalized * GLOW_KNOB_SWEEP_ANGLE
  const displayStartAngle =
    GLOW_KNOB_START_ANGLE + GLOW_KNOB_VISUAL_ROTATION_OFFSET_DEG
  const displayAngle = baseAngle + GLOW_KNOB_VISUAL_ROTATION_OFFSET_DEG

  return {
    normalized,
    baseAngle,
    displayAngle,
    displayStartAngle,
  }
}

export function GlowKnobSurface({
  value,
  className = "",
}: {
  value: number
  className?: string
}) {
  const {
    normalized,
    baseAngle,
    displayAngle,
    displayStartAngle,
  } = glowKnobGeometry(value)
  const pointerInner =
    polarPoint(displayAngle, GLOW_KNOB_POINTER_INNER_RADIUS)
  const pointerOuter =
    polarPoint(displayAngle, GLOW_KNOB_POINTER_OUTER_RADIUS)
  const hotspot = polarPoint(displayAngle, GLOW_KNOB_RING_RADIUS)
  const progressLength = GLOW_KNOB_ARC_PATH_PERCENT * normalized
  const style = {
    "--knob-light-x": `${(hotspot.x / 124) * 100}%`,
    "--knob-light-y": `${(hotspot.y / 124) * 100}%`,
  } as CSSProperties

  return (
    <span
      aria-hidden="true"
      className={`glow-knob-surface ${className}`.trim()}
      data-glow-knob-value={normalized.toFixed(4)}
      data-glow-knob-base-angle={baseAngle.toFixed(3)}
      data-glow-knob-display-angle={displayAngle.toFixed(3)}
      style={style}
    >
      <span className="glow-knob-face" />
      <svg className="glow-knob-ring" viewBox="0 0 124 124">
        <circle
          className="glow-knob-track"
          cx={GLOW_KNOB_CENTER}
          cy={GLOW_KNOB_CENTER}
          r={GLOW_KNOB_RING_RADIUS}
          pathLength="100"
          strokeDasharray={`${GLOW_KNOB_ARC_PATH_PERCENT} ${100 - GLOW_KNOB_ARC_PATH_PERCENT}`}
          transform={`rotate(${displayStartAngle} ${GLOW_KNOB_CENTER} ${GLOW_KNOB_CENTER})`}
        />
        <circle
          className="glow-knob-progress"
          cx={GLOW_KNOB_CENTER}
          cy={GLOW_KNOB_CENTER}
          r={GLOW_KNOB_RING_RADIUS}
          pathLength="100"
          strokeDasharray={`${progressLength} ${100 - progressLength}`}
          transform={`rotate(${displayStartAngle} ${GLOW_KNOB_CENTER} ${GLOW_KNOB_CENTER})`}
        />
        <line
          className="glow-knob-pointer"
          x1={pointerInner.x}
          y1={pointerInner.y}
          x2={pointerOuter.x}
          y2={pointerOuter.y}
        />
        <circle
          className="glow-knob-hotspot"
          cx={hotspot.x}
          cy={hotspot.y}
          r="3.2"
        />
      </svg>
    </span>
  )
}
