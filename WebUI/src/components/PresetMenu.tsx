import * as Select from "@radix-ui/react-select"
import {
  Check,
  ChevronDown,
  ChevronUp,
  FolderOpen,
  Save,
} from "lucide-react"
import { useEffect, useMemo, useRef, useState } from "react"
import type { LocaleDictionary } from "../i18n"
import { stabilityTelemetry } from "../stability/StabilityTelemetry"
import type { LanguageName, PresetOption, ThemeName } from "../types"
import type { NativePresetActionResult } from "../bridge/superVoxNativeBridge"

const SAVE_COMMAND = "__save_user_preset__"
const OPEN_FOLDER_COMMAND = "__open_preset_folder__"

type PresetMenuProps = {
  value: string
  options: readonly PresetOption[]
  language: LanguageName
  locale: LocaleDictionary
  theme: ThemeName
  overlayRoot: HTMLElement | null
  active: boolean
  onPresetChange: (presetId: string) => Promise<boolean>
  onSavePreset: (name: string, allowOverwrite: boolean) => Promise<NativePresetActionResult>
  onOpenPresetFolder: () => Promise<NativePresetActionResult>
}

function presetCopy(preset: PresetOption, language: LanguageName) {
  return language === "cn"
    ? { name: preset.displayNameCn, description: preset.descriptionCn }
    : { name: preset.displayNameEn, description: preset.descriptionEn }
}

function PresetItem({
  preset,
  language,
}: {
  preset: PresetOption
  language: LanguageName
}) {
  const copy = presetCopy(preset, language)
  return (
    <Select.Item
      className="select-item preset-menu-item"
      value={preset.id}
      data-source={preset.source}
    >
      <Select.ItemText>
        <span className="preset-menu-item-copy">
          <strong>{copy.name}</strong>
          {copy.description && <small>{copy.description}</small>}
        </span>
      </Select.ItemText>
      <Select.ItemIndicator className="preset-menu-check">
        <Check size={17} strokeWidth={1.8} />
      </Select.ItemIndicator>
    </Select.Item>
  )
}

export function PresetMenu({
  value,
  options,
  language,
  locale,
  theme,
  overlayRoot,
  active,
  onPresetChange,
  onSavePreset,
  onOpenPresetFolder,
}: PresetMenuProps) {
  stabilityTelemetry.recordRender("PresetMenu")
  const dialogRef = useRef<HTMLDialogElement>(null)
  const inputRef = useRef<HTMLInputElement>(null)
  const [saveOpen, setSaveOpen] = useState(false)
  const [presetName, setPresetName] = useState("")
  const [saving, setSaving] = useState(false)
  const [saveError, setSaveError] = useState("")
  const [canOverwrite, setCanOverwrite] = useState(false)
  const [folderError, setFolderError] = useState("")
  const [open, setOpen] = useState(false)
  const [pendingPresetId, setPendingPresetId] = useState<string | null>(null)
  const lastValidPresetRef = useRef<PresetOption | null>(null)
  const selectedPreset = options.find((preset) => preset.id === value)
  if (selectedPreset) lastValidPresetRef.current = selectedPreset
  const stableSelectedPreset = selectedPreset ?? lastValidPresetRef.current
  const selectedCopy = stableSelectedPreset
    ? presetCopy(stableSelectedPreset, language)
    : { name: locale.top.preset, description: "" }
  const factoryPresets = useMemo(
    () => options.filter((preset) => preset.source === "factory"),
    [options],
  )
  const userPresets = useMemo(
    () => options.filter((preset) => preset.source === "user"),
    [options],
  )

  useEffect(() => {
    if (!active) setOpen(false)
  }, [active])

  useEffect(() => {
    const dialog = dialogRef.current
    if (!dialog) return
    if (saveOpen && !dialog.open) {
      dialog.showModal()
      window.setTimeout(() => inputRef.current?.focus(), 0)
    } else if (!saveOpen && dialog.open) {
      dialog.close()
    }
  }, [saveOpen])

  function openSaveDialog() {
    setPresetName("")
    setSaveError("")
    setCanOverwrite(false)
    setSaveOpen(true)
  }

  async function submitSave(allowOverwrite: boolean) {
    const safeName = presetName.trim()
    if (!safeName) {
      setSaveError(locale.presetMenu.errors.emptyName)
      return
    }

    setSaving(true)
    const result = await onSavePreset(safeName, allowOverwrite)
    setSaving(false)
    if (result.success) {
      setSaveOpen(false)
      return
    }

    setCanOverwrite(Boolean(result.canOverwrite))
    if (result.reason === "already_exists")
      setSaveError(locale.presetMenu.errors.alreadyExists)
    else if (result.reason === "empty_name")
      setSaveError(locale.presetMenu.errors.emptyName)
    else if (!result.supported)
      setSaveError(locale.presetMenu.errors.unavailable)
    else
      setSaveError(result.message || locale.presetMenu.errors.saveFailed)
  }

  async function choose(valueOrCommand: string) {
    setFolderError("")
    if (valueOrCommand === SAVE_COMMAND) {
      openSaveDialog()
      return
    }
    if (valueOrCommand === OPEN_FOLDER_COMMAND) {
      const result = await onOpenPresetFolder()
      if (!result.success)
        setFolderError(result.message || locale.presetMenu.errors.folderUnavailable)
      return
    }
    setPendingPresetId(valueOrCommand)
    try {
      await onPresetChange(valueOrCommand)
    }
    finally {
      setPendingPresetId((current) =>
        current === valueOrCommand ? null : current)
    }
  }

  return (
    <>
      <Select.Root
        value={stableSelectedPreset?.id ?? ""}
        open={active && open}
        onOpenChange={(nextOpen) => active && setOpen(nextOpen)}
        onValueChange={(nextValue) => void choose(nextValue)}
      >
        <Select.Trigger
          className="control-select control-select--plain preset-select-trigger"
          aria-label={locale.aria.preset}
          data-pending={pendingPresetId ? "true" : "false"}
        >
          <span className="control-copy">
            <span className="control-primary">{selectedCopy.name}</span>
            <span className="control-secondary">{selectedCopy.description}</span>
          </span>
          <Select.Icon className="control-chevron">
            <ChevronDown size={31} strokeWidth={1.55} />
          </Select.Icon>
        </Select.Trigger>
        <Select.Portal container={overlayRoot}>
          <Select.Content
            className="select-content select-content--preset"
            data-theme={theme}
            position="popper"
            side="bottom"
            sideOffset={9}
            collisionPadding={18}
          >
            <Select.ScrollUpButton className="preset-scroll-button">
              <ChevronUp size={18} />
            </Select.ScrollUpButton>
            <Select.Viewport className="select-viewport preset-select-viewport">
              <Select.Group className="preset-command-group">
                <Select.Item className="select-item preset-command-item" value={SAVE_COMMAND}>
                  <Save size={19} strokeWidth={1.55} />
                  <Select.ItemText>{locale.presetMenu.saveCurrent}</Select.ItemText>
                </Select.Item>
                <Select.Item className="select-item preset-command-item" value={OPEN_FOLDER_COMMAND}>
                  <FolderOpen size={19} strokeWidth={1.55} />
                  <Select.ItemText>{locale.presetMenu.openFolder}</Select.ItemText>
                </Select.Item>
              </Select.Group>
              <Select.Separator className="preset-menu-separator" />
              <Select.Group>
                <Select.Label className="preset-section-label">
                  {locale.presetMenu.factory}
                </Select.Label>
                {factoryPresets.map((preset) => (
                  <PresetItem preset={preset} language={language} key={preset.id} />
                ))}
              </Select.Group>
              <Select.Separator className="preset-menu-separator" />
              <Select.Group>
                <Select.Label className="preset-section-label">
                  {locale.presetMenu.user}
                </Select.Label>
                {userPresets.length > 0 ? (
                  userPresets.map((preset) => (
                    <PresetItem preset={preset} language={language} key={preset.id} />
                  ))
                ) : (
                  <div className="preset-empty-state">{locale.presetMenu.emptyUser}</div>
                )}
              </Select.Group>
              {folderError && (
                <div className="preset-command-error" role="status">
                  {folderError}
                </div>
              )}
            </Select.Viewport>
            <Select.ScrollDownButton className="preset-scroll-button">
              <ChevronDown size={18} />
            </Select.ScrollDownButton>
          </Select.Content>
        </Select.Portal>
      </Select.Root>

      <dialog
        ref={dialogRef}
        className="preset-save-dialog"
        data-theme={theme}
        aria-labelledby="preset-save-title"
        onCancel={() => setSaveOpen(false)}
        onClose={() => setSaveOpen(false)}
      >
        <form
          method="dialog"
          onSubmit={(event) => {
            event.preventDefault()
            void submitSave(false)
          }}
        >
          <div className="preset-dialog-kicker">{locale.presetMenu.user}</div>
          <h2 id="preset-save-title">{locale.presetMenu.saveDialog.title}</h2>
          <p>{locale.presetMenu.saveDialog.description}</p>
          <label htmlFor="preset-name">{locale.presetMenu.saveDialog.nameLabel}</label>
          <input
            ref={inputRef}
            id="preset-name"
            value={presetName}
            maxLength={80}
            autoComplete="off"
            placeholder={locale.presetMenu.saveDialog.placeholder}
            onChange={(event) => {
              setPresetName(event.target.value)
              setSaveError("")
              setCanOverwrite(false)
            }}
          />
          {saveError && <div className="preset-save-error" role="alert">{saveError}</div>}
          <div className="preset-dialog-actions">
            <button type="button" onClick={() => setSaveOpen(false)}>
              {locale.presetMenu.saveDialog.cancel}
            </button>
            {canOverwrite && (
              <button
                type="button"
                className="preset-dialog-primary"
                disabled={saving}
                onClick={() => void submitSave(true)}
              >
                {locale.presetMenu.saveDialog.replace}
              </button>
            )}
            {!canOverwrite && (
              <button type="submit" className="preset-dialog-primary" disabled={saving}>
                {saving
                  ? locale.presetMenu.saveDialog.saving
                  : locale.presetMenu.saveDialog.save}
              </button>
            )}
          </div>
        </form>
      </dialog>
    </>
  )
}
