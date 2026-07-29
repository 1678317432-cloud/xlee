import type { ReactNode } from "react"
import { GlassPanel } from "../../visual-engine/Glass/GlassPanel"

export type ModuleCapsuleScale = "large" | "medium"
export type ModuleGlassLevel = "module" | "active"

export function ModuleCapsule({
  title,
  eyebrow,
  controls,
  children,
  className = "",
  beam = false,
  scale = "medium",
  glassLevel = "module",
}: {
  title: string
  eyebrow?: string
  controls?: ReactNode
  children: ReactNode
  className?: string
  beam?: boolean
  scale?: ModuleCapsuleScale
  glassLevel?: ModuleGlassLevel
}) {
  return (
    <GlassPanel
      className={[
        "ui2-module-capsule",
        `ui2-module-capsule--${scale}`,
        `ui2-module-capsule--${glassLevel}-glass`,
        controls ? "ui2-module-capsule--has-controls" : "",
        className,
      ].join(" ")}
      beam={beam}
      beamOptions={{
        size: 78,
        duration: 13,
        delay: 1.6,
        initialOffset: 19,
        borderWidth: 1,
      }}
    >
      <header className="ui2-module-header">
        <div>
          {eyebrow && <span>{eyebrow}</span>}
          <h2>{title}</h2>
        </div>
        {controls && <div className="ui2-module-header__controls">{controls}</div>}
      </header>
      <div className="ui2-module-content">{children}</div>
    </GlassPanel>
  )
}
