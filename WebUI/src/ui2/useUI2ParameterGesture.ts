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
import { glowKnobVisualAttributes } from "../visual-engine/Controls/GlowKnob"
import {
  formatUI2Parameter,
  type UI2ParameterId,
  type UI2ParameterReading,
} from "./UI2ParameterSchema"
import {
  normalizedToPlainValue,
  plainToNormalizedValue,
} from "./UI2ParameterConversion"
import { useUI2ParameterContext } from "./UI2ParameterContext"
import type { UI2ParameterStore } from "./UI2ParameterStore"
import { getHostViewportState } from "../layout/HostViewportState"
import { stabilityTelemetry } from "../stability/StabilityTelemetry"
import {
  sharedMotionClock,
  VisualFramePhase,
} from "../visual-engine/Motion/MotionClock"

type GestureKind = "keyboard" | "pointer" | "wheel"

type PendingUpdate =
  | { kind: "normalized"; normalizedValue: number }
  | { kind: "steps"; stepOffset: number }

type ActiveGesture = {
  kind: GestureKind
  gestureId: string
  sequence: number
  normalized: number
  canonicalNormalized: number
  stepOffset: number
  pending: PendingUpdate | null
  frameCancel: (() => void) | null
  inFlight: Promise<void> | null
  beginPromise: Promise<boolean>
  nativeStarted: boolean
  streamsPointerUpdates: boolean
  pointerId: number | null
  startY: number
  startNormalized: number
  pointerScale: number
  pointerY: number
  pointerFineScale: number
  pointerDirty: boolean
  wheelTimer: number
  closing: boolean
  finishPromise: Promise<void> | null
  failed: boolean
  pointerStreamFailed: boolean
  activityRegistered: boolean
  domTargets: KnobDomTargets | null
}

let gestureCounter = 0
const activeParameterGestures = new Map<string, () => void>()
const localGestureReleaseTimers = new Map<
  UI2ParameterId,
  { timer: number; store: UI2ParameterStore }
>()
let lifecycleListenersInstalled = false
const supportedGestureKeys = new Set([
  "ArrowUp",
  "ArrowRight",
  "ArrowDown",
  "ArrowLeft",
  "PageUp",
  "PageDown",
  "Home",
  "End",
])

type KnobDomTargets = {
  root: HTMLDivElement
  surface: HTMLElement | null
  progress: SVGCircleElement | null
  indicator: SVGGElement | null
  value: HTMLElement | null
  unit: HTMLElement | null
}

export function isUI2ParameterGestureActive() {
  return activeParameterGestures.size > 0
}

function closeAllActiveGestures() {
  for (const close of [...activeParameterGestures.values()])
    close()
  for (const [parameterId, release] of localGestureReleaseTimers) {
    window.clearTimeout(release.timer)
    release.store.releaseLocalGesture(parameterId)
  }
  localGestureReleaseTimers.clear()
}

function ensureLifecycleListeners() {
  if (lifecycleListenersInstalled) return
  const handleVisibility = () => {
    if (document.visibilityState === "hidden")
      closeAllActiveGestures()
  }
  window.addEventListener("pagehide", closeAllActiveGestures)
  document.addEventListener("visibilitychange", handleVisibility)
  lifecycleListenersInstalled = true
}

function registerGestureActivity(gestureId: string, close: () => void) {
  ensureLifecycleListeners()
  activeParameterGestures.set(gestureId, close)
  stabilityTelemetry.setPendingGestures(activeParameterGestures.size)
}

function releaseGestureActivity(gesture: ActiveGesture) {
  if (!gesture.activityRegistered) return
  gesture.activityRegistered = false
  activeParameterGestures.delete(gesture.gestureId)
  stabilityTelemetry.setPendingGestures(activeParameterGestures.size)
}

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

function captureKnobDomTargets(root: HTMLDivElement | null): KnobDomTargets | null {
  if (!root) return null
  const readout = root.querySelector<HTMLElement>(".ui2-parameter-value")
  return {
    root,
    surface: root.querySelector<HTMLElement>(".glow-knob-surface"),
    progress: root.querySelector<SVGCircleElement>(".glow-knob-progress"),
    indicator: root.querySelector<SVGGElement>(
      ".glow-knob-indicator",
    ),
    value: readout?.querySelector<HTMLElement>(
      ".ui2-parameter-value__text",
    ) ?? null,
    unit: readout?.querySelector<HTMLElement>(
      ".ui2-parameter-value__unit",
    ) ?? null,
  }
}

function setDomAttributeIfChanged(
  element: Element | null,
  name: string,
  value: string,
) {
  if (element && element.getAttribute(name) !== value)
    element.setAttribute(name, value)
}

function setStylePropertyIfChanged(
  element: HTMLElement | null,
  name: string,
  value: string,
) {
  if (element && element.style.getPropertyValue(name) !== value)
    element.style.setProperty(name, value)
}

function setTextNodeIfChanged(element: HTMLElement | null, value: string) {
  if (!element) return
  const textNode =
    element.childNodes.length === 1
    && element.firstChild?.nodeType === Node.TEXT_NODE
      ? element.firstChild
      : null
  if (textNode) {
    if (textNode.nodeValue !== value) textNode.nodeValue = value
    return
  }
  if (element.textContent !== value) element.textContent = value
}

function applyKnobDomValue(
  targets: KnobDomTargets | null,
  root: HTMLDivElement | null,
  parameterId: UI2ParameterId,
  normalizedValue: number,
  language: LanguageName,
  plainValue?: number,
) {
  const resolvedTargets =
    targets?.root === root ? targets : captureKnobDomTargets(root)
  if (!resolvedTargets) return
  const normalized = clamp01(normalizedValue)
  const visual = glowKnobVisualAttributes(normalized)
  const {
    root: resolvedRoot,
    surface,
    progress,
    indicator,
    value: valueElement,
    unit: unitElement,
  } = resolvedTargets

  setDomAttributeIfChanged(
    resolvedRoot,
    "aria-valuenow",
    String(Math.round(normalized * 1000) / 10),
  )
  setStylePropertyIfChanged(
    surface,
    "--knob-light-position",
    visual.lightPosition,
  )
  setDomAttributeIfChanged(
    progress,
    "stroke-dasharray",
    visual.progressDasharray,
  )
  setDomAttributeIfChanged(
    indicator,
    "transform",
    visual.indicatorTransform,
  )

  if (!Number.isFinite(plainValue)) return
  const formatted = formatUI2Parameter(parameterId, plainValue!, language)
  setDomAttributeIfChanged(
    resolvedRoot,
    "aria-valuetext",
    `${formatted.value}${formatted.unit ? ` ${formatted.unit}` : ""}`,
  )
  setTextNodeIfChanged(valueElement, formatted.value)
  setTextNodeIfChanged(unitElement, formatted.unit)
}

function scheduleGestureRelease(
  store: UI2ParameterStore,
  parameterId: UI2ParameterId,
) {
  const pending = localGestureReleaseTimers.get(parameterId)
  if (pending) window.clearTimeout(pending.timer)
  const timer = window.setTimeout(() => {
    localGestureReleaseTimers.delete(parameterId)
    store.releaseLocalGesture(parameterId)
  }, 750)
  localGestureReleaseTimers.set(parameterId, { timer, store })
}

export async function performUI2DiscreteGesture(
  store: UI2ParameterStore,
  parameterId: UI2ParameterId,
  normalizedValue: number,
) {
  if (!superVoxNativeBridge.isUI2Available) return false
  const normalized = clamp01(normalizedValue)
  const originalNormalized = store.getInteractionNormalizedValue(parameterId)
  const gestureId = makeGestureId(parameterId, "discrete")
  const pendingRelease = localGestureReleaseTimers.get(parameterId)
  if (pendingRelease) {
    window.clearTimeout(pendingRelease.timer)
    localGestureReleaseTimers.delete(parameterId)
  }
  registerGestureActivity(gestureId, () => undefined)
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
    if (
      !ended?.success
      || !isFiniteNumber(ended.normalizedValue)
      || !isFiniteNumber(ended.revision)
    )
      return false
    nativeGestureActive = false
    canonicalNormalized = clamp01(ended.normalizedValue)
    store.endLocalGesture(
      parameterId,
      canonicalNormalized,
      ended.revision,
    )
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
    activeParameterGestures.delete(gestureId)
    stabilityTelemetry.setPendingGestures(activeParameterGestures.size)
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
  const finishRef = useRef<() => Promise<void>>(async () => undefined)
  readingRef.current = reading
  languageRef.current = language

  const canInteract = enabled
    && nativeBridgeAvailable
    && superVoxNativeBridge.isUI2Available

  const setDraggingVisual = (dragging: boolean) => {
    const dial = rootRef.current?.querySelector<HTMLElement>(".glow-knob-control")
    if (dial) dial.dataset.dragging = dragging ? "true" : "false"
  }

  const applyTransientValue = (
    gesture: ActiveGesture,
    normalizedValue: number,
  ) => {
    const normalized = clamp01(normalizedValue)
    const metadata = store.getMetadata(parameterId)
    applyKnobDomValue(
      gesture.domTargets,
      rootRef.current,
      parameterId,
      normalized,
      languageRef.current,
      normalizedToPlainValue(
        metadata,
        store.getChoices(parameterId),
        normalized,
      ),
    )
  }

  const restoreGestureVisual = (
    gesture: ActiveGesture,
    normalizedValue = gesture.startNormalized,
  ) => {
    gesture.frameCancel?.()
    gesture.frameCancel = null
    gesture.pending = null
    gesture.pointerDirty = false
    const normalized = clamp01(normalizedValue)
    gesture.normalized = normalized
    const metadata = store.getMetadata(parameterId)
    applyKnobDomValue(
      gesture.domTargets,
      rootRef.current,
      parameterId,
      normalized,
      languageRef.current,
      normalizedToPlainValue(
        metadata,
        store.getChoices(parameterId),
        normalized,
      ),
    )
  }

  const recordNativeResult = (
    gesture: ActiveGesture,
    pendingUpdate: PendingUpdate | null,
    result: UI2NativeResult | undefined,
  ) => {
    if (!result?.success || !Number.isFinite(result.normalizedValue)) {
      gesture.failed = true
      return
    }
    gesture.canonicalNormalized = clamp01(result.normalizedValue!)

    // Pointer gestures own their transient display until release. A delayed
    // host echo must never pull the dial back under the user's pointer.
    if (pendingUpdate?.kind === "steps" && !gesture.pending && !gesture.closing) {
      gesture.normalized = gesture.canonicalNormalized
      applyKnobDomValue(
        gesture.domTargets,
        rootRef.current,
        parameterId,
        gesture.normalized,
        languageRef.current,
        result.value,
      )
    }
  }

  const streamPendingPointerUpdate = (
    gesture: ActiveGesture,
    pendingUpdate: Extract<PendingUpdate, { kind: "normalized" }>,
  ) => {
    gesture.sequence += 1
    const streamed = superVoxNativeBridge.streamUI2ParameterNormalized({
      parameterId,
      normalizedValue: pendingUpdate.normalizedValue,
      gestureId: gesture.gestureId,
      sequence: gesture.sequence,
    })
    if (!streamed) {
      gesture.pointerStreamFailed = true
      return false
    }
    gesture.canonicalNormalized = pendingUpdate.normalizedValue
    return true
  }

  const sendPendingNativeRequest = async (
    gesture: ActiveGesture,
    pendingUpdate: PendingUpdate,
  ) => {
    const begun = await gesture.beginPromise
    if (!begun || gesture.failed) return
    gesture.sequence += 1
    const sequence = gesture.sequence
    const result = pendingUpdate.kind === "normalized"
      ? await superVoxNativeBridge.setUI2ParameterNormalized({
          parameterId,
          normalizedValue: pendingUpdate.normalizedValue,
          gestureId: gesture.gestureId,
          sequence,
        })
      : await superVoxNativeBridge.stepUI2Parameter({
          parameterId,
          stepOffset: pendingUpdate.stepOffset,
          gestureId: gesture.gestureId,
          sequence,
        })
    recordNativeResult(gesture, pendingUpdate, result)
  }

  const pumpPending = (gesture: ActiveGesture) => {
    if (
      !gesture.pending
      || gesture.failed
      || gesture.closing
    )
      return

    if (gesture.streamsPointerUpdates) {
      if (!gesture.nativeStarted) return
      if (gesture.pointerStreamFailed) {
        gesture.pending = null
        return
      }
      const pendingUpdate = gesture.pending
      if (pendingUpdate.kind !== "normalized") {
        gesture.failed = true
        return
      }
      gesture.pending = null
      if (!streamPendingPointerUpdate(gesture, pendingUpdate)) {
        gesture.streamsPointerUpdates = false
        gesture.pending = pendingUpdate
        pumpPending(gesture)
      }
      return
    }

    if (gesture.inFlight) return
    const pendingUpdate = gesture.pending
    gesture.pending = null
    let request: Promise<void>
    request = sendPendingNativeRequest(gesture, pendingUpdate).finally(() => {
      if (gesture.inFlight === request) gesture.inFlight = null
      if (gesture.pending && !gesture.closing && !gesture.failed)
        scheduleFlush(gesture)
    })
    gesture.inFlight = request
  }

  const applyLatestPointerSample = (gesture: ActiveGesture) => {
    if (!gesture.pointerDirty || gesture.kind !== "pointer") return
    gesture.pointerDirty = false
    const normalized = gesture.startNormalized
      + (
        (gesture.startY - gesture.pointerY)
        / (230 * gesture.pointerScale)
      ) * gesture.pointerFineScale
    gesture.normalized = clamp01(normalized)
    gesture.pending = {
      kind: "normalized",
      normalizedValue: gesture.normalized,
    }
    applyTransientValue(gesture, gesture.normalized)
  }

  const flushPending = (gesture: ActiveGesture) => {
    applyLatestPointerSample(gesture)
    pumpPending(gesture)
  }

  const scheduleFlush = (gesture: ActiveGesture) => {
    if (gesture.frameCancel) return
    let unsubscribe: () => void = () => undefined
    unsubscribe = sharedMotionClock.subscribe(
      () => {
        unsubscribe()
        if (gesture.frameCancel === unsubscribe)
          gesture.frameCancel = null
        flushPending(gesture)
      },
      VisualFramePhase.Pointer,
    )
    gesture.frameCancel = unsubscribe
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
    applyTransientValue(gesture, gesture.normalized)
    scheduleFlush(gesture)
  }

  const scheduleNativeStep = (gesture: ActiveGesture, stepOffset: number) => {
    if (gesture.closing || gesture.failed) return
    gesture.stepOffset = stepOffset
    gesture.pending = { kind: "steps", stepOffset }
    const metadata = store.getMetadata(parameterId)
    const startPlainValue = normalizedToPlainValue(
      metadata,
      store.getChoices(parameterId),
      gesture.startNormalized,
    )
    gesture.normalized = plainToNormalizedValue(
      metadata,
      store.getChoices(parameterId),
      startPlainValue + stepOffset * metadata.interval,
    )
    applyTransientValue(gesture, gesture.normalized)
    scheduleFlush(gesture)
  }

  const begin = (kind: GestureKind, normalizedValue: number) => {
    if (!canInteract) return null
    const current = activeRef.current
    if (current)
      return current.kind === kind && !current.closing ? current : null

    const pendingRelease = localGestureReleaseTimers.get(parameterId)
    if (pendingRelease) {
      window.clearTimeout(pendingRelease.timer)
      localGestureReleaseTimers.delete(parameterId)
    }
    const gesture: ActiveGesture = {
      kind,
      gestureId: makeGestureId(parameterId, kind),
      sequence: 0,
      normalized: clamp01(normalizedValue),
      canonicalNormalized: clamp01(normalizedValue),
      stepOffset: 0,
      pending: null,
      frameCancel: null,
      inFlight: null,
      beginPromise: Promise.resolve(false),
      nativeStarted: false,
      streamsPointerUpdates:
        kind === "pointer"
        && superVoxNativeBridge.isUI2ParameterStreamAvailable,
      pointerId: null,
      startY: 0,
      startNormalized: clamp01(normalizedValue),
      pointerScale: 1,
      pointerY: 0,
      pointerFineScale: 1,
      pointerDirty: false,
      wheelTimer: 0,
      closing: false,
      finishPromise: null,
      failed: false,
      pointerStreamFailed: false,
      activityRegistered: true,
      domTargets: captureKnobDomTargets(rootRef.current),
    }
    activeRef.current = gesture
    registerGestureActivity(gesture.gestureId, () => void finishRef.current())
    store.beginLocalGesture(parameterId)
    setDraggingVisual(kind === "pointer")
    gesture.beginPromise = superVoxNativeBridge.beginUI2Gesture({
      parameterId,
      gestureId: gesture.gestureId,
    }).then((result) => {
      if (result?.success) {
        gesture.nativeStarted = true
        if (
          gesture.streamsPointerUpdates
          && gesture.pending
          && !gesture.closing
        )
          scheduleFlush(gesture)
        return true
      }
      gesture.failed = true
      if (activeRef.current === gesture) activeRef.current = null
      restoreGestureVisual(gesture)
      setDraggingVisual(false)
      store.releaseLocalGesture(parameterId)
      releaseGestureActivity(gesture)
      return false
    }).catch(() => {
      gesture.failed = true
      if (activeRef.current === gesture) activeRef.current = null
      restoreGestureVisual(gesture)
      setDraggingVisual(false)
      store.releaseLocalGesture(parameterId)
      releaseGestureActivity(gesture)
      return false
    })
    return gesture
  }

  const finish = () => {
    const gesture = activeRef.current
    if (!gesture) return Promise.resolve()
    if (gesture.finishPromise) return gesture.finishPromise
    gesture.closing = true
    gesture.finishPromise = (async () => {
      try {
        if (gesture.wheelTimer) window.clearTimeout(gesture.wheelTimer)
        if (gesture.frameCancel) {
          gesture.frameCancel()
          gesture.frameCancel = null
        }
        applyLatestPointerSample(gesture)
        const begun = await gesture.beginPromise
        if (gesture.inFlight) await gesture.inFlight

        if (gesture.streamsPointerUpdates) {
          // The end call below is the single authoritative final write. Any
          // unsent frame-coalesced pointer sample is therefore redundant.
          gesture.pending = null
        }
        else {
          // Keep only the latest update while a native request is in flight,
          // then deliver that exact final target before ending the gesture.
          while (gesture.pending && !gesture.failed) {
            const pendingUpdate = gesture.pending
            gesture.pending = null
            await sendPendingNativeRequest(gesture, pendingUpdate)
          }
        }

        let ended: UI2NativeResult | undefined
        if (begun && gesture.nativeStarted) {
          const finalNormalized = gesture.failed
            ? gesture.startNormalized
            : gesture.kind === "pointer"
              ? gesture.normalized
              : gesture.canonicalNormalized
          for (let attempt = 0; attempt < 2; attempt += 1) {
            gesture.sequence += 1
            ended = await superVoxNativeBridge.endUI2Gesture({
              parameterId,
              normalizedValue: finalNormalized,
              gestureId: gesture.gestureId,
              sequence: gesture.sequence,
            })
            if (ended?.success) {
              gesture.nativeStarted = false
              break
            }
          }
        }

        const committed = Boolean(
          !gesture.failed
          && ended?.success
          && Number.isFinite(ended.normalizedValue)
          && Number.isFinite(ended.revision),
        )
        if (committed) {
          gesture.normalized = clamp01(ended!.normalizedValue!)
          gesture.canonicalNormalized = gesture.normalized
          applyKnobDomValue(
            gesture.domTargets,
            rootRef.current,
            parameterId,
            gesture.normalized,
            languageRef.current,
            ended?.value,
          )
          store.endLocalGesture(
            parameterId,
            gesture.normalized,
            ended!.revision!,
          )
          scheduleGestureRelease(store, parameterId)
        }
        else {
          store.releaseLocalGesture(parameterId)
          restoreGestureVisual(
            gesture,
            store.getNormalizedValue(parameterId),
          )
        }
      }
      catch {
        gesture.failed = true
        store.releaseLocalGesture(parameterId)
        restoreGestureVisual(
          gesture,
          store.getNormalizedValue(parameterId),
        )
      }
      finally {
        if (activeRef.current === gesture) activeRef.current = null
        releaseGestureActivity(gesture)
        setDraggingVisual(false)
      }
    })()
    return gesture.finishPromise
  }
  finishRef.current = finish

  const onPointerDown: PointerEventHandler<HTMLDivElement> = (event) => {
    if (!canInteract || event.button !== 0) return
    event.preventDefault()
    event.stopPropagation()
    if (event.detail > 1) return
    event.currentTarget.focus()
    const gesture = begin(
      "pointer",
      store.getInteractionNormalizedValue(parameterId),
    )
    if (!gesture) return
    gesture.pointerId = event.pointerId
    gesture.startY = event.clientY
    gesture.startNormalized = gesture.normalized
    gesture.pointerScale = Math.max(0.0001, getHostViewportState().scale)
    gesture.pointerY = event.clientY
    gesture.pointerFineScale = event.shiftKey || event.altKey ? 0.15 : 1
    gesture.pointerDirty = false
    event.currentTarget.setPointerCapture(event.pointerId)
  }

  const onPointerMove: PointerEventHandler<HTMLDivElement> = (event) => {
    const gesture = activeRef.current
    if (!gesture || gesture.kind !== "pointer" || gesture.pointerId !== event.pointerId)
      return
    event.preventDefault()
    gesture.pointerY = event.clientY
    gesture.pointerFineScale = event.shiftKey || event.altKey ? 0.15 : 1
    gesture.pointerDirty = true
    scheduleFlush(gesture)
  }

  const finishPointer: PointerEventHandler<HTMLDivElement> = (event) => {
    const gesture = activeRef.current
    if (!gesture || gesture.kind !== "pointer" || gesture.pointerId !== event.pointerId)
      return
    gesture.pointerY = event.clientY
    gesture.pointerFineScale = event.shiftKey || event.altKey ? 0.15 : 1
    gesture.pointerDirty = true
    // Pointer ownership ends synchronously. Native gesture teardown may still
    // finish asynchronously, but it must not block a new route-surface press.
    releaseGestureActivity(gesture)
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
        : store.getInteractionNormalizedValue(parameterId),
    )
    if (!gesture || gesture.kind !== "wheel") return
    if (gesture.wheelTimer) window.clearTimeout(gesture.wheelTimer)
    const direction = event.deltaY < 0 ? 1 : -1
    const scale = event.shiftKey || event.altKey ? 0.1 : 1
    scheduleNativeStep(gesture, gesture.stepOffset + direction * scale)
    gesture.wheelTimer = window.setTimeout(() => void finish(), 260)
  }

  const onKeyDown: KeyboardEventHandler<HTMLDivElement> = (event) => {
    if (!canInteract || !supportedGestureKeys.has(event.key)) return
    event.preventDefault()
    const gesture = begin(
      "keyboard",
      store.getInteractionNormalizedValue(parameterId),
    )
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
    if (
      !supportedGestureKeys.has(event.key)
      || activeRef.current?.kind !== "keyboard"
    )
      return
    event.preventDefault()
    void finish()
  }

  const onDoubleClick = (event: React.MouseEvent<HTMLDivElement>) => {
    if (!canInteract) return
    event.preventDefault()
    event.stopPropagation()
    void (async () => {
      await finishRef.current()
      const metadata = store.getMetadata(parameterId)
      const rollbackNormalized = store.getInteractionNormalizedValue(parameterId)
      const rollbackPlainValue = normalizedToPlainValue(
        metadata,
        store.getChoices(parameterId),
        rollbackNormalized,
      )
      const normalized = metadata.defaultNormalizedValue
      if (!Number.isFinite(normalized)) return
      applyKnobDomValue(
        captureKnobDomTargets(rootRef.current),
        rootRef.current,
        parameterId,
        normalized,
        languageRef.current,
        metadata.defaultValue,
      )
      const committed = await performUI2DiscreteGesture(
        store,
        parameterId,
        normalized,
      )
      if (!committed) {
        applyKnobDomValue(
          captureKnobDomTargets(rootRef.current),
          rootRef.current,
          parameterId,
          rollbackNormalized,
          languageRef.current,
          rollbackPlainValue,
        )
      }
    })()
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

  useEffect(
    () => () => {
      void finishRef.current()
    },
    [parameterId],
  )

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
