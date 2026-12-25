// Matematyka wywołania. Ten plik kompiluje się ZARÓWNO jako GLSL (podgląd), jak i C++ (eksport, histogram),
// dzięki czemu eksport zawsze zgadza się z podglądem. Używaj tylko wspólnego podzbioru obu języków.
// Wejście: liniowe RGB aparatu z balansem bieli "as shot", 1.0 = nasycenie matrycy.
// Wyjście: przestrzeń robocza (primaries Rec.2020) z gammą 2.2, zakres 0..1.
struct DevParams {
    vec4 m0, m1, m2; // wiersze macierzy aparat -> Rec.2020 liniowe
    vec4 wb;         // xyz: mnożniki względem "as shot"; w: ekspozycja (mnożnik liniowy)
    vec4 tone;       // kontrast, światła, cienie, biele
    vec4 col;        // czernie, jaskrawość, nasycenie, nieużywane
};
FN float lum(vec3 c) { return dot(c, vec3(0.2627f, 0.6780f, 0.0593f)); }
FN float enc1(float x) { return pow(max(x, 0.0f), 1.0f / 2.2f); }
// Podstawowa krzywa wywołania, dopasowana do JPEG-ów z a6300 (styl Standard): kontrast w tonach średnich, łagodne światła.
// peak = najjaśniejsza możliwa wartość po ekspozycji; trafia dokładnie w biel, więc światła nie urywają się nagle.
FN float baseTone(float x, float peak) {
    float t = pow(max(x, 0.0f), 2.45f), q = pow(max(peak, 1.0f), 2.45f);
    return min(1.0f, t / (t + 0.0752f) * (q + 0.0752f) / q);
}
FN float workLum(vec3 c, DevParams p) {
    return lum(vec3(p.m0.x * c.x + p.m0.y * c.y + p.m0.z * c.z, p.m1.x * c.x + p.m1.y * c.y + p.m1.z * c.z, p.m2.x * c.x + p.m2.y * c.y + p.m2.z * c.z));
}
// ——— retusz tonu ——— d: różnica w EV między wygładzonym a zwykłym tonem; faktura dostaje ten sam mnożnik co ton
FN vec3 toneMix(vec3 c, vec3 d, float m) { return vec3(c.x * pow(2.0f, d.x * m), c.y * pow(2.0f, d.y * m), c.z * pow(2.0f, d.z * m)); }
// ——— dodge & burn ——— jasność w skali krzywych: taka, jaką widać przy zerowej ekspozycji
FN float dbTone(vec3 cam, DevParams p) { return baseTone(enc1(workLum(cam, p)), 1.0f); }
// m: maski × siła (makro dodge, makro burn, mikro dodge, mikro burn); cl: krzywe dla jasności wygładzonej, cp: dla piksela
FN float dbEv(vec4 m, vec4 cl, vec4 cp, float microLow, float protect) {
    return m.x * cl.x + m.y * cl.y + m.z * cp.z + m.w * cp.w - protect * microLow;
}
FN vec3 developPixel(vec3 cam, float gain, DevParams p) { // gain: rozjaśnienie z dodge & burn
    float clipAmt = smoothstep(0.92f, 1.0f, max(cam.x, max(cam.y, cam.z))) * smoothstep(0.55f, 0.95f, min(cam.x, min(cam.y, cam.z)));
    vec3 c = cam * vec3(p.wb.x, p.wb.y, p.wb.z);
    float mx = max(c.x, max(c.y, c.z));
    c = mix(c, vec3(mx, mx, mx), clipAmt); // przepalenia zostają neutralne po zmianie balansu bieli
    c = c * gain; // po ocenie przepaleń, żeby dodge nie udawał prześwietlenia
    vec3 r = vec3(p.m0.x * c.x + p.m0.y * c.y + p.m0.z * c.z, p.m1.x * c.x + p.m1.y * c.y + p.m1.z * c.z,
                  p.m2.x * c.x + p.m2.y * c.y + p.m2.z * c.z);
    r = r * p.wb.w;
    float pk = enc1(p.wb.w);
    vec3 v = vec3(baseTone(enc1(r.x), pk), baseTone(enc1(r.y), pk), baseTone(enc1(r.z), pk));
    float l = lum(v);
    float d = p.tone.y * 0.32f * smoothstep(0.35f, 1.0f, l) * (1.0f - 0.45f * l);
    d += p.tone.z * 0.34f * (1.0f - smoothstep(0.0f, 0.62f, l)) * min(1.0f, l * 4.0f);
    d += p.tone.w * 0.22f * smoothstep(0.5f, 1.0f, l);
    d += p.col.x * 0.18f * (1.0f - smoothstep(0.0f, 0.5f, l));
    // zmiana jasności z zachowaniem proporcji kanałów, a więc i odcienia skóry
    float l2 = max(l + d, 0.0f);
    v = l > 0.02f ? v * (l2 / l) : v + vec3(d, d, d);
    float k = p.tone.x * 0.9f;
    v = vec3(v.x + (v.x - 0.5f) * k * max(0.0f, 1.0f - abs(v.x - 0.5f) * 2.0f) , v.y + (v.y - 0.5f) * k * max(0.0f, 1.0f - abs(v.y - 0.5f) * 2.0f),
             v.z + (v.z - 0.5f) * k * max(0.0f, 1.0f - abs(v.z - 0.5f) * 2.0f));
    l = lum(v);
    float s = max(v.x, max(v.y, v.z)) - min(v.x, min(v.y, v.z));
    float g = (1.0f + p.col.z) * (1.0f + p.col.y * (1.0f - clamp(s * 1.6f, 0.0f, 1.0f)));
    v = vec3(l, l, l) + (v - vec3(l, l, l)) * g;
    return clamp(v, vec3(0.0f, 0.0f, 0.0f), vec3(1.0f, 1.0f, 1.0f));
}
