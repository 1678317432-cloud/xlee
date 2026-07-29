import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { useUI2ReadOnly } from "../UI2ReadOnlyContext"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { ReadOnlyGlassKnob } from "../controls/ReadOnlyGlassKnob"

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
      eyebrow={locale.ui2.moduleGroups.parallel}
      beam
    >
      <div className="ui2-parallel-grid">
        <ReadOnlyGlassKnob
          parameterId="PARALLEL_COMP_AMOUNT"
          reading={snapshot.parallel.compression}
          language={language}
          size="sm"
        />
        <ReadOnlyGlassKnob
          parameterId="WIDENER_AMOUNT"
          reading={snapshot.parallel.width}
          language={language}
          size="sm"
        />
        <ReadOnlyGlassKnob
          parameterId="SPACE_AMOUNT"
          reading={snapshot.parallel.space}
          language={language}
          size="sm"
        />
        <ReadOnlyGlassKnob
          parameterId="CRUSH_AMOUNT"
          reading={snapshot.parallel.tube}
          language={language}
          size="sm"
        />
      </div>
      <div className="ui2-parallel-detail">
        <ReadOnlyGlassKnob
          parameterId="PARALLEL_COMP_ATTACK"
          reading={snapshot.parallel.compressionAttack}
          language={language}
          size="xs"
        />
        <ReadOnlyGlassKnob
          parameterId="PARALLEL_COMP_RELEASE"
          reading={snapshot.parallel.compressionRelease}
          language={language}
          size="xs"
        />
        <ReadOnlyGlassKnob
          parameterId="WIDE_RATE"
          reading={snapshot.parallel.widthRate}
          language={language}
          size="xs"
        />
      </div>
    </ModuleCapsule>
  )
}
