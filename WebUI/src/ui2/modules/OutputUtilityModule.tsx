import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { PremiumGlassKnob } from "../controls/PremiumGlassKnob"

export function OutputUtilityModule({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  return (
    <ModuleCapsule
      className="ui2-module--output"
      title={locale.ui2.modules.output}
      beam
      scale="large"
    >
      <div className="ui2-output-knobs">
        <PremiumGlassKnob
          parameterId="INPUT_GAIN_DB"
          language={language}
          size="large"
        />
        <PremiumGlassKnob
          parameterId="OUTPUT_GAIN_DB"
          language={language}
          size="large"
        />
      </div>
    </ModuleCapsule>
  )
}
