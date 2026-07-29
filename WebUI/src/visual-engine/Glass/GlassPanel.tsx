import type { HTMLAttributes, ReactNode } from "react"
import { BorderBeam, type BorderBeamProps } from "../BorderBeam/BorderBeam"

export type GlassPanelProps = HTMLAttributes<HTMLDivElement> & {
  children: ReactNode
  beam?: boolean
  beamOptions?: BorderBeamProps
  quiet?: boolean
}

export function GlassPanel({
  children,
  beam = false,
  beamOptions,
  quiet = false,
  className = "",
  ...props
}: GlassPanelProps) {
  return (
    <div className={`glass-panel ${quiet ? "glass-panel--quiet" : ""} ${className}`} {...props}>
      {children}
      {beam && <BorderBeam {...beamOptions} />}
    </div>
  )
}

export const GlowFrame = GlassPanel
