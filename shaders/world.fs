layout(binding = 1) uniform sampler2DArray uAlb;
layout(binding = 2) uniform sampler2DArray uDet;
in vec4 vFog; in vec3 vP; in vec3 vN; in vec2 vUV; in vec4 vC; flat in vec4 vM;
#ifdef SHADOW
void main() {
    int mat = int(vM.y + 0.5);
    if (mat == 1 || mat == 8) { if (texture(uAlb, vec3(vUV, vM.x)).a < 0.5) discard; }
}
#else
layout(location = 0) out vec4 oC;
void main() {
    int mat = int(vM.y + 0.5);
    vec4 a = texture(uAlb, vec3(vUV, vM.x));
    vec3 tint = vC.rgb * vC.rgb;
    if (mat == 2) {      /* emissive: windows, lamps, bulbs */
        float e = vM.w / 255.0;
        vec3 c = tint * (0.85 + 0.15 * a.g) * e * 3.0;
        oC = vec4(applyFog(c, vFog), 1.0); return;
    }
    float alpha = a.a;
    bool card = (mat == 1 || mat == 8);
#ifndef NODISCARD
    if (card && alpha < 0.5) discard;
#endif
    vec3 N = normalize(vN);
    if (!gl_FrontFacing) N = -N;
    vec3 V = normalize(uCam.xyz - vP);
    vec4 d = texture(uDet, vec3(vUV, vM.x));
    vec3 alb = a.rgb * a.rgb * tint;
    float rough = card ? 0.7 : a.a, ao = d.b, trans = 0.0, spec = 0.25;
    N = perturb(N, vP, vUV, d.rg, card ? 0.4 : 0.9);
    if (mat == 4) { rough *= 0.35; spec = 1.0; }
    else if (mat == 1) { trans = 0.55; spec = 0.3; ao = mix(0.55, 1.0, ao); }
    else if (mat == 8) { trans = 0.2; spec = 0.6; rough = 0.35; }
    else if (mat == 5) { rough = 0.04; spec = 3.0; alb *= 0.6; }
    else if (mat == 6) {  /* iridescent beetle */
        float f = 1.0 - max(dot(N, V), 0.0);
        alb = mix(vec3(0.02, 0.18, 0.08), vec3(0.25, 0.05, 0.35), f) + vec3(0.0, 0.1, 0.05) * a.r;
        rough = 0.15; spec = 2.0;
    }
    else if (mat == 7) { spec = 0.15; trans = 0.15; }
    float sh = shadowAt(vP, N);
    vec3 c = lightAll(vP, N, V, alb, rough, ao, trans, spec, sh);
    if (mat == 7) {   /* soft fur sheen on the rim */
        float rim = pow(1.0 - max(dot(N, V), 0.0), 3.0);
        c += rim * (uMoonCol.rgb * 0.25 + uSkyAmb.rgb * 0.8) * alb * 4.0;
    }
    if (mat == 5) {   /* glossy eyes: a guaranteed catchlight */
        vec3 R = reflect(-V, N);
        c += vec3(1.0, 0.95, 0.85) * pow(max(dot(R, normalize(vec3(0.3, 0.8, 0.2))), 0.0), 180.0) * 4.0;
        c += vec3(1.0, 0.75, 0.5) * pow(max(dot(R, normalize(vec3(-0.5, 0.4, 0.6))), 0.0), 220.0) * 2.5;
    }
    if (vM.w > 0.5 && mat != 2) c += alb * 4.0 * vM.w / 255.0 + vec3(0.9, 0.6, 0.2) * 0.3 * vM.w / 255.0;   /* sniffed-out supper glows */
    oC = vec4(applyFog(c, vFog), 1.0);
}
#endif
