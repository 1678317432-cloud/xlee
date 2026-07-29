import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { useUI2ReadOnly } from "../UI2ReadOnlyContext"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { PremiumGlassKnob } from "../controls/PremiumGlassKnob"

export function ParallelSendModule({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  const { snapshot } = useUI2ReadOnly()
  return (
    <ModuleCapsule
      className="ui2-module--parallel"
      title={locale.ui2.modules.parallel}
      scale="medium"
    >
      <div className="ui2-parallel-grid">
        <PremiumGlassKnob
          parameterId="PARALLEL_COMP_AMOUNT"
          reading={snapshot.parallel.compression}
          language={language}
          size="medium"
        />
        <PremiumGlassKnob
          parameterId="WIDENER_AMOUNT"
          reading={snapshot.parallel.width}
          language={language}
          size="medium"
        />
        <PremiumGlassKnob
          parameterId="SPACE_AMOUNT"
          reading={snapshot.parallel.space}
          language={language}
          size="medium"
        />
        <PremiumGlassKnob
          parameterId="CRUSH_AMOUNT"
          reading={snapshot.parallel.tube}
          language={language}
          size="medium"
        />
      </div>
    </ModuleCapsule>
  )
}
