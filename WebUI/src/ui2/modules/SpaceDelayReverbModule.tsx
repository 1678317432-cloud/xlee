import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { ReadOnlyChoice } from "../controls/ReadOnlyChoice"
import { PremiumGlassKnob } from "../controls/PremiumGlassKnob"
import { ReadOnlyToggle } from "../controls/ReadOnlyToggle"
import { DelayTapTempoControl } from "../controls/DelayTapTempoControl"

export function SpaceDelayReverbModule({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  return (
    <ModuleCapsule
      className="ui2-module--space"
      title={locale.ui2.modules.space}
      beam
      scale="large"
      glassLevel="active"
      controls={(
        <ReadOnlyChoice
          parameterId="SPACE_ROUTING"
          language={language}
          hideLabel
        />
      )}
    >
      <section className="ui2-time-section">
        <header>
          <strong>{locale.ui2.sections.delay}</strong>
          <ReadOnlyToggle
            parameterId="DELAY_SMART"
            language={language}
            compact
          />
          <ReadOnlyToggle
            parameterId="DELAY_BPM_SYNC"
            language={language}
            compact
          />
          <DelayTapTempoControl locale={locale} />
          <ReadOnlyChoice
            parameterId="DELAY_MODE"
            language={language}
            hideLabel
          />
        </header>
        <div className="ui2-delay-grid">
          <PremiumGlassKnob parameterId="DELAY_AMOUNT" language={language} size="small" />
          <PremiumGlassKnob parameterId="DELAY_LEFT_MS" language={language} size="small" />
          <ReadOnlyChoice parameterId="DELAY_LEFT_DIVISION" language={language} />
          <PremiumGlassKnob parameterId="DELAY_RIGHT_MS" language={language} size="small" />
          <ReadOnlyChoice parameterId="DELAY_RIGHT_DIVISION" language={language} />
          <PremiumGlassKnob parameterId="DELAY_FEEDBACK" language={language} size="small" />
        </div>
      </section>
      <section className="ui2-time-section ui2-time-section--reverb">
        <header>
          <strong>{locale.ui2.sections.reverb}</strong>
          <ReadOnlyToggle
            parameterId="REVERB_SMART"
            language={language}
            compact
          />
        </header>
        <div className="ui2-reverb-grid">
          <PremiumGlassKnob parameterId="REVERB_MIX" language={language} size="small" />
          <PremiumGlassKnob parameterId="REVERB_PREDELAY" language={language} size="small" />
          <PremiumGlassKnob parameterId="REVERB_LENGTH" language={language} size="small" />
          <PremiumGlassKnob parameterId="REVERB_HIGHCUT" language={language} size="small" />
          <PremiumGlassKnob parameterId="REVERB_LOWCUT" language={language} size="small" />
          <PremiumGlassKnob parameterId="REVERB_DAMP_HIGH" language={language} size="small" />
          <PremiumGlassKnob parameterId="REVERB_DAMP_LOW" language={language} size="small" />
        </div>
      </section>
    </ModuleCapsule>
  )
}
