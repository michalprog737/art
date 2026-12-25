#version 440
#extension GL_GOOGLE_include_directive : enable
#define FN
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 frag;
layout(std140, binding = 0) uniform U { mat4 ndc; vec4 rect; vec4 m0, m1, m2, wb, tone, col; vec4 opt; vec4 d0, d1, d2; };
layout(binding = 1) uniform sampler2D img;
layout(binding = 2) uniform sampler3D lut; // przestrzeń robocza -> profil monitora
#include "develop_math.glsl"
#include "layers_math.glsl"
layout(std140, binding = 3) uniform B { vec4 stack; LayerP layers[32]; }; // stack: liczba warstw, maska do pokazania + 1, sposób (1 nakładka, 2 sama maska)
layout(binding = 4) uniform sampler2D curves;      // wiersz = warstwa
layout(binding = 5) uniform sampler2DArray masks;
float curveAt(float x, int row, int c) { return textureLod(curves, vec2((clamp(x, 0.0, 1.0) * 1023.0 + 0.5) / 1024.0, (float(row) + 0.5) / 33.0), 0.0)[c]; }
void main() {
    vec4 t = texture(img, uv);
    if (opt.x > 0.5) { frag = vec4(t.rgb, 1.0); return; } // osadzony podgląd JPEG
    DevParams p; p.m0 = m0; p.m1 = m1; p.m2 = m2; p.wb = wb; p.tone = tone; p.col = col;
    vec3 v = developPixel(t.rgb, p);
    int n = int(stack.x + 0.5);
    for (int i = 0; i < n; i++) {
        LayerP L = layers[i];
        float m = L.h.w > 0.5 ? textureLod(masks, vec3(uv, L.h.w - 1.0), 0.0).r : 1.0;
        vec3 c = L.h.x < 1.5 ? vec3(curveAt(v.r, i, 0), curveAt(v.g, i, 1), curveAt(v.b, i, 2)) : v;
        v = layerPixel(v, L, c, m);
    }
    vec3 o;
    if (opt.y > 0.5) { // zwykły profil monitora: wprost, jak w eksporcie
        vec3 l = pow(v, vec3(2.2));
        vec3 k = pow(clamp(vec3(dot(d0.xyz, l), dot(d1.xyz, l), dot(d2.xyz, l)), 0.0, 1.0), vec3(1.0 / 2.2));
        o = vec3(curveAt(k.r, 32, 0), curveAt(k.g, 32, 1), curveAt(k.b, 32, 2));
    } else o = clamp(texture(lut, v * (64.0 / 65.0) + 0.5 / 65.0).rgb, 0.0, 1.0);
    if (stack.y > 0.5) { float m = textureLod(masks, vec3(uv, stack.y - 1.0), 0.0).r; o = stack.z > 1.5 ? vec3(m) : mix(o, vec3(0.95, 0.12, 0.1), m * 0.55); }
    float d = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5; // dithering
    frag = vec4(o + d / 255.0, 1.0);
}
