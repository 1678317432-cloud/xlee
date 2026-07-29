import { ArrowRight } from "lucide-react"
import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import { useUI2ReadOnly } from "../UI2ReadOnlyContext"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { ReadOnlyChoice } from "../controls/ReadOnlyChoice"

export function RoutingEditorPreview({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  const { snapshot } = useUI2ReadOnly()
  const moduleNames = locale.ui2.routing.modules
  return (
    <ModuleCapsule
      className="ui2-module--routing"
      title={locale.ui2.modules.routing}
      eyebrow={locale.ui2.moduleGroups.flow}
      controls={(
        <ReadOnlyChoice
          parameterId="ROUTING_ORDER"
          reading={snapshot.routing.order}
          language={language}
          hideLabel
        />
      )}
    >
      <div className="ui2-routing-chain" aria-readonly="true">
        {snapshot.routing.modules.map((reading, index) => {
          const moduleIndex = Math.max(0, Math.min(4, Math.round(reading.value)))
          return (
            <span className="ui2-routing-step" key={`${moduleIndex}-${index}`}>
              <strong>{moduleNames[moduleIndex]}</strong>
              {index < snapshot.routing.modules.length - 1 && (
                <ArrowRight size={14} strokeWidth={1.5} aria-hidden="true" />
              )}
            </span>
          )
        })}
      </div>
      <p>{locale.ui2.routing.readOnlyHint}</p>
    </ModuleCapsule>
  )
}
