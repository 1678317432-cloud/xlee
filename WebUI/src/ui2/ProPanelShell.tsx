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
import { SignalChainEditor } from "./SignalChainEditor"
import { AirModule } from "./modules/AirModule"
import { CompressorModule } from "./modules/CompressorModule"
import { FiveBandEqModule } from "./modules/FiveBandEqModule"
import { OutputUtilityModule } from "./modules/OutputUtilityModule"
import { ParallelSendModule } from "./modules/ParallelSendModule"
import { SmartCorrectionModule } from "./modules/SmartCorrectionModule"
import { SpaceDelayReverbModule } from "./modules/SpaceDelayReverbModule"
import { TapeModule } from "./modules/TapeModule"
import { TubeWidthUtilityModule } from "./modules/TubeWidthUtilityModule"
import "./ui2.css"

export function ProPanelShell({
  locale,
  language,
  mode,
  selectedPreset,
  processingMode,
  theme,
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
  const presetName = selectedPreset
    ? language === "cn"
      ? selectedPreset.displayNameCn
      : selectedPreset.displayNameEn
    : snapshot.presetId
  return (
    <UI2ReadOnlyProvider
      snapshot={snapshot}
      nativeBridgeAvailable={nativeBridgeAvailable}
    >
      <section className="ui2-pro-panel" aria-label={locale.ui2.aria.panel}>
        <AdvancedHeader
          locale={locale}
          language={language}
          mode={mode}
          presetName={presetName}
          processingMode={processingMode}
          theme={theme}
          nativeBridgeAvailable={nativeBridgeAvailable}
          onBack={onBack}
        />
        <SignalChainEditor locale={locale} language={language} />
        <div className="ui2-workbench">
          <div className="ui2-workbench__top">
            <FiveBandEqModule locale={locale} language={language} />
            <CompressorModule locale={locale} language={language} />
            <AirModule locale={locale} language={language} />
            <div className="ui2-workbench__auxiliary-pair">
              <SmartCorrectionModule locale={locale} language={language} />
              <TapeModule locale={locale} language={language} />
            </div>
          </div>
          <div className="ui2-workbench__center-air" aria-hidden="true" />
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
