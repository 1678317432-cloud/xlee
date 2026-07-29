import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { useUI2ReadOnly } from "../UI2ReadOnlyContext"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { PremiumGlassKnob } from "../controls/PremiumGlassKnob"

export function OutputUtilityModule({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  const { snapshot } = useUI2ReadOnly()

  return (
    <ModuleCapsule
      className="ui2-module--output"
      title={locale.ui2.modules.output}
      beam
      scale="large"
      glassLevel="active"
    >
      <div className="ui2-output-knobs">
        <PremiumGlassKnob
          parameterId="INPUT_GAIN_DB"
          reading={snapshot.output.inputGain}
          language={language}
          size="medium"
        />
        <PremiumGlassKnob
          parameterId="OUTPUT_GAIN_DB"
          reading={snapshot.output.outputGain}
          language={language}
          size="medium"
        />
      </div>
    </ModuleCapsule>
  )
}
