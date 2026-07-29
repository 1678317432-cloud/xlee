import { useEffect, useRef, useState } from "react"
import type { LocaleDictionary } from "../i18n"
import type { LanguageName } from "../types"
import { superVoxNativeBridge } from "../bridge/superVoxNativeBridge"
import { useUI2ReadOnly } from "./UI2ReadOnlyContext"
import type { UI2ParameterId, UI2ParameterReading } from "./UI2ParameterSchema"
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
  const { snapshot, nativeBridgeAvailable } = useUI2ReadOnly()
  const sourceOrder = sanitizeOrder(snapshot.routing.modules)
  const sourceOrderKey = sourceOrder.join("-")
  const [order, setOrder] = useState<RouteModuleIndex[]>(sourceOrder)
  const [draggingModule, setDraggingModule] = useState<RouteModuleIndex | null>(null)
  const [dropTargetModule, setDropTargetModule] = useState<RouteModuleIndex | null>(null)
  const [isCommitting, setIsCommitting] = useState(false)
  const orderRef = useRef(order)
  const draggingRef = useRef<RouteModuleIndex | null>(null)
  const dropHandledRef = useRef(false)

  useEffect(() => {
    orderRef.current = order
  }, [order])

  useEffect(() => {
    if (draggingRef.current === null && !isCommitting) {
      orderRef.current = sourceOrder
      setOrder(sourceOrder)
    }
  }, [sourceOrderKey])

  const persistOrder = async (nextOrder: RouteModuleIndex[]) => {
    if (!nativeBridgeAvailable) return
    setIsCommitting(true)
    const compatibilityOrder = nextOrder.indexOf(1) < nextOrder.indexOf(0) ? 1 : 0
    const writes = [
      ...nextOrder.map((moduleIndex, position) => ({
        parameterId: routeParameterIds[position],
        normalized: moduleIndex / 4,
      })),
      { parameterId: "ROUTING_ORDER" as UI2ParameterId, normalized: compatibilityOrder },
    ]
    const started: UI2ParameterId[] = []
    try {
      for (const write of writes) {
        if (await superVoxNativeBridge.beginGesture(write.parameterId))
          started.push(write.parameterId)
      }
      for (const write of writes)
        await superVoxNativeBridge.setParameter(write.parameterId, write.normalized)
    }
    catch {
      orderRef.current = sourceOrder
      setOrder(sourceOrder)
    }
    finally {
      for (const parameterId of started.reverse())
        await superVoxNativeBridge.endGesture(parameterId).catch(() => false)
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
    orderRef.current = next
    setOrder(next)
    return next
  }

  const finishDrop = (
    event: React.DragEvent,
    targetModule?: RouteModuleIndex,
  ) => {
    event.preventDefault()
    event.stopPropagation()
    dropHandledRef.current = true
    const sourceModule = draggingRef.current
    const committedOrder = targetModule === undefined
      ? orderRef.current
      : previewMove(sourceModule, targetModule)
    draggingRef.current = null
    setDraggingModule(null)
    setDropTargetModule(null)
    void persistOrder(committedOrder)
  }

  return (
    <div
      className="ui2-routable-module-row"
      role="list"
      aria-label={locale.ui2.routing.editor}
      data-route-order={order.join(",")}
      data-route-source={nativeBridgeAvailable ? "apvts" : "preview"}
      onDragOver={(event) => event.preventDefault()}
      onDrop={finishDrop}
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
          draggable={!isCommitting}
          aria-grabbed={draggingModule === moduleIndex}
          data-module-index={moduleIndex}
          data-route-position={position}
          data-parameter-id={routeParameterIds[position]}
          onDragStart={(event) => {
            dropHandledRef.current = false
            draggingRef.current = moduleIndex
            setDraggingModule(moduleIndex)
            setDropTargetModule(null)
            event.dataTransfer.effectAllowed = "move"
            event.dataTransfer.setData("text/plain", String(moduleIndex))
          }}
          onDragEnter={() => {
            if (draggingRef.current !== null && draggingRef.current !== moduleIndex)
              setDropTargetModule(moduleIndex)
          }}
          onDragOver={(event) => {
            event.preventDefault()
          }}
          onDragLeave={(event) => {
            const nextTarget = event.relatedTarget
            if (!(nextTarget instanceof Node) || !event.currentTarget.contains(nextTarget))
              setDropTargetModule((current) => current === moduleIndex ? null : current)
          }}
          onDrop={(event) => finishDrop(event, moduleIndex)}
          onDragEnd={() => {
            if (!dropHandledRef.current) {
              orderRef.current = sourceOrder
              setOrder(sourceOrder)
            }
            dropHandledRef.current = false
            draggingRef.current = null
            setDraggingModule(null)
            setDropTargetModule(null)
          }}
        >
          {renderModule(moduleIndex)}
        </div>
      ))}
    </div>
  )
}
