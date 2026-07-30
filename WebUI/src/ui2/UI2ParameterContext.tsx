import {
  createContext,
  useContext,
  useMemo,
  useSyncExternalStore,
  type ReactNode,
} from "react"
import {
  UI2ParameterSchema,
  type UI2ParameterId,
} from "./UI2ParameterSchema"
import { UI2ParameterStore } from "./UI2ParameterStore"

type UI2ParameterContextValue = {
  store: UI2ParameterStore
  nativeBridgeAvailable: boolean
}

const UI2ParameterContext = createContext<UI2ParameterContextValue | null>(null)

export function UI2ParameterProvider({
  store,
  nativeBridgeAvailable,
  children,
}: UI2ParameterContextValue & { children: ReactNode }) {
  const value = useMemo(
    () => ({ store, nativeBridgeAvailable }),
    [store, nativeBridgeAvailable],
  )
  return (
    <UI2ParameterContext.Provider value={value}>
      {children}
    </UI2ParameterContext.Provider>
  )
}

export function useUI2ParameterContext() {
  const context = useContext(UI2ParameterContext)
  if (!context)
    throw new Error("UI2 controls require UI2ParameterProvider")
  return context
}

export function useUI2Parameter(parameterId: UI2ParameterId) {
  const { store } = useUI2ParameterContext()
  return useSyncExternalStore(
    (listener) => store.subscribeParameter(parameterId, listener),
    () => store.getReading(parameterId),
    () => store.getReading(parameterId),
  )
}

export function useUI2ParameterEnabled(parameterId: UI2ParameterId) {
  const { store } = useUI2ParameterContext()
  const enabledState = UI2ParameterSchema[parameterId]
    .enabledState as UI2ParameterId | null
  return useSyncExternalStore(
    (listener) => enabledState
      ? store.subscribeParameter(enabledState, listener)
      : () => undefined,
    () => enabledState ? store.getPlainValue(enabledState) >= 0.5 : true,
    () => enabledState ? store.getPlainValue(enabledState) >= 0.5 : true,
  )
}

export function useUI2StoreSnapshot() {
  const { store } = useUI2ParameterContext()
  return useSyncExternalStore(store.subscribe, store.getSnapshot, store.getSnapshot)
}
