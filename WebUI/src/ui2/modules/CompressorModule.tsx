import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { PremiumGlassKnob } from "../controls/PremiumGlassKnob"
import { ReadOnlyToggle } from "../controls/ReadOnlyToggle"

export function CompressorModule({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  return (
    <ModuleCapsule
      className="ui2-module--compressor"
      title={locale.ui2.modules.compressor}
      beam
      scale="large"
      glassLevel="active"
      controls={(
        <>
          <ReadOnlyToggle
            parameterId="COMP_ENABLE"
            language={language}
            compact
          />
          <ReadOnlyToggle
            parameterId="COMP_SMART"
            language={language}
            compact
          />
        </>
      )}
    >
      <div className="ui2-compressor-primary">
        <PremiumGlassKnob
          parameterId="COMP_THRESHOLD"
          language={language}
          size="medium"
        />
        <PremiumGlassKnob
          parameterId="COMP_RATIO"
          language={language}
          size="medium"
        />
      </div>
      <div className="ui2-compressor-secondary">
        <PremiumGlassKnob
          parameterId="COMP_ATTACK"
          language={language}
          size="small"
        />
        <PremiumGlassKnob
          parameterId="COMP_RELEASE"
          language={language}
          size="small"
        />
        <PremiumGlassKnob
          parameterId="COMP_GAIN"
          language={language}
          size="small"
        />
      </div>
    </ModuleCapsule>
  )
}
