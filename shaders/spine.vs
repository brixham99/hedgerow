layout(location = 0) in vec3 aT;       /* cos, sin, v */
layout(location = 1) in vec4 aBase;    /* xyz, tone */
layout(location = 2) in vec4 aTip;     /* xyz offset */
out vec4 vFog; out vec3 vP; out vec3 vN; out float vV; out float vTone;
void main() {
    vec3 d = aTip.xyz; float L = length(d); vec3 f = d / max(L, 1e-6);
    vec3 up = abs(f.y) < 0.9 ? vec3(0, 1, 0) : vec3(1, 0, 0);
    vec3 u = normalize(cross(f, up)), w = cross(u, f);
    float v = aT.z;
    float r = mix(0.0032, 0.0005, v) * (0.85 + 0.3 * fract(aBase.w * 17.0));
    vec3 rad = u * aT.x + w * aT.y;
    vec3 p = aBase.xyz + d * v + rad * r;
    vP = p; vN = normalize(rad + f * 0.15); vV = v; vTone = aBase.w;
#ifdef SHADOW
    gl_Position = uShadowVP * vec4(p, 1.0);
#else
    gl_Position = uVP * vec4(p, 1.0); vFog = fogParams(p);
#endif
}
