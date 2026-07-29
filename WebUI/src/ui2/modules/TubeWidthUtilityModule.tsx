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
    ? locale.ui2.tube.invalid
    : mic
      ? locale.ui2.tube.mic
      : crush
        ? locale.ui2.tube.crush
        : locale.ui2.tube.none
  return (
    <ModuleCapsule
      className="ui2-module--utility"
      title={locale.ui2.modules.widthTube}
      eyebrow={locale.ui2.moduleGroups.utility}
      scale="medium"
    >
      <div className="ui2-utility-knobs">
        <PremiumGlassKnob
          parameterId="WIDENER_AMOUNT"
          reading={snapshot.parallel.width}
          language={language}
          size="medium"
        />
        <PremiumGlassKnob
          parameterId="WIDE_RATE"
          reading={snapshot.parallel.widthRate}
          language={language}
          size="medium"
        />
        <PremiumGlassKnob
          parameterId="CRUSH_AMOUNT"
          reading={snapshot.tube.amount}
          language={language}
          size="medium"
        />
      </div>
      <div
        className={`ui2-tube-state ${mic && crush ? "is-invalid" : ""}`}
        aria-readonly="true"
      >
        <span>{locale.ui2.tube.state}</span>
        <strong>{tubeState}</strong>
      </div>
    </ModuleCapsule>
  )
}
