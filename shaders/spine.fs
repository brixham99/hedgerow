in vec4 vFog; in vec3 vP; in vec3 vN; in float vV; in float vTone;
#ifdef SHADOW
void main() {}
#else
layout(location = 0) out vec4 oC;
void main() {
    /* banding: dark root, cream band, chocolate shaft, pale tip */
    vec3 dark = vec3(0.055, 0.035, 0.022), cream = vec3(0.62, 0.52, 0.38), choc = vec3(0.11, 0.065, 0.035), tip = vec3(0.75, 0.66, 0.5);
    float s = vTone;
    float b1 = 0.22 + 0.06 * s, b2 = 0.42 + 0.08 * fract(s * 7.0), b3 = 0.8 + 0.06 * fract(s * 13.0);
    vec3 c = vV < b1 ? dark : vV < b2 ? cream : vV < b3 ? choc : tip;
    if (s > 0.9) c = mix(c, cream * 1.1, 0.7);      /* the odd pale spine */
    c *= 0.85 + 0.3 * fract(s * 31.0);
    vec3 N = normalize(vN); if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(uCam.xyz - vP);
    float sh = shadowAt(vP, N);
    vec3 col = lightAll(vP, N, V, c, 0.35, 0.6 + 0.4 * vV, 0.1, 1.2, sh);
    oC = vec4(applyFog(col, vFog), 1.0);
}
#endif
