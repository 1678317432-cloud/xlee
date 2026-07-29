import { ArrowLeft } from "lucide-react"
import type { LocaleDictionary } from "../i18n"
import { GlassPanel } from "../visual-engine/Glass/GlassPanel"

export function AdvancedHeader({
  locale,
  onBack,
}: {
  locale: LocaleDictionary
  onBack: () => void
}) {
  return (
    <GlassPanel className="ui2-advanced-header" beam beamOptions={{
      size: 112,
      duration: 12,
      delay: 0.4,
      initialOffset: 31,
      borderWidth: 1.15,
    }}>
      <button
        type="button"
        className="ui2-back-button"
        aria-label={locale.ui2.aria.back}
        onClick={onBack}
      >
        <ArrowLeft size={26} strokeWidth={1.7} />
        <span>{locale.ui2.header.back}</span>
      </button>
      <div className="ui2-header-title">
        <strong>{locale.ui2.header.title}</strong>
      </div>
    </GlassPanel>
  )
}
