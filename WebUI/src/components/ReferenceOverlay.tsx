import type { ThemeName } from "../types"

export function ReferenceOverlay({
  theme,
  visible,
  opacity,
}: {
  theme: ThemeName
  visible: boolean
  opacity: number
}) {
  if (!import.meta.env.DEV || !visible) return null

  return (
    <img
      className="reference-overlay"
      src={`/__reference/${theme}.png`}
      alt=""
      aria-hidden="true"
      style={{ opacity: opacity / 100 }}
    />
  )
}
