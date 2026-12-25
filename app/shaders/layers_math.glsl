// Matematyka warstw: wspólna dla GLSL (podgląd) i C++ (eksport), jak develop_math.glsl.
// Działa w przestrzeni roboczej z gammą 2.2, po wywołaniu.
struct LayerP {
    vec4 h;     // typ, tryb mieszania, krycie 0..1, numer maski + 1 (0 = bez maski)
    vec4 p[10]; // parametry zależne od typu
};
// Typy: 1 krzywe i poziomy (tablica LUT), 2 czarno-biały, 3 kolor selektywny, 4 jednolity kolor, 5 grafika (kolor w parametrze lut, krycie wliczone w maskę; p[0], p[1]: przekształcenie, p[2]: wymiary i skala maski)
// p[9]: y = numer grafiki, którą zamyka ta warstwa, z = grafika z dopasowaniami tylko dla niej, w = warstwa działa tylko na grafikę poniżej
FN float max3(vec3 c) { return max(c.x, max(c.y, c.z)); }
FN float min3(vec3 c) { return min(c.x, min(c.y, c.z)); }
FN float softCurve(float b) { return b <= 0.25f ? ((16.0f * b - 12.0f) * b + 4.0f) * b : pow(b, 0.5f); }
FN float blend1(int m, float b, float s) { // b: spód, s: warstwa
    if (m == 1) return min(b, s);
    if (m == 2) return b * s;
    if (m == 3) return b >= 1.0f ? 1.0f : s <= 0.0f ? 0.0f : 1.0f - min(1.0f, (1.0f - b) / s);
    if (m == 4) return b + s - 1.0f;
    if (m == 5) return max(b, s);
    if (m == 6) return b + s - b * s;
    if (m == 7) return b <= 0.0f ? 0.0f : s >= 1.0f ? 1.0f : min(1.0f, b / (1.0f - s));
    if (m == 8) return b + s;
    if (m == 9) return b <= 0.5f ? 2.0f * b * s : 1.0f - 2.0f * (1.0f - b) * (1.0f - s);
    if (m == 10) return s <= 0.5f ? b - (1.0f - 2.0f * s) * b * (1.0f - b) : b + (2.0f * s - 1.0f) * (softCurve(b) - b);
    if (m == 11) return s <= 0.5f ? 2.0f * b * s : 1.0f - 2.0f * (1.0f - b) * (1.0f - s);
    if (m == 12) return b + 2.0f * s - 1.0f;
    if (m == 13) return abs(b - s);
    return s;
}
FN vec3 clipColor(vec3 c) {
    float l = lum(c), n = min3(c), x = max3(c);
    vec3 g = vec3(l, l, l);
    if (n < 0.0f) c = g + (c - g) * (l / max(l - n, 0.00001f));
    if (x > 1.0f) c = g + (c - g) * ((1.0f - l) / max(x - l, 0.00001f));
    return c;
}
FN vec3 setLum(vec3 c, float l) { float d = l - lum(c); return clipColor(c + vec3(d, d, d)); }
FN vec3 setSat(vec3 c, float s) {
    float n = min3(c), d = max3(c) - n;
    if (d <= 0.00001f) return vec3(0.0f, 0.0f, 0.0f);
    return (c - vec3(n, n, n)) * (s / d);
}
FN vec3 blendPixel(int m, vec3 b, vec3 s) {
    if (m == 14) return setLum(setSat(s, max3(b) - min3(b)), lum(b)); // barwa
    if (m == 15) return setLum(setSat(b, max3(s) - min3(s)), lum(b)); // nasycenie
    if (m == 16) return setLum(s, lum(b));                            // kolor
    if (m == 17) return setLum(b, lum(s));                            // jasność
    return vec3(blend1(m, b.x, s.x), blend1(m, b.y, s.y), blend1(m, b.z, s.z));
}
// p0: czerwienie, żółcie, zielenie, cyjany; p1: niebieskie, magenty; p2: zabarwienie
FN vec3 bwPixel(vec3 c, vec4 p0, vec4 p1, vec4 p2) {
    float x = max3(c), n = min3(c), m = c.x + c.y + c.z - x - n;
    float a = c.x >= x ? p0.x : c.y >= x ? p0.z : p1.x;  // barwa główna
    float b = c.z <= n ? p0.y : c.x <= n ? p0.w : p1.y;  // barwa pośrednia
    float g = clamp(n + (x - m) * a + (m - n) * b, 0.0f, 1.0f);
    float t = 4.0f * g * (1.0f - g);
    return vec3(g + p2.x * t, g + p2.y * t, g + p2.z * t);
}
FN float selAdj(float v, float a, float k, float rel) {
    float d = (-1.0f - a) * k - a;
    if (rel > 0.5f) d = d * (1.0f - v);
    return clamp(d, -v, 1.0f - v);
}
FN vec3 selGroup(vec3 c, vec4 a, float w, float rel) {
    if (w <= 0.0f) return vec3(0.0f, 0.0f, 0.0f);
    return vec3(selAdj(c.x, a.x, a.w, rel), selAdj(c.y, a.y, a.w, rel), selAdj(c.z, a.z, a.w, rel)) * w;
}
FN vec3 layerPixel(vec3 b, LayerP L, vec3 lut, float mask) {
    int type = int(L.h.x + 0.5f);
    vec3 s = lut;
    if (type == 2) s = bwPixel(b, L.p[0], L.p[1], L.p[2]);
    if (type == 3) {
        float x = max3(b), n = min3(b), m = b.x + b.y + b.z - x - n, r = L.p[9].x;
        vec3 d = selGroup(b, L.p[0], b.x >= x ? x - m : 0.0f, r);
        d = d + selGroup(b, L.p[1], b.z <= n ? m - n : 0.0f, r);
        d = d + selGroup(b, L.p[2], b.y >= x ? x - m : 0.0f, r);
        d = d + selGroup(b, L.p[3], b.x <= n ? m - n : 0.0f, r);
        d = d + selGroup(b, L.p[4], b.z >= x ? x - m : 0.0f, r);
        d = d + selGroup(b, L.p[5], b.y <= n ? m - n : 0.0f, r);
        d = d + selGroup(b, L.p[6], max(0.0f, n - 0.5f) * 2.0f, r);
        d = d + selGroup(b, L.p[7], max(0.0f, 1.0f - abs(x - 0.5f) - abs(n - 0.5f)), r);
        d = d + selGroup(b, L.p[8], max(0.0f, 0.5f - x) * 2.0f, r);
        s = b + d;
    }
    if (type == 4) s = vec3(L.p[0].x, L.p[0].y, L.p[0].z);
    vec3 z = vec3(0.0f, 0.0f, 0.0f), o = vec3(1.0f, 1.0f, 1.0f);
    s = clamp(s, z, o);
    vec3 v = clamp(blendPixel(int(L.h.y + 0.5f), b, s), z, o);
    return mix(b, v, L.h.z * mask);
}
