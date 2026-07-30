import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { PremiumGlassKnob } from "../controls/PremiumGlassKnob"

export function ParallelSendModule({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  return (
    <ModuleCapsule
      className="ui2-module--parallel"
      title={locale.ui2.modules.parallel}
      scale="medium"
    >
      <div className="ui2-parallel-grid">
        <PremiumGlassKnob
          parameterId="PARALLEL_COMP_AMOUNT"
          language={language}
          size="medium"
        />
        <PremiumGlassKnob
          parameterId="WIDENER_AMOUNT"
          language={language}
          size="medium"
        />
        <PremiumGlassKnob
          parameterId="SPACE_AMOUNT"
          language={language}
          size="medium"
        />
        <PremiumGlassKnob
          parameterId="CRUSH_AMOUNT"
          language={language}
          size="medium"
        />
      </div>
    </ModuleCapsule>
  )
}
