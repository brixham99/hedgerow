in vec2 vNdc;
layout(location = 0) out vec4 oC;
void main() {
    vec4 a = uInvVP * vec4(vNdc, 1.0, 1.0);
    vec3 d = normalize(a.xyz / a.w - uCam.xyz);
    oC = vec4(skyCol(d), 1.0);
}
