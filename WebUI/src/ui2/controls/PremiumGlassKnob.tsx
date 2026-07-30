import { memo, useRef } from "react"
import type { LanguageName } from "../../types"
import { GlowKnobSurface } from "../../visual-engine/Controls/GlowKnob"
import { stabilityTelemetry } from "../../stability/StabilityTelemetry"
import {
  formatUI2Parameter,
  getUI2ParameterLabel,
  type UI2ParameterId,
} from "../UI2ParameterSchema"
import {
  useUI2Parameter,
  useUI2ParameterEnabled,
} from "../UI2ParameterContext"
import { useUI2ParameterGesture } from "../useUI2ParameterGesture"
import { ParameterValue } from "./ParameterValue"

export type PremiumGlassKnobSize = "small" | "medium" | "large"

function SuperVoxPremiumKnobComponent({
  parameterId,
  language,
  size = "medium",
  enabled = true,
}: {
  parameterId: UI2ParameterId
  language: LanguageName
  size?: PremiumGlassKnobSize
  enabled?: boolean
}) {
  stabilityTelemetry.recordRender("SuperVoxPremiumKnob")
  const rootRef = useRef<HTMLDivElement>(null)
  const reading = useUI2Parameter(parameterId)
  const parameterEnabled = useUI2ParameterEnabled(parameterId)
  const interactive = enabled && parameterEnabled
  const progress = Math.max(0, Math.min(1, reading.normalized))
  const formatted = formatUI2Parameter(parameterId, reading.value, language)
  const gesture = useUI2ParameterGesture({
    parameterId,
    language,
    reading,
    rootRef,
    enabled: interactive,
  })

  return (
    <div
      ref={rootRef}
      className={[
        "ui2-premium-knob",
        "supervox-premium-knob",
        `ui2-premium-knob--${size}`,
        interactive ? "" : "is-disabled",
      ].join(" ")}
      aria-label={getUI2ParameterLabel(parameterId, language)}
      aria-disabled={!gesture.canInteract}
      aria-valuetext={`${formatted.value}${formatted.unit ? ` ${formatted.unit}` : ""}`}
      role="slider"
      aria-valuemin={0}
      aria-valuemax={100}
      aria-valuenow={Math.round(progress * 1000) / 10}
      tabIndex={gesture.canInteract ? 0 : -1}
      data-parameter-id={parameterId}
      data-param-control
      data-component="SuperVoxPremiumKnob"
      data-knob-size={size}
      data-interactive={gesture.canInteract ? "true" : "false"}
      onPointerDown={gesture.onPointerDown}
      onPointerMove={gesture.onPointerMove}
      onPointerUp={gesture.onPointerUp}
      onPointerCancel={gesture.onPointerCancel}
      onLostPointerCapture={gesture.onLostPointerCapture}
      onKeyDown={gesture.onKeyDown}
      onKeyUp={gesture.onKeyUp}
      onBlur={gesture.onBlur}
      onDoubleClick={gesture.onDoubleClick}
    >
      <span className="ui2-premium-knob__label">
        {getUI2ParameterLabel(parameterId, language)}
      </span>
      <span
        className="ui2-premium-knob__dial glow-knob-control"
        aria-hidden="true"
      >
        <GlowKnobSurface value={progress} />
      </span>
      <ParameterValue
        parameterId={parameterId}
        reading={reading}
        language={language}
      />
    </div>
  )
}

export const SuperVoxPremiumKnob = memo(SuperVoxPremiumKnobComponent)
export const PremiumGlassKnob = SuperVoxPremiumKnob
