import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { useUI2ReadOnly } from "../UI2ReadOnlyContext"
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
  const { snapshot } = useUI2ReadOnly()
  const enabled = snapshot.eq.enabled.value >= 0.5
  return (
    <ModuleCapsule
      className="ui2-module--eq"
      title={locale.ui2.modules.eq}
      eyebrow={locale.ui2.moduleGroups.tone}
      beam
      scale="large"
      glassLevel="active"
      controls={(
        <>
          <ReadOnlyToggle
            parameterId="EQ_ENABLE"
            reading={snapshot.eq.enabled}
            language={language}
            compact
          />
          <ReadOnlyToggle
            parameterId="EQ_SMART"
            reading={snapshot.eq.smart}
            language={language}
            compact
          />
        </>
      )}
    >
      <div className="ui2-eq-grid" data-enabled={enabled ? "true" : "false"}>
        {snapshot.eq.frequencies.map((reading, index) => (
          <PremiumGlassKnob
            key={frequencyIds[index]}
            parameterId={frequencyIds[index]}
            reading={reading}
            language={language}
            size="small"
            enabled={enabled}
          />
        ))}
        {snapshot.eq.gains.map((reading, index) => (
          <PremiumGlassKnob
            key={gainIds[index]}
            parameterId={gainIds[index]}
            reading={reading}
            language={language}
            size="small"
            enabled={enabled}
          />
        ))}
      </div>
    </ModuleCapsule>
  )
}
