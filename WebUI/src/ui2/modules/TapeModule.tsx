import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { PremiumGlassKnob } from "../controls/PremiumGlassKnob"

export function TapeModule({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  return (
    <ModuleCapsule
      className="ui2-module--tape"
      title={locale.ui2.modules.tape}
      scale="medium"
    >
      <div className="ui2-single-knob">
        <PremiumGlassKnob
          parameterId="COLOR_DRIVE"
          language={language}
          size="large"
        />
      </div>
    </ModuleCapsule>
  )
}
