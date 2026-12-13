layout(binding = 2) uniform sampler2DArray uDet;
uniform float uWaterLayer;
in vec3 vP; in vec3 vN; in vec2 vUV; in vec4 vC; flat in vec4 vM;
layout(location = 0) out vec4 oC;
void main() {
    float t = uCam.w;
    vec2 a = texture(uDet, vec3(vP.xz * 0.35 + vec2(t * 0.02, t * 0.013), uWaterLayer)).rg;
    vec2 b = texture(uDet, vec3(vP.xz * 0.8 - vec2(t * 0.017, -t * 0.021), uWaterLayer)).rg;
    vec2 n2 = (a + b - 1.0) * 0.35;
    /* rings spreading from where the hedgehog drinks / a fish rises */
    vec2 rc = vP.xz - vec2(6.2, 31.0); float rr = length(rc);
    float ring = sin(rr * 40.0 - t * 4.0) * exp(-rr * 2.5) * (0.5 + 0.5 * sin(t * 0.3));
    n2 += normalize(rc + 1e-4) * ring * 0.15;
    vec3 N = normalize(vec3(n2.x, 1.0, n2.y));
    vec3 V = normalize(uCam.xyz - vP);
    vec3 R = reflect(-V, N);
    float fres = 0.03 + 0.97 * pow(1.0 - max(dot(N, V), 0.0), 5.0);
    vec3 refl = skyCol(normalize(vec3(R.x, abs(R.y), R.z)));
    /* glints of every light on the water */
    int nl = int(uMisc.z);
    for (int i = 0; i < NL; i++) {
        if (i >= nl) break;
        vec3 l = uLP[i].xyz - vP; float d2 = dot(l, l); l *= inversesqrt(d2);
        refl += uLC[i].rgb * pow(max(dot(R, l), 0.0), 300.0) * 30.0 / (1.0 + d2 * 0.05);
    }
    refl += uMoonCol.rgb * pow(max(dot(R, uMoonDir.xyz), 0.0), 400.0) * 40.0;
    vec3 deep = vec3(0.004, 0.009, 0.01);
    vec3 c = mix(deep, refl, fres);
    oC = vec4(fogIt(c, vP), 1.0);
}
