import { useEffect, useRef, useState } from "react"
import type { LocaleDictionary } from "../i18n"
import type { LanguageName } from "../types"
import { superVoxNativeBridge } from "../bridge/superVoxNativeBridge"
import { getHostViewportState } from "../layout/HostViewportState"
import {
  sharedMotionClock,
  VisualFramePhase,
} from "../visual-engine/Motion/MotionClock"
import {
  useUI2Parameter,
  useUI2ParameterContext,
} from "./UI2ParameterContext"
import type { UI2ParameterId, UI2ParameterReading } from "./UI2ParameterSchema"
import { isUI2ParameterGestureActive } from "./useUI2ParameterGesture"
import { AirModule } from "./modules/AirModule"
import { CompressorModule } from "./modules/CompressorModule"
import { FiveBandEqModule } from "./modules/FiveBandEqModule"
import { SmartCorrectionModule } from "./modules/SmartCorrectionModule"
import { TapeModule } from "./modules/TapeModule"

type RouteModuleIndex = 0 | 1 | 2 | 3 | 4

const defaultOrder: RouteModuleIndex[] = [0, 1, 2, 3, 4]
const routeParameterIds: UI2ParameterId[] = [
  "ROUTE_MODULE_0",
  "ROUTE_MODULE_1",
  "ROUTE_MODULE_2",
  "ROUTE_MODULE_3",
  "ROUTE_MODULE_4",
]
const moduleSlugs = ["eq", "compressor", "air", "smart", "tape"] as const
const routeDragBlockedSelector = [
  "[data-param-control]",
  "button",
  "input",
  "select",
  "textarea",
  "a",
  "[role='slider']",
  "[role='switch']",
  "[role='button']",
  "[contenteditable='true']",
].join(",")

type RouteDragCandidate = {
  pointerId: number
  sourceModule: RouteModuleIndex
  startX: number
  startY: number
  startOrder: RouteModuleIndex[]
  captureElement: HTMLDivElement
  dragging: boolean
  latestX: number
  latestY: number
  frameCancel: (() => void) | null
}

function sanitizeOrder(readings: UI2ParameterReading[]) {
  const used = new Set<RouteModuleIndex>()
  const result: RouteModuleIndex[] = []
  readings.forEach((reading) => {
    const moduleIndex = Math.max(0, Math.min(4, Math.round(reading.value))) as RouteModuleIndex
    if (!used.has(moduleIndex)) {
      used.add(moduleIndex)
      result.push(moduleIndex)
    }
  })
  defaultOrder.forEach((moduleIndex) => {
    if (!used.has(moduleIndex)) result.push(moduleIndex)
  })
  return result
}

function moveModule(
  order: RouteModuleIndex[],
  moduleIndex: RouteModuleIndex,
  targetIndex: RouteModuleIndex,
) {
  const from = order.indexOf(moduleIndex)
  const to = order.indexOf(targetIndex)
  if (from < 0 || to < 0 || from === to) return order
  const next = [...order]
  const [item] = next.splice(from, 1)
  next.splice(to, 0, item)
  return next
}

export function RoutableModuleRow({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  const { nativeBridgeAvailable } = useUI2ParameterContext()
  const routeReadings = [
    useUI2Parameter("ROUTE_MODULE_0"),
    useUI2Parameter("ROUTE_MODULE_1"),
    useUI2Parameter("ROUTE_MODULE_2"),
    useUI2Parameter("ROUTE_MODULE_3"),
    useUI2Parameter("ROUTE_MODULE_4"),
  ]
  const sourceOrder = sanitizeOrder(routeReadings)
  const sourceOrderKey = sourceOrder.join("-")
  const [order, setOrder] = useState<RouteModuleIndex[]>(sourceOrder)
  const [draggingModule, setDraggingModule] = useState<RouteModuleIndex | null>(null)
  const [dropTargetModule, setDropTargetModule] = useState<RouteModuleIndex | null>(null)
  const [isCommitting, setIsCommitting] = useState(false)
  const orderRef = useRef(order)
  const draggingRef = useRef<RouteModuleIndex | null>(null)
  const dropTargetRef = useRef<RouteModuleIndex | null>(null)
  const rowRef = useRef<HTMLDivElement>(null)
  const routeDragCleanupRef = useRef<(() => void) | null>(null)

  useEffect(() => {
    orderRef.current = order
  }, [order])

  useEffect(() => {
    if (draggingRef.current === null && !isCommitting) {
      orderRef.current = sourceOrder
      setOrder(sourceOrder)
    }
  }, [sourceOrderKey])

  useEffect(() => () => routeDragCleanupRef.current?.(), [])

  const persistOrder = async (nextOrder: RouteModuleIndex[]) => {
    if (!nativeBridgeAvailable) return
    setIsCommitting(true)
    try {
      const result = await superVoxNativeBridge.setUI2RoutingPermutation(nextOrder)
      if (!result?.success) {
        orderRef.current = sourceOrder
        setOrder(sourceOrder)
      }
    }
    catch {
      orderRef.current = sourceOrder
      setOrder(sourceOrder)
    }
    finally {
      setIsCommitting(false)
    }
  }

  const renderModule = (moduleIndex: RouteModuleIndex) => {
    if (moduleIndex === 0)
      return <FiveBandEqModule locale={locale} language={language} />
    if (moduleIndex === 1)
      return <CompressorModule locale={locale} language={language} />
    if (moduleIndex === 2)
      return <AirModule locale={locale} language={language} />
    if (moduleIndex === 3)
      return <SmartCorrectionModule locale={locale} language={language} />
    return <TapeModule locale={locale} language={language} />
  }

  const previewMove = (
    sourceModule: RouteModuleIndex | null,
    targetModule: RouteModuleIndex,
  ) => {
    if (sourceModule === null || sourceModule === targetModule) return orderRef.current
    const next = moveModule(orderRef.current, sourceModule, targetModule)
    if (next.join("-") === orderRef.current.join("-")) return orderRef.current
    orderRef.current = next
    setOrder(next)
    return next
  }

  const beginRouteCandidate = (
    event: React.PointerEvent<HTMLDivElement>,
    moduleIndex: RouteModuleIndex,
  ) => {
    if (
      !nativeBridgeAvailable
      || isCommitting
      || !event.isPrimary
      || event.button !== 0
      || isUI2ParameterGestureActive()
    )
      return

    const target = event.target
    if (!(target instanceof Element)) return
    if (target.closest(routeDragBlockedSelector)) return
    if (!event.currentTarget.hasAttribute("data-route-drag-surface")) return

    routeDragCleanupRef.current?.()
    const candidate: RouteDragCandidate = {
      pointerId: event.pointerId,
      sourceModule: moduleIndex,
      startX: event.clientX,
      startY: event.clientY,
      startOrder: [...orderRef.current],
      captureElement: event.currentTarget,
      dragging: false,
      latestX: event.clientX,
      latestY: event.clientY,
      frameCancel: null,
    }

    const cleanup = () => {
      candidate.frameCancel?.()
      candidate.frameCancel = null
      window.removeEventListener("pointermove", handlePointerMove)
      window.removeEventListener("pointerup", handlePointerUp)
      window.removeEventListener("pointercancel", handlePointerCancel)
      if (routeDragCleanupRef.current === cleanup)
        routeDragCleanupRef.current = null
    }

    const finishVisualState = () => {
      draggingRef.current = null
      dropTargetRef.current = null
      setDraggingModule(null)
      setDropTargetModule(null)
      if (candidate.captureElement.hasPointerCapture(candidate.pointerId))
        candidate.captureElement.releasePointerCapture(candidate.pointerId)
    }

    const moduleUnderPointer = (clientX: number, clientY: number) => {
      const hit = document.elementFromPoint(clientX, clientY)
      const module = hit?.closest<HTMLElement>("[data-route-draggable-module]")
      if (!module || !rowRef.current?.contains(module)) return null
      const rawIndex = Number(module.dataset.moduleIndex)
      return Number.isInteger(rawIndex) && rawIndex >= 0 && rawIndex <= 4
        ? rawIndex as RouteModuleIndex
        : null
    }

    const processLatestPointer = () => {
      const logicalDistance = Math.hypot(
        candidate.latestX - candidate.startX,
        candidate.latestY - candidate.startY,
      ) / Math.max(0.0001, getHostViewportState().scale)

      if (!candidate.dragging) {
        if (logicalDistance < 5 || isUI2ParameterGestureActive()) return
        candidate.dragging = true
        draggingRef.current = candidate.sourceModule
        setDraggingModule(candidate.sourceModule)
        candidate.captureElement.setPointerCapture(candidate.pointerId)
      }

      const targetModule = moduleUnderPointer(
        candidate.latestX,
        candidate.latestY,
      )
      if (targetModule === null || targetModule === candidate.sourceModule) {
        if (dropTargetRef.current !== null) {
          dropTargetRef.current = null
          setDropTargetModule(null)
        }
        return
      }
      if (dropTargetRef.current !== targetModule) {
        dropTargetRef.current = targetModule
        setDropTargetModule(targetModule)
      }
      previewMove(candidate.sourceModule, targetModule)
    }

    const schedulePointerFrame = () => {
      if (candidate.frameCancel) return
      let unsubscribe: () => void = () => undefined
      unsubscribe = sharedMotionClock.subscribe(() => {
        unsubscribe()
        if (candidate.frameCancel === unsubscribe)
          candidate.frameCancel = null
        processLatestPointer()
      }, VisualFramePhase.Pointer)
      candidate.frameCancel = unsubscribe
    }

    const handlePointerMove = (pointerEvent: PointerEvent) => {
      if (pointerEvent.pointerId !== candidate.pointerId) return
      pointerEvent.preventDefault()
      candidate.latestX = pointerEvent.clientX
      candidate.latestY = pointerEvent.clientY
      schedulePointerFrame()
    }

    const handlePointerUp = (pointerEvent: PointerEvent) => {
      if (pointerEvent.pointerId !== candidate.pointerId) return
      candidate.latestX = pointerEvent.clientX
      candidate.latestY = pointerEvent.clientY
      candidate.frameCancel?.()
      candidate.frameCancel = null
      processLatestPointer()
      cleanup()
      const shouldCommit = candidate.dragging
        && orderRef.current.join("-") !== candidate.startOrder.join("-")
      const committedOrder = [...orderRef.current]
      finishVisualState()
      if (shouldCommit) void persistOrder(committedOrder)
    }

    const handlePointerCancel = (pointerEvent: PointerEvent) => {
      if (pointerEvent.pointerId !== candidate.pointerId) return
      cleanup()
      orderRef.current = candidate.startOrder
      setOrder(candidate.startOrder)
      finishVisualState()
    }

    window.addEventListener("pointermove", handlePointerMove, { passive: false })
    window.addEventListener("pointerup", handlePointerUp)
    window.addEventListener("pointercancel", handlePointerCancel)
    routeDragCleanupRef.current = cleanup
  }

  return (
    <div
      ref={rowRef}
      className="ui2-routable-module-row"
      role="list"
      aria-label={locale.ui2.routing.editor}
      data-route-order={order.join(",")}
      data-route-source={nativeBridgeAvailable ? "apvts" : "preview"}
    >
      {order.map((moduleIndex, position) => (
        <div
          className={[
            "ui2-route-module",
            `ui2-route-module--${moduleSlugs[moduleIndex]}`,
            draggingModule === moduleIndex ? "is-dragging" : "",
            dropTargetModule === moduleIndex ? "is-drop-target" : "",
            isCommitting ? "is-committing" : "",
          ].join(" ")}
          key={moduleIndex}
          role="listitem"
          aria-grabbed={draggingModule === moduleIndex}
          data-route-draggable-module
          data-route-drag-surface
          data-module-index={moduleIndex}
          data-route-position={position}
          data-parameter-id={routeParameterIds[position]}
          onPointerDown={(event) => beginRouteCandidate(event, moduleIndex)}
        >
          {renderModule(moduleIndex)}
        </div>
      ))}
    </div>
  )
}
