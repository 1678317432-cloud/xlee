export type HostViewportState = {
  viewportWidth: number
  viewportHeight: number
  dpr: number
  designWidth: number
  designHeight: number
  scale: number
  offsetX: number
  offsetY: number
  revision: number
}

const initialState: HostViewportState = {
  viewportWidth: 0,
  viewportHeight: 0,
  dpr: 1,
  designWidth: 1920,
  designHeight: 1080,
  scale: 1,
  offsetX: 0,
  offsetY: 0,
  revision: 0,
}

let currentState = initialState
const viewportStateListeners = new Set<(state: HostViewportState) => void>()

export function getHostViewportState() {
  return currentState
}

export function subscribeHostViewportState(
  listener: (state: HostViewportState) => void,
) {
  viewportStateListeners.add(listener)
  return () => {
    viewportStateListeners.delete(listener)
  }
}

function sameGeometry(
  first: HostViewportState,
  second: Omit<HostViewportState, "revision">,
) {
  return first.viewportWidth === second.viewportWidth
    && first.viewportHeight === second.viewportHeight
    && first.dpr === second.dpr
    && first.designWidth === second.designWidth
    && first.designHeight === second.designHeight
    && Math.abs(first.scale - second.scale) <= 0.000001
    && Math.abs(first.offsetX - second.offsetX) <= 0.01
    && Math.abs(first.offsetY - second.offsetY) <= 0.01
}

export function installHostViewportState({
  viewport,
  canvas,
  designWidth,
  designHeight,
}: {
  viewport: HTMLElement
  canvas: HTMLElement
  designWidth: number
  designHeight: number
}) {
  let disposed = false

  const commit = () => {
    if (disposed) return

    const viewportWidth = Math.max(1, viewport.clientWidth)
    const viewportHeight = Math.max(1, viewport.clientHeight)
    const scale = Math.max(
      0.0001,
      Math.min(viewportWidth / designWidth, viewportHeight / designHeight),
    )
    const next = {
      viewportWidth,
      viewportHeight,
      dpr: Math.max(1, window.devicePixelRatio || 1),
      designWidth,
      designHeight,
      scale,
      offsetX: (viewportWidth - designWidth * scale) * 0.5,
      offsetY: (viewportHeight - designHeight * scale) * 0.5,
    }
    if (sameGeometry(currentState, next)) return

    currentState = {
      ...next,
      revision: currentState.revision + 1,
    }

    // ResizeObserver runs before paint. Updating all transform inputs here keeps
    // host size, scale, offsets, and pointer conversion on one revision.
    canvas.style.setProperty("--host-scale", currentState.scale.toFixed(8))
    canvas.style.setProperty("--host-offset-x", `${currentState.offsetX.toFixed(3)}px`)
    canvas.style.setProperty("--host-offset-y", `${currentState.offsetY.toFixed(3)}px`)
    canvas.style.setProperty("--host-dpr", currentState.dpr.toFixed(3))
    canvas.dataset.viewportRevision = String(currentState.revision)
    for (const listener of viewportStateListeners) listener(currentState)
  }

  commit()
  const observer = new ResizeObserver(commit)
  observer.observe(viewport)
  window.visualViewport?.addEventListener("resize", commit, { passive: true })
  window.addEventListener("resize", commit, { passive: true })

  return () => {
    disposed = true
    observer.disconnect()
    window.visualViewport?.removeEventListener("resize", commit)
    window.removeEventListener("resize", commit)
  }
}
