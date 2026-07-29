import type { CSSProperties } from "react"
import type { LanguageName } from "../../types"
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
  const angle = -135 + progress * 270
  const phase = [...parameterId].reduce(
    (value, character) => (value * 33 + character.charCodeAt(0)) % 997,
    19,
  )
  const style = {
    "--ui2-knob-progress": `${progress * 270}deg`,
    "--ui2-knob-angle": `${angle}deg`,
    "--ui2-knob-caustic-x": `${-1.35 + progress * 2.7}px`,
    "--ui2-knob-caustic-y": `${0.9 - progress * 1.8}px`,
    "--ui2-knob-caustic-angle": `${phase % 360}deg`,
    "--ui2-knob-caustic-counter-angle": `${-(phase % 360)}deg`,
    "--ui2-knob-caustic-delay": `${-(phase % 1900) / 100}s`,
  } as CSSProperties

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
      style={style}
    >
      <span className="ui2-premium-knob__label">
        {getUI2ParameterLabel(parameterId, language)}
      </span>
      <span className="ui2-premium-knob__dial" aria-hidden="true">
        <span className="ui2-premium-knob__metal" />
        <span className="ui2-premium-knob__liquid" />
        <span className="ui2-premium-knob__caustic" />
        <span className="ui2-premium-knob__pointer" />
        <span className="ui2-premium-knob__glint" />
        <span className="ui2-premium-knob__highlight-point" />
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
