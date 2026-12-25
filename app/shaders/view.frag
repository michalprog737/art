#version 440
#extension GL_GOOGLE_include_directive : enable
#define FN
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 frag;
layout(std140, binding = 0) uniform U { mat4 ndc; vec4 rect; vec4 m0, m1, m2, wb, tone, col; vec4 opt; vec4 d0, d1, d2; vec4 dbStrength, dbSlot, dbOpt; vec4 fs, fsScale; }; // dbOpt: skala mapy, ochrona, włączone; opt.z: podgląd pomocniczy (1 kontrast, 2 bryła)
layout(binding = 1) uniform sampler2D img;
layout(binding = 2) uniform sampler3D lut; // przestrzeń robocza -> profil monitora
#include "develop_math.glsl"
#include "layers_math.glsl"
layout(std140, binding = 3) uniform B { vec4 stack; vec4 picSize; LayerP layers[32]; }; // stack: liczba warstw, maska do pokazania + 1, sposób (1 nakładka, 2 sama maska), grafika + 1, z którą maska jest związana; picSize: 1 / wymiary tablic grafik
layout(binding = 4) uniform sampler2D curves;      // wiersz = warstwa
layout(binding = 5) uniform sampler2DArray masks;
layout(binding = 6) uniform sampler2D low;          // dodge & burn: wygładzona jasność, rozmyte EV mikro
vec4 dbCurves(float x) { return textureLod(curves, vec2((clamp(x, 0.0, 1.0) * 1023.0 + 0.5) / 1024.0, 33.5 / 34.0), 0.0); }
float dbMask(float slot, vec2 uv) { return slot > 0.5 ? textureLod(masks, vec3(uv, slot - 1.0), 0.0).r : 0.0; }
layout(binding = 7) uniform sampler2D fsLow;        // separacja częstotliwości: log2 tonu i jego wygładzenie; fs: maska + 1, siła, mapa gotowa, podgląd (1 ton, 2 faktura)
layout(binding = 8) uniform sampler2D fsDelta;
layout(binding = 9) uniform sampler2DArray pics;     // wstawiona grafika: małe i duże osobno, żeby logo nie zajmowało tyle co całe zdjęcie
layout(binding = 10) uniform sampler2DArray picsBig;
vec4 picTap(float slot, vec2 q, float lod) { return slot > 0.0 ? textureLod(pics, vec3(q * picSize.xy, slot - 1.0), lod) : textureLod(picsBig, vec3(q * picSize.zw, -slot - 1.0), lod); }
vec4 picAt(vec4 r0, vec4 r1, vec2 size, vec2 p, vec2 gx, vec2 gy) { // to samo liczy Picture::sample
    vec2 dx = vec2(dot(r0.xy, gx), dot(r1.xy, gx)), dy = vec2(dot(r0.xy, gy), dot(r1.xy, gy)); float f = max(max(length(dx), length(dy)), 1e-6);
    vec2 b = min(p, size - p); float e = clamp(min(b.x, b.y) / f + 0.5, 0.0, 1.0); if (e <= 0.0) return vec4(0.0);
    float lod = clamp(log2(f) - 1.0, 0.0, 8.0), s = 0.25 * clamp(f - 1.0, 0.0, 1.0); vec2 h = min(vec2(exp2(ceil(lod)) * 0.5), size * 0.5), m = size - h; vec4 v;
    if (s <= 0.0) v = picTap(r0.w, clamp(p, h, m), lod);
    else v = 0.25 * (picTap(r0.w, clamp(p - s * dx - s * dy, h, m), lod) + picTap(r0.w, clamp(p + s * dx - s * dy, h, m), lod) + picTap(r0.w, clamp(p - s * dx + s * dy, h, m), lod) + picTap(r0.w, clamp(p + s * dx + s * dy, h, m), lod));
    return vec4(min(v.rgb / max(v.a, 1e-4), vec3(1.0)), v.a * e);
}
vec2 picPoint(vec4 r0, vec4 r1, vec2 uv) { return vec2(dot(r0.xy, uv) + r0.z, dot(r1.xy, uv) + r1.z); }
float curveAt(float x, int row, int c) { return textureLod(curves, vec2((clamp(x, 0.0, 1.0) * 1023.0 + 0.5) / 1024.0, (float(row) + 0.5) / 34.0), 0.0)[c]; }
void main() {
    vec2 gx = dFdx(uv), gy = dFdy(uv);
    vec4 t = texture(img, uv);
    if (opt.x > 0.5) { frag = vec4(t.rgb, 1.0); return; } // osadzony podgląd JPEG
    DevParams p; p.m0 = m0; p.m1 = m1; p.m2 = m2; p.wb = wb; p.tone = tone; p.col = col;
    float hi = 0.0;
    if (fs.z > 0.5) {
        vec2 q = uv * fsScale.xy; vec3 dl = textureLod(fsDelta, q, 0.0).rgb; float m = dbMask(fs.x, uv) * fs.y;
        if (fs.w > 0.5) { vec3 lo = exp2(textureLod(fsLow, q, 0.0).rgb); hi = log2(max(dot(t.rgb, vec3(0.3, 0.55, 0.15)), 1e-4) / max(dot(lo, vec3(0.3, 0.55, 0.15)), 1e-4)); if (fs.w < 1.5) t.rgb = lo; }
        t.rgb = toneMix(t.rgb, dl, m);
    }
    float gain = 1.0, macro = 0.0, base = 0.0;
    if (dbOpt.w > 0.5 || opt.z > 1.5) {
        vec2 lo = textureLod(low, uv * dbOpt.xy, 0.0).rg;
        vec4 m = vec4(dbMask(dbSlot.x, uv), dbMask(dbSlot.y, uv), dbMask(dbSlot.z, uv), dbMask(dbSlot.w, uv)) * dbStrength;
        vec4 cl = dbCurves(lo.x);
        base = lo.x; macro = m.x * cl.x + m.y * cl.y;
        if (dbOpt.w > 0.5) gain = pow(2.0, dbEv(m, cl, dbCurves(dbTone(t.rgb, p)), lo.y, dbOpt.z));
    }
    vec3 v = developPixel(t.rgb, gain, p);
    int n = int(stack.x + 0.5); vec3 grp = vec3(0.0); float grpA = 0.0; // grafika razem z dopasowaniami, które działają tylko na nią
    for (int i = 0; i < n; i++) {
        LayerP L = layers[i];
        vec2 q = uv; vec4 pc = vec4(0.0);
        if (L.h.x > 4.5) { vec2 pp = picPoint(L.p[0], L.p[1], uv); pc = picAt(L.p[0], L.p[1], L.p[2].xy, pp, gx, gy); if (L.p[2].z > 0.0) q = pp * L.p[2].zw; }
        float m = L.h.w > 0.5 ? textureLod(masks, vec3(q, L.h.w - 1.0), 0.0).r : 1.0;
        bool clip = L.p[9].w > 0.5; vec3 b = clip ? grp : v, c = b;
        if (L.h.x < 1.5) c = vec3(curveAt(b.r, i, 0), curveAt(b.g, i, 1), curveAt(b.b, i, 2));
        if (L.h.x > 4.5) { c = pc.rgb; m *= pc.a; }
        if (L.p[9].z > 0.5) { grp = c; grpA = m; } else { b = layerPixel(b, L, c, m); if (clip) grp = b; else v = b; }
        if (L.p[9].y > 0.5) v = layerPixel(v, layers[int(L.p[9].y - 0.5)], grp, grpA);
    }
    vec3 o;
    if (opt.y > 0.5) { // zwykły profil monitora: wprost, jak w eksporcie
        vec3 l = pow(v, vec3(2.2));
        vec3 k = pow(clamp(vec3(dot(d0.xyz, l), dot(d1.xyz, l), dot(d2.xyz, l)), 0.0, 1.0), vec3(1.0 / 2.2));
        o = vec3(curveAt(k.r, 32, 0), curveAt(k.g, 32, 1), curveAt(k.b, 32, 2));
    } else o = clamp(texture(lut, v * (64.0 / 65.0) + 0.5 / 65.0).rgb, 0.0, 1.0);
    if (opt.z > 1.5) { // bryła: sam rozkład światła, bez skóry i koloru
        float q = min(base, 0.9999) / 1.0752, e = pow(0.0752 * q / (1.0 - q), 1.0 / 2.45);
        o = vec3(baseTone(e * pow(2.0, macro / 2.2) * enc1(p.wb.w), enc1(p.wb.w)));
    } else if (opt.z > 0.5) { // kontrast: plamy i nierówności widać wyraźniej niż w kolorze
        float g = dot(o, vec3(0.1, 0.5, 0.4)); o = vec3(mix(smoothstep(0.08, 0.85, g), smoothstep(0.0, 1.0, smoothstep(0.08, 0.85, g)), 0.6));
    }
    if (fs.w > 1.5) o = vec3(clamp(0.5 + 0.9 * hi, 0.0, 1.0)); // sama faktura na szarym tle
    if (stack.y > 0.5) { vec2 q = uv; float in_ = 1.0; if (stack.w > 0.5) { int k = int(stack.w - 0.5); vec2 pp = picPoint(layers[k].p[0], layers[k].p[1], uv); q = pp * layers[k].p[2].zw; vec2 z = min(pp, layers[k].p[2].xy - pp); in_ = min(z.x, z.y) > 0.0 ? 1.0 : 0.0; }
        float m = textureLod(masks, vec3(q, stack.y - 1.0), 0.0).r * in_; o = stack.z > 1.5 ? vec3(m) : mix(o, vec3(0.95, 0.12, 0.1), m * 0.55); }
    float d = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5; // dithering
    frag = vec4(o + d / 255.0, 1.0);
}
