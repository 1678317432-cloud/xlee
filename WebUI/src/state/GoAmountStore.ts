import { useSyncExternalStore } from "react"

function clamp(value: number) {
  return Math.max(0, Math.min(1, Number.isFinite(value) ? value : 0))
}

class GoAmountStore {
  private value = 0
  private readonly listeners = new Set<() => void>()

  getSnapshot = () => this.value

  subscribe = (listener: () => void) => {
    this.listeners.add(listener)
    return () => this.listeners.delete(listener)
  }

  set(nextValue: number) {
    const next = clamp(nextValue)
    if (Math.abs(next - this.value) <= 0.000001) return
    this.value = next
    this.listeners.forEach((listener) => listener())
  }
}

export const goAmountStore = new GoAmountStore()

export function useGoAmount() {
  return useSyncExternalStore(
    goAmountStore.subscribe,
    goAmountStore.getSnapshot,
    goAmountStore.getSnapshot,
  )
}
