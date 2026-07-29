import type { LanguageName } from "../../types"
import { GlowKnobSurface } from "../../visual-engine/Controls/GlowKnob"
import {
  getUI2ParameterLabel,
  type UI2ParameterId,
  type UI2ParameterReading,
} from "../UI2ParameterSchema"
import { ParameterValue } from "./ParameterValue"

export type PremiumGlassKnobSize = "small" | "medium" | "large"

export function SuperVoxPremiumKnob({
  parameterId,
  reading,
  language,
  size = "medium",
  enabled = true,
}: {
  parameterId: UI2ParameterId
  reading: UI2ParameterReading
  language: LanguageName
  size?: PremiumGlassKnobSize
  enabled?: boolean
}) {
  const progress = Math.max(0, Math.min(1, reading.normalized))

  return (
    <div
      className={[
        "ui2-premium-knob",
        "supervox-premium-knob",
        `ui2-premium-knob--${size}`,
        enabled ? "" : "is-disabled",
      ].join(" ")}
      aria-label={getUI2ParameterLabel(parameterId, language)}
      aria-readonly="true"
      role="meter"
      aria-valuemin={0}
      aria-valuemax={100}
      aria-valuenow={Math.round(progress * 100)}
      data-parameter-id={parameterId}
      data-component="SuperVoxPremiumKnob"
      data-knob-size={size}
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

export const PremiumGlassKnob = SuperVoxPremiumKnob
