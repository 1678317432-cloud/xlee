function clamp(value: number) {
  return Math.max(0, Math.min(1, Number.isFinite(value) ? value : 0))
}

class GoAmountStore {
  private value = 0
  private readonly listeners = new Set<(value: number) => void>()

  getSnapshot = () => this.value

  subscribe = (listener: (value: number) => void) => {
    this.listeners.add(listener)
    return () => {
      this.listeners.delete(listener)
    }
  }

  set(nextValue: number) {
    const next = clamp(nextValue)
    if (Math.abs(next - this.value) <= 0.000001) return
    this.value = next
    this.listeners.forEach((listener) => listener(next))
  }
}

export const goAmountStore = new GoAmountStore()
