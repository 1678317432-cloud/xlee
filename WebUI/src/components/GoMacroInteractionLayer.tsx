import { useEffect, useRef, useState, type KeyboardEvent, type PointerEvent } from "react"
import { getHostViewportState } from "../layout/HostViewportState"
import {
  sharedMotionClock,
  VisualFramePhase,
} from "../visual-engine/Motion/MotionClock"

const DRAG_RANGE_LOGICAL_PX = 420
const DRAG_THRESHOLD_LOGICAL_PX = 3
const FINE_DRAG_SENSITIVITY = 0.125
const NORMAL_STEP = 0.005
const FINE_STEP = 0.001
const PAGE_STEP = 0.05

type DragState = {
  pointerId: number
  startY: number
  lastY: number
  dragRange: number
  currentValue: number
  dragging: boolean
}

function clampGoValue(value: number) {
  return Math.round(Math.max(0, Math.min(1, value)) * 1000) / 1000
}

function formatPercent(value: number) {
  const percent = Math.round(clampGoValue(value) * 1000) / 10
  return Number.isInteger(percent) ? percent.toFixed(0) : percent.toFixed(1)
}

export type GoMacroInteractionState = "idle" | "hover" | "active"

type GoValueSource = {
  getSnapshot: () => number
  subscribe: (listener: (value: number) => void) => () => void
}

export function GoMacroInteractionLayer({
  value,
  valueSource,
  defaultValue,
  label,
  onValueChange,
  onInteractionStateChange,
  onGestureStart,
  onGestureEnd,
}: {
  value: number
  valueSource?: GoValueSource
  defaultValue: number
  label: string
  onValueChange: (value: number) => void
  onInteractionStateChange: (state: GoMacroInteractionState) => void
  onGestureStart?: () => void
  onGestureEnd?: () => void
}) {
  const layerRef = useRef<HTMLDivElement>(null)
  const dragRef = useRef<DragState | null>(null)
  const shiftHeldRef = useRef(false)
  const valueRef = useRef(value)
  const onValueChangeRef = useRef(onValueChange)
  const gestureActiveRef = useRef(false)
  const wheelGestureTimerRef = useRef<number | null>(null)
  const pendingValueRef = useRef<number | null>(null)
  const cancelValueFrameRef = useRef<(() => void) | null>(null)
  const [pointerCaptured, setPointerCaptured] = useState(false)
  const [dragging, setDragging] = useState(false)
  const ariaValue = Number(formatPercent(value))
  onValueChangeRef.current = onValueChange

  function syncAccessibleValue(nextValue: number) {
    const formatted = formatPercent(nextValue)
    layerRef.current?.setAttribute("aria-valuenow", formatted)
    layerRef.current?.setAttribute("aria-valuetext", `${formatted}%`)
  }

  useEffect(() => {
    valueRef.current = clampGoValue(value)
    syncAccessibleValue(valueRef.current)
  }, [value])

  useEffect(() => {
    if (!valueSource) return
    const syncValue = (nextValue: number) => {
      valueRef.current = clampGoValue(nextValue)
      syncAccessibleValue(valueRef.current)
    }
    syncValue(valueSource.getSnapshot())
    return valueSource.subscribe(syncValue)
  }, [valueSource])

  function beginGesture() {
    if (gestureActiveRef.current) return
    gestureActiveRef.current = true
    onGestureStart?.()
  }

  function flushScheduledValue() {
    cancelValueFrameRef.current?.()
    cancelValueFrameRef.current = null
    const pendingValue = pendingValueRef.current
    pendingValueRef.current = null
    if (pendingValue !== null)
      onValueChangeRef.current(pendingValue)
  }

  function scheduleValue(nextValue: number) {
    const clampedValue = clampGoValue(nextValue)
    valueRef.current = clampedValue
    syncAccessibleValue(clampedValue)
    pendingValueRef.current = clampedValue
    if (cancelValueFrameRef.current !== null) return

    cancelValueFrameRef.current = sharedMotionClock.subscribe(
      () => flushScheduledValue(),
      VisualFramePhase.Pointer,
    )
  }

  function endGesture() {
    if (!gestureActiveRef.current) return
    flushScheduledValue()
    gestureActiveRef.current = false
    onGestureEnd?.()
  }

  function scheduleWheelGestureEnd() {
    if (wheelGestureTimerRef.current !== null)
      window.clearTimeout(wheelGestureTimerRef.current)
    wheelGestureTimerRef.current = window.setTimeout(() => {
      wheelGestureTimerRef.current = null
      endGesture()
    }, 220)
  }

  useEffect(() => {
    const layer = layerRef.current
    if (!layer) return

    const handleWheel = (event: WheelEvent) => {
      if (!layer.matches(":hover")) return
      event.preventDefault()
      layer.focus({ preventScroll: true })
      const delta =
        Math.abs(event.deltaY) >= Math.abs(event.deltaX) ? event.deltaY : event.deltaX
      if (delta === 0) return
      beginGesture()
      const step = event.shiftKey || event.altKey || shiftHeldRef.current
        ? FINE_STEP
        : NORMAL_STEP
      scheduleValue(valueRef.current - Math.sign(delta) * step)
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
    }

    layer.addEventListener("wheel", handleWheel, { passive: false })
    window.addEventListener("keydown", handleWindowKeyDown)
    window.addEventListener("keyup", handleWindowKeyUp)
    window.addEventListener("blur", handleWindowBlur)
    return () => {
      layer.removeEventListener("wheel", handleWheel)
      window.removeEventListener("keydown", handleWindowKeyDown)
      window.removeEventListener("keyup", handleWindowKeyUp)
      window.removeEventListener("blur", handleWindowBlur)
      if (wheelGestureTimerRef.current !== null)
        window.clearTimeout(wheelGestureTimerRef.current)
      endGesture()
      cancelValueFrameRef.current?.()
      cancelValueFrameRef.current = null
      pendingValueRef.current = null
    }
  }, [])

  function updateValue(nextValue: number) {
    scheduleValue(nextValue)
  }

  function finishPointer(event: PointerEvent<HTMLDivElement>) {
    const drag = dragRef.current
    if (!drag || drag.pointerId !== event.pointerId) return

    if (event.currentTarget.hasPointerCapture(event.pointerId))
      event.currentTarget.releasePointerCapture(event.pointerId)

    dragRef.current = null
    setPointerCaptured(false)
    setDragging(false)
    endGesture()
    onInteractionStateChange(event.currentTarget.matches(":hover") ? "hover" : "idle")
  }

  function handlePointerDown(event: PointerEvent<HTMLDivElement>) {
    if (event.pointerType === "mouse" && event.button !== 0) return

    event.preventDefault()
    event.currentTarget.focus({ preventScroll: true })
    event.currentTarget.setPointerCapture(event.pointerId)
    const scale = Math.max(0.0001, getHostViewportState().scale)
    dragRef.current = {
      pointerId: event.pointerId,
      startY: event.clientY,
      lastY: event.clientY,
      dragRange: DRAG_RANGE_LOGICAL_PX * scale,
      currentValue: valueRef.current,
      dragging: false,
    }
    setPointerCaptured(true)
    onInteractionStateChange("active")
  }

  function handlePointerMove(event: PointerEvent<HTMLDivElement>) {
    const drag = dragRef.current
    if (!drag || drag.pointerId !== event.pointerId) return

    event.preventDefault()
    const scale = Math.max(0.0001, getHostViewportState().scale)
    const totalMovement = Math.abs(event.clientY - drag.startY)
    if (!drag.dragging && totalMovement < DRAG_THRESHOLD_LOGICAL_PX * scale) return

    if (!drag.dragging) {
      drag.dragging = true
      setDragging(true)
      beginGesture()
      const sensitivity = event.shiftKey || event.altKey ? FINE_DRAG_SENSITIVITY : 1
      drag.currentValue = clampGoValue(
        drag.currentValue - ((event.clientY - drag.startY) / drag.dragRange) * sensitivity,
      )
    } else {
      const sensitivity = event.shiftKey || event.altKey ? FINE_DRAG_SENSITIVITY : 1
      drag.currentValue = clampGoValue(
        drag.currentValue - ((event.clientY - drag.lastY) / drag.dragRange) * sensitivity,
      )
    }
    drag.lastY = event.clientY
    updateValue(drag.currentValue)
  }

  function handleKeyDown(event: KeyboardEvent<HTMLDivElement>) {
    if (event.key === "Shift") {
      shiftHeldRef.current = true
      return
    }
    const step = event.shiftKey || event.altKey ? FINE_STEP : NORMAL_STEP
    let nextValue: number | null = null

    if (event.key === "ArrowUp" || event.key === "ArrowRight")
      nextValue = valueRef.current + step
    if (event.key === "ArrowDown" || event.key === "ArrowLeft")
      nextValue = valueRef.current - step
    if (event.key === "Home") nextValue = 0
    if (event.key === "End") nextValue = 1
    if (event.key === "PageUp") nextValue = valueRef.current + PAGE_STEP
    if (event.key === "PageDown") nextValue = valueRef.current - PAGE_STEP
    if (nextValue === null) return

    event.preventDefault()
    beginGesture()
    updateValue(nextValue)
  }

  return (
    <div
      ref={layerRef}
      className="go-macro-interaction"
      role="slider"
      tabIndex={0}
      aria-label={label}
      aria-valuemin={0}
      aria-valuemax={100}
      aria-valuenow={ariaValue}
      aria-valuetext={`${formatPercent(value)}%`}
      data-go-macro-interaction="true"
      data-dragging={dragging ? "true" : "false"}
      data-pointer-captured={pointerCaptured ? "true" : "false"}
      onPointerEnter={() => {
        if (!dragRef.current) onInteractionStateChange("hover")
      }}
      onPointerLeave={() => {
        if (!dragRef.current) onInteractionStateChange("idle")
      }}
      onPointerDown={handlePointerDown}
      onPointerMove={handlePointerMove}
      onPointerUp={finishPointer}
      onPointerCancel={finishPointer}
      onKeyDown={handleKeyDown}
      onKeyUp={(event) => {
        if (event.key === "Shift") shiftHeldRef.current = false
        if (
          event.key.startsWith("Arrow")
          || event.key === "Home"
          || event.key === "End"
          || event.key === "PageUp"
          || event.key === "PageDown"
        )
          endGesture()
      }}
      onDoubleClick={(event) => {
        event.preventDefault()
        beginGesture()
        updateValue(defaultValue)
        endGesture()
      }}
      onFocus={() => {
        if (!dragRef.current) onInteractionStateChange("hover")
      }}
      onBlur={() => {
        shiftHeldRef.current = false
        endGesture()
        if (!dragRef.current) onInteractionStateChange("idle")
      }}
    />
  )
}
