import { useEffect, useSyncExternalStore } from "react"
import type { NativeTempoState } from "../../bridge/superVoxNativeBridge"
import { superVoxNativeBridge } from "../../bridge/superVoxNativeBridge"
import type { LocaleDictionary } from "../../i18n"
import { useUI2ParameterContext } from "../UI2ParameterContext"

const fallbackTempoState: NativeTempoState = Object.freeze({
  bpm: 120,
  source: "fallback",
  hostTempoValid: false,
  tapEnabled: true,
  revision: 0,
})

class DelayTempoStore {
  private state = fallbackTempoState
  private readonly listeners = new Set<() => void>()

  readonly getSnapshot = () => this.state

  readonly subscribe = (listener: () => void) => {
    this.listeners.add(listener)
    return () => {
      this.listeners.delete(listener)
    }
  }

  apply(next: NativeTempoState | undefined) {
    if (!next || next.revision < this.state.revision) return
    const bpm = Number.isFinite(next.bpm)
      ? Math.max(30, Math.min(300, next.bpm))
      : 120
    const source = next.source === "host" || next.source === "tap"
      ? next.source
      : "fallback"
    const normalized: NativeTempoState = {
      bpm,
      source,
      hostTempoValid: Boolean(next.hostTempoValid),
      tapEnabled: Boolean(next.tapEnabled),
      revision: next.revision,
    }
    if (
      normalized.revision === this.state.revision
      && normalized.bpm === this.state.bpm
      && normalized.source === this.state.source
      && normalized.hostTempoValid === this.state.hostTempoValid
      && normalized.tapEnabled === this.state.tapEnabled
    ) return

    this.state = normalized
    for (const listener of this.listeners) listener()
  }
}

const delayTempoStore = new DelayTempoStore()
let nextTapSequence = 0

export function DelayTapTempoControl({
  locale,
}: {
  locale: LocaleDictionary
}) {
  const { nativeBridgeAvailable } = useUI2ParameterContext()
  const tempo = useSyncExternalStore(
    delayTempoStore.subscribe,
    delayTempoStore.getSnapshot,
    delayTempoStore.getSnapshot,
  )

  useEffect(() => {
    const unsubscribe = superVoxNativeBridge.subscribeUI2TempoState(
      (state) => delayTempoStore.apply(state),
    )
    void superVoxNativeBridge.requestUI2TempoState().then(
      (state) => delayTempoStore.apply(state),
    )
    return unsubscribe
  }, [])

  const sourceLabel = locale.ui2.tempo[tempo.source]
  const bpmLabel = Math.round(tempo.bpm).toString()
  return (
    <button
      type="button"
      className="ui2-delay-tap"
      disabled={!nativeBridgeAvailable || !tempo.tapEnabled}
      data-param-control
      data-tempo-source={tempo.source}
      aria-label={`${bpmLabel} BPM, ${locale.ui2.tempo.tapAction}, ${sourceLabel}`}
      onClick={() => {
        nextTapSequence += 1
        void superVoxNativeBridge.delayTap(nextTapSequence).then(
          (state) => delayTempoStore.apply(state),
        )
      }}
    >
      <span className="ui2-delay-tap__bpm">
        <strong>{bpmLabel}</strong>
        <small>BPM</small>
      </span>
      <span className="ui2-delay-tap__action">TAP</span>
      <span className="ui2-delay-tap__source">{sourceLabel}</span>
    </button>
  )
}
