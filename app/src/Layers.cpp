#include "Layers.h"
#include <QUuid>
const QStringList &Layer::typeNames() { static const QStringList n{QStringLiteral("Krzywe"), QStringLiteral("Poziomy"), QStringLiteral("Czarno-biały"), QStringLiteral("Kolor selektywny"), QStringLiteral("Jednolity kolor"), QStringLiteral("Grafika")}; return n; }
const QStringList &Layer::modeNames() { static const QStringList n = QStringLiteral("Normalny|Ciemniej|Mnożenie|Ściemnianie koloru|Liniowe ściemnianie|Jaśniej|Ekran|Rozjaśnianie koloru|Liniowe rozjaśnianie|Nakładka|Łagodne światło|Ostre światło|Światło liniowe|Różnica|Barwa|Nasycenie|Kolor|Jasność").split(u'|'); return n; }
static const char *TYPE_KEYS[] = {"curves", "levels", "bw", "selective", "fill", "image"};
double Layer::defaultValue(Type t, int i) {
    if (t == Levels && i < 20) { static const double d[] = {0, 1, 255, 0, 255}; return d[i % 5]; }
    if (t == BlackWhite && i < 8) { static const double d[] = {40, 60, 40, 60, 20, 80, 35, 0}; return d[i]; }
    if (t == Fill && i < 3) { static const double d[] = {.878, .627, .502}; return d[i]; }
    if (t == Image && i < 7) { static const double d[] = {.5, .5, 50, 0, 0, 0, 1}; return d[i]; }
    return 0;
}
std::pair<double, double> Layer::range(Type t, int i) {
    if (t == Levels && i < 20) { static const std::pair<double, double> r[] = {{0, 253}, {.1, 9.99}, {2, 255}, {0, 255}, {0, 255}}; return r[i % 5]; }
    if (t == BlackWhite) return i < 6 ? std::pair{-200., 300.} : i == 6 ? std::pair{0., 360.} : std::pair{0., 100.};
    if (t == Selective) return i < 36 ? std::pair{-100., 100.} : std::pair{0., 1.};
    if (t == Image && i < 7) { static const std::pair<double, double> r[] = {{-3, 4}, {-3, 4}, {.2, 1000}, {-180, 180}, {0, 1}, {0, 1}, {0, 1}}; return r[i]; }
    return {0, 1};
}
Layer Layer::make(Type t) { Layer l; l.id = QUuid::createUuid().toString(QUuid::Id128).left(12); l.type = t; l.name = typeNames()[t]; for (int i = 0; i < VALUES; i++) l.v[i] = defaultValue(t, i); if (t == Fill) l.mode = 10; return l; }
static QJsonArray curvesJson(const std::array<Layer::Curve, 4> &cs) { QJsonArray a; for (auto &c : cs) { QJsonArray b; for (auto &q : c) b << QJsonArray{q.x(), q.y()}; a << b; } return a; }
static void readCurves(const QJsonArray &c, std::array<Layer::Curve, 4> &out) { for (int k = 0; k < 4 && k < c.size(); k++) { Layer::Curve q; for (const auto &p : c[k].toArray()) { const auto z = p.toArray(); const QPointF n(std::clamp(z.at(0).toDouble(), 0., 1.), std::clamp(z.at(1).toDouble(), 0., 1.)); if (q.empty() || n.x() > q.back().x()) q.push_back(n); } if (q.size() > 1) out[k] = q; } }
QJsonObject DodgeBurn::json() const {
    if (*this == DodgeBurn()) return {}; QJsonArray m, s; for (int i = 0; i < 4; i++) { m << (mask[i] ? mask[i]->uid : QString()); s << strength[i]; }
    return {{"masks", m}, {"strength", s}, {"curves", curvesJson(curve)}, {"macro", on[0]}, {"micro", on[1]}, {"split", split}, {"protect", protect}};
}
DodgeBurn DodgeBurn::fromJson(const QJsonObject &o, const QHash<QString, MaskPtr> &masks) {
    DodgeBurn d; if (o.isEmpty()) return d; const auto m = o["masks"].toArray(), s = o["strength"].toArray(); for (int i = 0; i < 4; i++) { d.mask[i] = masks.value(m.at(i).toString()); d.strength[i] = std::clamp(s.at(i).toDouble(100), 0., 200.); }
    readCurves(o["curves"].toArray(), d.curve); d.on = {o["macro"].toBool(true), o["micro"].toBool(true)}; d.split = std::clamp(o["split"].toDouble(2.5), .8, 8.); d.protect = std::clamp(o["protect"].toDouble(100), 0., 100.); return d;
}
QJsonObject Spot::json() const {
    QStringList p; for (auto &q : pts) p << QString::number(q[0], 'f', 1) << QString::number(q[1], 'f', 1) << QString::number(q[2], 'f', 2); // jeden napis: plik zostaje mały
    return {{"type", int(type)}, {"radius", radius}, {"hardness", hardness}, {"opacity", opacity}, {"flow", flow}, {"split", split}, {"pressFlow", pressFlow}, {"pressSize", pressSize}, {"dx", off.x()}, {"dy", off.y()}, {"path", p.join(u' ')}};
}
SpotPtr Spot::fromJson(const QJsonObject &o) {
    auto s = std::make_shared<Spot>(); auto num = [&](const char *k, double d, double a, double b) { const double v = o[QLatin1String(k)].toDouble(d); return std::isfinite(v) ? std::clamp(v, a, b) : d; };
    s->type = Type(std::clamp(o["type"].toInt(), 0, 3)); s->radius = num("radius", 30, .5, 4000); s->hardness = num("hardness", .5, 0, 1); s->opacity = num("opacity", 1, 0, 1); s->flow = num("flow", 1, 0, 1); s->split = num("split", 7, .5, 200); s->pressFlow = o["pressFlow"].toBool(true); s->pressSize = o["pressSize"].toBool(); s->off = {num("dx", 0, -20000, 20000), num("dy", 0, -20000, 20000)};
    const auto p = o["path"].toString().split(u' ', Qt::SkipEmptyParts); for (int i = 0; i + 2 < p.size(); i += 3) { std::array<double, 3> q{p[i].toDouble(), p[i + 1].toDouble(), p[i + 2].toDouble()}; if (std::abs(q[0]) < 30000 && std::abs(q[1]) < 30000 && q[2] >= 0 && q[2] <= 1) s->pts.push_back(q); }
    return s->pts.empty() ? nullptr : s;
}
QJsonObject Retouch::json() const {
    if (*this == Retouch()) return {}; QJsonArray a; for (auto &s : spots) a << s->json(); return {{"on", on}, {"radius", radius}, {"smooth", smooth}, {"strength", strength}, {"tone", tone ? tone->uid : QString()}, {"spots", a}};
}
Retouch Retouch::fromJson(const QJsonObject &o, const QHash<QString, MaskPtr> &masks) {
    Retouch r; if (o.isEmpty()) return r; r.on = o["on"].toBool(true); r.tone = masks.value(o["tone"].toString()); for (auto *n : {"radius", "smooth", "strength"}) { const QString k = QStringLiteral("R.") + QLatin1String(n); const auto l = range(k); double *f = r.field(k); *f = std::clamp(o[QLatin1String(n)].toDouble(*f), l.first, l.second); }
    for (const auto &s : o["spots"].toArray()) if (auto p = Spot::fromJson(s.toObject())) r.spots.push_back(p); return r;
}
QJsonObject Layer::json() const {
    QJsonObject o{{"id", id}, {"name", name}, {"type", QLatin1String(TYPE_KEYS[type])}, {"on", on}, {"opacity", op}, {"mode", mode}}; if (mask) o["mask"] = mask->uid; if (pic) o["picture"] = pic->uid; if (clip) o["clip"] = true;
    if (type == Curves) o["curves"] = curvesJson(curve);
    else { QJsonArray a; for (double x : v) a << x; o["values"] = a; }
    return o;
}
Layer Layer::fromJson(const QJsonObject &o, const QHash<QString, MaskPtr> &masks, const QHash<QString, PicturePtr> &pics) {
    int t = 0; for (int i = 0; i < 6; i++) if (o["type"].toString() == QLatin1String(TYPE_KEYS[i])) t = i;
    Layer l = make(Type(t)); if (!o["id"].toString().isEmpty()) l.id = o["id"].toString(); l.name = o["name"].toString(l.name); l.on = o["on"].toBool(true); l.op = std::clamp(o["opacity"].toDouble(100), 0., 100.); l.mode = std::clamp(o["mode"].toInt(), 0, int(modeNames().size()) - 1);
    const auto a = o["values"].toArray(); for (int i = 0; i < VALUES && i < a.size(); i++) { auto r = range(l.type, i); l.v[i] = std::clamp(a[i].toDouble(), r.first, r.second); }
    readCurves(o["curves"].toArray(), l.curve);
    l.mask = masks.value(o["mask"].toString()); if (l.type == Image) l.pic = pics.value(o["picture"].toString()); l.clip = o["clip"].toBool(); return l;
}
float curveAt(const Layer::Curve &c, float x) {
    const int n = int(c.size()); if (!n) return x; if (x <= c[0].x()) return float(c[0].y()); if (x >= c[n - 1].x()) return float(c[n - 1].y());
    int i = 0; while (i < n - 2 && x > c[i + 1].x()) i++;
    auto sl = [&](int k) { return (c[k + 1].y() - c[k].y()) / std::max(1e-6, c[k + 1].x() - c[k].x()); };
    auto tan = [&](int k) { if (k == 0) return sl(0); if (k == n - 1) return sl(n - 2); const double a = sl(k - 1), b = sl(k); if (a * b <= 0) return 0.0; const double h0 = c[k].x() - c[k - 1].x(), h1 = c[k + 1].x() - c[k].x(); return 3 * (h0 + h1) / ((2 * h1 + h0) / a + (h1 + 2 * h0) / b); };
    const double h = c[i + 1].x() - c[i].x(), t = (x - c[i].x()) / h, m0 = tan(i), m1 = tan(i + 1), t2 = t * t, t3 = t2 * t;
    return float(std::clamp((2 * t3 - 3 * t2 + 1) * c[i].y() + (t3 - 2 * t2 + t) * h * m0 + (-2 * t3 + 3 * t2) * c[i + 1].y() + (t3 - t2) * h * m1, 0., 1.));
}
QTransform Layer::toPicture(QSize s) const {
    if (!pic || s.isEmpty()) return {}; const double L = std::max(s.width(), s.height()), ax = s.width() / L, ay = s.height() / L, a = v[3] * 3.14159265358979 / 180, c = std::cos(a), n = std::sin(a), k = std::max(pic->w, pic->h) / (v[2] / 100), fx = v[4] > .5 ? -k : k, fy = v[5] > .5 ? -k : k;
    return {fx * c * ax, -fy * n * ax, fx * n * ay, fy * c * ay, pic->w / 2. - fx * (c * v[0] * ax + n * v[1] * ay), pic->h / 2. - fy * (-n * v[0] * ax + c * v[1] * ay)};
}
QPointF Layer::linkScale(const Picture &p, QSize m) { const double k = std::min(double(m.width()) / p.w, double(m.height()) / p.h); return {k / m.width(), k / m.height()}; } // jednakowa skala w obu kierunkach: pędzel zostaje okrągły
MaskPtr Layer::maskOnPhoto(QSize s) const { if (!mask || !linked() || !pic) return mask; const QSize m(mask->w, mask->h); const auto k = linkScale(*pic, m); return mask->warped(m, toPicture(s) * QTransform::fromScale(k.x(), k.y())); }
void Layer::setLinked(bool on, QSize s) {
    if (type != Image || on == linked()) return; if (mask && pic) { if (!on) mask = maskOnPhoto(s); else { const QSize m(mask->w, mask->h); const auto k = linkScale(*pic, m); mask = mask->warped(m, (toPicture(s) * QTransform::fromScale(k.x(), k.y())).inverted()); } } v[6] = on;
}
int Layer::clipRoot(const std::vector<Layer> &l, int i) { int r = -1; for (int j = 0; j < i; j++) if (!(l[j].clip && r >= 0 && l[r].type == Image)) r = j; return r >= 0 && l[r].type == Image ? r : -1; }
static float levelAt(const double *v, float x) { const double t = std::clamp((x * 255 - v[0]) / std::max(1., v[2] - v[0]), 0., 1.); return float(std::clamp((v[3] + (v[4] - v[3]) * std::pow(t, 1 / v[1])) / 255, 0., 1.)); }
LayerStack LayerStack::build(const std::vector<Layer> &ls, QSize photo) {
    LayerStack s; int root = -1; // root: grafika na liście wynikowej, do której ograniczają się kolejne warstwy
    for (size_t li = 0; li < ls.size(); li++) { const Layer &l = ls[li]; const bool clip = Layer::clipped(ls, int(li)); if (!clip) root = -1;
        if (!l.on || l.op <= 0 || int(s.p.size()) >= MAX || (clip && root < 0) || (l.type == Layer::Image && !l.pic)) continue;
        glsl::LayerP p{}; std::vector<float> t; auto V = [&](int k) { return &p.p[k].x; };
        p.h = {l.type <= Layer::Levels ? 1.f : float(l.type), float(l.mode), float(l.op / 100), 0};
        if (l.type <= Layer::Levels) { t.resize(LUT * 3); for (int i = 0; i < LUT; i++) for (int c = 0; c < 3; c++) { const float x = i / float(LUT - 1); t[i * 3 + c] = l.type == Layer::Curves ? curveAt(l.curve[0], curveAt(l.curve[c + 1], x)) : levelAt(&l.v[0], levelAt(&l.v[5 + c * 5], x)); } }
        if (l.type == Layer::BlackWhite) { for (int i = 0; i < 6; i++) V(i / 4)[i % 4] = float(l.v[i] / 100);
            glsl::vec3 c; float *q[] = {&c.x, &c.y, &c.z}; for (int i = 0; i < 3; i++) { const double k = std::fmod(l.v[6] / 60 + (i == 0 ? 0 : i == 1 ? 4 : 2), 6.0); *q[i] = float(1 - std::clamp(2 - std::abs(k - 3), 0., 1.)); }
            const float g = glsl::lum(c), a = float(l.v[7] / 100 * .35); p.p[2] = {(c.x - g) * a, (c.y - g) * a, (c.z - g) * a, 0}; }
        if (l.type == Layer::Selective) { for (int i = 0; i < 36; i++) V(i / 4)[i % 4] = float(l.v[i] / 100); p.p[9].x = l.v[36] > .5 ? 0.f : 1.f; }
        if (l.type == Layer::Fill) { const auto c = workColor(l.v[0], l.v[1], l.v[2]); p.p[0] = {c[0], c[1], c[2], 0}; }
        if (l.type == Layer::Image) { const QTransform t = l.toPicture(photo); s.pics.push_back(l.pic); p.p[0] = {float(t.m11()), float(t.m21()), float(t.dx()), float(s.pics.size())}; p.p[1] = {float(t.m12()), float(t.m22()), float(t.dy()), 0}; p.p[2] = {float(l.pic->w), float(l.pic->h), 0, 0}; if (l.mask && l.linked()) { const auto k = Layer::linkScale(*l.pic, {l.mask->w, l.mask->h}); p.p[2].z = float(k.x()); p.p[2].w = float(k.y()); } }
        if (l.mask) { s.masks.push_back(l.mask); p.h.w = float(s.masks.size()); }
        if (clip) { for (auto &q : s.p) if (q.p[9].y > root + .5f) q.p[9].y = 0; p.p[9].w = 1; p.p[9].y = float(root + 1); s.p[root].p[9].z = 1; } else if (l.type == Layer::Image) root = int(s.p.size());
        s.p.push_back(p); s.lut.push_back(std::move(t)); s.ids.push_back(l.id); }
    return s;
}
void LayerStack::picture(size_t k, int y, int W, int H, std::vector<glsl::vec3> &col, std::vector<float> &al) const {
    const auto &L = p[k]; const int mi = L.p[2].z > 0 ? int(L.h.w) : 0; col.resize(W); al.resize(W); const Picture &g = *pics[int(L.p[0].w) - 1]; const float v = (y + .5f) / H, dx[] = {L.p[0].x / W, L.p[1].x / W}, dy[] = {L.p[0].y / H, L.p[1].y / H}, f = std::max(std::hypot(dx[0], dx[1]), std::hypot(dy[0], dy[1]));
    for (int x = 0; x < W; x++) { const float u = (x + .5f) / W, X = L.p[0].x * u + L.p[0].y * v + L.p[0].z, Y = L.p[1].x * u + L.p[1].y * v + L.p[1].z; float o[4]; g.sample(X, Y, f, dx, dy, o); col[x] = {o[0], o[1], o[2]}; al[x] = o[3]; if (mi && o[3] > 0) al[x] *= masks[mi - 1]->at(X * L.p[2].z, Y * L.p[2].w); }
}
void LayerStack::apply(int y, int W, int H, glsl::vec3 *px, std::vector<float> &tmp) const {
    std::vector<glsl::vec3> col, grp; std::vector<float> al, gm; // kolor i krycie grafiki; obraz grupy: grafika z dopasowaniami, które działają tylko na nią
    for (size_t k = 0; k < p.size(); k++) { const auto &L = p[k]; const float *t = lut[k].empty() ? nullptr : lut[k].data(); const int mi = int(L.h.w); const bool pic = L.h.x > 4.5f, link = pic && L.p[2].z > 0, clip = L.p[9].w > .5f; if (mi && !link) { tmp.resize(W); masks[mi - 1]->row(y, W, H, tmp.data()); }
        if (pic) { picture(k, y, W, H, col, al); if (mi && !link) for (int x = 0; x < W; x++) al[x] *= tmp[x]; }
        if (L.p[9].z > .5f) { grp = col; gm = al; continue; } glsl::vec3 *to = clip ? grp.data() : px;
        auto at = [&](float x, int c) { const float f = std::clamp(x, 0.f, 1.f) * (LUT - 1); const int i = std::min(int(f), LUT - 2); const float a = t[i * 3 + c], b = t[i * 3 + 3 + c]; return a + (b - a) * (f - i); };
        for (int x = 0; x < W; x++) { const float m = pic ? al[x] : mi ? tmp[x] : 1.f; if (m <= 0 || (clip && gm[x] <= 0)) continue; const auto b = to[x]; to[x] = glsl::layerPixel(b, L, pic ? col[x] : t ? glsl::vec3{at(b.x, 0), at(b.y, 1), at(b.z, 2)} : b, m); }
        if (L.p[9].y > .5f) { const auto &B = p[int(L.p[9].y) - 1]; for (int x = 0; x < W; x++) if (gm[x] > 0) px[x] = glsl::layerPixel(px[x], B, grp[x], gm[x]); } }
}
