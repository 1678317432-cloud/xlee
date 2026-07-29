import { Geometry, type OGLRenderingContext } from "ogl"
import type { WaveFlowTuning } from "./signatureState"

export const WAVE_FLOW_FILAMENTS_PER_SIDE = 18
const CURVE_SAMPLES = 96
const VERTICES_PER_SEGMENT = 6
const TAU = Math.PI * 2

type FilamentDescriptor = {
  side: -1 | 1
  role: 0 | 1 | 2
  order: number
  bundle: 0 | 1 | 2
  offset: number
  seed: number
}

type WaveFlowGeometryData = {
  geometry: Geometry
  update: (time: number, tuning: WaveFlowTuning, audioEnergy: number) => void
}

const BUNDLE_OFFSETS = [-0.082, 0.002, 0.09]
const BUNDLE_PHASES = [-0.62, 0.18, 0.92]
const FILAMENT_OFFSETS = [-0.041, -0.017, 0.019, 0.044]
const BACKGROUND_OFFSETS = [-0.064, 0.058, -0.052]

function fract(value: number) {
  return value - Math.floor(value)
}

function hash2(x: number, y: number) {
  return fract(Math.sin(x * 127.1 + y * 311.7) * 43758.5453123) * 2 - 1
}

function smooth(value: number) {
  return value * value * (3 - 2 * value)
}

function smoothstep(edge0: number, edge1: number, value: number) {
  const normalized = Math.max(0, Math.min(1, (value - edge0) / (edge1 - edge0)))
  return smooth(normalized)
}

function valueNoise2(x: number, y: number) {
  const ix = Math.floor(x)
  const iy = Math.floor(y)
  const fx = smooth(x - ix)
  const fy = smooth(y - iy)
  const a = hash2(ix, iy)
  const b = hash2(ix + 1, iy)
  const c = hash2(ix, iy + 1)
  const d = hash2(ix + 1, iy + 1)
  const top = a + (b - a) * fx
  const bottom = c + (d - c) * fx
  return top + (bottom - top) * fy
}

function descriptors() {
  const result: FilamentDescriptor[] = []
  for (const side of [-1, 1] as const) {
    let order = 0
    for (let bundle = 0; bundle < 3; bundle += 1) {
      result.push({
        side,
        role: 0,
        order,
        bundle: bundle as 0 | 1 | 2,
        offset: 0,
        seed: side * 7.31 + bundle * 3.17,
      })
      order += 1
    }
    for (let bundle = 0; bundle < 3; bundle += 1) {
      FILAMENT_OFFSETS.forEach((offset, localIndex) => {
        result.push({
          side,
          role: 1,
          order,
          bundle: bundle as 0 | 1 | 2,
          offset,
          seed: side * 11.23 + bundle * 4.73 + localIndex * 1.91,
        })
        order += 1
      })
    }
    for (let bundle = 0; bundle < 3; bundle += 1) {
      result.push({
        side,
        role: 2,
        order,
        bundle: bundle as 0 | 1 | 2,
        offset: BACKGROUND_OFFSETS[bundle],
        seed: side * 13.71 + bundle * 5.47,
      })
      order += 1
    }
  }
  return result
}

function fillCurveScratch(
  descriptor: FilamentDescriptor,
  time: number,
  tuning: WaveFlowTuning,
  audioEnergy: number,
  pointX: Float32Array,
  pointY: Float32Array,
) {
  const { side, role, bundle, offset, seed } = descriptor
  const sidePhase = side < 0 ? 0.34 : -0.21
  const idleAmplitude = 0.034
  const activeAmplitude = 0.068 * audioEnergy
  const macroAmplitude = (idleAmplitude + activeAmplitude) * tuning.macroAmplitude
  const macroCycles = 0.68 + tuning.waveFrequency * 0.28
  const driftPhase = time * (0.58 + tuning.flowSpeed * 0.14)
  const microSpeed = 0.92 + tuning.flowSpeed * 0.38

  for (let index = 0; index < CURVE_SAMPLES; index += 1) {
    const along = index / (CURVE_SAMPLES - 1)
    const gather = smoothstep(0.015, 0.48, along)
    const endEase = 1 - smoothstep(0.74, 1, along) * 0.28
    const waveEnvelope = Math.pow(Math.max(0, Math.sin(Math.PI * along)), 0.72)
    const middleBody = 0.66 + waveEnvelope * 0.54
    const macroPhase =
      along * TAU * macroCycles -
      driftPhase +
      BUNDLE_PHASES[bundle] +
      sidePhase
    const macroWave = Math.sin(macroPhase) * macroAmplitude * waveEnvelope
    const slowerContour =
      Math.sin(along * Math.PI * 1.14 - driftPhase * 0.43 + bundle * 1.37 - side * 0.18) *
      macroAmplitude *
      0.28 *
      waveEnvelope
    const spatialNoise = valueNoise2(
      along * 1.46 + bundle * 2.17 + side * 0.31,
      time * 0.055 + seed * 0.023,
    )
    const warpedNoise = valueNoise2(
      along * 2.04 + spatialNoise * 0.42 + bundle * 1.39,
      time * 0.072 + seed * 0.041 + spatialNoise * 0.18,
    )
    const contourDrift =
      (spatialNoise * 0.12 + warpedNoise * 0.09)
      * macroAmplitude
      * waveEnvelope
    const routeOffset =
      BUNDLE_OFFSETS[bundle] *
      tuning.bundleSpread *
      gather *
      middleBody *
      endEase
    const localSpread = offset * tuning.bundleSpread * gather * middleBody * endEase
    const microRoleScale = role === 0 ? 0.16 : role === 1 ? 1 : 0.58
    const microWave =
      Math.sin(
        along * TAU * (1.62 + tuning.waveFrequency * 0.36 + fract(seed) * 0.22) -
          time * microSpeed +
          seed,
      ) *
      (0.006 + audioEnergy * 0.006) *
      tuning.microAmplitude *
      microRoleScale *
      waveEnvelope
    const strandDrift =
      valueNoise2(along * 2.2 + seed * 0.07, time * 0.09 + bundle) *
      0.0045 *
      tuning.microAmplitude *
      microRoleScale *
      waveEnvelope
    const asymmetry = side < 0 ? -0.008 : 0.011
    const sourceGather = smoothstep(0.0, 0.23, along)
    const sourceRelease =
      Math.sin(along * Math.PI * 1.42 - driftPhase * 0.72 + seed * 0.14) *
      0.0065 *
      (1 - sourceGather) *
      (0.65 + audioEnergy * 0.35)
    const x = (0.164 + along * 0.908) * side
    const y =
      macroWave +
      slowerContour +
      contourDrift +
      routeOffset +
      localSpread +
      microWave +
      strandDrift +
      sourceRelease +
      asymmetry * (0.35 + gather * 0.65)
    pointX[index] = x
    pointY[index] = y
  }
}

function writeDynamicVertex(
  positions: Float32Array,
  normals: Float32Array,
  vertexIndex: number,
  pointIndex: number,
  pointX: Float32Array,
  pointY: Float32Array,
  normalX: Float32Array,
  normalY: Float32Array,
) {
  const offset = vertexIndex * 2
  positions[offset] = pointX[pointIndex]
  positions[offset + 1] = pointY[pointIndex]
  normals[offset] = normalX[pointIndex]
  normals[offset + 1] = normalY[pointIndex]
}

export function createWaveFlowGeometry(gl: OGLRenderingContext): WaveFlowGeometryData {
  const filamentDescriptors = descriptors()
  const segmentCount = filamentDescriptors.length * (CURVE_SAMPLES - 1)
  const vertexCount = segmentCount * VERTICES_PER_SEGMENT
  const positions = new Float32Array(vertexCount * 2)
  const normals = new Float32Array(vertexCount * 2)
  const edges = new Float32Array(vertexCount)
  const alongs = new Float32Array(vertexCount)
  const metadata = new Float32Array(vertexCount * 4)
  const pointX = new Float32Array(CURVE_SAMPLES)
  const pointY = new Float32Array(CURVE_SAMPLES)
  const normalX = new Float32Array(CURVE_SAMPLES)
  const normalY = new Float32Array(CURVE_SAMPLES)

  let staticVertexIndex = 0
  for (let descriptorIndex = 0; descriptorIndex < filamentDescriptors.length; descriptorIndex += 1) {
    const descriptor = filamentDescriptors[descriptorIndex]
    for (let segment = 0; segment < CURVE_SAMPLES - 1; segment += 1) {
      const along0 = segment / (CURVE_SAMPLES - 1)
      const along1 = (segment + 1) / (CURVE_SAMPLES - 1)
      const edgePattern = [-1, 1, -1, -1, 1, 1]
      const alongPattern = [along0, along0, along1, along1, along0, along1]
      for (let localVertex = 0; localVertex < VERTICES_PER_SEGMENT; localVertex += 1) {
        edges[staticVertexIndex] = edgePattern[localVertex]
        alongs[staticVertexIndex] = alongPattern[localVertex]
        const metadataOffset = staticVertexIndex * 4
        metadata[metadataOffset] = descriptor.role
        metadata[metadataOffset + 1] = descriptor.order
        metadata[metadataOffset + 2] = descriptor.side
        metadata[metadataOffset + 3] = descriptor.seed
        staticVertexIndex += 1
      }
    }
  }

  const geometry = new Geometry(gl, {
    position: { size: 2, data: positions, usage: gl.DYNAMIC_DRAW },
    normal: { size: 2, data: normals, usage: gl.DYNAMIC_DRAW },
    edge: { size: 1, data: edges },
    along: { size: 1, data: alongs },
    metadata: { size: 4, data: metadata },
  })
  const update = (time: number, tuning: WaveFlowTuning, audioEnergy: number) => {
    let vertexIndex = 0
    for (let descriptorIndex = 0; descriptorIndex < filamentDescriptors.length; descriptorIndex += 1) {
      const descriptor = filamentDescriptors[descriptorIndex]
      fillCurveScratch(
        descriptor,
        time,
        tuning,
        audioEnergy,
        pointX,
        pointY,
      )
      for (let pointIndex = 0; pointIndex < CURVE_SAMPLES; pointIndex += 1) {
        const previousIndex = Math.max(0, pointIndex - 1)
        const nextIndex = Math.min(CURVE_SAMPLES - 1, pointIndex + 1)
        const tangentX = pointX[nextIndex] - pointX[previousIndex]
        const tangentY = pointY[nextIndex] - pointY[previousIndex]
        const tangentLength = Math.hypot(tangentX, tangentY) || 1
        normalX[pointIndex] = -tangentY / tangentLength
        normalY[pointIndex] = tangentX / tangentLength
      }
      for (let segment = 0; segment < CURVE_SAMPLES - 1; segment += 1) {
        const nextPoint = segment + 1
        writeDynamicVertex(positions, normals, vertexIndex++, segment, pointX, pointY, normalX, normalY)
        writeDynamicVertex(positions, normals, vertexIndex++, segment, pointX, pointY, normalX, normalY)
        writeDynamicVertex(positions, normals, vertexIndex++, nextPoint, pointX, pointY, normalX, normalY)
        writeDynamicVertex(positions, normals, vertexIndex++, nextPoint, pointX, pointY, normalX, normalY)
        writeDynamicVertex(positions, normals, vertexIndex++, segment, pointX, pointY, normalX, normalY)
        writeDynamicVertex(positions, normals, vertexIndex++, nextPoint, pointX, pointY, normalX, normalY)
      }
    }
    geometry.attributes.position.needsUpdate = true
    geometry.attributes.normal.needsUpdate = true
  }

  return { geometry, update }
}
