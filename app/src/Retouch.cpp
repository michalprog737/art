#include "Retouch.h"
#include "RawImage.h"
#include <qfloat16.h>
using glsl::vec3;
static const std::vector<float> &halfTable() { static const std::vector<float> t = [] { std::vector<float> f(65536); for (int i = 0; i < 65536; i++) { qfloat16 q; uint16_t u = uint16_t(i); memcpy(&q, &u, 2); f[i] = q; } return f; }(); return t; }
static uint16_t toHalf(float v) { qfloat16 h(v); uint16_t u; memcpy(&u, &h, 2); return u; }
static float lg(float v) { return std::log2(std::max(v, 1e-4f)); }
Retouched::Retouched(const RawImage &im) : w(im.width), h(im.height), cols((w + TS - 1) / TS), rows((h + TS - 1) / TS), t(size_t(cols) * rows), tone(im.tone) {}
const uint16_t *Retouched::px(const RawImage &im, int x, int y) const { const Tile *q = t[size_t(y / TS) * cols + x / TS].get(); return q ? &q->d[((y % TS) * TS + x % TS) * 4] : &im.px[(size_t(y) * im.width + x) * 4]; }
static const uint16_t *at(const RawImage &im, const Retouched *r, int x, int y) { return r ? r->px(im, x, y) : &im.px[(size_t(y) * im.width + x) * 4]; }
// Średnie w siatce komórek o boku cell pikseli obrazu, tylko dla komórek z prostokąta c.
template <class F> static void cells(const RawImage &im, const Retouched *r, double cell, QRect c, F out) {
    const auto &f = halfTable(); auto edge = [&](int j, int n) { return std::clamp(int(std::ceil(j * cell - .5)), 0, n); }; const int x0 = edge(c.left(), im.width), x1 = edge(c.right() + 1, im.width); std::vector<int> cx(std::max(0, x1 - x0)); for (int x = x0; x < x1; x++) cx[x - x0] = std::clamp(int((x + .5) / cell) - c.left(), 0, c.width() - 1);
    auto work = [&](int a, int b) { std::vector<vec3> s(c.width()); std::vector<int> n(c.width()); for (int j = c.top() + a; j < c.top() + b; j++) { std::fill(s.begin(), s.end(), vec3()); std::fill(n.begin(), n.end(), 0);
        for (int y = edge(j, im.height); y < edge(j + 1, im.height); y++) for (int x = x0; x < x1;) { const int e = r ? std::min(x1, (x / Retouched::TS + 1) * Retouched::TS) : x1; const uint16_t *q = at(im, r, x, y); for (; x < e; x++, q += 4) { auto &v = s[cx[x - x0]]; v.x += f[q[0]]; v.y += f[q[1]]; v.z += f[q[2]]; n[cx[x - x0]]++; } }
        for (int i = 0; i < c.width(); i++) out(c.left() + i, j, n[i] ? s[i] * (1.f / n[i]) : vec3()); } };
    if (c.height() * cell * (x1 - x0) > 200000) parallelRows(c.height(), work); else work(0, c.height());
}
static double toneCell(const RawImage &im) { return double(DbStack::CELL) * im.width / Mask::sizeFor(im.full).width(); }
void buildTone(RawImage &im) {
    const QSize s = Mask::sizeFor(im.full); constexpr int C = DbStack::CELL; im.lw = (s.width() + C - 1) / C; im.lh = (s.height() + C - 1) / C; im.tone.assign(size_t(im.lw) * im.lh, 0);
    const auto p = Color::params(im.color, Develop::defaults(im.color)); cells(im, nullptr, toneCell(im), {0, 0, im.lw, im.lh}, [&](int x, int y, vec3 v) { im.tone[size_t(y) * im.lw + x] = glsl::dbTone(v, p); });
}
// ——— pociągnięcia ———
static void rows(int h, size_t work, const std::function<void(int, int)> &f) { if (work > 60000) parallelRows(h, f); else f(0, h); }
namespace {
struct Buf { // wycinek obrazu; poza zdjęciem powtarza brzeg
    QRect r; std::vector<vec3> v; vec3 &at(int x, int y) { return v[size_t(y) * r.width() + x]; } const vec3 &at(int x, int y) const { return v[size_t(y) * r.width() + x]; }
    Buf(const RawImage &im, const Retouched *q, QRect a) : r(a), v(size_t(a.width()) * a.height()) { const auto &f = halfTable(); rows(a.height(), v.size(), [&](int p, int e) { for (int y = p; y < e; y++) for (int x = 0; x < a.width(); x++) { const auto *s = ::at(im, q, std::clamp(a.x() + x, 0, im.width - 1), std::clamp(a.y() + y, 0, im.height - 1)); at(x, y) = {f[s[0]], f[s[1]], f[s[2]]}; } }); }
};
struct Cov { QRect r; std::vector<float> c; float at(int x, int y) const { return c[size_t(y) * r.width() + x]; } };
}
static BrushSet brushOf(const Spot &s, double k) { BrushSet b{s.radius * k, s.hardness, 1, s.type == Spot::Heal ? 1 : s.flow, false, s.type != Spot::Heal && s.pressFlow, s.pressSize}; return b; }
static Cov coverage(const Spot &s, double k, QRect lim) { // k: piksele obrazu na piksel pełnego zdjęcia
    std::vector<Dab> d; DabPath p(brushOf(s, k)); for (auto &q : s.pts) p.to({q[0] * k, q[1] * k}, q[2], d); QRectF b; for (auto &q : d) b |= QRectF(q.x - q.r - 1, q.y - q.r - 1, 2 * q.r + 2, 2 * q.r + 2);
    Cov o; o.r = b.toAlignedRect() & lim; if (o.r.isEmpty()) return o; o.c.assign(size_t(o.r.width()) * o.r.height(), 0); double sum = 0; for (auto &q : d) sum += 4. * q.r * q.r;
    rows(o.r.height(), size_t(sum), [&](int a, int e) { for (auto &q : d) stampDab(q, float(s.hardness), o.r.x(), o.r.y(), o.r.width(), a, e, o.c.data()); }); return o;
}
QRect Heal::bounds(const Spot &s) { QRectF b; for (auto &q : s.pts) b |= QRectF(q[0] - s.radius, q[1] - s.radius, 2 * s.radius, 2 * s.radius); return b.toAlignedRect(); }
// Rozkłada wartości z brzegu gładko do środka (piramida, potem wygładzenie): jak napięta błona.
static void fillIn(std::vector<vec3> &v, std::vector<float> &w, int W, int H) {
    if (W <= 2 && H <= 2) { vec3 s; float n = 0; for (size_t i = 0; i < v.size(); i++) { s = s + v[i] * w[i]; n += w[i]; } for (size_t i = 0; i < v.size(); i++) if (w[i] < 1) v[i] = n > 0 ? s * (1 / n) : vec3(); return; }
    const int A = (W + 1) / 2, B = (H + 1) / 2; std::vector<vec3> c(size_t(A) * B); std::vector<float> m(c.size());
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const size_t i = size_t(y) * W + x, j = size_t(y / 2) * A + x / 2; c[j] = c[j] + v[i] * w[i]; m[j] += w[i]; } for (size_t j = 0; j < c.size(); j++) if (m[j] > 0) { c[j] = c[j] * (1 / m[j]); m[j] = std::min(1.f, m[j]); }
    fillIn(c, m, A, B);
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const size_t i = size_t(y) * W + x; if (w[i] >= 1) continue; const float fx = std::clamp((x + .5f) / 2 - .5f, 0.f, A - 1.f), fy = std::clamp((y + .5f) / 2 - .5f, 0.f, B - 1.f); const int x0 = int(fx), y0 = int(fy), x1 = std::min(x0 + 1, A - 1), y1 = std::min(y0 + 1, B - 1);
        const vec3 u = glsl::mix(glsl::mix(c[size_t(y0) * A + x0], c[size_t(y0) * A + x1], fx - x0), glsl::mix(c[size_t(y1) * A + x0], c[size_t(y1) * A + x1], fx - x0), fy - y0); v[i] = glsl::mix(u, v[i], w[i]); }
    for (int k = 0; k < 6; k++) for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const size_t i = size_t(y) * W + x; if (w[i] >= 1) continue; const vec3 a = (v[y ? i - W : i] + v[y + 1 < H ? i + W : i] + v[x ? i - 1 : i] + v[x + 1 < W ? i + 1 : i]) * .25f; v[i] = glsl::mix(a, v[i], w[i]); }
}
static void blurLog(std::vector<vec3> &v, int w, int h, int r) { std::vector<float> c(v.size()); for (int k = 0; k < 3; k++) { auto f = [k](vec3 &q) -> float & { return k == 0 ? q.x : k == 1 ? q.y : q.z; }; for (size_t i = 0; i < v.size(); i++) c[i] = f(v[i]); for (int n = 0; n < 3; n++) boxBlur(c, w, h, r); for (size_t i = 0; i < v.size(); i++) f(v[i]) = c[i]; } }
static vec3 lg3(vec3 v) { return {lg(v.x), lg(v.y), lg(v.z)}; }
static vec3 ex3(vec3 v) { return {std::exp2(v.x), std::exp2(v.y), std::exp2(v.z)}; }
RetouchedPtr Heal::apply(const RawImage &im, RetouchedPtr before, const Spot &s) {
    const double k = double(im.width) / im.full.width(); const QRect all(0, 0, im.width, im.height); const Cov c = coverage(s, k, all); auto out = before ? std::make_shared<Retouched>(*before) : std::make_shared<Retouched>(im); if (c.r.isEmpty()) return out;
    const Retouched *prev = before.get(); const QRect R = c.r; const int W = R.width(), H = R.height(); const QPoint off(int(std::lround(s.off.x() * k)), int(std::lround(s.off.y() * k))); const double rad = std::max(1., s.radius * k); Buf res(im, s.type == Spot::Erase ? nullptr : prev, s.type == Spot::Erase ? R : R.translated(off));
    if (s.type == Spot::Heal) { // faktura ze źródła, ton z otoczenia poprawianego miejsca
        const int m = std::max(4, int(rad * .5)), g = std::max(1, int(rad / 6)); const QRect Q = R.adjusted(-m, -m, m, m); const Buf d(im, prev, Q), q(im, prev, Q.translated(off)); const int gw = (Q.width() + g - 1) / g, gh = (Q.height() + g - 1) / g; std::vector<vec3> f(size_t(gw) * gh); std::vector<float> w(f.size());
        rows(gh, size_t(Q.width()) * Q.height(), [&](int j0, int j1) { for (int j = j0; j < j1; j++) for (int i = 0; i < gw; i++) { vec3 a, b; int n = 0, t = 0; for (int y = j * g; y < std::min(Q.height(), (j + 1) * g); y++) for (int x = i * g; x < std::min(Q.width(), (i + 1) * g); x++) { t++; const int X = Q.x() + x - R.x(), Y = Q.y() + y - R.y(); if (!all.contains(Q.x() + x, Q.y() + y) || (X >= 0 && Y >= 0 && X < W && Y < H && c.at(X, Y) > .02f)) continue; a = a + d.at(x, y); b = b + q.at(x, y); n++; } if (n) { const auto z = size_t(j) * gw + i; f[z] = lg3(a * (1.f / n)) - lg3(b * (1.f / n)); w[z] = float(n) / t; } } });
        fillIn(f, w, gw, gh);
        rows(H, size_t(W) * H, [&](int a, int b) { for (int y = a; y < b; y++) for (int x = 0; x < W; x++) { if (c.at(x, y) <= 0) continue; const float fx = std::clamp((x + m + .5f) / g - .5f, 0.f, gw - 1.f), fy = std::clamp((y + m + .5f) / g - .5f, 0.f, gh - 1.f); const int x0 = int(fx), y0 = int(fy), x1 = std::min(x0 + 1, gw - 1), y1 = std::min(y0 + 1, gh - 1); const vec3 u = glsl::mix(glsl::mix(f[size_t(y0) * gw + x0], f[size_t(y0) * gw + x1], fx - x0), glsl::mix(f[size_t(y1) * gw + x0], f[size_t(y1) * gw + x1], fx - x0), fy - y0); res.at(x, y) = res.at(x, y) * ex3(u); } });
    } else if (s.type == Spot::Texture) { // same pory ze źródła, ton zostaje
        const int r = std::max(1, int(std::lround(s.split * k))), m = 3 * r + 1; const QRect Q = R.adjusted(-m, -m, m, m); Buf d(im, prev, Q), q(im, prev, Q.translated(off)); for (auto *b : {&d, &q}) for (auto &v : b->v) v = lg3(v); auto dl = d.v, ql = q.v; blurLog(dl, Q.width(), Q.height(), r); blurLog(ql, Q.width(), Q.height(), r);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const size_t i = size_t(y + m) * Q.width() + x + m; res.at(x, y) = ex3(dl[i] + q.v[i] - ql[i]); }
    }
    const auto &f = halfTable(); constexpr int TS = Retouched::TS; const int c0 = R.left() / TS, c1 = R.right() / TS, r0 = R.top() / TS, r1 = R.bottom() / TS, n = (c1 - c0 + 1) * (r1 - r0 + 1); const float op = float(s.opacity);
    auto work = [&](int a, int b) { for (int i = a; i < b; i++) { const int tx = c0 + i % (c1 - c0 + 1), ty = r0 + i / (c1 - c0 + 1); const QRect A = QRect(tx * TS, ty * TS, TS, TS) & all, z = A & R; auto &slot = out->t[size_t(ty) * out->cols + tx]; auto t = std::make_shared<Retouched::Tile>();
        if (slot) *t = *slot; else for (int y = A.top(); y <= A.bottom(); y++) memcpy(&t->d[(y - ty * TS) * TS * 4], &im.px[(size_t(y) * im.width + A.left()) * 4], size_t(A.width()) * 8);
        for (int y = z.top(); y <= z.bottom(); y++) for (int x = z.left(); x <= z.right(); x++) { const float m = c.at(x - R.x(), y - R.y()) * op; if (m <= 0) continue; uint16_t *q = &t->d[((y - ty * TS) * TS + x - tx * TS) * 4]; const vec3 v = res.at(x - R.x(), y - R.y()); const float u[3] = {v.x, v.y, v.z}; for (int j = 0; j < 3; j++) q[j] = toHalf(std::clamp(f[q[j]] + (u[j] - f[q[j]]) * m, 0.f, 1.f)); }
        slot = t; } };
    if (n > 2) parallelRows(n, work); else work(0, n);
    if (!im.tone.empty()) { const double cell = toneCell(im); const QRect g = QRect(QPoint(int(R.left() / cell), int(R.top() / cell)), QPoint(int(R.right() / cell), int(R.bottom() / cell))) & QRect(0, 0, im.lw, im.lh); const auto p = Color::params(im.color, Develop::defaults(im.color)); if (!g.isEmpty()) cells(im, out.get(), cell, g, [&](int x, int y, vec3 v) { out->tone[size_t(y) * im.lw + x] = glsl::dbTone(v, p); }); }
    return out;
}
// Źródło: otoczenie, barwa i ziarnistość mają pasować do otoczenia plamy, a wnętrze ma być gładkie (bez włosów, krawędzi i innych plam).
bool Heal::findSource(const RawImage &im, const Retouched *r, Spot &s) {
    const double k = double(im.width) / im.full.width(); const QRect all(0, 0, im.width, im.height); const Cov c = coverage(s, k, all); if (c.r.isEmpty()) return false; const double rad = std::max(1., s.radius * k); const double g = std::max({1., rad / 5, std::max(c.r.width(), c.r.height()) / 60.}); const int far = int(rad * 6 + g * 6), m = std::max(3, int(rad * .6));
    const QRect Z = c.r.adjusted(-far - m, -far - m, far + m, far + m) & all, G(QPoint(int(Z.left() / g), int(Z.top() / g)), QPoint(int(Z.right() / g), int(Z.bottom() / g))); const int W = G.width(), H = G.height(); std::vector<vec3> v(size_t(W) * H); cells(im, r, g, G, [&](int x, int y, vec3 q) { v[size_t(y - G.y()) * W + x - G.x()] = {lg(q.x + .002f), lg(q.y + .002f), lg(q.z + .002f)}; });
    std::vector<float> grain(v.size()); { const auto &f = halfTable(); const int st = std::max(1, int(g / 4)); // log2 średniej różnicy między pikselami odległymi o 2: pory, meszek, ostrość
        rows(H, size_t(Z.width()) * Z.height() / st / st, [&](int A, int B) { for (int j = A; j < B; j++) for (int i = 0; i < W; i++) { double e = 0; int n = 0; for (int y = int((G.y() + j) * g); y < int((G.y() + j + 1) * g) || !n; y += st) { for (int x = int((G.x() + i) * g); x < int((G.x() + i + 1) * g) || !n; x += st) { const int X = std::min(x, im.width - 3), Y = std::min(y, im.height - 3); const float a = f[at(im, r, X, Y)[1]] + .002f, b = f[at(im, r, X + 2, Y)[1]] + .002f, d = f[at(im, r, X, Y + 2)[1]] + .002f; e += std::abs(a - b) / (a + b) + std::abs(a - d) / (a + d); n++; } } grain[size_t(j) * W + i] = float(e / n); } }); }
    std::vector<uint8_t> in(v.size()); std::vector<QPoint> I, O; const int b = std::max(1, int(std::ceil(m / g)));
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const int X = int((G.x() + x + .5) * g) - c.r.x(), Y = int((G.y() + y + .5) * g) - c.r.y(); if (X >= 0 && Y >= 0 && X < c.r.width() && Y < c.r.height() && c.at(X, Y) > .02f) { in[size_t(y) * W + x] = 1; I.push_back({x, y}); } } if (I.empty()) return false;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { if (in[size_t(y) * W + x]) continue; bool near = false; for (int j = std::max(0, y - b); j <= std::min(H - 1, y + b) && !near; j++) for (int i = std::max(0, x - b); i <= std::min(W - 1, x + b); i++) if (in[size_t(j) * W + i]) { near = true; break; } if (near) O.push_back({x, y}); }
    auto thin = [](std::vector<QPoint> &p, size_t n) { if (p.size() <= n) return; std::vector<QPoint> q; for (size_t i = 0; i < n; i++) q.push_back(p[i * p.size() / n]); p = q; }; std::vector<QPoint> Ia = I; thin(I, 90); thin(O, 90); thin(Ia, 250); const int reach = int(far / g); double ringGrain = 0; for (auto &p : O) ringGrain += grain[size_t(p.y()) * W + p.x()] / O.size(); double best = 1e30; QPoint pick; bool ok = false;
    std::vector<std::pair<double, QPoint>> per(2 * reach + 1, {1e30, {}});
    rows(2 * reach + 1, size_t(reach) * reach * 200, [&](int A, int B) { for (int j = A; j < B; j++) for (int dx = -reach; dx <= reach; dx++) { const int dy = j - reach; bool bad = false; for (auto &p : Ia) { const int x = p.x() + dx, y = p.y() + dy; if (x < 0 || y < 0 || x >= W || y >= H || in[size_t(y) * W + x]) { bad = true; break; } } if (bad) continue;
        auto V = [&](QPoint p) { return v[size_t(p.y() + dy) * W + p.x() + dx]; }; vec3 mean; double sq = 0; int n = 0; for (auto &p : O) { const int x = p.x() + dx, y = p.y() + dy; if (x < 0 || y < 0 || x >= W || y >= H) continue; const vec3 d = V(p) - v[size_t(p.y()) * W + p.x()]; mean = mean + d; sq += glsl::dot(d, d); n++; } if (n < int(O.size() + 1) / 2) continue;
        double score = 0; if (n) { mean = mean * (1.f / n); const double mm = glsl::dot(mean, mean), l = (mean.x + mean.y + mean.z) / 3; score = std::max(0., sq / n - mm) + .35 * l * l; const double hue = mm - 3 * l * l; score += 4 * hue + (hue > .12 ? 20 : 0); } /* inna barwa to inna rzecz niż skóra */ vec3 a; double q = 0, gr = 0; for (auto &p : I) { gr += grain[size_t(p.y() + dy) * W + p.x() + dx] / I.size(); const vec3 u = V(p); a = a + u; q += glsl::dot(u, u); } a = a * (1.f / I.size()); score += 1.5 * std::max(0., q / I.size() - glsl::dot(a, a)); const double z = std::log2((gr + .001) / (ringGrain + .001)); score += .08 * z * z + .004 * std::hypot(dx, dy) / std::max(1, reach); if (score < per[j].first) per[j] = {score, {dx, dy}}; } });
    for (auto &p : per) if (p.first < best) { best = p.first; pick = p.second; ok = true; } if (ok) s.off = QPointF(std::round(pick.x() * g / k), std::round(pick.y() * g / k)); return ok;
}
// ——— separacja częstotliwości ———
// Wygładzanie bilateralne: uśrednia tylko miejsca podobne kolorem, więc plamy znikają, a kontur twarzy, usta i tło nie mieszają się
// ze skórą, także przy tej samej jasności. Liczone na rzadkiej siatce, potem przenoszone na gęstą z tą samą regułą podobieństwa.
FsMap FsMap::build(const RawImage &im, const Retouched *r, double radius, double smooth) {
    constexpr float CUT = 1 / (.8f * .8f); // różnica koloru w EV (norma trzech kanałów), od której piksele nie mają na siebie wpływu
    auto alike = [](vec3 a, vec3 b) { const vec3 d = a - b; const float t = std::max(0.f, 1 - glsl::dot(d, d) * CUT); return t * t; };
    FsMap o; o.w = (im.full.width() + CELL - 1) / CELL; o.h = (im.full.height() + CELL - 1) / CELL; o.sx = im.full.width() / float(CELL) / o.w; o.sy = im.full.height() / float(CELL) / o.h; const size_t N = size_t(o.w) * o.h; std::vector<vec3> c(N);
    cells(im, r, double(CELL) * im.width / im.full.width(), {0, 0, o.w, o.h}, [&](int x, int y, vec3 v) { c[size_t(y) * o.w + x] = lg3(v); });
    const double side = std::max(o.w, o.h), want = smooth / 100 * side; const int a = int(std::lround(radius / 100 * side * 1.5)), d = std::max(1, int(want / 3)), R = std::max(1, int(std::lround(want * 1.7 / d)));
    if (a > 0) for (int k = 0; k < 2; k++) { std::vector<vec3> t(N); const std::vector<vec3> &z = c; parallelRows(o.h, [&](int y0, int y1) { for (int y = y0; y < y1; y++) for (int x = 0; x < o.w; x++) { const size_t i = size_t(y) * o.w + x; const int lo = std::max(-a, k ? -y : -x), hi = std::min(a, k ? o.h - 1 - y : o.w - 1 - x); const ptrdiff_t st = k ? o.w : 1; vec3 s; float n = 0; for (int j = lo; j <= hi; j++) { const vec3 q = z[i + j * st]; const float e = (1 - float(j * j) / ((a + 1.f) * (a + 1.f))) * alike(q, z[i]); s = s + q * e; n += e; } t[i] = s * (1 / n); } }); c.swap(t); } // ton bez faktury; zwykłe rozmycie dałoby obwódki przy konturach
    const int w = (o.w + d - 1) / d, h = (o.h + d - 1) / d; std::vector<vec3> p(size_t(w) * h), g, t(p.size());
    parallelRows(h, [&](int y0, int y1) { for (int y = y0; y < y1; y++) for (int x = 0; x < w; x++) { vec3 s; int n = 0; for (int j = y * d; j < std::min(o.h, (y + 1) * d); j++) for (int i = x * d; i < std::min(o.w, (x + 1) * d); i++) { const size_t q = size_t(j) * o.w + i; s = s + c[q]; n++; } p[size_t(y) * w + x] = s * (1.f / n); } });
    std::vector<float> sp; for (int j = -R; j <= R; j++) for (int i = -R; i <= R; i++) sp.push_back(std::max(0.f, 1 - float(i * i + j * j) / ((R + .5f) * (R + .5f))));
    g = p; for (int pass = 0; pass < 2; pass++) { // drugi przebieg ocenia podobieństwo na już wygładzonym obrazie: plamy nie chronią same siebie
        parallelRows(h, [&](int y0, int y1) { for (int y = y0; y < y1; y++) for (int x = 0; x < w; x++) { const vec3 m = g[size_t(y) * w + x]; vec3 s; float n = 0; for (int j = std::max(-R, -y); j <= std::min(R, h - 1 - y); j++) for (int i = std::max(-R, -x); i <= std::min(R, w - 1 - x); i++) { const float e = sp[size_t(j + R) * (2 * R + 1) + i + R]; if (e <= 0) continue; const size_t q = size_t(y + j) * w + x + i; const float k = e * alike(g[q], m); s = s + p[q] * k; n += k; } t[size_t(y) * w + x] = s * (1 / n); } }); std::swap(g, t); }
    o.low.resize(N * 3); o.delta.resize(N * 3); parallelRows(o.h, [&](int y0, int y1) { for (int y = y0; y < y1; y++) for (int x = 0; x < o.w; x++) { const size_t i = size_t(y) * o.w + x; const vec3 v = c[i]; const float fx = (x + .5f) / d - .5f, fy = (y + .5f) / d - .5f; const int cx = int(std::lround(fx)), cy = int(std::lround(fy)); vec3 s; float n = 0;
        for (int j = -1; j <= 1; j++) for (int k = -1; k <= 1; k++) { const int X = std::clamp(cx + k, 0, w - 1), Y = std::clamp(cy + j, 0, h - 1); auto b = [](float z) { z = std::abs(z); return z < .5f ? .75f - z * z : z < 1.5f ? .5f * (1.5f - z) * (1.5f - z) : 0.f; }; const size_t q = size_t(Y) * w + X; const float e = b(fx - cx - k) * b(fy - cy - j) * alike(g[q], v); s = s + (g[q] - v) * e; n += e; }
        s = s * (n > 0 ? 1 / (n + .02f) : 0); const float u[6] = {s.x, s.y, s.z, v.x, v.y, v.z}; for (int k = 0; k < 3; k++) { o.low[i * 3 + k] = u[3 + k]; o.delta[i * 3 + k] = u[k]; } } });
    return o;
}
void FsMap::row(int y, int W, int H, vec3 *out) const {
    const float fy = std::clamp((y + .5f) / H * sy * h - .5f, 0.f, float(h - 1)); const int y0 = int(fy), y1 = std::min(y0 + 1, h - 1); const float *a = &delta[size_t(y0) * w * 3], *b = &delta[size_t(y1) * w * 3]; const float ty = fy - y0; auto v = [](const float *p, int x) { return vec3(p[x * 3], p[x * 3 + 1], p[x * 3 + 2]); };
    for (int x = 0; x < W; x++) { const float fx = std::clamp((x + .5f) / W * sx * w - .5f, 0.f, float(w - 1)); const int x0 = int(fx), x1 = std::min(x0 + 1, w - 1); out[x] = glsl::mix(glsl::mix(v(a, x0), v(a, x1), fx - x0), glsl::mix(v(b, x0), v(b, x1), fx - x0), ty); }
}
Prepared Prepared::build(const RawImage &im, const Edit &e, PrepCache *c) {
    Prepared p; PrepCache own; if (!c) c = &own; c->stale = false; const auto &R = e.rt;
    if (R.on && !R.spots.empty()) { // najdłuższy znany początek listy, reszta od nowa
        size_t n = 0; for (auto &s : c->shots) if (s.first.size() >= n && s.first.size() <= R.spots.size() && std::equal(s.first.begin(), s.first.end(), R.spots.begin())) { n = s.first.size(); p.rt = s.second; }
        if (n < R.spots.size() || !p.rt) { for (; n < R.spots.size(); n++) p.rt = Heal::apply(im, p.rt, *R.spots[n]); c->shots.push_back({R.spots, p.rt}); if (c->shots.size() > 40) c->shots.erase(c->shots.begin()); } }
    if (R.on && R.tone && R.strength > 0) { p.tone = R.tone; p.strength = float(R.strength / 100); if (!c->fresh(p.rt, R)) { if (c->defer) c->stale = true; else c->setFs(std::make_shared<const FsMap>(FsMap::build(im, p.rt.get(), R.radius, R.smooth)), p.rt, R.radius, R.smooth); } p.fs = c->fs; }
    if (e.db.painted()) p.db = std::make_shared<const DbStack>(DbStack::build(e.db, im, &c->db, p.rt)); return p;
}
