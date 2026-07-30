import { Profiler, StrictMode } from "react"
import { createRoot } from "react-dom/client"
import { App } from "./App"
import { stabilityTelemetry } from "./stability/StabilityTelemetry"
import "./styles.css"

stabilityTelemetry.install()

createRoot(document.getElementById("root")!).render(
  <StrictMode>
    <Profiler
      id="App"
      onRender={(id, _phase, actualDuration) => {
        stabilityTelemetry.recordCommit(id, actualDuration)
      }}
    >
      <App />
    </Profiler>
  </StrictMode>,
)
