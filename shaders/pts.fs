in vec4 vC;
layout(location = 0) out vec4 oC;
void main() {
    vec2 q = gl_PointCoord * 2.0 - 1.0; float r = dot(q, q);
    if (r > 1.0) discard;
    float a = mix(exp(-r * 6.0), 1.0 - r, vC.a);
    oC = vec4(vC.rgb * a, 1.0);
}
