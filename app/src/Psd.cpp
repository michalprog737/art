#include "Psd.h"
#include "Output.h"
#include <QDataStream>
#include <QFile>
#include <QtEndian>
#include <atomic>
#include <thread>
namespace Psd {
float splineAt(const Layer::Curve &c, float x) {
    const int n = int(c.size()); if (!n) return x; if (x <= c[0].x()) return float(c[0].y()); if (x >= c[n - 1].x()) return float(c[n - 1].y());
    std::vector<double> m(n, 0.), u(n, 0.); // drugie pochodne, zero na końcach
    for (int i = 1; i < n - 1; i++) { const double h0 = c[i].x() - c[i - 1].x(), h1 = c[i + 1].x() - c[i].x(), s = h0 / (h0 + h1), p = s * m[i - 1] + 2; m[i] = (s - 1) / p; u[i] = (6 * ((c[i + 1].y() - c[i].y()) / h1 - (c[i].y() - c[i - 1].y()) / h0) / (h0 + h1) - s * u[i - 1]) / p; }
    for (int i = n - 2; i >= 0; i--) m[i] = i ? m[i] * m[i + 1] + u[i] : 0;
    int i = 0; while (i < n - 2 && x > c[i + 1].x()) i++; const double h = c[i + 1].x() - c[i].x(), a = (c[i + 1].x() - x) / h, b = 1 - a;
    return float(std::clamp(a * c[i].y() + b * c[i + 1].y() + ((a * a * a - a) * m[i] + (b * b * b - b) * m[i + 1]) * h * h / 6, 0., 1.));
}
Layer::Curve splinePoints(const Layer::Curve &c) {
    auto r = [](double v) { return std::round(std::clamp(v, 0., 1.) * 255) / 255; }; Layer::Curve q; for (auto &p : c) { const QPointF z(r(p.x()), r(p.y())); if ((q.empty() || z.x() > q.back().x()) && q.size() < 16) q.push_back(z); }
    if (q.size() < 2) return {{0, 0}, {1, 1}};
    while (q.size() < 16) { double worst = 1.2 / 255; int at = -1; for (int i = 0; i < 256; i++) { const float x = i / 255.f; const double d = std::abs(splineAt(q, x) - curveAt(c, x)); if (d > worst && std::none_of(q.begin(), q.end(), [&](auto &p) { return std::abs(p.x() * 255 - i) < 2; })) { worst = d; at = i; } }
        if (at < 0) break; const QPointF n(at / 255., r(curveAt(c, at / 255.f))); q.insert(std::find_if(q.begin(), q.end(), [&](auto &p) { return p.x() > n.x(); }), n); }
    return q;
}
float splineError(const Layer::Curve &c) { const auto q = splinePoints(c); float m = 0; for (int i = 0; i < 256; i++) m = std::max(m, std::abs(splineAt(q, i / 255.f) - curveAt(c, i / 255.f))); return m; }
namespace {
struct Bytes { // zawsze big endian
    QByteArray b; QDataStream s{&b, QIODevice::WriteOnly};
    template<class T> Bytes &operator<<(T v) { s << v; return *this; }
    Bytes &raw(const QByteArray &x) { s.writeRawData(x.constData(), int(x.size())); return *this; }
    Bytes &uni(const QString &t) { s << quint32(t.size() + 1); for (QChar c : t) s << quint16(c.unicode()); s << quint16(0); return *this; }
    Bytes &key(const QByteArray &k) { s << quint32(k.size() == 4 ? 0 : k.size()); return raw(k); }
    Bytes &rgb(const QByteArray &name, const double *v) { key(name).raw("Objc").uni({}).key("RGBC"); s << quint32(3); int i = 0; for (auto *k : {"Rd  ", "Grn ", "Bl  "}) { key(k).raw("doub"); s << v[i++]; } return *this; }
};
const char *MODES[] = {"norm", "dark", "mul ", "idiv", "lbrn", "lite", "scrn", "div ", "lddg", "over", "sLit", "hLit", "lLit", "diff", "hue ", "sat ", "colr", "lum "};
QByteArray block(const char *key, QByteArray d) { while (d.size() & 3) d.append('\0'); Bytes b; b.raw("8BIM").raw(key); b << quint32(d.size()); b.raw(d); return b.b; }
QByteArray curves(const Layer &l) {
    std::vector<std::pair<int, Layer::Curve>> k; const Layer::Curve flat{{0, 0}, {1, 1}}; for (int i = 0; i < 4; i++) if (l.curve[i] != flat || !i) k.push_back({i, splinePoints(l.curve[i])});
    quint32 map = 0; for (auto &c : k) map |= 1u << c.first; Bytes b, x; b << quint8(0) << quint16(1) << map; x.raw("Crv ") << quint16(4) << quint32(k.size());
    for (auto &c : k) { x << quint16(c.first); for (auto *o : {&b, &x}) { *o << quint16(c.second.size()); for (auto &p : c.second) *o << quint16(std::lround(p.y() * 255)) << quint16(std::lround(p.x() * 255)); } }
    return block("curv", b.b + x.b);
}
QByteArray levels(const Layer &l) {
    Bytes b; b << quint16(2); for (int i = 0; i < 29; i++) { const double d[] = {0, 1, 255, 0, 255}, *v = i < 4 ? &l.v[i * 5] : d; b << quint16(std::lround(v[0])) << quint16(std::lround(v[2])) << quint16(std::lround(v[3])) << quint16(std::lround(v[4])) << quint16(std::lround(v[1] * 100)); }
    return block("levl", b.b);
}
QByteArray selective(const Layer &l) { Bytes b; b << quint16(1) << quint16(l.v[36] > .5); for (int i = 0; i < 4; i++) b << qint16(0); for (int i = 0; i < 36; i++) b << qint16(std::lround(l.v[i])); return block("selc", b.b); }
QByteArray solid(const Layer &l) { const auto s = LayerStack::build({[&] { Layer q = l; q.on = true; q.op = 100; q.mask.reset(); q.clip = false; return q; }()}, {1, 1}); const auto &p = s.p[0].p[0]; const double v[] = {p.x * 255., p.y * 255., p.z * 255.}; Bytes b; b << quint32(16); b.uni({}).key("null"); b << quint32(1); b.rgb("Clr ", v); return block("SoCo", b.b); }
QByteArray blackWhite(const Layer &l) {
    Bytes b; b << quint32(16); b.uni({}).key("null"); b << quint32(10); int i = 0; for (auto *k : {"Rd  ", "Yllw", "Grn ", "Cyn ", "Bl  ", "Mgnt"}) { b.key(k).raw("long"); b << qint32(std::lround(l.v[i++])); }
    const double t[] = {225, 211, 179}; b.key("useTint").raw("bool"); b << quint8(0); b.rgb("tintColor", t).key("bwPresetKind").raw("long"); b << qint32(1); b.key("blackAndWhitePresetFileName").raw("TEXT").uni({}); return block("blwh", b.b);
}
QByteArray pack(int w, int h, const std::function<void(int, uint16_t *)> &row) { // ZIP z przewidywaniem, jak zapisuje Photoshop
    QByteArray z(qsizetype(w) * h * 2, Qt::Uninitialized); std::vector<uint16_t> r(w); auto *o = reinterpret_cast<uchar *>(z.data());
    for (int y = 0; y < h; y++) { row(y, r.data()); uint16_t p = 0; for (int x = 0; x < w; x++, o += 2) { qToBigEndian(uint16_t(r[x] - p), o); p = r[x]; } }
    QByteArray c = qCompress(z, 1); z.clear(); return QByteArray("\0\3", 2) + QByteArrayView(c).sliced(4).toByteArray(); // qCompress dodaje na początku 4 bajty rozmiaru
}
struct Out { QByteArray record, extra; std::vector<std::pair<int, std::function<QByteArray()>>> make; std::vector<QByteArray> data; int w = 0, h = 0; };
}
QString write(const RawImage &im, const Edit &e, const QString &path, const Prepared *prep, const QByteArray &exif) {
    Edit flat = e; flat.layers.clear(); const QImage base = Output::render(im, flat, 0, prep); if (base.isNull()) return QStringLiteral("Za mało pamięci"); const int w = base.width(), h = base.height();
    auto line = [&](int y, glsl::vec3 *r) { auto *s = reinterpret_cast<const uint16_t *>(base.constScanLine(y)); for (int x = 0; x < w; x++, s += 4) r[x] = {s[0] / 65535.f, s[1] / 65535.f, s[2] / 65535.f}; };
    auto put = [](float v) { return uint16_t(std::clamp(v, 0.f, 1.f) * 65535 + .5f); };
    std::vector<Out> out(1); out[0].w = w; out[0].h = h; for (int c = 0; c < 3; c++) out[0].make.push_back({c, [&, c] { return pack(w, h, [&, c](int y, uint16_t *r) { auto *s = reinterpret_cast<const uint16_t *>(base.constScanLine(y)) + c; for (int x = 0; x < w; x++) r[x] = s[x * 4]; }); }});
    std::vector<QImage> raster; raster.reserve(e.layers.size());
    auto info = [&](Out &o, const QString &name, int mode, double op, bool on, bool adjust, bool clip, const MaskPtr &mask, const QByteArray &extra) {
        if (adjust) for (int c = -1; c < 3; c++) o.make.push_back({c, [] { return QByteArray(2, '\0'); }});
        if (mask) o.make.push_back({-2, [&, mask] { return pack(w, h, [&, t = std::vector<float>(w)](int y, uint16_t *r) mutable { mask->row(y, w, h, t.data()); for (int x = 0; x < w; x++) r[x] = put(t[x]); }); }});
        Bytes r; r.raw("8BIM").raw(MODES[mode]); r << quint8(std::lround(op * 2.55)) << quint8(clip) << quint8(8 | (on ? 0 : 2) | (adjust ? 16 : 0)) << quint8(0); o.record = r.b;
        Bytes x; if (mask) x << quint32(20) << qint32(0) << qint32(0) << qint32(h) << qint32(w) << quint8(mask->base ? 255 : 0) << quint8(0) << quint16(0); else x << quint32(0); x << quint32(0);
        QByteArray n = name.toLatin1().left(200); n.prepend(char(n.size())); while (n.size() & 3) n.append('\0'); x.raw(n); Bytes u; u << quint32(name.size()); for (QChar c : name) u << quint16(c.unicode()); o.extra = x.b + block("luni", u.b) + extra;
    };
    info(out[0], QStringLiteral("Zdjęcie"), 0, 100, true, false, false, nullptr, {});
    for (size_t i = 0; i < e.layers.size() && i < size_t(LayerStack::MAX); i++) { const Layer &l = e.layers[i]; Out o; QByteArray x; const bool clip = Layer::clipped(e.layers, int(i)); if (l.type == Layer::Image && !l.pic) continue;
        const bool sharp = l.type == Layer::Curves && std::any_of(l.curve.begin(), l.curve.end(), [](auto &c) { return splineError(c) > 3 / 255.f; });
        if (l.type == Layer::Image) { // gotowe piksele w układzie zdjęcia, z przezroczystością
            Layer q = l; q.on = true; q.op = 100; q.mask.reset(); q.clip = false; const auto st = LayerStack::build({q}, im.full); raster.emplace_back(w, h, QImage::Format_RGBA64); QImage &g = raster.back(); if (g.isNull()) return QStringLiteral("Za mało pamięci"); uchar *bits = g.bits(); const auto bpl = g.bytesPerLine();
            parallelRows(h, [&](int a, int b) { std::vector<glsl::vec3> r; std::vector<float> al; for (int y = a; y < b; y++) { st.picture(0, y, w, h, r, al); auto *d = reinterpret_cast<uint16_t *>(bits + bpl * y); for (int k = 0; k < w; k++, d += 4) { d[0] = put(r[k].x); d[1] = put(r[k].y); d[2] = put(r[k].z); d[3] = put(al[k]); } } });
            o.w = w; o.h = h; const QImage *gp = &g; for (int c = -1; c < 3; c++) o.make.push_back({c, [=] { return pack(w, h, [=](int y, uint16_t *r) { auto *s = reinterpret_cast<const uint16_t *>(gp->constScanLine(y)) + (c + 4) % 4; for (int k = 0; k < w; k++) r[k] = s[k * 4]; }); }});
        } else if (sharp || (l.type == Layer::BlackWhite && l.v[7] > 0)) { // zabarwienie i bardzo ostre krzywe Photoshop liczy inaczej: gotowy obraz warstwy
            Layer q = l; q.on = true; q.op = 100; q.mode = 0; q.mask.reset(); q.clip = false; std::vector<Layer> under(e.layers.begin(), e.layers.begin() + i); if (clip) { under.erase(under.begin(), under.begin() + Layer::clipRoot(e.layers, int(i))); auto &u = under[0]; u.on = true; u.op = 100; u.mode = 0; u.mask.reset(); } const auto below = LayerStack::build(under, im.full), self = LayerStack::build({q}, im.full); raster.emplace_back(w, h, QImage::Format_RGBX64); QImage &g = raster.back(); if (g.isNull()) return QStringLiteral("Za mało pamięci"); uchar *bits = g.bits(); const auto bpl = g.bytesPerLine();
            parallelRows(h, [&](int a, int b) { std::vector<glsl::vec3> r(w); std::vector<float> t; for (int y = a; y < b; y++) { line(y, r.data()); below.apply(y, w, h, r.data(), t); self.apply(y, w, h, r.data(), t); auto *d = reinterpret_cast<uint16_t *>(bits + bpl * y); for (int k = 0; k < w; k++, d += 4) { d[0] = put(r[k].x); d[1] = put(r[k].y); d[2] = put(r[k].z); d[3] = 65535; } } });
            o.w = w; o.h = h; const QImage *gp = &g; for (int c = 0; c < 3; c++) o.make.push_back({c, [=] { return pack(w, h, [=](int y, uint16_t *r) { auto *s = reinterpret_cast<const uint16_t *>(gp->constScanLine(y)) + c; for (int k = 0; k < w; k++) r[k] = s[k * 4]; }); }});
        } else x = l.type == Layer::Curves ? curves(l) : l.type == Layer::Levels ? levels(l) : l.type == Layer::Selective ? selective(l) : l.type == Layer::Fill ? solid(l) : blackWhite(l);
        info(o, l.name, l.mode, l.op, l.on, x.size() > 0, clip, l.maskOnPhoto(im.full), x); out.push_back(std::move(o)); }
    std::vector<std::pair<Out *, size_t>> todo; for (auto &o : out) { o.data.resize(o.make.size()); for (size_t i = 0; i < o.make.size(); i++) todo.push_back({&o, i}); }
    { std::atomic<size_t> next{0}; std::vector<std::thread> t; for (int i = 0, n = std::clamp<int>(std::thread::hardware_concurrency(), 1, 4); i < n; i++) t.emplace_back([&] { for (size_t k; (k = next++) < todo.size();) todo[k].first->data[todo[k].second] = todo[k].first->make[todo[k].second].second(); }); for (auto &x : t) x.join(); }
    Bytes li; li << qint16(out.size()); qint64 body = 0; for (auto &o : out) { li << qint32(0) << qint32(0) << qint32(o.h) << qint32(o.w) << quint16(o.make.size()); for (size_t i = 0; i < o.make.size(); i++) { li << qint16(o.make[i].first) << quint32(o.data[i].size()); body += o.data[i].size(); } li.raw(o.record); li << quint32(o.extra.size()); li.raw(o.extra); }
    const qint64 lr = li.b.size() + body, lrp = (lr + 3) & ~qint64(3), all = lrp + qint64(w) * h * 6; if (all > 2000000000) return QStringLiteral("Plik PSD przekroczyłby 2 GB. Wybierz TIFF albo usuń część warstw");
    auto res = [](quint16 id, QByteArray d) { Bytes b; b.raw("8BIM"); b << id << quint16(0) << quint32(d.size()); if (d.size() & 1) d.append('\0'); b.raw(d); return b.b; };
    Bytes dpi, ver; dpi << quint32(300 << 16) << quint16(1) << quint16(1) << quint32(300 << 16) << quint16(1) << quint16(1); ver << quint32(1) << quint8(1); ver.uni(QStringLiteral("Lico")).uni(QStringLiteral("Lico")); ver << quint32(1);
    const QByteArray resources = res(1005, dpi.b) + res(1039, Output::workProfile()) + res(1057, ver.b) + (exif.isEmpty() ? QByteArray() : res(1058, exif));
    Bytes head; head.raw("8BPS"); head << quint16(1) << quint32(0) << quint16(0) << quint16(3) << quint32(h) << quint32(w) << quint16(16) << quint16(3) << quint32(0) << quint32(resources.size()); head.raw(resources);
    head << quint32(4 + 4 + 12 + lrp) << quint32(0) << quint32(0); head.raw("8BIM").raw("Lr16"); head << quint32(lrp); head.raw(li.b); // 16-bitowe warstwy leżą w bloku Lr16
    QFile f(path); if (!f.open(QIODevice::WriteOnly)) return QStringLiteral("Nie udało się zapisać pliku"); auto wr = [&](const QByteArray &b) { return f.write(b) == b.size(); };
    bool ok = wr(head.b); for (auto &o : out) for (auto &d : o.data) { ok = ok && wr(d); d.clear(); } ok = ok && wr(QByteArray(lrp - lr, '\0')) && wr(QByteArray(2, '\0')); raster.clear();
    // obraz złożony: dokładnie to, co pokazuje Lico; korzystają z niego programy, które nie czytają warstw
    const LayerStack ls = LayerStack::build(e.layers, im.full); QByteArray plane(qsizetype(w) * h * 6, Qt::Uninitialized); if (!ok) return QStringLiteral("Nie udało się zapisać pliku"); auto *pl = reinterpret_cast<uchar *>(plane.data());
    parallelRows(h, [&](int a, int b) { std::vector<glsl::vec3> r(w); std::vector<float> t; for (int y = a; y < b; y++) { line(y, r.data()); ls.apply(y, w, h, r.data(), t); for (int c = 0; c < 3; c++) { uchar *d = pl + (qsizetype(c) * h + y) * w * 2; for (int x = 0; x < w; x++) qToBigEndian(put((&r[x].x)[c]), d + x * 2); } } });
    ok = wr(plane) && f.flush(); f.close(); return ok ? QString() : QStringLiteral("Nie udało się zapisać pliku");
}
}
