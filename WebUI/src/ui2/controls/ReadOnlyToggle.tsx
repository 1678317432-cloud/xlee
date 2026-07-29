import type { LanguageName } from "../../types"
import {
  formatUI2Parameter,
  getUI2ParameterLabel,
  type UI2ParameterId,
  type UI2ParameterReading,
} from "../UI2ParameterSchema"

export function ReadOnlyToggle({
  parameterId,
  reading,
  language,
  compact = false,
}: {
  parameterId: UI2ParameterId
  reading: UI2ParameterReading
  language: LanguageName
  compact?: boolean
}) {
  const active = reading.value >= 0.5
  const formatted = formatUI2Parameter(parameterId, reading.value, language)
  return (
    <span
      className={`ui2-readonly-toggle ${active ? "is-active" : ""} ${compact ? "is-compact" : ""}`}
      role="switch"
      aria-checked={active}
      aria-readonly="true"
      data-parameter-id={parameterId}
    >
      <span>{getUI2ParameterLabel(parameterId, language)}</span>
      <strong>{formatted.value}</strong>
    </span>
  )
}
