#include "DodgeBurn.h"
#include "RawImage.h"
#include <qfloat16.h>
constexpr float K = .0752f;
static float toLinear(double y) { const double q = std::clamp(y, 0., .9999) / (1 + K); return float(std::pow(K * q / (1 - q), 2.2 / 2.45)); } // odwrotność dbTone
void buildTone(RawImage &im) {
    const QSize s = Mask::sizeFor(im.full); constexpr int C = DbStack::CELL; im.lw = (s.width() + C - 1) / C; im.lh = (s.height() + C - 1) / C; im.tone.assign(size_t(im.lw) * im.lh, 0);
    static const std::vector<float> f = [] { std::vector<float> t(65536); for (int i = 0; i < 65536; i++) { qfloat16 q; uint16_t u = uint16_t(i); memcpy(&q, &u, 2); t[i] = q; } return t; }();
    const auto p = Color::params(im.color, Develop::defaults(im.color)); std::vector<int> cx(im.width); for (int x = 0; x < im.width; x++) cx[x] = std::min(im.lw - 1, int((x + .5) / im.width * s.width() / C));
    auto edge = [&](int j) { return std::min(im.height, int(std::ceil(double(j) * C / s.height() * im.height - .5))); };
    parallelRows(im.lh, [&](int a, int b) { std::vector<glsl::vec3> sum(im.lw); std::vector<int> n(im.lw); for (int j = a; j < b; j++) { std::fill(sum.begin(), sum.end(), glsl::vec3()); std::fill(n.begin(), n.end(), 0);
        for (int y = std::max(0, edge(j)); y < edge(j + 1); y++) { const uint16_t *q = &im.px[size_t(y) * im.width * 4]; for (int x = 0; x < im.width; x++, q += 4) { auto &v = sum[cx[x]]; v.x += f[q[0]]; v.y += f[q[1]]; v.z += f[q[2]]; n[cx[x]]++; } }
        for (int i = 0; i < im.lw; i++) im.tone[size_t(j) * im.lw + i] = n[i] ? glsl::dbTone(sum[i] * (1.f / n[i]), p) : 0; } });
}
static void box(std::vector<float> &v, int w, int h, int r) { // średnia w oknie, przy brzegach okno mniejsze
    std::vector<float> t(v.size()); auto line = [r](const float *s, float *d, int n, int st) { double a = 0; int c = 0; for (int i = 0; i < std::min(n, r); i++) { a += s[i * st]; c++; } for (int i = 0; i < n; i++) { if (i + r < n) { a += s[(i + r) * st]; c++; } if (i - r - 1 >= 0) { a -= s[(i - r - 1) * st]; c--; } d[i * st] = float(a / c); } };
    for (int y = 0; y < h; y++) line(&v[size_t(y) * w], &t[size_t(y) * w], w, 1); for (int x = 0; x < w; x++) line(&t[x], &v[x], h, w);
}
// Filtr prowadzony: wygładza skórę, ale nie rozlewa jasności przez kontur twarzy (bez poświat).
static std::vector<float> guided(const std::vector<float> &I, int w, int h, int r) {
    constexpr float EPS = .004f; auto m = I, c = I; for (auto &x : c) x *= x; box(m, w, h, r); box(c, w, h, r); std::vector<float> a(I.size()), b(I.size());
    for (size_t i = 0; i < I.size(); i++) { const float v = std::max(0.f, c[i] - m[i] * m[i]); a[i] = v / (v + EPS); b[i] = m[i] * (1 - a[i]); } box(a, w, h, r); box(b, w, h, r); for (size_t i = 0; i < I.size(); i++) a[i] = a[i] * I[i] + b[i]; box(a, w, h, std::max(1, r / 4)); return a;
}
static void shrink(const MaskPtr &m, const MaskPtr &old, std::vector<float> &o, int lw, int lh) {
    constexpr int C = DbStack::CELL, TS = Mask::TS, N = TS / C; const bool all = !old || old->base != m->base || old->t.size() != m->t.size() || o.size() != size_t(lw) * lh; o.resize(size_t(lw) * lh);
    for (size_t k = 0; k < m->t.size(); k++) { if (!all && m->t[k] == old->t[k]) continue; const int ox = int(k) % m->cols * N, oy = int(k) / m->cols * N; const auto *t = m->t[k].get();
        for (int j = 0; j < N && oy + j < lh; j++) for (int i = 0; i < N && ox + i < lw; i++) { float s = m->base; if (t) { uint32_t q = 0; int n = 0; for (int y = j * C; y < (j + 1) * C && oy * C + y < m->h; y++) for (int x = i * C; x < (i + 1) * C && ox * C + x < m->w; x++) { q += t->d[y * TS + x]; n++; } s = n ? float(q) / n : 0; } o[size_t(oy + j) * lw + ox + i] = s / 65535.f; } }
}
DbStack DbStack::build(const DodgeBurn &d, const RawImage &im, DbCache *c) {
    DbStack s; for (int i = 0; i < 4; i++) if (d.mask[i] && d.on[i / 2] && d.strength[i] > 0) { s.mask[i] = d.mask[i]; s.strength[i] = float(d.strength[i] / 100); s.on = true; }
    if (!s.on || im.tone.empty()) { s.on = false; return s; }
    s.ev.resize(LUT * 4); for (int i = 0; i < LUT; i++) { const float x = std::max(.02f, i / float(LUT - 1)); for (int k = 0; k < 4; k++) s.ev[i * 4 + k] = s.mask[k] ? std::clamp(std::log2(toLinear(std::max(.004f, curveAt(d.curve[k], x))) / toLinear(x)), -4.f, 4.f) : 0; }
    s.protect = float(d.protect / 100); s.lw = im.lw; s.lh = im.lh; const QSize z = Mask::sizeFor(im.full); s.sx = z.width() / float(CELL) / s.lw; s.sy = z.height() / float(CELL) / s.lh;
    DbCache local; if (!c) c = &local; const int r = std::max(1, int(std::lround(d.split / 100 * std::max(s.lw, s.lh))));
    if (c->image != &im || c->split != d.split || c->smooth.size() != im.tone.size()) { c->smooth = guided(im.tone, s.lw, s.lh, r); c->image = &im; c->split = d.split; }
    std::vector<float> h(im.tone.size()); bool micro = false;
    for (int k = 2; k < 4; k++) if (s.mask[k] && s.protect > 0) { micro = true; auto &m = c->small[k - 2]; shrink(s.mask[k], c->src[k - 2], m, s.lw, s.lh); c->src[k - 2] = s.mask[k]; for (size_t i = 0; i < h.size(); i++) if (m[i] > 0) h[i] += m[i] * s.strength[k] * s.ev[std::clamp(int(im.tone[i] * (LUT - 1) + .5f), 0, LUT - 1) * 4 + k]; }
    if (micro) for (int i = 0; i < 3; i++) box(h, s.lw, s.lh, r);
    s.low.resize(h.size() * 2); for (size_t i = 0; i < h.size(); i++) { s.low[i * 2] = c->smooth[i]; s.low[i * 2 + 1] = h[i]; }
    return s;
}
void DbStack::row(int y, int W, int H, const glsl::vec3 *cam, const glsl::DevParams &p, float *gain, std::vector<float> &tmp) const {
    tmp.assign(size_t(W) * 4, 0); for (int k = 0; k < 4; k++) if (mask[k]) mask[k]->row(y, W, H, &tmp[size_t(W) * k]);
    auto lut = [&](float x) { const float f = std::clamp(x, 0.f, 1.f) * (LUT - 1); const int i = std::min(int(f), LUT - 2); const float t = f - i, *a = &ev[i * 4]; return glsl::vec4{a[0] + (a[4] - a[0]) * t, a[1] + (a[5] - a[1]) * t, a[2] + (a[6] - a[2]) * t, a[3] + (a[7] - a[3]) * t}; };
    const float fy = std::clamp((y + .5f) / H * sy * lh - .5f, 0.f, float(lh - 1)); const int y0 = int(fy), y1 = std::min(y0 + 1, lh - 1); const float ty = fy - y0;
    for (int x = 0; x < W; x++) { const float fx = std::clamp((x + .5f) / W * sx * lw - .5f, 0.f, float(lw - 1)); const int x0 = int(fx), x1 = std::min(x0 + 1, lw - 1); const float tx = fx - x0;
        auto L = [&](int c) { const float a = low[(size_t(y0) * lw + x0) * 2 + c], b = low[(size_t(y0) * lw + x1) * 2 + c], e = low[(size_t(y1) * lw + x0) * 2 + c], g = low[(size_t(y1) * lw + x1) * 2 + c]; const float u = a + (b - a) * tx, v = e + (g - e) * tx; return u + (v - u) * ty; };
        const glsl::vec4 m{tmp[x] * strength[0], tmp[size_t(W) + x] * strength[1], tmp[size_t(W) * 2 + x] * strength[2], tmp[size_t(W) * 3 + x] * strength[3]};
        gain[x] = glsl::pow(2.f, glsl::dbEv(m, lut(L(0)), lut(glsl::dbTone(cam[x], p)), L(1), protect)); }
}
