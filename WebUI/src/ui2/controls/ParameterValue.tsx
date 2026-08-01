import type { LanguageName } from "../../types"
import {
  formatUI2Parameter,
  type UI2ParameterId,
  type UI2ParameterReading,
} from "../UI2ParameterSchema"

export function ParameterValue({
  parameterId,
  reading,
  language,
}: {
  parameterId: UI2ParameterId
  reading: UI2ParameterReading
  language: LanguageName
}) {
  const formatted = formatUI2Parameter(parameterId, reading.value, language)
  return (
    <span className="ui2-parameter-value">
      <span className="ui2-parameter-value__text">{formatted.value}</span>
      {formatted.unit && (
        <small className="ui2-parameter-value__unit">{formatted.unit}</small>
      )}
    </span>
  )
}
