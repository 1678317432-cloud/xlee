import {
  useEffect,
  useRef,
  type KeyboardEventHandler,
  type PointerEventHandler,
  type RefObject,
} from "react"
import {
  superVoxNativeBridge,
  type UI2NativeResult,
} from "../bridge/superVoxNativeBridge"
import type { LanguageName } from "../types"
import { glowKnobGeometry } from "../visual-engine/Controls/GlowKnob"
import {
  formatUI2Parameter,
  type UI2ParameterId,
  type UI2ParameterReading,
} from "./UI2ParameterSchema"
import { useUI2ParameterContext } from "./UI2ParameterContext"
import type { UI2ParameterStore } from "./UI2ParameterStore"

type GestureKind = "keyboard" | "pointer" | "wheel"

type PendingUpdate =
  | { kind: "normalized"; normalizedValue: number }
  | { kind: "steps"; stepOffset: number }

type ActiveGesture = {
  kind: GestureKind
  gestureId: string
  sequence: number
  normalized: number
  stepOffset: number
  pending: PendingUpdate | null
  rafId: number
  pointerId: number | null
  startY: number
  startNormalized: number
  wheelTimer: number
  nativeChain: Promise<void>
  closing: boolean
  failed: boolean
}

let gestureCounter = 0

function makeGestureId(parameterId: UI2ParameterId, kind: string) {
  gestureCounter = (gestureCounter + 1) >>> 0
  return `${parameterId}:${kind}:${Date.now().toString(36)}:${gestureCounter.toString(36)}`
}

function clamp01(value: number) {
  return Math.max(0, Math.min(1, Number.isFinite(value) ? value : 0))
}

function isFiniteNumber(value: unknown): value is number {
  return typeof value === "number" && Number.isFinite(value)
}

function applyKnobDomValue(
  root: HTMLDivElement | null,
  parameterId: UI2ParameterId,
  normalizedValue: number,
  language: LanguageName,
  plainValue?: number,
) {
  if (!root) return
  const normalized = clamp01(normalizedValue)
  const geometry = glowKnobGeometry(normalized)
  const radians = geometry.displayAngle * Math.PI / 180
  const point = (radius: number) => ({
    x: 62 + Math.cos(radians) * radius,
    y: 62 + Math.sin(radians) * radius,
  })
  const pointerInner = point(25)
  const pointerOuter = point(43)
  const hotspot = point(53)
  const surface = root.querySelector<HTMLElement>(".glow-knob-surface")
  const progress = root.querySelector<SVGCircleElement>(".glow-knob-progress")
  const pointer = root.querySelector<SVGLineElement>(".glow-knob-pointer")
  const hotspotElement = root.querySelector<SVGCircleElement>(".glow-knob-hotspot")

  root.setAttribute("aria-valuenow", String(Math.round(normalized * 1000) / 10))
  if (surface) {
    surface.dataset.glowKnobValue = normalized.toFixed(4)
    surface.dataset.glowKnobBaseAngle = geometry.baseAngle.toFixed(3)
    surface.dataset.glowKnobDisplayAngle = geometry.displayAngle.toFixed(3)
    surface.style.setProperty("--knob-light-x", `${hotspot.x / 1.24}%`)
    surface.style.setProperty("--knob-light-y", `${hotspot.y / 1.24}%`)
  }
  progress?.setAttribute(
    "stroke-dasharray",
    `${75 * normalized} ${100 - 75 * normalized}`,
  )
  if (pointer) {
    pointer.setAttribute("x1", String(pointerInner.x))
    pointer.setAttribute("y1", String(pointerInner.y))
    pointer.setAttribute("x2", String(pointerOuter.x))
    pointer.setAttribute("y2", String(pointerOuter.y))
  }
  if (hotspotElement) {
    hotspotElement.setAttribute("cx", String(hotspot.x))
    hotspotElement.setAttribute("cy", String(hotspot.y))
  }

  if (!Number.isFinite(plainValue)) return
  const formatted = formatUI2Parameter(parameterId, plainValue!, language)
  const valueElement = root.querySelector<HTMLElement>(
    ".ui2-parameter-value > span",
  )
  const unitElement = root.querySelector<HTMLElement>(
    ".ui2-parameter-value > small",
  )
  root.setAttribute(
    "aria-valuetext",
    `${formatted.value}${formatted.unit ? ` ${formatted.unit}` : ""}`,
  )
  if (valueElement) valueElement.textContent = formatted.value
  if (unitElement) unitElement.textContent = formatted.unit
}

function scheduleGestureRelease(
  store: UI2ParameterStore,
  parameterId: UI2ParameterId,
) {
  window.setTimeout(() => store.releaseLocalGesture(parameterId), 750)
}

export async function performUI2DiscreteGesture(
  store: UI2ParameterStore,
  parameterId: UI2ParameterId,
  normalizedValue: number,
) {
  if (!superVoxNativeBridge.isUI2Available) return false
  const normalized = clamp01(normalizedValue)
  const originalNormalized = store.getNormalizedValue(parameterId)
  const gestureId = makeGestureId(parameterId, "discrete")
  store.beginLocalGesture(parameterId)
  let nativeGestureActive = false
  let committed = false
  let canonicalNormalized = normalized
  try {
    const beginResult = await superVoxNativeBridge.beginUI2Gesture({
      parameterId,
      gestureId,
    })
    nativeGestureActive = Boolean(beginResult?.success)
    if (!nativeGestureActive) return false

    const updated = await superVoxNativeBridge.setUI2ParameterNormalized({
      parameterId,
      normalizedValue: normalized,
      gestureId,
      sequence: 1,
    })
    if (!updated?.success || !isFiniteNumber(updated.normalizedValue))
      return false
    canonicalNormalized = clamp01(updated.normalizedValue)

    const ended = await superVoxNativeBridge.endUI2Gesture({
      parameterId,
      normalizedValue: canonicalNormalized,
      gestureId,
      sequence: 2,
    })
    if (!ended?.success || !isFiniteNumber(ended.normalizedValue))
      return false
    nativeGestureActive = false
    canonicalNormalized = clamp01(ended.normalizedValue)
    store.endLocalGesture(parameterId, canonicalNormalized)
    scheduleGestureRelease(store, parameterId)
    committed = true
    return true
  }
  finally {
    if (nativeGestureActive) {
      await superVoxNativeBridge.endUI2Gesture({
        parameterId,
        normalizedValue: committed
          ? canonicalNormalized
          : originalNormalized,
        gestureId,
        sequence: 2,
      })
    }
    if (!committed) store.releaseLocalGesture(parameterId)
  }
}

export function useUI2ParameterGesture({
  parameterId,
  language,
  reading,
  rootRef,
  enabled,
}: {
  parameterId: UI2ParameterId
  language: LanguageName
  reading: UI2ParameterReading
  rootRef: RefObject<HTMLDivElement | null>
  enabled: boolean
}) {
  const { store, nativeBridgeAvailable } = useUI2ParameterContext()
  const activeRef = useRef<ActiveGesture | null>(null)
  const readingRef = useRef(reading)
  const languageRef = useRef(language)
  readingRef.current = reading
  languageRef.current = language

  const canInteract = enabled
    && nativeBridgeAvailable
    && superVoxNativeBridge.isUI2Available

  const setDraggingVisual = (dragging: boolean) => {
    const dial = rootRef.current?.querySelector<HTMLElement>(".glow-knob-control")
    if (dial) dial.dataset.dragging = dragging ? "true" : "false"
  }

  const applyNativeResult = (
    gesture: ActiveGesture,
    result: UI2NativeResult | undefined,
  ) => {
    if (!result?.success || !Number.isFinite(result.normalizedValue)) {
      gesture.failed = true
      return
    }
    gesture.normalized = clamp01(result.normalizedValue!)
    applyKnobDomValue(
      rootRef.current,
      parameterId,
      gesture.normalized,
      languageRef.current,
      result.value,
    )
  }

  const flushPending = (gesture: ActiveGesture) => {
    if (gesture.rafId) {
      cancelAnimationFrame(gesture.rafId)
      gesture.rafId = 0
    }
    const pending = gesture.pending
    if (!pending || gesture.failed) return
    gesture.pending = null
    gesture.sequence += 1
    const sequence = gesture.sequence
    gesture.nativeChain = gesture.nativeChain.then(async () => {
      if (gesture.failed) return
      const result = pending.kind === "normalized"
        ? await superVoxNativeBridge.setUI2ParameterNormalized({
            parameterId,
            normalizedValue: pending.normalizedValue,
            gestureId: gesture.gestureId,
            sequence,
          })
        : await superVoxNativeBridge.stepUI2Parameter({
            parameterId,
            stepOffset: pending.stepOffset,
            gestureId: gesture.gestureId,
            sequence,
          })
      applyNativeResult(gesture, result)
    })
  }

  const scheduleFlush = (gesture: ActiveGesture) => {
    if (gesture.rafId) return
    gesture.rafId = requestAnimationFrame(() => {
      gesture.rafId = 0
      flushPending(gesture)
    })
  }

  const scheduleNativeUpdate = (
    gesture: ActiveGesture,
    normalizedValue: number,
  ) => {
    if (gesture.closing || gesture.failed) return
    gesture.normalized = clamp01(normalizedValue)
    gesture.pending = {
      kind: "normalized",
      normalizedValue: gesture.normalized,
    }
    applyKnobDomValue(
      rootRef.current,
      parameterId,
      gesture.normalized,
      languageRef.current,
    )
    scheduleFlush(gesture)
  }

  const scheduleNativeStep = (gesture: ActiveGesture, stepOffset: number) => {
    if (gesture.closing || gesture.failed) return
    gesture.stepOffset = stepOffset
    gesture.pending = { kind: "steps", stepOffset }
    scheduleFlush(gesture)
  }

  const begin = (kind: GestureKind, normalizedValue: number) => {
    if (!canInteract) return null
    const current = activeRef.current
    if (current)
      return current.kind === kind && !current.closing ? current : null

    const gesture: ActiveGesture = {
      kind,
      gestureId: makeGestureId(parameterId, kind),
      sequence: 0,
      normalized: clamp01(normalizedValue),
      stepOffset: 0,
      pending: null,
      rafId: 0,
      pointerId: null,
      startY: 0,
      startNormalized: clamp01(normalizedValue),
      wheelTimer: 0,
      nativeChain: Promise.resolve(),
      closing: false,
      failed: false,
    }
    activeRef.current = gesture
    store.beginLocalGesture(parameterId)
    setDraggingVisual(kind === "pointer")
    gesture.nativeChain = superVoxNativeBridge.beginUI2Gesture({
      parameterId,
      gestureId: gesture.gestureId,
    }).then((result) => {
      if (result?.success) return
      gesture.failed = true
      if (activeRef.current === gesture) activeRef.current = null
      setDraggingVisual(false)
      store.releaseLocalGesture(parameterId)
    })
    return gesture
  }

  const finish = async () => {
    const gesture = activeRef.current
    if (!gesture || gesture.closing) return
    gesture.closing = true
    if (gesture.wheelTimer) window.clearTimeout(gesture.wheelTimer)
    flushPending(gesture)
    await gesture.nativeChain

    gesture.sequence += 1
    const ended = await superVoxNativeBridge.endUI2Gesture({
      parameterId,
      normalizedValue: gesture.failed
        ? gesture.startNormalized
        : gesture.normalized,
      gestureId: gesture.gestureId,
      sequence: gesture.sequence,
    })
    if (!gesture.failed)
      applyNativeResult(gesture, ended)

    if (activeRef.current === gesture) activeRef.current = null
    if (ended?.success && !gesture.failed) {
      store.endLocalGesture(parameterId, gesture.normalized)
      scheduleGestureRelease(store, parameterId)
    }
    else {
      store.releaseLocalGesture(parameterId)
    }
    setDraggingVisual(false)
  }

  const onPointerDown: PointerEventHandler<HTMLDivElement> = (event) => {
    if (!canInteract || event.button !== 0) return
    event.preventDefault()
    event.currentTarget.focus()
    const gesture = begin("pointer", readingRef.current.normalized)
    if (!gesture) return
    gesture.pointerId = event.pointerId
    gesture.startY = event.clientY
    gesture.startNormalized = gesture.normalized
    event.currentTarget.setPointerCapture(event.pointerId)
  }

  const onPointerMove: PointerEventHandler<HTMLDivElement> = (event) => {
    const gesture = activeRef.current
    if (!gesture || gesture.kind !== "pointer" || gesture.pointerId !== event.pointerId)
      return
    event.preventDefault()
    const fineScale = event.shiftKey || event.altKey ? 0.15 : 1
    const normalized = gesture.startNormalized
      + ((gesture.startY - event.clientY) / 230) * fineScale
    scheduleNativeUpdate(gesture, normalized)
  }

  const finishPointer: PointerEventHandler<HTMLDivElement> = (event) => {
    const gesture = activeRef.current
    if (!gesture || gesture.kind !== "pointer" || gesture.pointerId !== event.pointerId)
      return
    void finish()
    if (event.currentTarget.hasPointerCapture(event.pointerId))
      event.currentTarget.releasePointerCapture(event.pointerId)
  }

  const onWheel = (event: WheelEvent) => {
    if (!canInteract) return
    event.preventDefault()
    const gesture = begin(
      "wheel",
      activeRef.current?.kind === "wheel"
        ? activeRef.current.normalized
        : readingRef.current.normalized,
    )
    if (!gesture || gesture.kind !== "wheel") return
    if (gesture.wheelTimer) window.clearTimeout(gesture.wheelTimer)
    const direction = event.deltaY < 0 ? 1 : -1
    const scale = event.shiftKey || event.altKey ? 0.1 : 1
    scheduleNativeStep(gesture, gesture.stepOffset + direction * scale)
    gesture.wheelTimer = window.setTimeout(() => void finish(), 260)
  }

  const supportedKeys = new Set([
    "ArrowUp",
    "ArrowRight",
    "ArrowDown",
    "ArrowLeft",
    "PageUp",
    "PageDown",
    "Home",
    "End",
  ])

  const onKeyDown: KeyboardEventHandler<HTMLDivElement> = (event) => {
    if (!canInteract || !supportedKeys.has(event.key)) return
    event.preventDefault()
    const gesture = begin("keyboard", readingRef.current.normalized)
    if (!gesture || gesture.kind !== "keyboard") return
    if (event.key === "Home" || event.key === "End") {
      scheduleNativeUpdate(gesture, event.key === "Home" ? 0 : 1)
      return
    }
    const direction =
      event.key === "ArrowUp"
      || event.key === "ArrowRight"
      || event.key === "PageUp" ? 1 : -1
    const pageScale = event.key === "PageUp" || event.key === "PageDown" ? 10 : 1
    const fineScale = event.shiftKey || event.altKey ? 0.1 : 1
    scheduleNativeStep(
      gesture,
      gesture.stepOffset + direction * pageScale * fineScale,
    )
  }

  const onKeyUp: KeyboardEventHandler<HTMLDivElement> = (event) => {
    if (!supportedKeys.has(event.key) || activeRef.current?.kind !== "keyboard")
      return
    event.preventDefault()
    void finish()
  }

  const onDoubleClick = () => {
    if (!canInteract) return
    const normalized = store.getMetadata(parameterId).defaultNormalizedValue
    if (!Number.isFinite(normalized)) return
    applyKnobDomValue(
      rootRef.current,
      parameterId,
      normalized,
      languageRef.current,
    )
    void performUI2DiscreteGesture(store, parameterId, normalized)
  }

  const onWheelRef = useRef(onWheel)
  onWheelRef.current = onWheel

  useEffect(() => {
    const root = rootRef.current
    if (!root) return
    const handleWheel = (event: WheelEvent) => onWheelRef.current(event)
    root.addEventListener("wheel", handleWheel, { passive: false })
    return () => root.removeEventListener("wheel", handleWheel)
  }, [rootRef])

  useEffect(() => {
    const closeGesture = () => void finish()
    const handleVisibility = () => {
      if (document.visibilityState === "hidden") closeGesture()
    }
    window.addEventListener("pagehide", closeGesture)
    document.addEventListener("visibilitychange", handleVisibility)
    return () => {
      window.removeEventListener("pagehide", closeGesture)
      document.removeEventListener("visibilitychange", handleVisibility)
      closeGesture()
    }
  }, [parameterId])

  return {
    canInteract,
    onPointerDown,
    onPointerMove,
    onPointerUp: finishPointer,
    onPointerCancel: finishPointer,
    onLostPointerCapture: finishPointer,
    onKeyDown,
    onKeyUp,
    onBlur: () => void finish(),
    onDoubleClick,
  }
}
