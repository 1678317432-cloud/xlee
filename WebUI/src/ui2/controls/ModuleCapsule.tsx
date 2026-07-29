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
  beam = true,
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
  const activeGlass = glassLevel === "active"

  return (
    <GlassPanel
      className={[
        "ui2-module-capsule",
        "ui2-premium-glass-panel",
        "module-glass",
        `ui2-module-capsule--${scale}`,
        `ui2-module-capsule--${glassLevel}-glass`,
        controls ? "ui2-module-capsule--has-controls" : "",
        className,
      ].join(" ")}
      data-glass-level={glassLevel}
      data-module-scale={scale}
      beam={beam}
      beamOptions={{
        size: 74,
        duration: 16,
        delay: 0,
        initialOffset: 28,
        borderWidth: activeGlass ? 0.95 : 0.78,
        reverse: false,
        className: [
          "ui2-module-border-beam",
          activeGlass
            ? "ui2-module-border-beam--active"
            : "ui2-module-border-beam--module",
        ].join(" "),
      }}
    >
      <div aria-hidden="true" className="ui2-module-glass__body glass-body" />
      <div aria-hidden="true" className="ui2-module-glass__refraction glass-refraction" />
      <div aria-hidden="true" className="ui2-module-glass__reflection glass-inner-reflection" />
      <div aria-hidden="true" className="ui2-module-glass__specular glass-specular" />
      <div className="ui2-module-glass__content glass-content">
        <header className="ui2-module-header">
          <div>
            {eyebrow && <span>{eyebrow}</span>}
            <h2>{title}</h2>
          </div>
          {controls && <div className="ui2-module-header__controls">{controls}</div>}
        </header>
        <div className="ui2-module-content">{children}</div>
      </div>
    </GlassPanel>
  )
}
