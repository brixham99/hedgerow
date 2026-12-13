precision highp float;
precision highp int;
precision highp sampler2DArray;
precision highp sampler2DShadow;
#define NL 12
layout(std140, binding = 0) uniform Frame {
    mat4 uVP; mat4 uShadowVP; mat4 uInvVP;
    vec4 uCam;      /* xyz camera, w time */
    vec4 uMoonDir;  /* xyz toward the moon, w moon-in-sky elevation tweak */
    vec4 uMoonCol;  /* rgb, w exposure */
    vec4 uSkyAmb;   /* rgb, w wind */
    vec4 uGndAmb;   /* rgb, w dawn 0..1 */
    vec4 uFog;      /* rgb, w density */
    vec4 uHog;      /* xyz hedgehog, w curl */
    vec4 uMisc;     /* x sniff, y flood, z light count, w grass radius */
    vec4 uLP[NL];   /* xyz, w range */
    vec4 uLC[NL];   /* rgb */
    mat4 uDynVP;    /* creature shadow box around the hedgehog */
};
float hash12(vec2 p) { vec3 p3 = fract(vec3(p.xyx) * 0.1031); p3 += dot(p3, p3.yzx + 33.33); return fract((p3.x + p3.y) * p3.z); }
float vnoise(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash12(i), hash12(i + vec2(1, 0)), f.x), mix(hash12(i + vec2(0, 1)), hash12(i + vec2(1, 1)), f.x), f.y); }
vec2 windAt(vec3 p) {
    float t = uCam.w, w = uSkyAmb.w;
    float g = 0.6 + 0.4 * sin(t * 0.37 + p.x * 0.05) * sin(t * 0.23 + p.z * 0.07);
    return vec2(sin(t * 1.7 + p.x * 0.9 + p.z * 0.4) + 0.4 * sin(t * 3.9 + p.z * 2.1), cos(t * 1.3 + p.z * 0.8) * 0.6) * w * g;
}
/* fog + drifting mist + the glow of nearby lights, evaluated per vertex */
vec4 fogParams(vec3 P) {
    vec3 d = P - uCam.xyz; float dist = length(d);
    float f = 1.0 - exp(-dist * uFog.w);
    float m = vnoise(P.xz * 0.35 + vec2(uCam.w * 0.05, uCam.w * 0.02)) * 0.6 + vnoise(P.xz * 1.3 - uCam.w * 0.08) * 0.4;
    float mist = exp(-max(P.y, 0.0) * 4.0) * (0.35 + 0.65 * m) * (1.0 - exp(-dist * 0.12)) * 0.55;
    int nl = int(uMisc.z); vec3 glow = vec3(0.0);
    for (int i = 0; i < NL; i++) { if (i >= nl) break; vec3 q = uLP[i].xyz - P; float d2 = dot(q, q); glow += uLC[i].rgb * 0.06 / (1.0 + d2 * 0.6); }
    return vec4(glow, clamp(f + mist, 0.0, 0.92));
}
vec4 fogLite(vec3 P) {
    float dist = length(P - uCam.xyz);
    float f = 1.0 - exp(-dist * uFog.w);
    float m = vnoise(P.xz * 0.35 + vec2(uCam.w * 0.05, uCam.w * 0.02));
    float mist = exp(-max(P.y, 0.0) * 4.0) * (0.35 + 0.65 * m) * (1.0 - exp(-dist * 0.12)) * 0.55;
    return vec4(0.0, 0.0, 0.0, clamp(f + mist, 0.0, 0.92));
}
