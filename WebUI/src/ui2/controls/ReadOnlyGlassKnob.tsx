import type { CSSProperties } from "react"
import type { LanguageName } from "../../types"
import {
  getUI2ParameterLabel,
  type UI2ParameterId,
  type UI2ParameterReading,
} from "../UI2ParameterSchema"
import { ParameterValue } from "./ParameterValue"

export type ReadOnlyKnobSize = "xs" | "sm" | "md" | "lg"

export function ReadOnlyGlassKnob({
  parameterId,
  reading,
  language,
  size = "sm",
  enabled = true,
}: {
  parameterId: UI2ParameterId
  reading: UI2ParameterReading
  language: LanguageName
  size?: ReadOnlyKnobSize
  enabled?: boolean
}) {
  const progress = Math.max(0, Math.min(1, reading.normalized))
  const angle = -135 + progress * 270
  const style = {
    "--ui2-knob-progress": `${progress * 270}deg`,
    "--ui2-knob-angle": `${angle}deg`,
  } as CSSProperties

  return (
    <div
      className={`ui2-readonly-knob ui2-readonly-knob--${size} ${enabled ? "" : "is-disabled"}`}
      aria-label={getUI2ParameterLabel(parameterId, language)}
      aria-readonly="true"
      role="meter"
      aria-valuemin={0}
      aria-valuemax={100}
      aria-valuenow={Math.round(progress * 100)}
      data-parameter-id={parameterId}
      style={style}
    >
      <span className="ui2-readonly-knob__label">
        {getUI2ParameterLabel(parameterId, language)}
      </span>
      <span className="ui2-readonly-knob__dial" aria-hidden="true">
        <span className="ui2-readonly-knob__liquid" />
        <span className="ui2-readonly-knob__pointer" />
        <span className="ui2-readonly-knob__glint" />
      </span>
      <ParameterValue
        parameterId={parameterId}
        reading={reading}
        language={language}
        compact={size === "xs"}
      />
    </div>
  )
}
