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
  varying vec2 vClipPosition;

  void main() {
    float role = metadata.x;
    float coreWidth = mix(
      uHeroWidth,
      mix(uSecondaryWidth, uSecondaryWidth * 0.58, step(1.5, role)),
      step(0.5, role)
    );
    float widthScale = uPass < 0.5 ? 1.0 : (uPass < 1.5 ? uHaloRadius * 1.04 : 1.62);
    vec2 pixelToClip = vec2(2.0 / max(uCssResolution.x, 1.0), 2.0 / max(uCssResolution.y, 1.0));
    vec2 expanded = position + normal * edge * coreWidth * widthScale * pixelToClip;
    vEdge = edge;
    vAlong = along;
    vMetadata = metadata;
    vClipPosition = expanded;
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
  uniform float uTextureDebugMode;
  uniform vec2 uCssResolution;

  varying float vEdge;
  varying float vAlong;
  varying vec4 vMetadata;
  varying vec2 vClipPosition;

  float hash11(float value) {
    return fract(sin(value * 127.1) * 43758.5453123);
  }

  float smoothNoise1(float coordinate) {
    float cell = floor(coordinate);
    float fraction = fract(coordinate);
    float interpolation = fraction * fraction * fraction
      * (fraction * (fraction * 6.0 - 15.0) + 10.0);
    return mix(hash11(cell), hash11(cell + 1.0), interpolation);
  }

  float wrappedDistance(float a, float b) {
    return abs(fract(a - b + 0.5) - 0.5);
  }

  float aaCore(float edgeDistance) {
    float antialiasWidth = max(fwidth(edgeDistance) * 1.1, 0.006);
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
    float transportCoordinate =
      along * 5.2 - uTime * (0.38 + uFlowSpeed * 0.46) + vMetadata.w;
    float leakPulse = 0.9 + 0.1 * smoothNoise1(transportCoordinate);
    return source * leakPulse;
  }

  float orbNormalizedRadius() {
    float aspect = uCssResolution.x / max(uCssResolution.y, 1.0);
    return length(vec2(vClipPosition.x * aspect, vClipPosition.y)) / 0.772;
  }

  float orbOcclusionMask(float radial) {
    return smoothstep(0.994, 1.026, radial);
  }

  float orbEdgeCoupling(float radial) {
    float outside = smoothstep(0.992, 1.008, radial);
    float edgeShell = exp(-pow((radial - 1.024) / 0.04, 2.0));
    return outside * edgeShell;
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
    if (uTextureDebugMode > 1.5) discard;
    float role = vMetadata.x;
    float order = vMetadata.y;
    float seed = vMetadata.w;
    float active = activeLineMask(order);
    float edgeAlpha = aaCore(abs(vEdge));
    float roleStrength = role < 0.5 ? 1.0 : role < 1.5 ? 0.74 : 0.12;
    float idleFloor = role < 0.5 ? 0.3 : role < 1.5 ? 0.08 : 0.02;
    float energy = idleFloor + uReactiveEnergy * (1.0 - idleFloor);
    float transportCoordinate =
      vAlong * (7.2 + hash11(seed) * 1.4)
      - uTime * (0.72 + uFlowSpeed * 0.9)
      + seed;
    float domainWarp = smoothNoise1(transportCoordinate * 0.47 + seed * 0.31);
    float flowA = smoothNoise1(transportCoordinate + domainWarp * 0.42);
    float flowB = smoothNoise1(
      transportCoordinate * 1.83
      - uTime * (0.19 + uFlowSpeed * 0.14)
      + seed * 1.37
    );
    float causticThread = 0.5 + 0.5 * sin(
      transportCoordinate * 0.72 + domainWarp * 0.58
    );
    float outwardFlow = 0.84 + flowA * 0.09 + flowB * 0.045 + causticThread * 0.025;
    float localPeakCenter = fract(uTime * (0.13 + uFlowSpeed * 0.095) + hash11(seed) * 0.82);
    float localPeak = uAudioPeak * exp(-pow((vAlong - localPeakCenter) * 23.0, 2.0));
    float transfer = sourceTransfer(vAlong);
    float orbRadial = orbNormalizedRadius();
    float occlusion = orbOcclusionMask(orbRadial);
    float edgeCoupling = orbEdgeCoupling(orbRadial);
    float alpha = edgeAlpha
      * endpointFade(vAlong)
      * spatialProfile(vAlong)
      * active
      * roleStrength
      * energy
      * (0.66 + uGoAmount * 0.34)
      * (outwardFlow + transfer * (0.08 + uReactiveEnergy * 0.07))
      * uPower;
    alpha *= occlusion * (1.0 + edgeCoupling * 0.26);
    alpha *= mix(1.0, 0.86, uMuted);
    alpha = min(alpha, 0.94);
    vec3 color = linearColor(role, vAlong, outwardFlow + localPeak + transfer * 0.42);
    color = mix(color, uHighlightColor, transfer * (0.05 + uReactiveEnergy * 0.04));
    color = mix(color, uHighlightColor, edgeCoupling * 0.12);
    alpha *= clamp(uCoreHaloRatio / 4.35, 0.82, 1.18) + localPeak * 0.15;
    gl_FragColor = vec4(color * alpha, alpha);
  }
`

export const waveHaloFragmentShader = /* glsl */ `
  ${waveFlowSharedFragment}

  void main() {
    if (uTextureDebugMode > 0.5 && uTextureDebugMode < 1.5) discard;
    float role = vMetadata.x;
    float order = vMetadata.y;
    if (role > 0.5) discard;
    float radial = abs(vEdge);
    float lightCore = exp(-radial * radial * 5.1);
    float volumetricScatter =
      exp(-radial * radial * 2.35) * 0.76
      + exp(-radial * radial * 0.88) * 0.24;
    float haloCoordinate =
      vAlong * 5.4 - uTime * (0.24 + uFlowSpeed * 0.31) + vMetadata.w;
    float volumetricFold = 0.89 + 0.11 * smoothNoise1(haloCoordinate);
    float atmosphericVariation =
      0.91 + 0.09 * smoothNoise1(haloCoordinate * 0.53 + 11.7);
    float transfer = sourceTransfer(vAlong);
    float scatterShape = lightCore * 0.18
      + volumetricScatter * atmosphericVariation * 0.82;
    float energy = 0.13 + uReactiveEnergy * 0.87;
    float orbRadial = orbNormalizedRadius();
    float occlusion = orbOcclusionMask(orbRadial);
    float edgeCoupling = orbEdgeCoupling(orbRadial);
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
    alpha *= occlusion * (1.0 + edgeCoupling * 0.42);
    alpha = min(alpha * 1.12, 0.32);
    alpha *= mix(1.0, 0.84, uMuted);
    vec3 color = linearColor(role, vAlong, 0.2 + transfer * 0.34) * 0.7;
    color = mix(color, uHighlightColor, transfer * 0.075 + edgeCoupling * 0.1);
    gl_FragColor = vec4(color * alpha, alpha);
  }
`

export const wavePacketFragmentShader = /* glsl */ `
  ${waveFlowSharedFragment}

  void main() {
    if (uTextureDebugMode > 1.5) discard;
    float role = vMetadata.x;
    float order = vMetadata.y;
    float seed = vMetadata.w;
    if (role > 0.5) discard;
    float effectiveCount = mix(min(uPacketCount, 1.0), uPacketCount, uReactiveEnergy);
    effectiveCount += uAudioPeak * 1.15;
    float speed = (0.05 + uPacketSpeed * 0.09) * (0.62 + uReactiveEnergy * 0.84);
    float transportSheen = 0.0;
    for (int packetIndex = 0; packetIndex < 8; packetIndex++) {
      float index = float(packetIndex);
      float enabled = 1.0 - smoothstep(effectiveCount - 0.7, effectiveCount + 0.1, index);
      float owner = 1.0 - step(0.2, abs(mod(index, 3.0) - order));
      float center = fract(
        uTime * speed * mix(0.86, 1.18, hash11(index + 3.7))
        + hash11(seed * 1.91 + index * 7.13) * 0.88
      );
      float appearance =
        0.62 + 0.38 * smoothNoise1(uTime * 0.16 + seed * 0.17 + index * 1.43);
      float distanceToCenter = wrappedDistance(vAlong, center);
      transportSheen += enabled
        * owner
        * appearance
        * exp(-pow(distanceToCenter * 6.2, 2.0));
    }
    float across = exp(-pow(abs(vEdge) * 2.3, 2.0));
    float energy = 0.1 + uReactiveEnergy * 0.9 + uAudioPeak * 0.34;
    float transfer = sourceTransfer(vAlong);
    float orbRadial = orbNormalizedRadius();
    float occlusion = orbOcclusionMask(orbRadial);
    float edgeCoupling = orbEdgeCoupling(orbRadial);
    float alpha = transportSheen
      * across
      * endpointFade(vAlong)
      * spatialProfile(vAlong)
      * energy
      * (1.0 + transfer * 0.16)
      * (0.055 + uGoAmount * 0.075)
      * uPower;
    alpha *= occlusion * (1.0 + edgeCoupling * 0.18);
    alpha = min(alpha, 0.24);
    vec3 color = linearColor(role, vAlong, 1.0);
    gl_FragColor = vec4(color * alpha, alpha);
  }
`
