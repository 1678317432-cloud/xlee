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
  #extension GL_OES_standard_derivatives : enable
  precision highp float;

  uniform float uTime;
  uniform vec2 uResolution;
  uniform vec3 uThemeColor;
  uniform vec3 uSecondaryColor;
  uniform vec3 uHighlightColor;
  uniform float uGoAmount;
  uniform float uAudioLevel;
  uniform float uAudioPeak;
  uniform float uOrbRotationPhase;
  uniform float uOrbFlowPhase;
  uniform float uGlow;
  uniform float uPower;
  uniform float uReducedMotion;
  uniform float uTextureDebugMode;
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

  float angularDistance(float angle, float center) {
    float delta = angle - center;
    return abs(atan(sin(delta), cos(delta)));
  }

  float brokenArcWindow(float angle, float center, float halfLength, float feather) {
    return 1.0 - smoothstep(
      halfLength,
      halfLength + feather,
      angularDistance(angle, center)
    );
  }

  vec3 drawOrb(vec2 p, float time, out float orbAlpha) {
    float radius = 0.386;
    vec2 orbUv = p / radius;
    float radial = length(orbUv);
    float sphereZ = sqrt(max(0.0, 1.0 - radial * radial));
    vec2 rotatedUv = rotate2d(uOrbRotationPhase) * orbUv;
    float flowTime = uOrbFlowPhase;
    float flowA = signatureFbm3(vec3(rotatedUv * 2.05, sphereZ * 1.7 + flowTime));
    float flowB = signatureFbm3(vec3(rotatedUv.yx * 3.15 + vec2(2.7, -1.4), sphereZ - flowTime * 0.72));
    float flowC = signatureFbm3(vec3(
      rotatedUv * 5.15 + vec2(-1.7, 3.2),
      sphereZ * 2.35 + flowTime * 0.46
    ));
    float detailFrequency = 8.4;
    float detailFootprint = length(fwidth(rotatedUv)) * detailFrequency;
    float detailFilter = 1.0 - smoothstep(0.12, 0.34, detailFootprint);
    float fineFlow = signatureSimplex3(vec3(
      rotatedUv * detailFrequency + vec2(flowA, flowB) * 0.34,
      sphereZ * 3.1 + flowTime * 0.31
    )) * detailFilter;
    float angle = atan(rotatedUv.y, rotatedUv.x);
    float liquidBand = sin(angle * 3.0 + flowA * 3.8 - flowTime * 2.1 + radial * 7.0);
    float filament = pow(smoothstep(0.48, 0.96, liquidBand * 0.5 + 0.5), 4.1);
    float cells = smoothstep(0.18, 0.82, flowA * 0.56 + flowB * 0.44 + 0.5);
    float vein = softLine(abs(flowA * 0.72 - flowB * 0.56), 0.095);
    float directionalRidge = softLine(
      abs(flowC * 0.7 + flowB * 0.2 - flowA * 0.32),
      0.078
    );
    float microFlow = pow(smoothstep(
      0.55,
      0.94,
      sin(angle * 6.0 + radial * 10.0 + flowC * 3.1 - flowTime * 1.16) * 0.5 + 0.5
    ), 3.4);
    float fineRidge = softLine(
      abs(fineFlow * 0.62 + flowC * 0.31 - flowB * 0.17),
      0.068
    ) * detailFilter;

    float radialAa = max(fwidth(radial) * 1.45, 0.0022);
    float inside = 1.0 - smoothstep(1.0 - radialAa, 1.0 + radialAa, radial);
    float shellWeight = mix(0.18, 1.0, smoothstep(0.12, 0.98, radial));
    float centerDepth = mix(0.022, 0.17, smoothstep(0.18, 0.96, radial));
    float rim = pow(smoothstep(0.66, 0.995, radial), 3.35) * inside;
    float edgeNeedle = softLine(
      abs(radial - 0.982),
      max(radialAa * 2.2, 0.0075)
    ) * inside;
    float localSpark = softLine(length(orbUv - vec2(0.34, -0.42)), 0.12);
    float bottomMask = smoothstep(0.08, 0.94, -orbUv.y);
    float bottomCaustic = softLine(abs(radial - 0.79), 0.105)
      * bottomMask
      * (0.52 + 0.48 * sin(angle * 7.0 + flowA * 3.2 - flowTime * 2.4));
    float internalEnergy = (filament * 0.22 + cells * 0.085 + vein * 0.11)
      * shellWeight
      * (0.3 + uGoAmount * 0.45 + uAudioLevel * 0.58);
    internalEnergy += (directionalRidge * 0.055 + microFlow * 0.034 + fineRidge * 0.026)
      * shellWeight
      * (0.28 + uGoAmount * 0.38 + uAudioLevel * 0.32);
    float peakEnergy = uAudioPeak * (rim * 0.48 + localSpark * 0.22);

    vec3 deepColor = uThemeColor * centerDepth * (0.13 + uGoAmount * 0.12);
    vec3 flowColor = mix(uThemeColor, uSecondaryColor, cells) * internalEnergy;
    flowColor *= 0.96 + (fineFlow * 0.5 + 0.5) * 0.08 * detailFilter;
    flowColor = mix(
      flowColor,
      mix(uSecondaryColor, uHighlightColor, 0.34) * internalEnergy,
      clamp((directionalRidge + microFlow * 0.62) * 0.16, 0.0, 0.18)
    );
    vec3 edgeColor = mix(uSecondaryColor, uHighlightColor, 0.58)
      * (rim * (0.39 + uGlow * 0.48) + edgeNeedle * 0.33 + peakEnergy);
    vec3 shellHighlight = uHighlightColor * localSpark
      * (0.08 + uGoAmount * 0.15 + uAudioPeak * 0.22);
    vec3 causticColor = mix(uSecondaryColor, uHighlightColor, 0.72)
      * bottomCaustic
      * (0.16 + uGoAmount * 0.24 + uAudioLevel * 0.22);

    float shellNoise = signatureFbm3(vec3(
      vec2(cos(angle), sin(angle)) * 1.7,
      time * 0.035
    ));
    float shellWarp = shellNoise * 0.018
      + sin(angle * 1.37 + time * 0.021) * 0.005;
    float exteriorMask = smoothstep(0.998, 1.018, radial);
    float exteriorFade = 1.0 - smoothstep(1.03, 1.48, radial);
    vec2 angularNormal = vec2(cos(angle), sin(angle));
    float sourceFacing = smoothstep(
      -0.62,
      0.92,
      dot(angularNormal, normalize(vec2(-0.48, -0.88)))
    );
    float fresnelVisibility = smoothstep(
      0.16,
      0.68,
      sourceFacing
        + shellNoise * 0.24
        + sin(angle * 1.73 - time * 0.014) * 0.11
    );
    float fresnelVariation = fresnelVisibility
      * (0.24 + sourceFacing * 0.58 + smoothstep(-0.2, 0.72, shellNoise) * 0.18);
    float thinFresnelRim = softLine(
      abs(radial - (1.001 + shellWarp * 0.08)),
      max(radialAa * 1.28, 0.0038)
    ) * fresnelVariation;

    float shellCenter = 1.105 + shellWarp;
    float shellScatter = exp(-pow((radial - shellCenter) / 0.112, 2.0))
      * exteriorMask
      * exteriorFade;
    float shellVariation = smoothstep(
      -0.08,
      0.62,
      shellNoise + sin(angle * 1.17 - time * 0.017) * 0.27
    ) * (0.34 + sourceFacing * 0.21);
    float atmosphericShell = shellScatter
      * shellVariation
      * (0.012 + uGlow * 0.019);

    float arcWindowA = brokenArcWindow(
      angle,
      -0.88 + time * 0.024,
      0.66 + shellNoise * 0.035,
      0.19
    );
    float arcWindowB = brokenArcWindow(
      angle,
      2.18 - time * 0.017,
      0.43 - shellNoise * 0.024,
      0.15
    );
    float arcWindowC = brokenArcWindow(
      angle,
      0.64 + time * 0.011,
      0.28 + shellNoise * 0.018,
      0.12
    );
    float innerArc = softLine(
      abs(radial - (1.075 + shellWarp * 0.34)),
      max(radialAa * 1.6, 0.0072)
    ) * arcWindowA;
    float middleArc = softLine(
      abs(radial - (1.205 - shellWarp * 0.46)),
      max(radialAa * 2.0, 0.0105)
    ) * arcWindowB;
    float outerArc = softLine(
      abs(radial - (1.335 + shellWarp * 0.58)),
      max(radialAa * 2.35, 0.0145)
    ) * arcWindowC;
    float localArcEnergy = (
      innerArc * (0.056 + uAudioLevel * 0.016 + uAudioPeak * 0.025)
      + middleArc * (0.029 + uAudioLevel * 0.011)
      + outerArc * (0.012 + uAudioPeak * 0.011)
    ) * (0.36 + uGoAmount * 0.44) * uPower;
    float localFresnelEnergy = thinFresnelRim
      * (0.044 + uGlow * 0.038 + sourceFacing * uAudioPeak * 0.02)
      * uPower;

    vec3 atmosphericColor = mix(uThemeColor, uSecondaryColor, 0.24)
      * atmosphericShell
      * uPower;
    vec3 fresnelColor = mix(uSecondaryColor, uHighlightColor, 0.64)
      * localFresnelEnergy;
    vec3 energyArcColor = mix(uSecondaryColor, uHighlightColor, 0.42)
      * localArcEnergy;

    vec3 body = (deepColor + flowColor + edgeColor + shellHighlight + causticColor)
      * inside
      * uPower;
    vec3 sharpOrb = body;
    vec3 opticalShell = atmosphericColor + fresnelColor + energyArcColor;
    float sharpAlpha = clamp(
      inside * (0.24 + rim * 0.62),
      0.0,
      0.94
    ) * uPower;
    float opticalAlpha = clamp(
      max(
        atmosphericShell * 0.58,
        max(localFresnelEnergy, localArcEnergy)
      ),
      0.0,
      0.24
    ) * uPower;
    if (uTextureDebugMode > 1.5) {
      orbAlpha = opticalAlpha;
      return opticalShell;
    }
    if (uTextureDebugMode > 0.5) {
      orbAlpha = sharpAlpha;
      return sharpOrb;
    }
    orbAlpha = clamp(max(sharpAlpha, opticalAlpha), 0.0, 0.94);
    return opticalShell + sharpOrb;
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
