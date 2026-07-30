import type { LanguageName } from "../../types"
import {
  formatUI2Parameter,
  getUI2ParameterLabel,
  type UI2ParameterId,
} from "../UI2ParameterSchema"
import {
  useUI2Parameter,
  useUI2ParameterContext,
  useUI2ParameterEnabled,
} from "../UI2ParameterContext"
import { performUI2DiscreteGesture } from "../useUI2ParameterGesture"

export function ReadOnlyToggle({
  parameterId,
  language,
  compact = false,
}: {
  parameterId: UI2ParameterId
  language: LanguageName
  compact?: boolean
}) {
  const { store, nativeBridgeAvailable } = useUI2ParameterContext()
  const reading = useUI2Parameter(parameterId)
  const enabled = useUI2ParameterEnabled(parameterId)
  const active = reading.value >= 0.5
  const formatted = formatUI2Parameter(parameterId, reading.value, language)
  const label = getUI2ParameterLabel(parameterId, language)
  const targetChoice = store.getChoices(parameterId).find(
    (choice) => choice.value === (active ? 0 : 1),
  )
  return (
    <button
      type="button"
      className={`ui2-readonly-toggle ${active ? "is-active" : ""} ${compact ? "is-compact" : ""}`}
      role="switch"
      aria-checked={active}
      disabled={
        !enabled
        || !nativeBridgeAvailable
        || !Number.isFinite(targetChoice?.normalizedValue)
      }
      aria-label={`${label}: ${formatted.value}`}
      data-parameter-id={parameterId}
      data-param-control
      data-state={active ? "on" : "off"}
      onClick={() => {
        if (!targetChoice || !Number.isFinite(targetChoice.normalizedValue))
          return
        void performUI2DiscreteGesture(
          store,
          parameterId,
          targetChoice.normalizedValue,
        )
      }}
    >
      <span>{label}</span>
      <strong aria-hidden="true">
        <i />
      </strong>
    </button>
  )
}
