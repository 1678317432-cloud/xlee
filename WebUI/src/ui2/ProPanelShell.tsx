import { memo, useLayoutEffect } from "react"
import type { LocaleDictionary } from "../i18n"
import { stabilityTelemetry } from "../stability/StabilityTelemetry"
import type {
  LanguageName,
  ModeName,
  PresetOption,
  ProcessingModeName,
  ThemeName,
} from "../types"
import { UI2ParameterProvider } from "./UI2ParameterContext"
import type { UI2ParameterStore } from "./UI2ParameterStore"
import { AdvancedHeader } from "./AdvancedHeader"
import { RoutableModuleRow } from "./RoutableModuleRow"
import { OutputUtilityModule } from "./modules/OutputUtilityModule"
import { ParallelSendModule } from "./modules/ParallelSendModule"
import { SpaceDelayReverbModule } from "./modules/SpaceDelayReverbModule"
import { TubeWidthUtilityModule } from "./modules/TubeWidthUtilityModule"
import "./ui2.css"

function ProPanelShellComponent({
  locale,
  language,
  parameterStore,
  nativeBridgeAvailable,
  onBack,
  onReady,
}: {
  locale: LocaleDictionary
  language: LanguageName
  mode: ModeName
  selectedPreset: PresetOption | undefined
  processingMode: ProcessingModeName
  theme: ThemeName
  parameterStore: UI2ParameterStore
  nativeBridgeAvailable: boolean
  onBack: () => void
  onReady: () => void
}) {
  stabilityTelemetry.recordRender("UI2/ProPanelShell")
  useLayoutEffect(() => {
    onReady()
  }, [onReady])

  return (
    <UI2ParameterProvider
      store={parameterStore}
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
    </UI2ParameterProvider>
  )
}

export const ProPanelShell = memo(ProPanelShellComponent)
