#version 440
#extension GL_GOOGLE_include_directive : enable
#define FN
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 frag;
layout(std140, binding = 0) uniform U { mat4 ndc; vec4 rect; vec4 m0, m1, m2, wb, tone, col; vec4 opt; };
layout(binding = 1) uniform sampler2D img;
layout(binding = 2) uniform sampler3D lut; // przestrzeń robocza -> profil monitora
#include "develop_math.glsl"
void main() {
    vec4 t = texture(img, uv);
    if (opt.x > 0.5) { frag = vec4(t.rgb, 1.0); return; } // osadzony podgląd JPEG
    DevParams p; p.m0 = m0; p.m1 = m1; p.m2 = m2; p.wb = wb; p.tone = tone; p.col = col;
    vec3 v = developPixel(t.rgb, p);
    vec3 o = texture(lut, v * (32.0 / 33.0) + 0.5 / 33.0).rgb;
    float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5; // dithering
    frag = vec4(o + n / 255.0, 1.0);
}
