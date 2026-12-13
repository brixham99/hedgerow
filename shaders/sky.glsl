vec3 skyCol(vec3 d) {
    float t = uCam.w, dawn = uGndAmb.w;
    float y = d.y;
    vec3 zen = mix(vec3(0.004, 0.007, 0.024), vec3(0.06, 0.09, 0.2), dawn);
    vec3 hor = mix(vec3(0.03, 0.05, 0.11), vec3(0.5, 0.3, 0.25), dawn);
    vec3 c = mix(hor, zen, pow(clamp(y, 0.0, 1.0), 0.45));
    /* last of the dusk / town glow low in the west-north-west */
    float az = atan(d.x, -d.z);
    float glow = exp(-max(y, 0.0) * 9.0) * (0.5 + 0.5 * cos(az + 1.9));
    c += vec3(0.08, 0.045, 0.03) * glow * (1.0 + dawn * 4.0);
    c += vec3(0.02, 0.025, 0.04) * exp(-max(y, 0.0) * 4.0);
    /* stars */
    if (y > 0.02) {
        vec3 sd = d * 220.0; vec3 cell = floor(sd); vec3 f = fract(sd) - 0.5;
        float h = hash12(cell.xy + cell.z * 13.1);
        float star = step(0.985, h) * smoothstep(0.32, 0.0, length(f)) * (0.5 + 0.5 * sin(t * (2.0 + h * 5.0) + h * 40.0));
        c += vec3(0.8, 0.85, 1.0) * star * 0.9 * smoothstep(0.02, 0.25, y) * (1.0 - dawn);
        /* the milky haze */
        c += vec3(0.01, 0.012, 0.02) * vnoise(d.xz * 6.0 + d.y * 3.0) * smoothstep(0.1, 0.6, y);
    }
    /* crescent moon */
    vec3 md = normalize(vec3(uMoonDir.x, uMoonDir.y * 0.62, uMoonDir.z));
    float cm = dot(d, md);
    float disc = smoothstep(0.99955, 0.9997, cm);
    vec3 off = normalize(md + vec3(0.012, 0.009, 0.0));
    float bite = smoothstep(0.99955, 0.9997, dot(d, off));
    c += vec3(1.0, 0.96, 0.85) * max(disc - bite, 0.0) * 6.0;
    c += vec3(0.25, 0.3, 0.45) * pow(max(cm, 0.0), 300.0) * 0.6 + vec3(0.08, 0.1, 0.16) * pow(max(cm, 0.0), 20.0) * 0.4;
    /* thin moonlit cloud */
    if (y > 0.0) {
        vec2 cp = d.xz / (y + 0.15) * 1.3 + vec2(t * 0.004, t * 0.002);
        float cl = vnoise(cp) * 0.55 + vnoise(cp * 2.3) * 0.3 + vnoise(cp * 5.1) * 0.15;
        cl = smoothstep(0.55, 0.85, cl) * smoothstep(0.0, 0.25, y);
        vec3 cc = mix(vec3(0.02, 0.025, 0.045), vec3(0.12, 0.13, 0.17), pow(max(cm, 0.0), 6.0)) + vec3(0.05, 0.03, 0.03) * glow;
        c = mix(c, cc, cl * 0.8);
    }
    return c;
}
