import { ArrowLeft } from "lucide-react"
import type { LocaleDictionary } from "../i18n"
import { GlowButton } from "../visual-engine/Controls/GlowButton"
import { GlowFrame } from "../visual-engine/Glass/GlassPanel"

export function AdvancedHeader({
  locale,
  onBack,
}: {
  locale: LocaleDictionary
  onBack: () => void
}) {
  return (
    <GlowFrame className="ui2-advanced-header" quiet beam beamOptions={{
      size: 58,
      duration: 14,
      delay: 0,
      initialOffset: 28,
      borderWidth: 0.82,
      className: "ui2-header-border-beam",
    }}>
      <GlowButton
        type="button"
        className="ui2-back-button"
        aria-label={locale.ui2.aria.back}
        onClick={onBack}
      >
        <ArrowLeft size={26} strokeWidth={1.7} />
        <span>{locale.ui2.header.back}</span>
      </GlowButton>
      <div className="ui2-header-title">
        <strong>{locale.ui2.header.title}</strong>
      </div>
    </GlowFrame>
  )
}
