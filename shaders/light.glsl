layout(binding = 3) uniform sampler2DShadow uShadow;
layout(binding = 6) uniform sampler2DShadow uShadowDyn;
float pcf4(sampler2DShadow sm, mat4 m, vec3 P, float bias) {   /* one tap: LINEAR compare filtering gives 2x2 PCF in hardware */
    vec4 s = m * vec4(P, 1.0);
    vec3 c = s.xyz * 0.5 + 0.5;
    if (c.x <= 0.0 || c.x >= 1.0 || c.y <= 0.0 || c.y >= 1.0 || c.z >= 1.0) return 1.0;
    return texture(sm, vec3(c.xy, c.z - bias));
}
float shadowAt(vec3 P, vec3 N) {
    vec3 Q = P + N * 0.02 + uMoonDir.xyz * 0.01;
    float s = pcf4(uShadow, uShadowVP, Q, 0.0005);
    vec2 dd = abs(P.xz - uHog.xz);
    if (max(dd.x, dd.y) < 3.4) s = min(s, pcf4(uShadowDyn, uDynVP, P + N * 0.006 + uMoonDir.xyz * 0.003, 0.0008));
    return s;
}
/* moon + sky/ground ambient + up to NL warm point lights; trans = leaf translucency, spec = specular weight */
vec3 lightAll(vec3 P, vec3 N, vec3 V, vec3 alb, float rough, float ao, float trans, float spec, float sh) {
    vec3 L = uMoonDir.xyz;
    float ndl = dot(N, L);
    vec3 c = uMoonCol.rgb * sh * (max(ndl, 0.0) + max(-ndl, 0.0) * trans * 0.7) * alb;
    float sp = pow(max(dot(N, normalize(L + V)), 0.0), mix(160.0, 8.0, rough)) * spec * (1.0 - rough * 0.8);
    c += uMoonCol.rgb * sp * sh * max(ndl, 0.0);
    float hemi = N.y * 0.5 + 0.5;
    c += alb * mix(uGndAmb.rgb, uSkyAmb.rgb, hemi) * ao;
    int nl = int(uMisc.z);
    for (int i = 0; i < NL; i++) {
        if (i >= nl) break;
        vec3 d = uLP[i].xyz - P; float d2 = dot(d, d), r = uLP[i].w;
        if (d2 > r * r) continue;
        float inv = inversesqrt(d2); vec3 l = d * inv;
        float f = 1.0 - d2 / (r * r); float att = f * f / (1.0 + d2 * 0.9);
        float nd = dot(N, l);
        float s = spec > 0.9 ? pow(max(dot(N, normalize(l + V)), 0.0), mix(120.0, 8.0, rough)) * spec * (1.0 - rough * 0.8) : 0.0;
        c += uLC[i].rgb * att * ((max(nd, 0.0) + max(-nd, 0.0) * trans) * alb * mix(ao, 1.0, 0.5) + s * max(nd, 0.0));
    }
    return c;
}
vec3 fogIt(vec3 c, vec3 P) {
    vec3 d = P - uCam.xyz; float dist = length(d);
    float f = 1.0 - exp(-dist * uFog.w);
    float m = vnoise(P.xz * 0.35 + vec2(uCam.w * 0.05, uCam.w * 0.02)) * 0.6 + vnoise(P.xz * 1.3 - uCam.w * 0.08) * 0.4;
    float mist = exp(-max(P.y, 0.0) * 4.0) * (0.35 + 0.65 * m) * (1.0 - exp(-dist * 0.12)) * 0.55;
    vec3 fc = uFog.rgb;
    /* the mist picks up the warm lights it drifts through */
    int nl = int(uMisc.z);
    vec3 glow = vec3(0.0);
    for (int i = 0; i < NL; i++) { if (i >= nl) break; vec3 q = uLP[i].xyz - P; float d2 = dot(q, q); glow += uLC[i].rgb * 0.06 / (1.0 + d2 * 0.6); }
    return mix(c, fc + glow, clamp(f + mist, 0.0, 0.92));
}
vec3 perturb(vec3 N, vec3 P, vec2 uv, vec2 nxy, float strength) {
    vec3 dp1 = dFdx(P), dp2 = dFdy(P); vec2 du1 = dFdx(uv), du2 = dFdy(uv);
    vec3 dp2perp = cross(dp2, N), dp1perp = cross(N, dp1);
    vec3 T = dp2perp * du1.x + dp1perp * du2.x, B = dp2perp * du1.y + dp1perp * du2.y;
    float im = inversesqrt(max(max(dot(T, T), dot(B, B)), 1e-12));
    vec2 n = (nxy * 2.0 - 1.0) * strength;
    return normalize(T * im * n.x + B * im * n.y + N * sqrt(max(1.0 - dot(n, n), 0.0)));
}
vec3 applyFog(vec3 c, vec4 fg) { return mix(c, uFog.rgb + fg.rgb, fg.a); }
/* cheap diffuse-only lighting for grass blades */
vec3 lightLite(vec3 P, vec3 N, vec3 alb, float ao, float trans, float sh) {
    float ndl = dot(N, uMoonDir.xyz);
    vec3 c = uMoonCol.rgb * sh * (max(ndl, 0.0) + max(-ndl, 0.0) * trans * 0.7) * alb;
    c += alb * mix(uGndAmb.rgb, uSkyAmb.rgb, N.y * 0.5 + 0.5) * ao;
    int nl = int(uMisc.z);
    for (int i = 0; i < NL; i++) {
        if (i >= nl) break;
        vec3 d = uLP[i].xyz - P; float d2 = dot(d, d), r = uLP[i].w;
        if (d2 > r * r) continue;
        float f = 1.0 - d2 / (r * r); float att = f * f / (1.0 + d2 * 0.9);
        float nd = dot(N, d * inversesqrt(d2));
        c += uLC[i].rgb * att * (max(nd, 0.0) + max(-nd, 0.0) * trans) * alb * mix(ao, 1.0, 0.5);
    }
    return c;
}
