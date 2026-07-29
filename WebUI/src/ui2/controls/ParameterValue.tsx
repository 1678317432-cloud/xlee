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
  compact = false,
}: {
  parameterId: UI2ParameterId
  reading: UI2ParameterReading
  language: LanguageName
  compact?: boolean
}) {
  const formatted = formatUI2Parameter(parameterId, reading.value, language)
  return (
    <span className={`ui2-parameter-value ${compact ? "is-compact" : ""}`}>
      <span>{formatted.value}</span>
      {formatted.unit && <small>{formatted.unit}</small>}
    </span>
  )
}
