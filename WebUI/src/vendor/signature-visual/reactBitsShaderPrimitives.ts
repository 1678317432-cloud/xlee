/*
 * Adapted from the React Bits Orb and Threads shader primitives.
 * Source and license details are recorded in SOURCES.md beside this file.
 */
export const reactBitsNoisePrimitives = /* glsl */ `
  vec3 signatureHash33(vec3 p3) {
    p3 = fract(p3 * vec3(0.1031, 0.11369, 0.13787));
    p3 += dot(p3, p3.yxz + 19.19);
    return -1.0 + 2.0 * fract(
      vec3(p3.x + p3.y, p3.x + p3.z, p3.y + p3.z) * p3.zyx
    );
  }

  float signatureSimplex3(vec3 p) {
    const float k1 = 0.333333333;
    const float k2 = 0.166666667;
    vec3 i = floor(p + (p.x + p.y + p.z) * k1);
    vec3 d0 = p - (i - (i.x + i.y + i.z) * k2);
    vec3 e = step(vec3(0.0), d0 - d0.yzx);
    vec3 i1 = e * (1.0 - e.zxy);
    vec3 i2 = 1.0 - e.zxy * (1.0 - e);
    vec3 d1 = d0 - (i1 - k2);
    vec3 d2 = d0 - (i2 - k1);
    vec3 d3 = d0 - 0.5;
    vec4 h = max(
      0.6 - vec4(dot(d0, d0), dot(d1, d1), dot(d2, d2), dot(d3, d3)),
      0.0
    );
    vec4 n = h * h * h * h * vec4(
      dot(d0, signatureHash33(i)),
      dot(d1, signatureHash33(i + i1)),
      dot(d2, signatureHash33(i + i2)),
      dot(d3, signatureHash33(i + 1.0))
    );
    return dot(vec4(31.316), n);
  }

  float signatureFbm3(vec3 p) {
    float value = 0.0;
    float amplitude = 0.55;
    for (int octave = 0; octave < 3; octave++) {
      value += signatureSimplex3(p) * amplitude;
      p = p * 1.93 + vec3(1.7, -0.9, 1.3);
      amplitude *= 0.48;
    }
    return value;
  }
`
