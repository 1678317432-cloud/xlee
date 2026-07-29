import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { useUI2ReadOnly } from "../UI2ReadOnlyContext"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { ReadOnlyChoice } from "../controls/ReadOnlyChoice"
import { PremiumGlassKnob } from "../controls/PremiumGlassKnob"

export function SmartCorrectionModule({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  const { snapshot } = useUI2ReadOnly()
  return (
    <ModuleCapsule
      className="ui2-module--smart"
      title={locale.ui2.modules.smart}
      eyebrow={locale.ui2.moduleGroups.intelligence}
      scale="medium"
    >
      <div className="ui2-smart-stack">
        <PremiumGlassKnob
          parameterId="SMART_EQ_MIX"
          reading={snapshot.smart.eqMix}
          language={language}
          size="large"
        />
        <ReadOnlyChoice
          parameterId="SMART_MIC_LEVEL_PROFILE"
          reading={snapshot.smart.micProfile}
          language={language}
        />
      </div>
    </ModuleCapsule>
  )
}
