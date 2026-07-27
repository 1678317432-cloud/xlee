import fs from "node:fs"
import path from "node:path"
import { defineConfig, type Plugin } from "vite"
import react from "@vitejs/plugin-react"

const referenceFiles: Record<string, string> = {
  "/__reference/blue.png": "references/supervox-ui1-blue-reference.png",
  "/__reference/gold.png": "references/supervox-ui1-gold-reference.png",
}

function developmentReferenceOverlay(): Plugin {
  return {
    name: "supervox-development-reference-overlay",
    apply: "serve",
    configureServer(server) {
      server.middlewares.use((request, response, next) => {
        const relativePath = request.url ? referenceFiles[request.url] : undefined
        if (!relativePath) {
          next()
          return
        }

        const absolutePath = path.resolve(import.meta.dirname, relativePath)
        if (!fs.existsSync(absolutePath)) {
          response.statusCode = 404
          response.end()
          return
        }

        response.setHeader("Content-Type", "image/png")
        response.setHeader("Cache-Control", "no-store")
        fs.createReadStream(absolutePath).pipe(response)
      })
    },
  }
}

export default defineConfig({
  plugins: [react(), developmentReferenceOverlay()],
  build: {
    outDir: "dist",
    emptyOutDir: true,
    sourcemap: false,
  },
  server: {
    strictPort: true,
  },
})
