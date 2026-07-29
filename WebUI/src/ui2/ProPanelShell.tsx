import type { LocaleDictionary } from "../i18n"
import type {
  LanguageName,
  ModeName,
  PresetOption,
  ProcessingModeName,
  ThemeName,
} from "../types"
import { UI2ReadOnlyProvider } from "./UI2ReadOnlyContext"
import type { UI2ParameterSnapshot } from "./UI2ParameterSchema"
import { AdvancedHeader } from "./AdvancedHeader"
import { RoutableModuleRow } from "./RoutableModuleRow"
import { OutputUtilityModule } from "./modules/OutputUtilityModule"
import { ParallelSendModule } from "./modules/ParallelSendModule"
import { SpaceDelayReverbModule } from "./modules/SpaceDelayReverbModule"
import { TubeWidthUtilityModule } from "./modules/TubeWidthUtilityModule"
import "./ui2.css"

export function ProPanelShell({
  locale,
  language,
  snapshot,
  nativeBridgeAvailable,
  onBack,
}: {
  locale: LocaleDictionary
  language: LanguageName
  mode: ModeName
  selectedPreset: PresetOption | undefined
  processingMode: ProcessingModeName
  theme: ThemeName
  snapshot: UI2ParameterSnapshot
  nativeBridgeAvailable: boolean
  onBack: () => void
}) {
  return (
    <UI2ReadOnlyProvider
      snapshot={snapshot}
      nativeBridgeAvailable={nativeBridgeAvailable}
    >
      <section className="ui2-pro-panel" aria-label={locale.ui2.aria.panel}>
        <AdvancedHeader
          locale={locale}
          onBack={onBack}
        />
        <div className="ui2-workbench">
          <RoutableModuleRow locale={locale} language={language} />
          <div className="ui2-workbench__bottom">
            <ParallelSendModule locale={locale} language={language} />
            <SpaceDelayReverbModule locale={locale} language={language} />
            <TubeWidthUtilityModule locale={locale} language={language} />
            <OutputUtilityModule locale={locale} language={language} />
          </div>
        </div>
      </section>
    </UI2ReadOnlyProvider>
  )
}
