in vec2 vUV;
layout(binding = 0) uniform sampler2D uScene;
layout(binding = 1) uniform sampler2D uBloom1;
layout(binding = 2) uniform sampler2D uBloom2;
uniform vec4 uPost;   /* exposure, bloom, vignette, fade-to-black */
layout(location = 0) out vec4 oC;
float ign(vec2 p) { return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715)))); }
void main() {
    vec3 c = texture(uScene, vUV).rgb;
    vec3 b = texture(uBloom1, vUV).rgb * 0.6 + texture(uBloom2, vUV).rgb * 0.8;
    c = (c + b * uPost.y) * uPost.x;
    c = clamp((c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14), 0.0, 1.0);
    float l = dot(c, vec3(0.299, 0.587, 0.114));
    /* moonlit grade: cool, slightly lifted shadows; warm highlights */
    c = mix(vec3(l), c, 1.08);
    c += vec3(-0.004, 0.004, 0.018) * (1.0 - l) * (1.0 - l);
    c += vec3(0.02, 0.008, -0.015) * l * l;
    vec2 d = vUV - 0.5;
    c *= 1.0 - dot(d, d) * uPost.z;
    c *= 1.0 - uPost.w;
    c = pow(max(c, 0.0), vec3(0.4545));
    oC = vec4(c + (ign(gl_FragCoord.xy) - 0.5) / 255.0, 1.0);
}
