import * as Select from "@radix-ui/react-select"
import * as ToggleGroup from "@radix-ui/react-toggle-group"
import { ChevronDown, ChevronRight } from "lucide-react"
import { motion } from "motion/react"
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

type TopControlStripProps = {
  state: Stage1State
  theme: ThemeName
  locale: LocaleDictionary
  selectedPresetId: string
  presetOptions: readonly PresetOption[]
  processingMode: ProcessingModeName
  onModeChange: (value: ModeName) => void
  onPresetChange: (presetId: string) => void
  onSavePreset: (name: string, allowOverwrite: boolean) => Promise<NativePresetActionResult>
  onOpenPresetFolder: () => Promise<NativePresetActionResult>
  onProcessingModeChange: (value: ProcessingModeName) => void
  onLanguageChange: (value: LanguageName) => void
  onNavigateNext: () => void
}

type ControlSelectProps = {
  value: string
  options: Array<{ value: string; primary: string; secondary: string }>
  onChange: (value: string) => void
  variant?: "plain" | "selected"
  label: string
  theme: ThemeName
  selectedSecondary?: string
  contentClassName?: string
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
}: ControlSelectProps) {
  const selected = options.find((option) => option.value === value) ?? options[0]
  const selectedCopy = selected ?? { value: "", primary: label, secondary: "" }

  return (
    <Select.Root value={selected?.value ?? ""} onValueChange={onChange}>
      <Select.Trigger
        className={`control-select control-select--${variant}`}
        data-variant={variant}
        aria-label={label}
      >
        <motion.span
          key={`${selectedCopy.value}-${selectedCopy.primary}`}
          className="control-copy"
          initial={{ opacity: 0.5, y: 3 }}
          animate={{ opacity: 1, y: 0 }}
          transition={{ duration: 0.18, ease: [0.22, 1, 0.36, 1] }}
        >
          <span className="control-primary">{selectedCopy.primary}</span>
          <span className="control-secondary">
            {selectedSecondary ?? selectedCopy.secondary}
          </span>
        </motion.span>
        {variant === "plain" && (
          <Select.Icon className="control-chevron">
            <ChevronDown size={31} strokeWidth={1.55} />
          </Select.Icon>
        )}
      </Select.Trigger>
      <Select.Portal>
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
}: TopControlStripProps) {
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
        />
      </div>
      <div className="top-control-cell top-control-cell--preset">
        <PresetMenu
          value={selectedPresetId}
          options={presetOptions}
          language={state.language}
          locale={locale}
          theme={theme}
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
