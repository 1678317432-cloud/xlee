import * as Slider from "@radix-ui/react-slider"
import * as Switch from "@radix-ui/react-switch"
import {
  ArrowLeftRight,
  ChevronDown,
  ExternalLink,
  Volume2,
  VolumeX,
} from "lucide-react"
import { createPortal } from "react-dom"
import { useEffect, useRef, useState } from "react"
import type {
  KeyboardEvent as ReactKeyboardEvent,
  PointerEvent as ReactPointerEvent,
} from "react"
import {
  superVoxNativeBridge,
  type NativeMeterState,
} from "../bridge/superVoxNativeBridge"
import type { LocaleDictionary } from "../i18n"
import { diagnosticFeatures } from "../stability/DiagnosticFeatureSet"
import type { EditionName, Stage1State } from "../types"
import { BorderBeam } from "../visual-engine/BorderBeam/BorderBeam"
import {
  GLOW_KNOB_VISUAL_ROTATION_OFFSET_DEG,
  GlowKnobSurface,
  glowKnobGeometry,
} from "../visual-engine/Controls/GlowKnob"
import { GlassPanel } from "../visual-engine/Glass/GlassPanel"
import { getHostViewportState } from "../layout/HostViewportState"
import {
  sharedMotionClock,
  VisualFramePhase,
} from "../visual-engine/Motion/MotionClock"

type FooterConsoleProps = {
  state: Stage1State
  defaultSpaceValue: number
  locale: LocaleDictionary
  learnMoreUnavailable: boolean
  productLearnMoreUrl: string
  overlayRoot: HTMLElement | null
  active: boolean
  onInputChange: (value: number) => void
  onOutputChange: (value: number) => void
  onMutedChange: (value: boolean) => void
  onSpaceChange: (value: number) => void
  onInputGestureStart?: () => void
  onInputGestureEnd?: () => void
  onOutputGestureStart?: () => void
  onOutputGestureEnd?: () => void
  onMuteGestureStart?: () => void
  onMuteGestureEnd?: () => void
  onSpaceGestureStart?: () => void
  onSpaceGestureEnd?: () => void
  onSpaceInteractionChange?: (state: "idle" | "hover" | "active") => void
  onLearnMore: () => void
}

type LocalizedCopy = {
  primary: string
  secondary: string
}

function LocalizedTitle({ copy }: { copy: LocalizedCopy }) {
  return (
    <span className="localized-title" key={copy.primary}>
      <span>{copy.primary}</span>
      {copy.secondary && <small>/ {copy.secondary}</small>}
    </span>
  )
}

function LevelModule({
  copy,
  ariaLabel,
  meterLabel,
  meterSource,
  value,
  onChange,
  onGestureStart,
  onGestureEnd,
}: {
  copy: LocalizedCopy
  ariaLabel: string
  meterLabel: string
  meterSource: "input" | "output"
  value: number
  onChange: (value: number) => void
  onGestureStart?: () => void
  onGestureEnd?: () => void
}) {
  const [isDragging, setIsDragging] = useState(false)
  const gestureActiveRef = useRef(false)

  function beginGesture() {
    if (gestureActiveRef.current) return
    gestureActiveRef.current = true
    onGestureStart?.()
  }

  function endGesture() {
    if (!gestureActiveRef.current) return
    gestureActiveRef.current = false
    onGestureEnd?.()
  }

  return (
    <section className="footer-module level-module">
      <div className="footer-icon footer-icon--large">
        <ArrowLeftRight size={44} strokeWidth={1.35} />
      </div>
      <div className="level-content">
        <div className="module-title">
          <LocalizedTitle copy={copy} />
          <LiveMiniDbfsBadge source={meterSource} label={meterLabel} />
        </div>
        <Slider.Root
          className="level-slider"
          data-dragging={isDragging ? "true" : "false"}
          min={0}
          max={100}
          step={1}
          value={[value]}
          onValueChange={([next]) => onChange(next)}
          onValueCommit={() => {
            setIsDragging(false)
            endGesture()
          }}
          onPointerDown={() => {
            beginGesture()
            setIsDragging(true)
          }}
          onPointerUp={() => {
            setIsDragging(false)
            endGesture()
          }}
          onPointerCancel={() => {
            setIsDragging(false)
            endGesture()
          }}
          onKeyDown={(event) => {
            if (event.key.startsWith("Arrow") || event.key === "Home" || event.key === "End")
              beginGesture()
          }}
          onKeyUp={(event) => {
            if (event.key.startsWith("Arrow") || event.key === "Home" || event.key === "End")
              endGesture()
          }}
          onBlur={endGesture}
          aria-label={ariaLabel}
        >
          <Slider.Track className="level-track">
            <Slider.Range className="level-range" />
          </Slider.Track>
          <Slider.Thumb className="level-thumb" aria-label={ariaLabel} />
        </Slider.Root>
        <div className="sr-only">{value}%</div>
      </div>
    </section>
  )
}

const METER_FLOOR_DB = -90
const METER_CLIP_THRESHOLD_DB = -1
const METER_CLIP_HOLD_MS = 900
const METER_ATTACK_SECONDS = 0.035
const METER_RELEASE_SECONDS = 0.32

function LiveMiniDbfsBadge({
  source,
  label,
}: {
  source: "input" | "output"
  label: string
}) {
  const [peakDb, setPeakDb] = useState(METER_FLOOR_DB)

  useEffect(() => {
    const applyMeters = (meters: NativeMeterState) => {
      setPeakDb(source === "input" ? meters.inputPeakDb : meters.outputPeakDb)
    }
    const unsubscribe = diagnosticFeatures.metersEnabled
      && superVoxNativeBridge.isAvailable
      ? superVoxNativeBridge.subscribeMeters(applyMeters)
      : () => undefined
    const handleMeterDemo = (event: Event) => {
      const detail = (event as CustomEvent<Partial<NativeMeterState>>).detail
      const next = source === "input" ? detail.inputPeakDb : detail.outputPeakDb
      if (typeof next === "number") setPeakDb(next)
    }
    if (import.meta.env.DEV)
      window.addEventListener("supervox-meter-demo", handleMeterDemo)
    return () => {
      unsubscribe()
      if (import.meta.env.DEV)
        window.removeEventListener("supervox-meter-demo", handleMeterDemo)
    }
  }, [source])

  return <MiniDbfsBadge value={peakDb} label={label} />
}

function MiniDbfsBadge({ value, label }: { value: number; label: string }) {
  const targetRef = useRef(METER_FLOOR_DB)
  const displayRef = useRef(METER_FLOOR_DB)
  const frameRef = useRef<(() => void) | null>(null)
  const lastFrameRef = useRef(0)
  const clipUntilRef = useRef(0)
  const [displayDb, setDisplayDb] = useState(METER_FLOOR_DB)
  const [clipHeld, setClipHeld] = useState(false)

  useEffect(() => {
    const target = Number.isFinite(value)
      ? Math.max(METER_FLOOR_DB, Math.min(12, value))
      : METER_FLOOR_DB
    targetRef.current = target
    if (target >= METER_CLIP_THRESHOLD_DB)
      clipUntilRef.current = performance.now() + METER_CLIP_HOLD_MS

    if (frameRef.current !== null) return

    const updateDisplay = (now: number) => {
      const previousTime = lastFrameRef.current || now
      const deltaSeconds = Math.min(0.05, Math.max(0, (now - previousTime) / 1000))
      lastFrameRef.current = now
      const current = displayRef.current
      const nextTarget = targetRef.current
      const timeConstant = nextTarget > current
        ? METER_ATTACK_SECONDS
        : METER_RELEASE_SECONDS
      const alpha = 1 - Math.exp(-deltaSeconds / timeConstant)
      const next = current + (nextTarget - current) * alpha
      const held = now < clipUntilRef.current

      displayRef.current = Math.abs(nextTarget - next) < 0.025 ? nextTarget : next
      setDisplayDb((previous) =>
        Math.abs(previous - displayRef.current) >= 0.05 ? displayRef.current : previous)
      setClipHeld((previous) => previous === held ? previous : held)

      const settled = Math.abs(nextTarget - displayRef.current) < 0.025
      if (settled && !held) {
        frameRef.current?.()
        frameRef.current = null
        lastFrameRef.current = 0
      }
    }

    frameRef.current = sharedMotionClock.subscribe(
      updateDisplay,
      VisualFramePhase.Css,
    )
  }, [value])

  useEffect(() => {
    return () => {
      if (frameRef.current !== null) {
        frameRef.current()
        frameRef.current = null
      }
      lastFrameRef.current = 0
    }
  }, [])

  const level = clipHeld || displayDb >= METER_CLIP_THRESHOLD_DB
    ? "overload"
    : displayDb >= -6
      ? "hot"
      : displayDb >= -12
        ? "active"
        : "safe"
  const display = clipHeld
    ? "CLIP"
    : displayDb <= -89.5
      ? "−∞"
      : `${displayDb > 0 ? "+" : ""}${displayDb.toFixed(1)}`

  return (
    <output
      className="dbfs-badge"
      data-meter-level={level}
      aria-label={`${label}: ${display}${display === "CLIP" ? "" : " dBFS"}`}
      title={`${display}${display === "CLIP" ? "" : " dBFS"}`}
    >
      <strong>{display}</strong>
      {display !== "CLIP" && <small>dBFS</small>}
    </output>
  )
}

const SPACE_DRAG_RANGE_PX = 320
const SPACE_DRAG_THRESHOLD_PX = 4
const SPACE_DISPLAY_TIME_CONSTANT_SECONDS = 0.085

type SpaceDragState = {
  pointerId: number
  startY: number
  startValue: number
  renderedScale: number
  dragging: boolean
}

function clampSpaceValue(value: number) {
  return Math.round(Math.max(0, Math.min(1, value)) * 1000) / 1000
}

function SpaceKnob({
  value,
  defaultValue,
  ariaLabel,
  resetTitle,
  onChange,
  onGestureStart,
  onGestureEnd,
  onInteractionChange,
}: {
  value: number
  defaultValue: number
  ariaLabel: string
  resetTitle: string
  onChange: (value: number) => void
  onGestureStart?: () => void
  onGestureEnd?: () => void
  onInteractionChange?: (state: "idle" | "hover" | "active") => void
}) {
  const knobRef = useRef<HTMLButtonElement>(null)
  const dragRef = useRef<SpaceDragState | null>(null)
  const valueRef = useRef(value)
  const onChangeRef = useRef(onChange)
  const displayFrameRef = useRef<(() => void) | null>(null)
  const displayValueRef = useRef(clampSpaceValue(value))
  const lastDisplayFrameRef = useRef(0)
  const shiftHeldRef = useRef(false)
  const gestureActiveRef = useRef(false)
  const wheelGestureTimerRef = useRef<number | null>(null)
  const [isDragging, setIsDragging] = useState(false)
  const [displaySpaceValue, setDisplaySpaceValue] = useState(displayValueRef.current)
  const targetSpaceValue = clampSpaceValue(value)
  const visualSpaceValue = isDragging ? targetSpaceValue : displaySpaceValue
  const percent = Math.round(targetSpaceValue * 100)
  const { baseAngle, displayAngle } = glowKnobGeometry(visualSpaceValue)
  valueRef.current = targetSpaceValue
  onChangeRef.current = onChange

  function beginGesture() {
    if (gestureActiveRef.current) return
    gestureActiveRef.current = true
    onGestureStart?.()
  }

  function endGesture() {
    if (!gestureActiveRef.current) return
    gestureActiveRef.current = false
    onGestureEnd?.()
  }

  function scheduleWheelGestureEnd() {
    cancelWheelGestureEnd()
    wheelGestureTimerRef.current = window.setTimeout(() => {
      wheelGestureTimerRef.current = null
      onInteractionChange?.(
        knobRef.current?.matches(":hover") ? "hover" : "idle",
      )
      endGesture()
    }, 220)
  }

  function cancelWheelGestureEnd() {
    if (wheelGestureTimerRef.current === null) return
    window.clearTimeout(wheelGestureTimerRef.current)
    wheelGestureTimerRef.current = null
  }

  function sendInteractiveValue(value: number) {
    const next = clampSpaceValue(value)
    displayValueRef.current = next
    setDisplaySpaceValue(next)
    onChangeRef.current(next)
  }

  useEffect(() => {
    function settleDisplayValue(now: number) {
      const previousTime = lastDisplayFrameRef.current || now
      const deltaSeconds = Math.min(0.05, Math.max(0, (now - previousTime) / 1000))
      lastDisplayFrameRef.current = now
      const target = valueRef.current
      const current = displayValueRef.current
      const alpha = 1 - Math.exp(-deltaSeconds / SPACE_DISPLAY_TIME_CONSTANT_SECONDS)
      const next = current + (target - current) * alpha

      if (Math.abs(target - next) <= 0.0005) {
        displayValueRef.current = target
        setDisplaySpaceValue(target)
        displayFrameRef.current?.()
        displayFrameRef.current = null
        lastDisplayFrameRef.current = 0
        return
      }

      displayValueRef.current = next
      setDisplaySpaceValue(next)
    }

    if (Math.abs(valueRef.current - displayValueRef.current) > 0.0005
        && displayFrameRef.current === null) {
      displayFrameRef.current = sharedMotionClock.subscribe(
        settleDisplayValue,
        VisualFramePhase.Css,
      )
    }

    return () => {
      displayFrameRef.current?.()
      displayFrameRef.current = null
      lastDisplayFrameRef.current = 0
    }
  }, [targetSpaceValue])

  useEffect(() => {
    const knob = knobRef.current
    if (!knob) return

    const handleWheel = (event: WheelEvent) => {
      if (!knob.matches(":hover") && document.activeElement !== knob) return
      const delta =
        Math.abs(event.deltaY) >= Math.abs(event.deltaX) ? event.deltaY : event.deltaX
      if (delta === 0) return

      event.preventDefault()
      beginGesture()
      onInteractionChange?.("active")
      const step = event.altKey
        ? 0.0008
        : event.shiftKey || shiftHeldRef.current
          ? 0.001
          : 0.01
      sendInteractiveValue(valueRef.current - Math.sign(delta) * step)
      scheduleWheelGestureEnd()
    }
    const handleWindowKeyDown = (event: globalThis.KeyboardEvent) => {
      if (event.key === "Shift") shiftHeldRef.current = true
    }
    const handleWindowKeyUp = (event: globalThis.KeyboardEvent) => {
      if (event.key === "Shift") shiftHeldRef.current = false
    }
    const handleWindowBlur = () => {
      shiftHeldRef.current = false
      cancelWheelGestureEnd()
      clearPointerDrag(knob)
      knob.blur()
      onInteractionChange?.("idle")
      endGesture()
    }

    knob.addEventListener("wheel", handleWheel, { passive: false })
    window.addEventListener("keydown", handleWindowKeyDown)
    window.addEventListener("keyup", handleWindowKeyUp)
    window.addEventListener("blur", handleWindowBlur)
    return () => {
      knob.removeEventListener("wheel", handleWheel)
      window.removeEventListener("keydown", handleWindowKeyDown)
      window.removeEventListener("keyup", handleWindowKeyUp)
      window.removeEventListener("blur", handleWindowBlur)
      displayFrameRef.current?.()
      displayFrameRef.current = null
      cancelWheelGestureEnd()
      clearPointerDrag(knob, false)
      endGesture()
    }
  }, [])

  function start(event: ReactPointerEvent<HTMLButtonElement>) {
    if (event.pointerType === "mouse" && event.button !== 0) return

    event.preventDefault()
    cancelWheelGestureEnd()
    event.currentTarget.blur()
    event.currentTarget.setPointerCapture(event.pointerId)
    beginGesture()
    onInteractionChange?.("active")
    const bounds = event.currentTarget.getBoundingClientRect()
    const renderedScale = Math.max(0.01, bounds.height / event.currentTarget.offsetHeight)
    dragRef.current = {
      pointerId: event.pointerId,
      startY: event.clientY,
      startValue: valueRef.current,
      renderedScale,
      dragging: false,
    }
  }

  function move(event: ReactPointerEvent<HTMLButtonElement>) {
    const drag = dragRef.current
    if (!drag || drag.pointerId !== event.pointerId) return

    event.preventDefault()
    const deltaY = drag.startY - event.clientY
    if (!drag.dragging
        && Math.abs(deltaY) < SPACE_DRAG_THRESHOLD_PX * drag.renderedScale) {
      return
    }

    if (!drag.dragging) {
      drag.dragging = true
      setIsDragging(true)
    }

    const sensitivity = event.altKey ? 0.08 : event.shiftKey ? 0.2 : 1
    const dragRange = SPACE_DRAG_RANGE_PX * drag.renderedScale
    sendInteractiveValue(drag.startValue + (deltaY / dragRange) * sensitivity)
  }

  function clearPointerDrag(target: HTMLButtonElement, updateState = true) {
    const drag = dragRef.current
    dragRef.current = null
    if (updateState) setIsDragging(false)
    if (drag && target.hasPointerCapture(drag.pointerId))
      target.releasePointerCapture(drag.pointerId)
  }

  function end(event: ReactPointerEvent<HTMLButtonElement>) {
    const drag = dragRef.current
    if (!drag || drag.pointerId !== event.pointerId) return

    clearPointerDrag(event.currentTarget)
    onInteractionChange?.(
      event.currentTarget.matches(":hover") ? "hover" : "idle",
    )
    endGesture()
    event.currentTarget.blur()
  }

  function changeFromKeyboard(event: ReactKeyboardEvent<HTMLButtonElement>) {
    if (event.key === "Shift") {
      shiftHeldRef.current = true
      return
    }
    const step = event.altKey ? 0.0005 : event.shiftKey ? 0.001 : 0.01
    let next = targetSpaceValue

    switch (event.key) {
      case "ArrowUp":
      case "ArrowRight":
        next += step
        break
      case "ArrowDown":
      case "ArrowLeft":
        next -= step
        break
      case "PageUp":
        next += 0.1
        break
      case "PageDown":
        next -= 0.1
        break
      case "Home":
        next = 0
        break
      case "End":
        next = 1
        break
      default:
        return
    }

    event.preventDefault()
    cancelWheelGestureEnd()
    beginGesture()
    onInteractionChange?.("active")
    sendInteractiveValue(next)
  }

  return (
    <button
      ref={knobRef}
      type="button"
      role="slider"
      className="space-knob glow-knob-control glow-knob-control--no-full-ring"
      data-dragging={isDragging ? "true" : "false"}
      data-space-value={targetSpaceValue.toFixed(3)}
      data-space-target-value={targetSpaceValue.toFixed(3)}
      data-space-display-value={visualSpaceValue.toFixed(4)}
      data-space-base-angle={baseAngle.toFixed(3)}
      data-space-display-angle={displayAngle.toFixed(3)}
      data-space-visual-offset={GLOW_KNOB_VISUAL_ROTATION_OFFSET_DEG}
      aria-label={ariaLabel}
      aria-valuemin={0}
      aria-valuemax={100}
      aria-valuenow={percent}
      aria-valuetext={`${percent}%`}
      onPointerDown={start}
      onPointerMove={move}
      onPointerUp={end}
      onPointerCancel={end}
      onLostPointerCapture={end}
      onPointerEnter={() => {
        if (!isDragging) onInteractionChange?.("hover")
      }}
      onPointerLeave={() => {
        if (!isDragging) onInteractionChange?.("idle")
      }}
      onKeyDown={changeFromKeyboard}
      onKeyUp={(event) => {
        if (event.key === "Shift") shiftHeldRef.current = false
        if (event.key.startsWith("Arrow")
            || event.key === "Home"
            || event.key === "End"
            || event.key === "PageUp"
            || event.key === "PageDown")
          endGesture()
        onInteractionChange?.("hover")
      }}
      onBlur={(event) => {
        shiftHeldRef.current = false
        cancelWheelGestureEnd()
        clearPointerDrag(event.currentTarget)
        onInteractionChange?.("idle")
        endGesture()
      }}
      onDoubleClick={(event) => {
        event.preventDefault()
        beginGesture()
        sendInteractiveValue(defaultValue)
        endGesture()
      }}
      title={resetTitle}
    >
      <GlowKnobSurface value={visualSpaceValue} />
    </button>
  )
}

function EditionModule({
  edition,
  locale,
  learnMoreUnavailable,
  productLearnMoreUrl,
  overlayRoot,
  active,
  onLearnMore,
}: {
  edition: EditionName
  locale: LocaleDictionary
  learnMoreUnavailable: boolean
  productLearnMoreUrl: string
  overlayRoot: HTMLElement | null
  active: boolean
  onLearnMore: () => void
}) {
  const rootRef = useRef<HTMLElement>(null)
  const triggerRef = useRef<HTMLButtonElement>(null)
  const popoverRef = useRef<HTMLDivElement>(null)
  const [open, setOpen] = useState(false)
  const [popoverPosition, setPopoverPosition] = useState({ left: 0, top: 0 })

  function updatePopoverPosition() {
    const trigger = triggerRef.current
    if (!trigger || !overlayRoot) return
    const triggerBounds = trigger.getBoundingClientRect()
    const overlayBounds = overlayRoot.getBoundingClientRect()
    const scale = Math.max(0.0001, getHostViewportState().scale)
    const width = 320
    const estimatedHeight = 208
    const gap = 14
    const left = Math.max(
      18,
      Math.min(
        1920 - width - 18,
        (triggerBounds.right - overlayBounds.left) / scale - width,
      ),
    )
    const top = Math.max(
      18,
      (triggerBounds.top - overlayBounds.top) / scale - estimatedHeight - gap,
    )
    setPopoverPosition({ left, top })
  }

  useEffect(() => {
    if (!open) return

    function onPointerDown(event: PointerEvent) {
      const target = event.target as Node
      if (
        !rootRef.current?.contains(target)
        && !popoverRef.current?.contains(target)
      )
        setOpen(false)
    }

    function onKeyDown(event: KeyboardEvent) {
      if (event.key !== "Escape") return
      setOpen(false)
      triggerRef.current?.focus()
    }

    document.addEventListener("pointerdown", onPointerDown)
    document.addEventListener("keydown", onKeyDown)
    return () => {
      document.removeEventListener("pointerdown", onPointerDown)
      document.removeEventListener("keydown", onKeyDown)
    }
  }, [open])

  useEffect(() => {
    if (!active) setOpen(false)
  }, [active])

  return (
    <section ref={rootRef} className="footer-module edition-module">
      <button
        ref={triggerRef}
        type="button"
        className="edition-trigger"
        data-open={open ? "true" : "false"}
        data-edition={edition}
        aria-label={locale.aria.edition}
        aria-expanded={open}
        aria-haspopup="dialog"
        aria-controls="edition-popover"
        onClick={() => {
          if (open) {
            setOpen(false)
            return
          }
          updatePopoverPosition()
          setOpen(true)
        }}
      >
        <BorderBeam
          className="edition-trigger-border-beam"
          duration={12.4}
          delay={4.6}
          initialOffset={31}
          size={104}
          borderWidth={1.4}
          reverse
        />
        <span className="edition-trigger-copy">
          <span className="module-title">
            <LocalizedTitle copy={locale.footer.edition} />
          </span>
          <strong className="edition-name">{locale.edition.badges[edition]}</strong>
        </span>
        <ChevronDown className="edition-chevron" size={25} strokeWidth={1.45} />
      </button>
      {open && active && overlayRoot && createPortal(
        <div
          ref={popoverRef}
          id="edition-popover"
          className="edition-popover"
          data-theme-edition={edition}
          role="dialog"
          aria-label={locale.aria.edition}
          style={{
            left: popoverPosition.left,
            top: popoverPosition.top,
          }}
        >
          <BorderBeam
            className="edition-panel-border-beam"
            duration={10.6}
            delay={2.7}
            initialOffset={22}
            size={112}
            borderWidth={1.46}
          />
          <div className="edition-popover-kicker">{locale.edition.currentTitle}</div>
          <strong>{locale.edition.productNames[edition]}</strong>
          <p>{locale.edition.description}</p>
          <button
            type="button"
            className="edition-learn-more"
            data-configured={productLearnMoreUrl ? "true" : "false"}
            onClick={onLearnMore}
          >
            <span>{locale.edition.learnMore}</span>
            <ExternalLink size={15} strokeWidth={1.5} />
          </button>
          {learnMoreUnavailable && (
            <div className="edition-development-note" role="status">
              {locale.edition.unavailable}
            </div>
          )}
        </div>,
        overlayRoot,
      )}
    </section>
  )
}

export function FooterConsole({
  state,
  defaultSpaceValue,
  locale,
  learnMoreUnavailable,
  productLearnMoreUrl,
  overlayRoot,
  active,
  onInputChange,
  onOutputChange,
  onMutedChange,
  onSpaceChange,
  onInputGestureStart,
  onInputGestureEnd,
  onOutputGestureStart,
  onOutputGestureEnd,
  onMuteGestureStart,
  onMuteGestureEnd,
  onSpaceGestureStart,
  onSpaceGestureEnd,
  onSpaceInteractionChange,
  onLearnMore,
}: FooterConsoleProps) {
  const spacePercent = Math.round(state.spaceValue * 100)

  return (
    <GlassPanel
      className="footer-console"
      beam
      beamOptions={{
        variant: "footer-path",
        size: 82,
        duration: 17.2,
        delay: 5.1,
        reverse: true,
        initialOffset: 38,
        borderWidth: 1.1,
      }}
    >
      <LevelModule
        copy={locale.footer.input}
        ariaLabel={locale.aria.input}
        meterLabel={locale.aria.inputMeter}
        meterSource="input"
        value={state.input}
        onChange={onInputChange}
        onGestureStart={onInputGestureStart}
        onGestureEnd={onInputGestureEnd}
      />
      <LevelModule
        copy={locale.footer.output}
        ariaLabel={locale.aria.output}
        meterLabel={locale.aria.outputMeter}
        meterSource="output"
        value={state.output}
        onChange={onOutputChange}
        onGestureStart={onOutputGestureStart}
        onGestureEnd={onOutputGestureEnd}
      />

      <section className="footer-module mute-module" data-muted={state.muted ? "true" : "false"}>
        {state.muted ? (
          <VolumeX size={54} strokeWidth={1.25} />
        ) : (
          <Volume2 size={54} strokeWidth={1.25} />
        )}
        <div className="mute-copy">
          <div className="module-title">
            <LocalizedTitle copy={locale.footer.mute} />
          </div>
          <div className="mute-switch-row">
            <span>{state.muted ? locale.footer.on : locale.footer.off}</span>
            <Switch.Root
              checked={state.muted}
              onCheckedChange={(next) => {
                onMuteGestureStart?.()
                onMutedChange(next)
                onMuteGestureEnd?.()
              }}
              className="mute-switch"
              aria-label={locale.aria.mute}
            >
              <Switch.Thumb className="mute-switch-thumb" />
            </Switch.Root>
          </div>
        </div>
      </section>

      <section className="footer-module space-module">
        <div className="space-copy">
          <div className="module-title">
            <LocalizedTitle copy={locale.footer.space} />
          </div>
          <div className="space-control-row">
            <SpaceKnob
              value={state.spaceValue}
              defaultValue={defaultSpaceValue}
              ariaLabel={locale.aria.space}
              resetTitle={locale.aria.spaceReset}
              onChange={onSpaceChange}
              onGestureStart={onSpaceGestureStart}
              onGestureEnd={onSpaceGestureEnd}
              onInteractionChange={onSpaceInteractionChange}
            />
            <span className="space-value">{spacePercent}%</span>
          </div>
        </div>
      </section>

      <EditionModule
        edition={state.edition}
        locale={locale}
        learnMoreUnavailable={learnMoreUnavailable}
        productLearnMoreUrl={productLearnMoreUrl}
        overlayRoot={overlayRoot}
        active={active}
        onLearnMore={onLearnMore}
      />
    </GlassPanel>
  )
}
