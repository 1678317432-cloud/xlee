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

export function glowKnobVisualAttributes(value: number) {
  const geometry = glowKnobGeometry(value)
  const hotspot = polarPoint(geometry.displayAngle, GLOW_KNOB_RING_RADIUS)
  const progressLength = GLOW_KNOB_ARC_PATH_PERCENT * geometry.normalized

  return {
    ...geometry,
    lightPosition: `${(hotspot.x / 1.24)}% ${(hotspot.y / 1.24)}%`,
    progressDasharray: `${progressLength} ${100 - progressLength}`,
    indicatorTransform:
      `rotate(${geometry.displayAngle} ${GLOW_KNOB_CENTER} ${GLOW_KNOB_CENTER})`,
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
    lightPosition,
    progressDasharray,
    indicatorTransform,
  } = glowKnobVisualAttributes(value)
  const style = {
    "--knob-light-position": lightPosition,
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
          strokeDasharray={progressDasharray}
          transform={`rotate(${displayStartAngle} ${GLOW_KNOB_CENTER} ${GLOW_KNOB_CENTER})`}
        />
        <g
          className="glow-knob-indicator"
          transform={indicatorTransform}
        >
          <line
            className="glow-knob-pointer"
            x1={GLOW_KNOB_CENTER + GLOW_KNOB_POINTER_INNER_RADIUS}
            y1={GLOW_KNOB_CENTER}
            x2={GLOW_KNOB_CENTER + GLOW_KNOB_POINTER_OUTER_RADIUS}
            y2={GLOW_KNOB_CENTER}
          />
          <circle
            className="glow-knob-hotspot"
            cx={GLOW_KNOB_CENTER + GLOW_KNOB_RING_RADIUS}
            cy={GLOW_KNOB_CENTER}
            r="3.2"
          />
        </g>
      </svg>
    </span>
  )
}
