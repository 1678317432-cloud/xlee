import * as Select from "@radix-ui/react-select"
import * as ToggleGroup from "@radix-ui/react-toggle-group"
import { ChevronDown, ChevronRight } from "lucide-react"
import { motion } from "motion/react"
import { useEffect, useRef, useState } from "react"
import type { LocaleDictionary } from "../i18n"
import type {
  LanguageName,
  ModeName,
  PresetOption,
  ProcessingModeName,
  Stage1State,
  ThemeName,
} from "../types"
import type { NativePresetActionResult } from "../bridge/superVoxNativeBridge"
import { GlassPanel } from "../visual-engine/Glass/GlassPanel"
import { PresetMenu } from "./PresetMenu"
import { stabilityTelemetry } from "../stability/StabilityTelemetry"

type TopControlStripProps = {
  state: Stage1State
  theme: ThemeName
  locale: LocaleDictionary
  selectedPresetId: string
  presetOptions: readonly PresetOption[]
  processingMode: ProcessingModeName
  overlayRoot: HTMLElement | null
  active: boolean
  onModeChange: (value: ModeName) => Promise<boolean>
  onPresetChange: (presetId: string) => Promise<boolean>
  onSavePreset: (name: string, allowOverwrite: boolean) => Promise<NativePresetActionResult>
  onOpenPresetFolder: () => Promise<NativePresetActionResult>
  onProcessingModeChange: (value: ProcessingModeName) => void
  onLanguageChange: (value: LanguageName) => void
  onNavigateNext: () => void
}

type ControlSelectProps = {
  value: string
  options: Array<{ value: string; primary: string; secondary: string }>
  onChange: (value: string) => Promise<boolean>
  variant?: "plain" | "selected"
  label: string
  theme: ThemeName
  selectedSecondary?: string
  contentClassName?: string
  overlayRoot: HTMLElement | null
  active: boolean
}

function ControlSelect({
  value,
  options,
  onChange,
  variant = "plain",
  label,
  theme,
  selectedSecondary,
  contentClassName = "",
  overlayRoot,
  active,
}: ControlSelectProps) {
  const [open, setOpen] = useState(false)
  const [pending, setPending] = useState(false)
  const lastValidRef = useRef<(typeof options)[number] | null>(null)
  const selected = options.find((option) => option.value === value)
  if (selected) lastValidRef.current = selected
  const selectedCopy =
    selected ?? lastValidRef.current ?? { value: "", primary: label, secondary: "" }

  useEffect(() => {
    if (!active) setOpen(false)
  }, [active])

  async function changeValue(nextValue: string) {
    setPending(true)
    try {
      await onChange(nextValue)
    }
    finally {
      setPending(false)
    }
  }

  return (
    <Select.Root
      value={selectedCopy.value}
      open={active && open}
      onOpenChange={(nextOpen) => active && setOpen(nextOpen)}
      onValueChange={(nextValue) => void changeValue(nextValue)}
    >
      <Select.Trigger
        className={`control-select control-select--${variant}`}
        data-variant={variant}
        data-pending={pending ? "true" : "false"}
        aria-label={label}
      >
        <span className="control-copy">
          <span className="control-primary">{selectedCopy.primary}</span>
          <span className="control-secondary">
            {selectedSecondary ?? selectedCopy.secondary}
          </span>
        </span>
        {variant === "plain" && (
          <Select.Icon className="control-chevron">
            <ChevronDown size={31} strokeWidth={1.55} />
          </Select.Icon>
        )}
      </Select.Trigger>
      <Select.Portal container={overlayRoot}>
        <Select.Content
          className={`select-content ${contentClassName}`.trim()}
          data-theme={theme}
          position="popper"
          side="bottom"
          sideOffset={9}
          collisionPadding={18}
        >
          <Select.Viewport className="select-viewport">
            {options.map((option) => (
              <Select.Item className="select-item" value={option.value} key={option.value}>
                <Select.ItemText>
                  <span>{option.primary}</span>
                  {option.secondary && <small>{option.secondary}</small>}
                </Select.ItemText>
              </Select.Item>
            ))}
          </Select.Viewport>
        </Select.Content>
      </Select.Portal>
    </Select.Root>
  )
}

function ProcessingModeButton({
  value,
  locale,
  onChange,
}: {
  value: ProcessingModeName
  locale: LocaleDictionary
  onChange: (value: ProcessingModeName) => void
}) {
  const copy = value === "low-latency"
    ? locale.top.processingMode.lowLatency
    : locale.top.processingMode.aiEnhance
  const nextValue = value === "ai-enhance" ? "low-latency" : "ai-enhance"

  return (
    <button
      type="button"
      className="control-select control-select--selected processing-mode-button"
      data-processing-mode={value}
      aria-label={copy.primary}
      onClick={() => onChange(nextValue)}
    >
      <motion.span
        key={value}
        className="control-copy"
        initial={{ opacity: 0.42, y: 3 }}
        animate={{ opacity: 1, y: 0 }}
        transition={{ duration: 0.18, ease: [0.22, 1, 0.36, 1] }}
      >
        <span className="control-primary">{copy.primary}</span>
        <span className="control-secondary">{copy.secondary}</span>
      </motion.span>
    </button>
  )
}

export function TopControlStrip({
  state,
  theme,
  locale,
  selectedPresetId,
  presetOptions,
  processingMode,
  onModeChange,
  onPresetChange,
  onSavePreset,
  onOpenPresetFolder,
  onProcessingModeChange,
  onLanguageChange,
  onNavigateNext,
  overlayRoot,
  active,
}: TopControlStripProps) {
  stabilityTelemetry.recordRender("TopControlStrip")
  const modeOptions = [
    { value: "streamer", ...locale.top.mode.streamer },
    { value: "music", ...locale.top.mode.music },
  ]
  return (
    <GlassPanel
      className="top-control-strip"
      beam
      beamOptions={{
        size: 136,
        duration: 10.5,
        delay: 2.7,
        initialOffset: 21,
        borderWidth: 1.98,
      }}
    >
      <div className="top-control-cell top-control-cell--mode">
        <ControlSelect
          value={state.mode}
          options={modeOptions}
          onChange={(value) => onModeChange(value as ModeName)}
          label={locale.aria.mode}
          theme={theme}
          overlayRoot={overlayRoot}
          active={active}
        />
      </div>
      <div className="top-control-cell top-control-cell--preset">
        <PresetMenu
          value={selectedPresetId}
          options={presetOptions}
          language={state.language}
          locale={locale}
          theme={theme}
          overlayRoot={overlayRoot}
          active={active}
          onPresetChange={onPresetChange}
          onSavePreset={onSavePreset}
          onOpenPresetFolder={onOpenPresetFolder}
        />
      </div>
      <div className="top-control-cell top-control-cell--latency">
        <ProcessingModeButton
          value={processingMode}
          locale={locale}
          onChange={onProcessingModeChange}
        />
      </div>
      <div className="top-control-cell top-control-cell--language">
        <ToggleGroup.Root
          type="single"
          value={state.language}
          onValueChange={(value) => value && onLanguageChange(value as LanguageName)}
          className="language-toggle"
          data-value={state.language}
          aria-label={locale.aria.language}
        >
          <ToggleGroup.Item value="cn" className="language-option">
            {locale.top.language.cn}
          </ToggleGroup.Item>
          <ToggleGroup.Item value="en" className="language-option">
            {locale.top.language.en}
          </ToggleGroup.Item>
        </ToggleGroup.Root>
      </div>
      <div className="top-control-cell top-control-cell--next">
        <motion.button
          type="button"
          className="next-button"
          aria-label={locale.aria.next}
          onClick={onNavigateNext}
          whileHover={{ x: 3 }}
          whileTap={{ scale: 0.96 }}
        >
          <ChevronRight size={42} strokeWidth={1.45} />
        </motion.button>
      </div>
    </GlassPanel>
  )
}
