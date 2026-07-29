import type { ComponentType, MouseEventHandler } from "react"
import { GlowButton } from "../visual-engine/Controls/GlowButton"

type IconButtonProps = {
  label: string
  icon: ComponentType<{ size?: number; strokeWidth?: number }>
  size?: "power" | "square" | "round"
  active?: boolean
  disabled?: boolean
  onClick?: MouseEventHandler<HTMLButtonElement>
}

export function IconButton({
  label,
  icon: Icon,
  size = "square",
  active = false,
  disabled = false,
  onClick,
}: IconButtonProps) {
  return (
    <GlowButton
      type="button"
      className={`icon-button icon-button--${size} ${active ? "is-active" : ""}`}
      aria-label={label}
      title={label}
      disabled={disabled}
      onClick={onClick}
      whileHover={disabled ? undefined : { scale: 1.025 }}
      whileTap={disabled ? undefined : { scale: 0.965 }}
      transition={{ duration: 0.16, ease: [0.22, 1, 0.36, 1] }}
    >
      <Icon size={size === "power" ? 56 : size === "round" ? 42 : 38} strokeWidth={1.6} />
    </GlowButton>
  )
}
