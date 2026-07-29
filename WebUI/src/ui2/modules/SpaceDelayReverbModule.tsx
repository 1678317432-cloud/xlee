import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { useUI2ReadOnly } from "../UI2ReadOnlyContext"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { ReadOnlyChoice } from "../controls/ReadOnlyChoice"
import { PremiumGlassKnob } from "../controls/PremiumGlassKnob"
import { ReadOnlyToggle } from "../controls/ReadOnlyToggle"

export function SpaceDelayReverbModule({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  const { snapshot } = useUI2ReadOnly()
  return (
    <ModuleCapsule
      className="ui2-module--space"
      title={locale.ui2.modules.space}
      eyebrow={locale.ui2.moduleGroups.space}
      beam
      scale="large"
      glassLevel="active"
      controls={(
        <ReadOnlyChoice
          parameterId="SPACE_ROUTING"
          reading={snapshot.space.routing}
          language={language}
          hideLabel
        />
      )}
    >
      <section className="ui2-space-macro">
        <PremiumGlassKnob
          parameterId="SPACE_AMOUNT"
          reading={snapshot.space.amount}
          language={language}
          size="small"
        />
        <div className="ui2-space-description">
          <strong>{locale.ui2.sections.signalPath}</strong>
          <span>{locale.ui2.sections.spaceDescription}</span>
        </div>
      </section>
      <section className="ui2-time-section">
        <header>
          <strong>{locale.ui2.sections.delay}</strong>
          <ReadOnlyToggle
            parameterId="DELAY_SMART"
            reading={snapshot.delay.smart}
            language={language}
            compact
          />
          <ReadOnlyToggle
            parameterId="DELAY_BPM_SYNC"
            reading={snapshot.delay.bpmSync}
            language={language}
            compact
          />
          <ReadOnlyChoice
            parameterId="DELAY_MODE"
            reading={snapshot.delay.mode}
            language={language}
            hideLabel
          />
        </header>
        <div className="ui2-delay-grid">
          <PremiumGlassKnob parameterId="DELAY_AMOUNT" reading={snapshot.delay.amount} language={language} size="small" />
          <PremiumGlassKnob parameterId="DELAY_LEFT_MS" reading={snapshot.delay.leftMs} language={language} size="small" />
          <ReadOnlyChoice parameterId="DELAY_LEFT_DIVISION" reading={snapshot.delay.leftDivision} language={language} />
          <PremiumGlassKnob parameterId="DELAY_RIGHT_MS" reading={snapshot.delay.rightMs} language={language} size="small" />
          <ReadOnlyChoice parameterId="DELAY_RIGHT_DIVISION" reading={snapshot.delay.rightDivision} language={language} />
          <PremiumGlassKnob parameterId="DELAY_FEEDBACK" reading={snapshot.delay.feedback} language={language} size="small" />
        </div>
      </section>
      <section className="ui2-time-section ui2-time-section--reverb">
        <header>
          <strong>{locale.ui2.sections.reverb}</strong>
          <ReadOnlyToggle
            parameterId="REVERB_SMART"
            reading={snapshot.reverb.smart}
            language={language}
            compact
          />
        </header>
        <div className="ui2-reverb-grid">
          <PremiumGlassKnob parameterId="REVERB_MIX" reading={snapshot.reverb.mix} language={language} size="small" />
          <PremiumGlassKnob parameterId="REVERB_PREDELAY" reading={snapshot.reverb.predelay} language={language} size="small" />
          <PremiumGlassKnob parameterId="REVERB_LENGTH" reading={snapshot.reverb.length} language={language} size="small" />
          <PremiumGlassKnob parameterId="REVERB_HIGHCUT" reading={snapshot.reverb.highCut} language={language} size="small" />
          <PremiumGlassKnob parameterId="REVERB_LOWCUT" reading={snapshot.reverb.lowCut} language={language} size="small" />
          <PremiumGlassKnob parameterId="REVERB_DAMP_HIGH" reading={snapshot.reverb.dampHigh} language={language} size="small" />
          <PremiumGlassKnob parameterId="REVERB_DAMP_LOW" reading={snapshot.reverb.dampLow} language={language} size="small" />
        </div>
      </section>
    </ModuleCapsule>
  )
}
