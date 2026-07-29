import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { useUI2ReadOnly } from "../UI2ReadOnlyContext"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { ReadOnlyGlassKnob } from "../controls/ReadOnlyGlassKnob"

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
    >
      <div className="ui2-utility-knobs">
        <ReadOnlyGlassKnob
          parameterId="WIDENER_AMOUNT"
          reading={snapshot.parallel.width}
          language={language}
          size="sm"
        />
        <ReadOnlyGlassKnob
          parameterId="WIDE_RATE"
          reading={snapshot.parallel.widthRate}
          language={language}
          size="sm"
        />
        <ReadOnlyGlassKnob
          parameterId="CRUSH_AMOUNT"
          reading={snapshot.tube.amount}
          language={language}
          size="sm"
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
