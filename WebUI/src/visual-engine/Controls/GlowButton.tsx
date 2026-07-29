import { motion, type HTMLMotionProps } from "motion/react"
import type { ReactNode } from "react"

export function GlowButton({
  children,
  className = "",
  type = "button",
  ...props
}: HTMLMotionProps<"button"> & {
  children: ReactNode
}) {
  return (
    <motion.button
      type={type}
      className={`glow-button ${className}`.trim()}
      {...props}
    >
      {children}
    </motion.button>
  )
}
