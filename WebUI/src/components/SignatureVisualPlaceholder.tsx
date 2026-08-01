import { useEffect, useRef, useState } from "react"
import type { LocaleDictionary } from "../i18n"
import {
  GoMacroInteractionLayer,
  type GoMacroInteractionState,
} from "./GoMacroInteractionLayer"
import { SignatureScene } from "../visual-engine/SignatureScene/SignatureScene"
import type { WaveFlowTuning } from "../visual-engine/EnergyWave/WaveTypes"
import { useVisualState } from "../visual-engine/Theme/ThemeProvider"
import type { TextureDebugMode } from "../visual-engine/types"
import { goAmountStore } from "../state/GoAmountStore"

function formatGoPercent(value: number) {
  const percentValue = Math.round(Math.max(0, Math.min(1, value)) * 1000) / 10
  return Number.isInteger(percentValue)
    ? percentValue.toFixed(0)
    : percentValue.toFixed(1)
}

export function SignatureVisualPlaceholder({
  interfaceMode = "ui1",
  waveFlowTuning,
  textureDebugMode,
  crossSectionVisible,
  locale,
  defaultGoAmount,
  onGoAmountChange,
  onInteractionStateChange,
  onVisualEnvelopeChange,
  onGoGestureStart,
  onGoGestureEnd,
}: {
  interfaceMode?: "ui1" | "ui2"
  waveFlowTuning: WaveFlowTuning
  textureDebugMode: TextureDebugMode
  crossSectionVisible: boolean
  locale: LocaleDictionary
  defaultGoAmount: number
  onGoAmountChange: (value: number) => void
  onInteractionStateChange?: (state: GoMacroInteractionState) => void
  onVisualEnvelopeChange?: (audioLevel: number, audioPeak: number) => void
  onGoGestureStart?: () => void
  onGoGestureEnd?: () => void
}) {
  const state = useVisualState()
  const [interactionState, setInteractionState] =
    useState<GoMacroInteractionState>("idle")
  const percentRef = useRef<HTMLDivElement>(null)
  useEffect(() => {
    goAmountStore.set(state.goAmount)
  }, [state.goAmount])
  useEffect(() => {
    const updatePercent = (value: number) => {
      if (percentRef.current)
        percentRef.current.textContent = `${formatGoPercent(value)}%`
    }
    updatePercent(goAmountStore.getSnapshot())
    return goAmountStore.subscribe(updatePercent)
  }, [])
  const normalizedGo = Math.max(0, Math.min(1, state.goAmount))
  const percent = formatGoPercent(normalizedGo)
  const interactionAmount =
    interfaceMode === "ui1"
      ? interactionState === "active" ? 1 : interactionState === "hover" ? 0.55 : 0
      : 0

  return (
    <section
      className="signature-zone"
      aria-label={interfaceMode === "ui1" ? locale.signature.ariaLabel : undefined}
      aria-hidden={interfaceMode === "ui2" ? true : undefined}
      data-go-interaction-state={interactionState}
      data-interface-mode={interfaceMode}
    >
      <SignatureScene
        waveFlowTuning={waveFlowTuning}
        textureDebugMode={textureDebugMode}
        interactionAmount={interactionAmount}
        goAmount={normalizedGo}
        goAmountSource={goAmountStore}
        onVisualEnvelopeChange={onVisualEnvelopeChange}
      />
      {interfaceMode === "ui1" && crossSectionVisible && (
        <aside className="crystal-cross-section" data-crystal-cross-section="true">
          <span>{locale.signature.crossSectionTitle}</span>
          <svg
            viewBox="0 0 420 154"
            role="img"
            aria-label={locale.signature.crossSectionAria}
          >
            <line x1="24" y1="126" x2="396" y2="126" className="cross-section-axis" />
            <path
              d="M24 126 C102 126 136 116 166 86 C187 65 194 42 210 42 C226 42 233 65 254 86 C284 116 318 126 396 126"
              className="cross-section-halo"
            />
            <path
              d="M24 126 C168 126 191 124 204 58 C207 41 208 20 210 10 C212 20 213 41 216 58 C229 124 252 126 396 126"
              className="cross-section-core"
            />
            <text x="210" y="148" textAnchor="middle">
              {locale.signature.crossSectionCaption}
            </text>
          </svg>
        </aside>
      )}
      <div
        className="signature-ui1-controls"
        data-page-active={interfaceMode === "ui1" ? "true" : "false"}
        aria-hidden={interfaceMode !== "ui1"}
        inert={interfaceMode !== "ui1"}
      >
          <GoMacroInteractionLayer
            value={normalizedGo}
            valueSource={goAmountStore}
            defaultValue={defaultGoAmount}
            label={locale.signature.subtitle}
            onValueChange={onGoAmountChange}
            onGestureStart={onGoGestureStart}
            onGestureEnd={onGoGestureEnd}
            onInteractionStateChange={(nextState) => {
              setInteractionState(nextState)
              onInteractionStateChange?.(nextState)
            }}
          />
          <div className="signature-copy">
            <div className="signature-title">{locale.signature.title}</div>
            <div className="signature-subtitle">{locale.signature.subtitle}</div>
            <div ref={percentRef} className="signature-value">{percent}%</div>
          </div>
      </div>
    </section>
  )
}
