import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { PremiumGlassKnob } from "../controls/PremiumGlassKnob"
import { ReadOnlyToggle } from "../controls/ReadOnlyToggle"
import type { UI2ParameterId } from "../UI2ParameterSchema"

const frequencyIds: UI2ParameterId[] = [
  "EQ1_FREQ", "EQ2_FREQ", "EQ3_FREQ", "EQ4_FREQ", "EQ5_FREQ",
]
const gainIds: UI2ParameterId[] = [
  "EQ1_GAIN", "EQ2_GAIN", "EQ3_GAIN", "EQ4_GAIN", "EQ5_GAIN",
]

export function FiveBandEqModule({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  return (
    <ModuleCapsule
      className="ui2-module--eq"
      title={locale.ui2.modules.eq}
      beam
      scale="large"
      glassLevel="active"
      controls={(
        <>
          <ReadOnlyToggle
            parameterId="EQ_ENABLE"
            language={language}
            compact
          />
          <ReadOnlyToggle
            parameterId="EQ_SMART"
            language={language}
            compact
          />
        </>
      )}
    >
      <div className="ui2-eq-grid">
        {frequencyIds.map((parameterId) => (
          <PremiumGlassKnob
            key={parameterId}
            parameterId={parameterId}
            language={language}
            size="small"
          />
        ))}
        {gainIds.map((parameterId) => (
          <PremiumGlassKnob
            key={parameterId}
            parameterId={parameterId}
            language={language}
            size="small"
          />
        ))}
      </div>
    </ModuleCapsule>
  )
}
