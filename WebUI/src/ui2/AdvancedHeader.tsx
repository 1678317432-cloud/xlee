import { ArrowLeft, DatabaseZap } from "lucide-react"
import type { LocaleDictionary } from "../i18n"
import type {
  LanguageName,
  ModeName,
  ProcessingModeName,
  ThemeName,
} from "../types"
import { GlassPanel } from "../visual-engine/Glass/GlassPanel"

export function AdvancedHeader({
  locale,
  language,
  mode,
  presetName,
  processingMode,
  theme,
  nativeBridgeAvailable,
  onBack,
}: {
  locale: LocaleDictionary
  language: LanguageName
  mode: ModeName
  presetName: string
  processingMode: ProcessingModeName
  theme: ThemeName
  nativeBridgeAvailable: boolean
  onBack: () => void
}) {
  const modeName = locale.top.mode[mode].primary
  const processingName = processingMode === "ai-enhance"
    ? locale.top.processingMode.aiEnhance.primary
    : locale.top.processingMode.lowLatency.primary
  const themeName = theme === "blue"
    ? locale.ui2.context.blueTheme
    : locale.ui2.context.goldTheme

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
        <span>{locale.ui2.header.readOnly}</span>
      </div>
      <div className="ui2-context-strip" data-language={language}>
        <span>
          <small>{locale.ui2.context.mode}</small>
          <strong>{modeName}</strong>
        </span>
        <span className="ui2-context-strip__preset">
          <small>{locale.ui2.context.preset}</small>
          <strong>{presetName || locale.ui2.context.unavailable}</strong>
        </span>
        <span>
          <small>{locale.ui2.context.processing}</small>
          <strong>{processingName}</strong>
        </span>
        <span>
          <small>{locale.ui2.context.theme}</small>
          <strong>{themeName}</strong>
        </span>
        <span
          className={nativeBridgeAvailable ? "is-connected" : ""}
          title={nativeBridgeAvailable
            ? locale.ui2.context.nativeConnected
            : locale.ui2.context.browserPreview}
        >
          <DatabaseZap size={15} strokeWidth={1.6} />
          <strong>
            {nativeBridgeAvailable
              ? locale.ui2.context.native
              : locale.ui2.context.preview}
          </strong>
        </span>
      </div>
    </GlassPanel>
  )
}
