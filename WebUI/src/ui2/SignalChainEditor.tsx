import { useState } from "react"
import { ArrowRight, GripVertical, Route } from "lucide-react"
import type { LocaleDictionary } from "../i18n"
import type { LanguageName } from "../types"
import { GlassPanel } from "../visual-engine/Glass/GlassPanel"
import { useUI2ReadOnly } from "./UI2ReadOnlyContext"
import { formatUI2Parameter } from "./UI2ParameterSchema"

function moveItem(order: number[], from: number, to: number) {
  if (from === to) return order
  const next = [...order]
  const [item] = next.splice(from, 1)
  next.splice(to, 0, item)
  return next
}

export function SignalChainEditor({
  locale,
  language,
}: {
  locale: LocaleDictionary
  language: LanguageName
}) {
  const { snapshot } = useUI2ReadOnly()
  const sourceOrder = snapshot.routing.modules.map((reading) => (
    Math.max(0, Math.min(4, Math.round(reading.value)))
  ))
  const [draggingIndex, setDraggingIndex] = useState<number | null>(null)
  const [previewOrder, setPreviewOrder] = useState<number[] | null>(null)
  const displayedOrder = previewOrder ?? sourceOrder
  const moduleNames = locale.ui2.routing.modules
  const compatibilityOrder = formatUI2Parameter(
    "ROUTING_ORDER",
    snapshot.routing.order.value,
    language,
  ).value

  const finishPreview = () => {
    setDraggingIndex(null)
    setPreviewOrder(null)
  }

  return (
    <GlassPanel
      className="ui2-signal-chain"
      beam
      beamOptions={{
        size: 82,
        duration: 13.5,
        delay: 2.1,
        initialOffset: 44,
        borderWidth: 1,
      }}
    >
      <div className="ui2-signal-chain__identity">
        <Route size={17} strokeWidth={1.6} aria-hidden="true" />
        <span>
          <small>{locale.ui2.moduleGroups.flow}</small>
          <strong>{locale.ui2.routing.editor}</strong>
        </span>
      </div>
      <div
        className="ui2-signal-chain__track"
        role="list"
        aria-label={locale.ui2.routing.editor}
        aria-describedby="ui2-signal-chain-hint"
        data-routing-order={snapshot.routing.order.value}
        onDragOver={(event) => event.preventDefault()}
        onDrop={(event) => {
          event.preventDefault()
          finishPreview()
        }}
        onDragEnd={finishPreview}
      >
        {displayedOrder.map((moduleIndex, position) => (
          <span className="ui2-signal-chain__segment" key={moduleIndex}>
            <span
              className={`ui2-signal-chain__node ${draggingIndex === position ? "is-dragging" : ""}`}
              role="listitem"
              draggable
              data-module-index={moduleIndex}
              data-parameter-id={`ROUTE_MODULE_${position}`}
              onDragStart={(event) => {
                event.dataTransfer.effectAllowed = "move"
                event.dataTransfer.setData("text/plain", String(position))
                setDraggingIndex(position)
                setPreviewOrder(sourceOrder)
              }}
              onDragEnter={() => {
                if (draggingIndex === null || draggingIndex === position) return
                setPreviewOrder((current) => moveItem(
                  current ?? sourceOrder,
                  draggingIndex,
                  position,
                ))
                setDraggingIndex(position)
              }}
              onDragOver={(event) => {
                event.preventDefault()
                event.dataTransfer.dropEffect = "move"
              }}
              onDrop={(event) => {
                event.preventDefault()
                finishPreview()
              }}
              onDragEnd={finishPreview}
            >
              <GripVertical size={13} strokeWidth={1.5} aria-hidden="true" />
              <strong>{moduleNames[moduleIndex]}</strong>
              <small>{String(position + 1).padStart(2, "0")}</small>
            </span>
            {position < displayedOrder.length - 1 && (
              <ArrowRight size={15} strokeWidth={1.4} aria-hidden="true" />
            )}
          </span>
        ))}
      </div>
      <div className="ui2-signal-chain__meta">
        <strong>{compatibilityOrder}</strong>
        <span id="ui2-signal-chain-hint">{locale.ui2.routing.dragPreviewHint}</span>
      </div>
    </GlassPanel>
  )
}
