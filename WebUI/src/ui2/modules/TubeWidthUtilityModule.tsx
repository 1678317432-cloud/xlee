import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { useUI2ReadOnly } from "../UI2ReadOnlyContext"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { PremiumGlassKnob } from "../controls/PremiumGlassKnob"
import { ReadOnlyToggle } from "../controls/ReadOnlyToggle"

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
        className={`ui2-tube-mode-row ${mic && crush ? "is-invalid" : ""}`}
        data-tube-state={mic && crush ? "invalid" : mic ? "mic" : crush ? "crush" : "off"}
      >
        <ReadOnlyToggle
          parameterId="TUBE_MOD1"
          reading={snapshot.tube.mic}
          language={language}
        />
        <ReadOnlyToggle
          parameterId="TUBE_MOD2"
          reading={snapshot.tube.crush}
          language={language}
        />
      </div>
    </ModuleCapsule>
  )
}
