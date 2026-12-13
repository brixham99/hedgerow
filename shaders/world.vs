invariant gl_Position;
layout(location = 0) in vec3 aP;
layout(location = 1) in vec3 aN;
layout(location = 2) in vec2 aUV;
layout(location = 3) in vec4 aC;
layout(location = 4) in vec4 aM;
out vec4 vFog; out vec3 vP; out vec3 vN; out vec2 vUV; out vec4 vC; flat out vec4 vM;
void main() {
    vec3 p = aP;
    float w = aM.z / 255.0;
    if (w > 0.0) { vec2 o = windAt(p) * w * 0.06; p.xz += o; p.y -= dot(o, o) * 2.0; }
    vP = p; vN = aN; vUV = aUV; vC = aC; vM = aM;
#if defined(PREPASS)
    gl_Position = uVP * vec4(p, 1.0);
#elif defined(SHADOW)
    gl_Position = uShadowVP * vec4(p, 1.0);
#else
    gl_Position = uVP * vec4(p, 1.0); vFog = fogParams(p);
#endif
}
