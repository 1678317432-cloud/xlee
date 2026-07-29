import { createContext, useContext, type ReactNode } from "react"
import type { VisualState, VisualTheme } from "../types"
import { blueTheme } from "./BlueTheme"
import { goldTheme } from "./GoldTheme"

export const visualThemes = {
  blue: blueTheme,
  gold: goldTheme,
} as const

type VisualThemeContextValue = {
  state: VisualState
  theme: VisualTheme
}

const VisualThemeContext = createContext<VisualThemeContextValue | null>(null)

export function ThemeProvider({
  state,
  children,
}: {
  state: VisualState
  children: ReactNode
}) {
  return (
    <VisualThemeContext.Provider
      value={{ state, theme: visualThemes[state.theme] }}
    >
      {children}
    </VisualThemeContext.Provider>
  )
}

export function useVisualState() {
  const context = useContext(VisualThemeContext)
  if (!context)
    throw new Error("Visual Engine components require ThemeProvider")
  return context.state
}

export function useVisualTheme() {
  const context = useContext(VisualThemeContext)
  if (!context)
    throw new Error("Visual Engine components require ThemeProvider")
  return context.theme
}
