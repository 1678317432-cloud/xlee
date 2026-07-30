import { execFileSync } from "node:child_process"
import { createHash } from "node:crypto"
import fs from "node:fs"
import path from "node:path"
import { defineConfig, type Plugin } from "vite"
import react from "@vitejs/plugin-react"

const parameterContractVersion = "v2.003-apvts-68"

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

function sourceCommit() {
  try {
    return execFileSync("/usr/bin/git", ["rev-parse", "HEAD"], {
      cwd: path.resolve(import.meta.dirname, ".."),
      encoding: "utf8",
    }).trim()
  }
  catch {
    return "unreported"
  }
}

function collectFiles(root: string): string[] {
  if (!fs.existsSync(root)) return []
  return fs.readdirSync(root, { withFileTypes: true })
    .flatMap((entry) => {
      const absolutePath = path.join(root, entry.name)
      return entry.isDirectory() ? collectFiles(absolutePath) : [absolutePath]
    })
}

function webUiBuildId() {
  const root = import.meta.dirname
  const inputs = [
    ...collectFiles(path.join(root, "src")),
    path.join(root, "index.html"),
    path.join(root, "package.json"),
    path.join(root, "pnpm-lock.yaml"),
    path.join(root, "tsconfig.json"),
    path.join(root, "vite.config.ts"),
  ].filter(fs.existsSync).sort()
  const hash = createHash("sha256")
  inputs.forEach((filename) => {
    hash.update(path.relative(root, filename))
    hash.update("\0")
    hash.update(fs.readFileSync(filename))
    hash.update("\0")
  })
  return `webui-${hash.digest("hex").slice(0, 16)}`
}

function runtimeProvenanceAsset(metadata: Record<string, string>): Plugin {
  return {
    name: "supervox-runtime-provenance",
    apply: "build",
    generateBundle() {
      this.emitFile({
        type: "asset",
        fileName: "runtime-provenance.json",
        source: `${JSON.stringify(metadata, null, 2)}\n`,
      })
    },
  }
}

export default defineConfig(({ mode }) => {
  const metadata = {
    sourceCommit: sourceCommit(),
    webUiBuildId: webUiBuildId(),
    buildType: mode,
    parameterContractVersion,
  }

  return {
    plugins: [
      react(),
      developmentReferenceOverlay(),
      runtimeProvenanceAsset(metadata),
    ],
    define: {
      "import.meta.env.VITE_SUPERVOX_SOURCE_COMMIT":
        JSON.stringify(metadata.sourceCommit),
      "import.meta.env.VITE_SUPERVOX_WEBUI_BUILD_ID":
        JSON.stringify(metadata.webUiBuildId),
      "import.meta.env.VITE_SUPERVOX_BUILD_TYPE":
        JSON.stringify(metadata.buildType),
      "import.meta.env.VITE_SUPERVOX_PARAMETER_CONTRACT_VERSION":
        JSON.stringify(metadata.parameterContractVersion),
    },
    build: {
      outDir: "dist",
      emptyOutDir: true,
      sourcemap: false,
    },
    server: {
      strictPort: true,
    },
  }
})
