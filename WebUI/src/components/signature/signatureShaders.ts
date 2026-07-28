import { reactBitsNoisePrimitives } from "../../vendor/signature-visual/reactBitsShaderPrimitives"

export const signatureVertexShader = /* glsl */ `
  precision highp float;
  attribute vec2 position;
  attribute vec2 uv;
  varying vec2 vUv;

  void main() {
    vUv = uv;
    gl_Position = vec4(position, 0.0, 1.0);
  }
`

export const signatureFragmentShader = /* glsl */ `
  precision highp float;

  uniform float uTime;
  uniform vec2 uResolution;
  uniform vec3 uThemeColor;
  uniform vec3 uSecondaryColor;
  uniform vec3 uHighlightColor;
  uniform float uGoAmount;
  uniform float uAudioLevel;
  uniform float uAudioPeak;
  uniform float uOrbRotation;
  uniform float uOrbFlow;
  uniform float uGlow;
  uniform float uPower;
  uniform float uReducedMotion;
  varying vec2 vUv;

  ${reactBitsNoisePrimitives}

  mat2 rotate2d(float angle) {
    float sine = sin(angle);
    float cosine = cos(angle);
    return mat2(cosine, -sine, sine, cosine);
  }

  float softLine(float distanceToLine, float width) {
    float normalized = distanceToLine / max(width, 0.0001);
    return exp(-normalized * normalized);
  }

  vec3 drawOrb(vec2 p, float time, out float orbAlpha) {
    float radius = 0.386;
    vec2 orbUv = p / radius;
    float radial = length(orbUv);
    float sphereZ = sqrt(max(0.0, 1.0 - radial * radial));
    float rotation = uOrbRotation * time * mix(0.52, 1.0, 1.0 - uReducedMotion);
    vec2 rotatedUv = rotate2d(rotation) * orbUv;
    float flowTime = time * uOrbFlow * mix(0.52, 1.0, 1.0 - uReducedMotion);
    float flowA = signatureFbm3(vec3(rotatedUv * 2.05, sphereZ * 1.7 + flowTime));
    float flowB = signatureFbm3(vec3(rotatedUv.yx * 3.15 + vec2(2.7, -1.4), sphereZ - flowTime * 0.72));
    float angle = atan(rotatedUv.y, rotatedUv.x);
    float liquidBand = sin(angle * 3.0 + flowA * 3.8 - flowTime * 2.1 + radial * 7.0);
    float filament = pow(smoothstep(0.48, 0.96, liquidBand * 0.5 + 0.5), 4.1);
    float cells = smoothstep(0.12, 0.88, flowA * 0.56 + flowB * 0.44 + 0.5);
    float vein = softLine(abs(flowA * 0.72 - flowB * 0.56), 0.115);

    float inside = smoothstep(1.015, 0.965, radial);
    float shellWeight = mix(0.18, 1.0, smoothstep(0.12, 0.98, radial));
    float centerDepth = mix(0.022, 0.17, smoothstep(0.18, 0.96, radial));
    float rim = pow(smoothstep(0.58, 1.0, radial), 3.1) * inside;
    float edgeNeedle = softLine(abs(radial - 0.965), 0.022) * inside;
    float localSpark = softLine(length(orbUv - vec2(0.34, -0.42)), 0.12);
    float bottomMask = smoothstep(0.08, 0.94, -orbUv.y);
    float bottomCaustic = softLine(abs(radial - 0.79), 0.105)
      * bottomMask
      * (0.52 + 0.48 * sin(angle * 7.0 + flowA * 3.2 - flowTime * 2.4));
    float internalEnergy = (filament * 0.22 + cells * 0.085 + vein * 0.11)
      * shellWeight
      * (0.3 + uGoAmount * 0.45 + uAudioLevel * 0.58);
    float peakEnergy = uAudioPeak * (rim * 0.48 + localSpark * 0.22);

    vec3 deepColor = uThemeColor * centerDepth * (0.13 + uGoAmount * 0.12);
    vec3 flowColor = mix(uThemeColor, uSecondaryColor, cells) * internalEnergy;
    vec3 edgeColor = mix(uSecondaryColor, uHighlightColor, 0.58)
      * (rim * (0.39 + uGlow * 0.48) + edgeNeedle * 0.33 + peakEnergy);
    vec3 shellHighlight = uHighlightColor * localSpark
      * (0.08 + uGoAmount * 0.15 + uAudioPeak * 0.22);
    vec3 causticColor = mix(uSecondaryColor, uHighlightColor, 0.72)
      * bottomCaustic
      * (0.16 + uGoAmount * 0.24 + uAudioLevel * 0.22);

    float haloDistance = max(radial - 1.0, 0.0);
    float halo = exp(-haloDistance * haloDistance * 19.0)
      * (1.0 - smoothstep(1.0, 1.62, radial))
      * (0.12 + uGlow * 0.25);
    vec3 haloColor = uThemeColor * halo * uPower;

    float ringNoise = signatureFbm3(vec3(
      vec2(cos(angle), sin(angle)) * 1.7,
      time * 0.035
    ));
    float arcMaskA = smoothstep(
      0.22,
      0.72,
      sin(angle * 1.35 - time * 0.055 + ringNoise * 0.28)
    );
    float arcMaskB = smoothstep(
      0.35,
      0.83,
      sin(angle * 2.15 + time * 0.041 + 1.8 - ringNoise * 0.22)
    );
    float arcMaskC = smoothstep(
      0.47,
      0.9,
      sin(angle * 2.8 - time * 0.032 - 0.75 + ringNoise * 0.18)
    );
    float shellWarp = ringNoise * 0.026
      + sin(angle * 1.7 + time * 0.028) * 0.008;
    float refractedShell = exp(
      -pow((radial - (1.18 + shellWarp)) / 0.095, 2.0)
    ) * (0.025 + uGlow * 0.018);
    float innerArc = softLine(
      abs(radial - (1.16 + shellWarp * 0.52 + uAudioPeak * 0.008)),
      0.021
    ) * arcMaskA;
    float middleArc = softLine(
      abs(radial - (1.25 - shellWarp * 0.68)),
      0.03
    ) * arcMaskB;
    float outerArc = softLine(
      abs(radial - (1.37 + shellWarp * 0.86)),
      0.047
    ) * arcMaskC;
    float rings = (
      innerArc * 0.068 +
      middleArc * 0.032 +
      outerArc * 0.014
    ) * (0.36 + uGoAmount * 0.46) * uPower;
    vec3 ringColor = mix(uThemeColor, uHighlightColor, 0.28)
      * (rings + refractedShell * uPower);

    vec3 body = (deepColor + flowColor + edgeColor + shellHighlight + causticColor)
      * inside
      * uPower;
    orbAlpha = clamp(max(inside * (0.24 + rim * 0.62), halo + rings), 0.0, 0.94) * uPower;
    return body + haloColor + ringColor;
  }

  void main() {
    vec2 centered = vUv - 0.5;
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    vec2 p = centered * vec2(aspect, 1.0);
    float orbAlpha = 0.0;
    vec3 color = drawOrb(p, uTime, orbAlpha);
    gl_FragColor = vec4(clamp(color, 0.0, 1.0), clamp(orbAlpha, 0.0, 0.96));
  }
`
