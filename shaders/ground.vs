layout(location = 0) in vec3 aP;
out vec3 vP; out vec4 vFog; out float vMacro;
void main() { vP = aP;
#ifdef SHADOW
    gl_Position = uShadowVP * vec4(aP, 1.0);
#else
    gl_Position = uVP * vec4(aP, 1.0); vFog = fogParams(aP); vMacro = vnoise(aP.xz * 0.3) * 0.5 + vnoise(aP.xz * 1.1) * 0.5;
#endif
}
