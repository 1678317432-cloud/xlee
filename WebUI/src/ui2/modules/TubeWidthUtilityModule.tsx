import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { useUI2ReadOnly } from "../UI2ReadOnlyContext"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { PremiumGlassKnob } from "../controls/PremiumGlassKnob"

export function TubeWidthUtilityModule({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  const { snapshot } = useUI2ReadOnly()
  const mic = snapshot.tube.mic.value >= 0.5
  const crush = snapshot.tube.crush.value >= 0.5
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
          reading={snapshot.parallel.widthRate}
          language={language}
          size="medium"
        />
        <PremiumGlassKnob
          parameterId="PARALLEL_COMP_ATTACK"
          reading={snapshot.parallel.compressionAttack}
          language={language}
          size="medium"
        />
        <PremiumGlassKnob
          parameterId="PARALLEL_COMP_RELEASE"
          reading={snapshot.parallel.compressionRelease}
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
          aria-readonly="true"
          data-parameter-ids="TUBE_MOD1,TUBE_MOD2"
        >
          <span
            className={tubeState === "mic" ? "is-active" : ""}
            data-parameter-id="TUBE_MOD1"
          >
            {locale.ui2.tube.mic}
          </span>
          <span
            className={tubeState === "crush" ? "is-active" : ""}
            data-parameter-id="TUBE_MOD2"
          >
            {locale.ui2.tube.crush}
          </span>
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
