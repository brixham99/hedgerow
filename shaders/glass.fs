in vec3 vP; in vec3 vN; in vec2 vUV; in vec4 vC; flat in vec4 vM;
layout(location = 0) out vec4 oC;
void main() {
    vec3 N = normalize(vN); vec3 V = normalize(uCam.xyz - vP); if (dot(N, V) < 0.0) N = -N;
    float fres = 0.06 + 0.94 * pow(1.0 - max(dot(N, V), 0.0), 4.0);
    vec3 R = reflect(-V, N);
    vec3 c = skyCol(normalize(vec3(R.x, abs(R.y), R.z))) * 1.5;
    int nl = int(uMisc.z); vec3 glow = vec3(0.0);
    for (int i = 0; i < NL; i++) { if (i >= nl) break; vec3 l = uLP[i].xyz - vP; float d2 = dot(l, l); glow += uLC[i].rgb * 0.25 / (1.0 + d2 * 0.8); }
    float smear = vnoise(vUV * 9.0) * 0.5 + 0.5;
    oC = vec4(fogIt(c * fres + glow * smear * 0.4, vP), clamp(0.12 + fres * 0.6 + smear * 0.06, 0.0, 0.9));
}
