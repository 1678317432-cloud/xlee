import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { useUI2ReadOnly } from "../UI2ReadOnlyContext"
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
  const { snapshot } = useUI2ReadOnly()
  const enabled = snapshot.air.enabled.value >= 0.5
  return (
    <ModuleCapsule
      className="ui2-module--air"
      title={locale.ui2.modules.air}
      eyebrow={locale.ui2.moduleGroups.detail}
      scale="medium"
      controls={(
        <ReadOnlyToggle
          parameterId="AIR_EXCITER_ENABLE"
          reading={snapshot.air.enabled}
          language={language}
          compact
        />
      )}
    >
      <div className="ui2-two-knob-row">
        <PremiumGlassKnob
          parameterId="AIR_FREQ"
          reading={snapshot.air.frequency}
          language={language}
          size="large"
          enabled={enabled}
        />
        <PremiumGlassKnob
          parameterId="AIR_MIX"
          reading={snapshot.air.mix}
          language={language}
          size="large"
          enabled={enabled}
        />
      </div>
    </ModuleCapsule>
  )
}
