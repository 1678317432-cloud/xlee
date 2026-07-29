import type { ReactNode } from "react"
import { GlassPanel } from "../../visual-engine/Glass/GlassPanel"

export type ModuleCapsuleScale = "large" | "medium"
export type ModuleGlassLevel = "module" | "active"

function beamSeed(value: string) {
  return [...value].reduce((seed, character) => (
    (seed * 31 + character.charCodeAt(0)) % 997
  ), 17)
}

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
  const seed = beamSeed(className || title)
  const activeGlass = glassLevel === "active"

  return (
    <GlassPanel
      className={[
        "ui2-module-capsule",
        "ui2-premium-glass-panel",
        `ui2-module-capsule--${scale}`,
        `ui2-module-capsule--${glassLevel}-glass`,
        controls ? "ui2-module-capsule--has-controls" : "",
        className,
      ].join(" ")}
      data-glass-level={glassLevel}
      data-module-scale={scale}
      beam={beam}
      beamOptions={{
        size: activeGlass ? 82 : 68,
        duration: (activeGlass ? 14.5 : 16.5) + (seed % 4) * 0.35,
        delay: (seed % 9) * 0.31,
        initialOffset: (seed * 17) % 100,
        borderWidth: activeGlass ? 1.05 : 0.82,
        reverse: seed % 2 === 0,
        className: [
          "ui2-module-border-beam",
          activeGlass
            ? "ui2-module-border-beam--active"
            : "ui2-module-border-beam--module",
        ].join(" "),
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
