import type { LanguageName } from "../../types"
import {
  formatUI2Parameter,
  getUI2ParameterLabel,
  type UI2ParameterId,
  type UI2ParameterReading,
} from "../UI2ParameterSchema"

export function ReadOnlyChoice({
  parameterId,
  reading,
  language,
  hideLabel = false,
}: {
  parameterId: UI2ParameterId
  reading: UI2ParameterReading
  language: LanguageName
  hideLabel?: boolean
}) {
  const formatted = formatUI2Parameter(parameterId, reading.value, language)
  return (
    <span
      className="ui2-readonly-choice"
      aria-readonly="true"
      data-parameter-id={parameterId}
    >
      {!hideLabel && (
        <span>{getUI2ParameterLabel(parameterId, language)}</span>
      )}
      <strong>{formatted.value}</strong>
    </span>
  )
}
