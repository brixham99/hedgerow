layout(location = 0) in vec3 aT;   /* blade index, height t, side */
layout(location = 1) in vec2 aG;   /* per clump, baked on the CPU: grass height, meadow */
layout(binding = 4) uniform sampler2D uMap1;
layout(binding = 5) uniform sampler2D uMap2;
uniform vec4 uGrid;   /* origin x, origin z, spacing, cells per row */
uniform vec4 uGrid2;  /* inner skip radius, outer radius, blades per clump, width scale */
out vec4 vFog; out vec3 vP; out vec3 vN; out float vT; out vec3 vCol;
float h1(float n) { return fract(sin(n) * 43758.5453); }
void main() {
    int id = gl_InstanceID; float n = uGrid.w;
    vec2 cell = vec2(float(id % int(n)), float(id / int(n)));
    vec2 base = uGrid.xy + cell * uGrid.z;
    vec2 cw = floor(base / uGrid.z + 0.5);
    float b = aT.x, t = aT.y, side = aT.z;
    float seed = cw.x * 17.13 + cw.y * 91.7 + b * 7.31;
    vec2 pos = base + (vec2(h1(seed), h1(seed + 3.1)) - 0.5) * uGrid.z * 1.6;
    vec2 muv = pos / vec2(32.0, 44.0);
    vec4 w = vec4(1.0), m2 = vec4(aG.x, 0.0, 0.0, aG.y);   /* no vertex texture fetches: they are slow on V3D */
    float d = distance(pos, uCam.xz);
    float H = m2.r * w.r * 0.6 * mix(0.55, 1.25, h1(seed + 9.0)) * mix(1.0, 0.62, m2.a);
    H *= smoothstep(uGrid2.y, uGrid2.y * 0.75, d) * smoothstep(uGrid2.x * 0.85, uGrid2.x, d) * smoothstep(0.12, 0.45, d);
    if (b >= uGrid2.z || H < 0.012) { gl_Position = vec4(2.0, 2.0, 2.0, 1.0); vP = vec3(0); vN = vec3(0, 1, 0); vT = 0.0; vCol = vec3(0); vFog = vec4(0); return; }
    float ang = h1(seed + 5.0) * 6.2832;
    vec2 dir = vec2(cos(ang), sin(ang));
    float wid = (0.004 + 0.012 * m2.a) * uGrid2.w * (1.0 - t * 0.85);
    vec2 lean = vec2(h1(seed + 11.0) - 0.5, h1(seed + 13.0) - 0.5) * H * 0.7;
    vec3 hp = uHog.xyz; vec2 away = pos - hp.xz; float ad = length(away);
    vec2 push = ad < 0.32 ? normalize(away + 1e-4) * (0.32 - ad) * 1.6 * (1.0 - uHog.w * 0.3) : vec2(0.0);
    vec2 wind = windAt(vec3(pos.x, 0.0, pos.y)) * (0.06 + 0.25 * H);
    vec2 off = (lean + wind + push) * t * t;
    float gy = (vnoise(pos * 0.18 + vec2(3.0, 7.0)) - 0.5) * 0.12 + (vnoise(pos * 0.6) - 0.5) * 0.03;
    gy *= 1.0 - clamp(smoothstep(4.5, 3.0, pos.y) + smoothstep(39.5, 41.0, pos.y), 0.0, 1.0);
    vec3 p = vec3(pos.x + dir.x * wid * side + off.x, gy + H * t * (1.0 - 0.25 * dot(off, off) / max(H * H, 1e-4)), pos.y + dir.y * wid * side + off.y);
    vP = p; vT = t;
    vN = normalize(vec3(-dir.y, 0.0, dir.x) * 0.6 + vec3(0.0, 0.8, 0.0) + vec3(off.x, 0.0, off.y) * 0.5);
    float tone = h1(seed + 21.0);
    vec3 lawn = mix(vec3(0.034, 0.072, 0.022), vec3(0.075, 0.135, 0.045), tone);
    vec3 meadow = mix(vec3(0.12, 0.17, 0.05), vec3(0.38, 0.34, 0.16), tone * t);
    vCol = mix(lawn, meadow, m2.a);
    gl_Position = uVP * vec4(p, 1.0); vFog = fogLite(p);
}
