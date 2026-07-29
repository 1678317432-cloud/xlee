import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { useUI2ReadOnly } from "../UI2ReadOnlyContext"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { ReadOnlyChoice } from "../controls/ReadOnlyChoice"
import { ReadOnlyGlassKnob } from "../controls/ReadOnlyGlassKnob"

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
    >
      <div className="ui2-smart-stack">
        <ReadOnlyGlassKnob
          parameterId="SMART_EQ_MIX"
          reading={snapshot.smart.eqMix}
          language={language}
          size="lg"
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
