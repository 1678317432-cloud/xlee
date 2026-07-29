import { useEffect, useState } from "react"
import type { LocaleDictionary } from "../../i18n"
import type { LanguageName } from "../../types"
import {
  superVoxNativeBridge,
  type NativeMeterState,
} from "../../bridge/superVoxNativeBridge"
import { useUI2ReadOnly } from "../UI2ReadOnlyContext"
import { ModuleCapsule } from "../controls/ModuleCapsule"
import { PremiumGlassKnob } from "../controls/PremiumGlassKnob"
import { ReadOnlyToggle } from "../controls/ReadOnlyToggle"

const silentMeters: NativeMeterState = {
  inputRms: 0,
  inputPeak: 0,
  outputRms: 0,
  outputPeak: 0,
  inputRmsDb: -160,
  inputPeakDb: -160,
  outputRmsDb: -160,
  outputPeakDb: -160,
  audioLevel: 0,
  audioPeak: 0,
}

function meterText(value: number) {
  return Number.isFinite(value) && value > -96 ? value.toFixed(1) : "−∞"
}

export function OutputUtilityModule({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  const { snapshot } = useUI2ReadOnly()
  const [meters, setMeters] = useState(silentMeters)
  useEffect(() => {
    if (!superVoxNativeBridge.isAvailable) return
    return superVoxNativeBridge.subscribeMeters(setMeters)
  }, [])

  return (
    <ModuleCapsule
      className="ui2-module--output"
      title={locale.ui2.modules.output}
      eyebrow={locale.ui2.moduleGroups.master}
      beam
      scale="large"
      glassLevel="active"
      controls={(
        <ReadOnlyToggle
          parameterId="GLOBAL_INPUT_MUTE"
          reading={snapshot.output.muted}
          language={language}
          compact
        />
      )}
    >
      <div className="ui2-output-knobs">
        <PremiumGlassKnob
          parameterId="INPUT_GAIN_DB"
          reading={snapshot.output.inputGain}
          language={language}
          size="large"
        />
        <PremiumGlassKnob
          parameterId="OUTPUT_GAIN_DB"
          reading={snapshot.output.outputGain}
          language={language}
          size="large"
        />
      </div>
      <div className="ui2-meter-pair">
        <div>
          <span>{locale.ui2.output.inputPeak}</span>
          <i><b style={{ width: `${Math.max(0, Math.min(100, meters.inputPeak * 100))}%` }} /></i>
          <strong>{meterText(meters.inputPeakDb)} <small>dBFS</small></strong>
        </div>
        <div>
          <span>{locale.ui2.output.outputPeak}</span>
          <i><b style={{ width: `${Math.max(0, Math.min(100, meters.outputPeak * 100))}%` }} /></i>
          <strong>{meterText(meters.outputPeakDb)} <small>dBFS</small></strong>
        </div>
      </div>
    </ModuleCapsule>
  )
}
