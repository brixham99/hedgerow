layout(binding = 1) uniform sampler2DArray uAlb;
layout(binding = 2) uniform sampler2DArray uDet;
layout(binding = 4) uniform sampler2D uMap1;
layout(binding = 5) uniform sampler2D uMap2;
uniform ivec4 uLayers;   /* grass soil gravel patio */
in vec4 vFog; in vec3 vP; in float vMacro;
#ifdef SHADOW
void main() {}
#else
layout(location = 0) out vec4 oC;
void main() {
    vec2 muv = vP.xz / vec2(32.0, 44.0);
    vec4 w = texture(uMap1, muv), m2 = texture(uMap2, muv);
    bool inside = muv.x > 0.0 && muv.x < 1.0 && muv.y > 0.0 && muv.y < 1.0;
    if (!inside) { w = vec4(1, 0, 0, 0); m2 = vec4(0.1, 0, 0, 0); }
    vec2 uvg = vP.xz / 1.4, uvs = vP.xz / 1.6, uvr = vP.xz / 1.1, uvp = vP.xz / 2.6;
    /* only fetch the materials present here (most pixels are one) */
    vec4 ag = vec4(0.0), dg = vec4(0.5, 0.5, 1.0, 0.0), as_ = ag, ds = dg, ar = ag, dr = dg, ap = ag, dp = dg;
    if (w.x > 0.004) { ag = texture(uAlb, vec3(uvg, float(uLayers.x))); dg = texture(uDet, vec3(uvg, float(uLayers.x))); }
    if (w.y > 0.004) { as_ = texture(uAlb, vec3(uvs, float(uLayers.y))); ds = texture(uDet, vec3(uvs, float(uLayers.y))); }
    if (w.z > 0.004) { ar = texture(uAlb, vec3(uvr, float(uLayers.z))); dr = texture(uDet, vec3(uvr, float(uLayers.z))); }
    if (w.w > 0.004) { ap = texture(uAlb, vec3(uvp, float(uLayers.w))); dp = texture(uDet, vec3(uvp, float(uLayers.w))); }
    /* height-aware blend for crisper transitions */
    vec4 h = vec4(dg.a, ds.a, dr.a, dp.a);
    vec4 b = max(w + h * 0.35 - (max(max(w.x, w.y), max(w.z, w.w)) * 0.75), 0.0);
    b /= max(b.x + b.y + b.z + b.w, 1e-4);
    vec3 alb = ag.rgb * ag.rgb * b.x * 0.75 + as_.rgb * as_.rgb * b.y + ar.rgb * ar.rgb * b.z * 0.55 + ap.rgb * ap.rgb * b.w * 0.8;
    float rough = ag.a * b.x + as_.a * b.y + ar.a * b.z + ap.a * b.w;
    float ao = dg.b * b.x + ds.b * b.y + dr.b * b.z + dp.b * b.w;
    vec2 nxy = dg.rg * b.x + ds.rg * b.y + dr.rg * b.z + dp.rg * b.w;
    /* mown stripes */
    float stripe = mod(floor(vP.x / 1.1), 2.0);
    alb *= 1.0 + (stripe - 0.5) * 0.22 * m2.g * b.x;
    /* leaf litter and shade at the foot of hedges */
    float lit = fract(dg.a * 7.31 + ds.a * 3.7);
    alb = mix(alb, vec3(0.05, 0.035, 0.02) * (0.6 + 0.8 * lit), m2.b * 0.75);
    ao *= 1.0 - m2.b * 0.45;
    /* meadow floor */
    alb = mix(alb, alb * vec3(1.1, 1.0, 0.65), m2.a * 0.6);
    float macro = vMacro;
    alb *= 0.8 + 0.4 * macro;
    vec3 N = perturb(vec3(0.0, 1.0, 0.0), vP, uvg * b.x + uvs * b.y + uvr * b.z + uvp * b.w, nxy, 0.9);
    vec3 V = normalize(uCam.xyz - vP);
    float sh = shadowAt(vP, N);
    vec3 c = lightAll(vP, N, V, alb, rough, ao, 0.0, 0.25 + b.w * 0.2, sh);
    oC = vec4(applyFog(c, vFog), 1.0);
}
#endif
