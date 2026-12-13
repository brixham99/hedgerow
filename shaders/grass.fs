in vec4 vFog; in vec3 vP; in vec3 vN; in float vT; in vec3 vCol;
layout(location = 0) out vec4 oC;
void main() {
    vec3 N = normalize(vN); if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(uCam.xyz - vP);
    float sh = shadowAt(vP, N);
    vec3 alb = vCol * mix(0.35, 1.15, vT);
    vec3 c = lightLite(vP, N, alb, mix(0.3, 1.0, vT), 0.6, sh);
    oC = vec4(applyFog(c, vFog), 1.0);
}
