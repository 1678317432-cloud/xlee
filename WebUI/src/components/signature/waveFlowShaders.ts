export const waveFlowVertexShader = /* glsl */ `
  precision highp float;
  attribute vec2 position;
  attribute vec2 normal;
  attribute float edge;
  attribute float along;
  attribute vec4 metadata;

  uniform vec2 uCssResolution;
  uniform float uHeroWidth;
  uniform float uSecondaryWidth;
  uniform float uHaloRadius;
  uniform float uPass;

  varying float vEdge;
  varying float vAlong;
  varying vec4 vMetadata;

  void main() {
    float role = metadata.x;
    float coreWidth = mix(
      uHeroWidth,
      mix(uSecondaryWidth, uSecondaryWidth * 0.58, step(1.5, role)),
      step(0.5, role)
    );
    float widthScale = uPass < 0.5 ? 1.0 : (uPass < 1.5 ? uHaloRadius * 1.22 : 1.62);
    vec2 pixelToClip = vec2(2.0 / max(uCssResolution.x, 1.0), 2.0 / max(uCssResolution.y, 1.0));
    vec2 expanded = position + normal * edge * coreWidth * widthScale * pixelToClip;
    vEdge = edge;
    vAlong = along;
    vMetadata = metadata;
    gl_Position = vec4(expanded, 0.0, 1.0);
  }
`

const waveFlowSharedFragment = /* glsl */ `
  #extension GL_OES_standard_derivatives : enable
  precision highp float;

  uniform vec3 uThemeColor;
  uniform vec3 uSecondaryColor;
  uniform vec3 uHighlightColor;
  uniform float uTime;
  uniform float uReactiveEnergy;
  uniform float uGoAmount;
  uniform float uAudioPeak;
  uniform float uPower;
  uniform float uMuted;
  uniform float uFilamentCount;
  uniform float uFlowSpeed;
  uniform float uHaloOpacity;
  uniform float uPacketCount;
  uniform float uPacketSpeed;
  uniform float uCoreHaloRatio;

  varying float vEdge;
  varying float vAlong;
  varying vec4 vMetadata;

  float hash11(float value) {
    return fract(sin(value * 127.1) * 43758.5453123);
  }

  float aaCore(float edgeDistance) {
    float antialiasWidth = max(fwidth(edgeDistance) * 1.35, 0.008);
    return 1.0 - smoothstep(1.0 - antialiasWidth, 1.0, edgeDistance);
  }

  float endpointFade(float along) {
    return smoothstep(0.0, 0.048, along) * (1.0 - smoothstep(0.78, 1.0, along));
  }

  float spatialProfile(float along) {
    float middleLift = 1.0 + exp(-pow((along - 0.46) * 3.8, 2.0)) * 0.18;
    float farFalloff = mix(1.0, 0.56, smoothstep(0.64, 1.0, along));
    float sourceCoupling = mix(1.44, 1.0, smoothstep(0.015, 0.27, along));
    return middleLift * farFalloff * sourceCoupling;
  }

  float sourceTransfer(float along) {
    float source = 1.0 - smoothstep(0.015, 0.24, along);
    float leakPulse = 0.74 + 0.26 * smoothstep(
      -0.42,
      0.86,
      sin(along * 25.0 - uTime * (0.72 + uFlowSpeed * 0.84) + vMetadata.w)
    );
    return source * leakPulse;
  }

  float activeLineMask(float order) {
    float idleCount = 3.0;
    float visibleCount = mix(idleCount, uFilamentCount, uReactiveEnergy);
    return 1.0 - smoothstep(visibleCount - 0.35, visibleCount + 0.35, order);
  }

  vec3 linearColor(float role, float along, float bright) {
    vec3 primaryLinear = pow(max(uThemeColor, vec3(0.0)), vec3(2.2));
    vec3 secondaryLinear = pow(max(uSecondaryColor, vec3(0.0)), vec3(2.2));
    vec3 highlightLinear = pow(max(uHighlightColor, vec3(0.0)), vec3(2.2));
    float hero = 1.0 - step(0.5, role);
    float distant = smoothstep(0.18, 0.94, along);
    vec3 base = mix(primaryLinear * 0.48, secondaryLinear, 0.45 + hero * 0.23);
    base = mix(base, highlightLinear, bright * (0.17 + hero * 0.31));
    base *= mix(1.09, 0.74, distant);
    return pow(max(base, vec3(0.0)), vec3(1.0 / 2.2));
  }
`

export const waveCoreFragmentShader = /* glsl */ `
  ${waveFlowSharedFragment}

  void main() {
    float role = vMetadata.x;
    float order = vMetadata.y;
    float seed = vMetadata.w;
    float active = activeLineMask(order);
    float edgeAlpha = aaCore(abs(vEdge));
    float roleStrength = role < 0.5 ? 1.0 : role < 1.5 ? 0.67 : 0.14;
    float idleFloor = role < 0.5 ? 0.3 : role < 1.5 ? 0.08 : 0.02;
    float energy = idleFloor + uReactiveEnergy * (1.0 - idleFloor);
    float flowA = smoothstep(
      -0.58,
      0.9,
      sin(vAlong * 38.0 - uTime * (1.7 + uFlowSpeed * 2.45) + seed)
    );
    float flowB = smoothstep(
      0.1,
      0.94,
      sin(vAlong * 67.0 - uTime * (2.1 + uFlowSpeed * 2.9) + seed * 1.37)
    );
    float causticThread = smoothstep(
      0.18,
      0.94,
      sin(vAlong * 24.0 - uTime * (0.82 + uFlowSpeed * 1.24) + seed * 0.63)
    );
    float outwardFlow = 0.69 + flowA * 0.17 + flowB * 0.08 + causticThread * 0.06;
    float localPeakCenter = fract(uTime * (0.13 + uFlowSpeed * 0.095) + hash11(seed) * 0.82);
    float localPeak = uAudioPeak * exp(-pow((vAlong - localPeakCenter) * 23.0, 2.0));
    float transfer = sourceTransfer(vAlong);
    float alpha = edgeAlpha
      * endpointFade(vAlong)
      * spatialProfile(vAlong)
      * active
      * roleStrength
      * energy
      * (0.66 + uGoAmount * 0.34)
      * (outwardFlow + transfer * (0.08 + uReactiveEnergy * 0.07))
      * uPower;
    alpha *= mix(1.0, 0.86, uMuted);
    alpha = min(alpha, 0.94);
    vec3 color = linearColor(role, vAlong, outwardFlow + localPeak + transfer * 0.42);
    color = mix(color, uHighlightColor, transfer * (0.05 + uReactiveEnergy * 0.04));
    alpha *= clamp(uCoreHaloRatio / 4.35, 0.82, 1.18) + localPeak * 0.15;
    gl_FragColor = vec4(color * alpha, alpha);
  }
`

export const waveHaloFragmentShader = /* glsl */ `
  ${waveFlowSharedFragment}

  void main() {
    float role = vMetadata.x;
    float order = vMetadata.y;
    if (role > 0.5) discard;
    float radial = abs(vEdge);
    float lightCore = exp(-radial * radial * 4.2);
    float volumetricScatter =
      exp(-radial * radial * 1.84) * 0.68
      + exp(-radial * radial * 0.58) * 0.32;
    float volumetricFold = 0.72 + 0.28 * smoothstep(
      -0.4,
      0.82,
      sin(vAlong * 17.0 - uTime * (0.48 + uFlowSpeed * 0.72) + vMetadata.w)
    );
    float atmosphericVariation = 0.78 + 0.22 * smoothstep(
      -0.5,
      0.76,
      sin(vAlong * 9.0 + uTime * 0.19 + vMetadata.w * 0.73)
    );
    float transfer = sourceTransfer(vAlong);
    float scatterShape = lightCore * 0.22
      + volumetricScatter * atmosphericVariation * 0.78;
    float energy = 0.13 + uReactiveEnergy * 0.87;
    float alpha = scatterShape
      * endpointFade(vAlong)
      * spatialProfile(vAlong)
      * activeLineMask(order)
      * uHaloOpacity
      * volumetricFold
      * energy
      * (1.0 + transfer * (0.62 + uReactiveEnergy * 0.32))
      * (0.72 + uGoAmount * 0.28)
      * uPower;
    alpha = min(alpha * 1.42, 0.46);
    alpha *= mix(1.0, 0.84, uMuted);
    vec3 color = linearColor(role, vAlong, 0.2 + transfer * 0.34) * 0.7;
    color = mix(color, uHighlightColor, transfer * 0.075);
    gl_FragColor = vec4(color * alpha, alpha);
  }
`

export const wavePacketFragmentShader = /* glsl */ `
  ${waveFlowSharedFragment}

  void main() {
    float role = vMetadata.x;
    float order = vMetadata.y;
    float seed = vMetadata.w;
    if (role > 0.5) discard;
    float effectiveCount = mix(min(uPacketCount, 1.0), uPacketCount, uReactiveEnergy);
    effectiveCount += uAudioPeak * 1.15;
    float speed = (0.05 + uPacketSpeed * 0.09) * (0.62 + uReactiveEnergy * 0.84);
    float packetField = 0.0;
    float sparkField = 0.0;
    for (int packetIndex = 0; packetIndex < 8; packetIndex++) {
      float index = float(packetIndex);
      float enabled = 1.0 - step(effectiveCount, index);
      float owner = 1.0 - step(0.2, abs(mod(index, 3.0) - order));
      float center = fract(
        uTime * speed * mix(0.86, 1.18, hash11(index + 3.7))
        + hash11(seed * 1.91 + index * 7.13) * 0.88
      );
      float appearance = 0.35 + 0.65 * smoothstep(
        -0.45,
        0.72,
        sin(uTime * 0.31 + seed * 0.17 + index * 1.43)
      );
      packetField += enabled
        * owner
        * appearance
        * exp(-pow((vAlong - center) * 30.0, 2.0));
      sparkField += enabled
        * owner
        * appearance
        * pow(max(0.0, cos((vAlong - center) * 92.0)), 18.0);
    }
    float across = exp(-pow(abs(vEdge) * 2.3, 2.0));
    float energy = 0.1 + uReactiveEnergy * 0.9 + uAudioPeak * 0.34;
    float transfer = sourceTransfer(vAlong);
    float alpha = (packetField * 0.78 + sparkField * 0.22)
      * across
      * endpointFade(vAlong)
      * spatialProfile(vAlong)
      * energy
      * (1.0 + transfer * 0.16)
      * (0.22 + uGoAmount * 0.32)
      * uPower;
    alpha = min(alpha, 0.82);
    vec3 color = linearColor(role, vAlong, 1.0);
    gl_FragColor = vec4(color * alpha, alpha);
  }
`
