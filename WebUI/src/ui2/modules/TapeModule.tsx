import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { useUI2ReadOnly } from "../UI2ReadOnlyContext"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { ReadOnlyGlassKnob } from "../controls/ReadOnlyGlassKnob"

export function TapeModule({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  const { snapshot } = useUI2ReadOnly()
  return (
    <ModuleCapsule
      className="ui2-module--tape"
      title={locale.ui2.modules.tape}
      eyebrow={locale.ui2.moduleGroups.color}
    >
      <div className="ui2-single-knob">
        <ReadOnlyGlassKnob
          parameterId="COLOR_DRIVE"
          reading={snapshot.tape.drive}
          language={language}
          size="lg"
        />
      </div>
    </ModuleCapsule>
  )
}
