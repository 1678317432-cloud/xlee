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

export function ReadOnlyChoice({
  parameterId,
  language,
  hideLabel = false,
}: {
  parameterId: UI2ParameterId
  language: LanguageName
  hideLabel?: boolean
}) {
  const { store, nativeBridgeAvailable } = useUI2ParameterContext()
  const reading = useUI2Parameter(parameterId)
  const enabled = useUI2ParameterEnabled(parameterId)
  const formatted = formatUI2Parameter(parameterId, reading.value, language)
  const choices = store.getChoices(parameterId)
  return (
    <button
      type="button"
      className="ui2-readonly-choice"
      disabled={!enabled || !nativeBridgeAvailable || choices.length === 0}
      data-parameter-id={parameterId}
      data-param-control
      onClick={() => {
        const currentIndex = Math.max(
          0,
          choices.findIndex(
            (choice) => choice.value === Math.round(reading.value),
          ),
        )
        const next = choices[(currentIndex + 1) % choices.length]
        if (!next || !Number.isFinite(next.normalizedValue)) return
        void performUI2DiscreteGesture(
          store,
          parameterId,
          next.normalizedValue,
        )
      }}
    >
      {!hideLabel && (
        <span>{getUI2ParameterLabel(parameterId, language)}</span>
      )}
      <strong>{formatted.value}</strong>
    </button>
  )
}
