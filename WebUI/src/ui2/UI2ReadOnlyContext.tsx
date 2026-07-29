import { createContext, useContext, type ReactNode } from "react"
import type { UI2ParameterSnapshot } from "./UI2ParameterSchema"

type UI2ReadOnlyContextValue = {
  snapshot: UI2ParameterSnapshot
  nativeBridgeAvailable: boolean
}

const UI2ReadOnlyContext = createContext<UI2ReadOnlyContextValue | null>(null)

export function UI2ReadOnlyProvider({
  snapshot,
  nativeBridgeAvailable,
  children,
}: UI2ReadOnlyContextValue & { children: ReactNode }) {
  return (
    <UI2ReadOnlyContext.Provider value={{ snapshot, nativeBridgeAvailable }}>
      {children}
    </UI2ReadOnlyContext.Provider>
  )
}

export function useUI2ReadOnly() {
  const context = useContext(UI2ReadOnlyContext)
  if (!context)
    throw new Error("UI2 read-only components require UI2ReadOnlyProvider")
  return context
}
