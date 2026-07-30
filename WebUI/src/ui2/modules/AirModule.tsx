import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { PremiumGlassKnob } from "../controls/PremiumGlassKnob"
import { ReadOnlyToggle } from "../controls/ReadOnlyToggle"

export function AirModule({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  return (
    <ModuleCapsule
      className="ui2-module--air"
      title={locale.ui2.modules.air}
      scale="medium"
      controls={(
        <ReadOnlyToggle
          parameterId="AIR_EXCITER_ENABLE"
          language={language}
          compact
        />
      )}
    >
      <div className="ui2-two-knob-row">
        <PremiumGlassKnob
          parameterId="AIR_FREQ"
          language={language}
          size="large"
        />
        <PremiumGlassKnob
          parameterId="AIR_MIX"
          language={language}
          size="large"
        />
      </div>
    </ModuleCapsule>
  )
}
