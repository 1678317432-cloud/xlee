import { ArrowLeft } from "lucide-react"
import type { LocaleDictionary } from "../i18n"
import { GlowButton } from "../visual-engine/Controls/GlowButton"

export function AdvancedHeader({
  locale,
  onBack,
}: {
  locale: LocaleDictionary
  onBack: () => void
}) {
  return (
    <nav className="ui2-workbench-navigation" aria-label={locale.ui2.header.title}>
      <GlowButton
        type="button"
        className="ui2-back-button"
        aria-label={locale.ui2.aria.back}
        onClick={onBack}
      >
        <ArrowLeft size={22} strokeWidth={1.7} />
        <span>{locale.ui2.header.back}</span>
      </GlowButton>
      <div className="ui2-header-title">
        <span className="ui2-header-title__accent" aria-hidden="true" />
        <strong>{locale.ui2.header.title}</strong>
      </div>
    </nav>
  )
}
