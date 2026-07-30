import { superVoxNativeBridge } from "../../bridge/superVoxNativeBridge"
import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import {
  useUI2Parameter,
  useUI2ParameterContext,
} from "../UI2ParameterContext"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { PremiumGlassKnob } from "../controls/PremiumGlassKnob"

export function TubeWidthUtilityModule({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  const { nativeBridgeAvailable } = useUI2ParameterContext()
  const mic = useUI2Parameter("TUBE_MOD1").value >= 0.5
  const crush = useUI2Parameter("TUBE_MOD2").value >= 0.5
  const tubeState = mic && crush
    ? "invalid"
    : mic
      ? "mic"
      : crush
        ? "crush"
        : "off"
  return (
    <ModuleCapsule
      className="ui2-module--utility"
      title={locale.ui2.modules.widthTube}
      scale="medium"
    >
      <div className="ui2-utility-knobs">
        <PremiumGlassKnob
          parameterId="WIDE_RATE"
          language={language}
          size="medium"
        />
        <PremiumGlassKnob
          parameterId="PARALLEL_COMP_ATTACK"
          language={language}
          size="medium"
        />
        <PremiumGlassKnob
          parameterId="PARALLEL_COMP_RELEASE"
          language={language}
          size="medium"
        />
      </div>
      <div
        className={`ui2-tube-mode ${tubeState === "invalid" ? "is-invalid" : ""}`}
        data-tube-state={tubeState}
        role="group"
        aria-label={locale.ui2.tube.state}
      >
        <span className="ui2-tube-mode__label">{locale.ui2.tube.state}</span>
        <span
          className="ui2-tube-mode__choice"
          data-parameter-ids="TUBE_MOD1,TUBE_MOD2"
          data-param-control
        >
          <button
            type="button"
            className={tubeState === "mic" ? "is-active" : ""}
            data-parameter-id="TUBE_MOD1"
            disabled={!nativeBridgeAvailable}
            onClick={() => {
              void superVoxNativeBridge.setUI2TubeMode("tubeMic")
            }}
          >
            {locale.ui2.tube.mic}
          </button>
          <button
            type="button"
            className={tubeState === "crush" ? "is-active" : ""}
            data-parameter-id="TUBE_MOD2"
            disabled={!nativeBridgeAvailable}
            onClick={() => {
              void superVoxNativeBridge.setUI2TubeMode("tubeCrush")
            }}
          >
            {locale.ui2.tube.crush}
          </button>
        </span>
        {(tubeState === "invalid" || tubeState === "off") && (
          <span className="ui2-tube-mode__compatibility" role="status">
            {tubeState === "invalid" ? locale.ui2.tube.invalid : locale.ui2.tube.none}
          </span>
        )}
      </div>
    </ModuleCapsule>
  )
}
