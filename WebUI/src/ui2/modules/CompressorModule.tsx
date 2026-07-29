import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { useUI2ReadOnly } from "../UI2ReadOnlyContext"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { ReadOnlyGlassKnob } from "../controls/ReadOnlyGlassKnob"
import { ReadOnlyToggle } from "../controls/ReadOnlyToggle"

export function CompressorModule({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  const { snapshot } = useUI2ReadOnly()
  const enabled = snapshot.compressor.enabled.value >= 0.5
  return (
    <ModuleCapsule
      className="ui2-module--compressor"
      title={locale.ui2.modules.compressor}
      eyebrow={locale.ui2.moduleGroups.dynamics}
      beam
      controls={(
        <>
          <ReadOnlyToggle
            parameterId="COMP_ENABLE"
            reading={snapshot.compressor.enabled}
            language={language}
            compact
          />
          <ReadOnlyToggle
            parameterId="COMP_SMART"
            reading={snapshot.compressor.smart}
            language={language}
            compact
          />
        </>
      )}
    >
      <div className="ui2-compressor-primary">
        <ReadOnlyGlassKnob
          parameterId="COMP_THRESHOLD"
          reading={snapshot.compressor.threshold}
          language={language}
          size="md"
          enabled={enabled}
        />
        <ReadOnlyGlassKnob
          parameterId="COMP_RATIO"
          reading={snapshot.compressor.ratio}
          language={language}
          size="md"
          enabled={enabled}
        />
      </div>
      <div className="ui2-compressor-secondary">
        <ReadOnlyGlassKnob
          parameterId="COMP_ATTACK"
          reading={snapshot.compressor.attack}
          language={language}
          size="xs"
          enabled={enabled}
        />
        <ReadOnlyGlassKnob
          parameterId="COMP_RELEASE"
          reading={snapshot.compressor.release}
          language={language}
          size="xs"
          enabled={enabled}
        />
        <ReadOnlyGlassKnob
          parameterId="COMP_GAIN"
          reading={snapshot.compressor.gain}
          language={language}
          size="xs"
          enabled={enabled}
        />
      </div>
    </ModuleCapsule>
  )
}
