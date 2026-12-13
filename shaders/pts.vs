layout(location = 0) in vec4 aP;    /* xyz, size (m) */
layout(location = 1) in vec4 aC;    /* rgb intensity, softness */
out vec4 vC;
uniform float uPx;   /* pixels per metre at distance 1 */
void main() {
    vec4 c = uVP * vec4(aP.xyz, 1.0);
    gl_Position = c;
    gl_PointSize = clamp(aP.w * uPx / max(c.w, 0.05), 1.0, 64.0);
    float fade = clamp(aP.w * uPx / max(c.w, 0.05), 0.0, 1.0);
    vC = vec4(aC.rgb * fade, aC.a);
}
