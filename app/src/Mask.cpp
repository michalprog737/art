#include "Mask.h"
#include "RawImage.h"
#include <QDataStream>
#include <QFile>
#include <QSaveFile>
#include <QTransform>
#include <QUuid>
Mask::Mask(QSize s, uint16_t v) : w(s.width()), h(s.height()), cols((w + TS - 1) / TS), rows((h + TS - 1) / TS), base(v), t(size_t(cols) * rows) { newUid(); }
void Mask::newUid() { uid = QUuid::createUuid().toString(QUuid::Id128).left(16); }
QSize Mask::sizeFor(QSize p) { return std::max(p.width(), p.height()) <= 4096 ? p : p.scaled(4096, 4096, Qt::KeepAspectRatio); }
void Mask::row(int y, int W, int H, float *out) const {
    const float fy = std::clamp((y + .5f) * h / H - .5f, 0.f, float(h - 1)); const int y0 = int(fy), y1 = std::min(y0 + 1, h - 1); const float ty = fy - y0, k = 1 / 65535.f;
    auto at = [&](int x, int yy) { const Tile *q = t[size_t(yy / TS) * cols + x / TS].get(); return q ? q->d[(yy % TS) * TS + x % TS] : base; };
    for (int x = 0; x < W; x++) { const float fx = std::clamp((x + .5f) * w / W - .5f, 0.f, float(w - 1)); const int x0 = int(fx), x1 = std::min(x0 + 1, w - 1); const float tx = fx - x0;
        const float a = at(x0, y0) + (at(x1, y0) - float(at(x0, y0))) * tx, b = at(x0, y1) + (at(x1, y1) - float(at(x0, y1))) * tx; out[x] = (a + (b - a) * ty) * k; }
}
MaskPtr Mask::inverted() const {
    auto m = std::make_shared<Mask>(QSize(w, h), uint16_t(65535 - base));
    for (size_t i = 0; i < t.size(); i++) if (t[i]) { auto q = std::make_shared<Tile>(); for (int k = 0; k < TS * TS; k++) q->d[k] = 65535 - t[i]->d[k]; m->t[i] = q; }
    return m;
}
MaskPtr Mask::resized(QSize s) const {
    auto m = std::make_shared<Mask>(s, base); if (std::none_of(t.begin(), t.end(), [](auto &q) { return !!q; })) { m->uid = uid; return m; } // jednolita
    std::vector<std::shared_ptr<Tile>> n(m->t.size()); std::vector<float> r(s.width());
    for (int y = 0; y < m->h; y++) { row(y, m->w, m->h, r.data()); for (int x = 0; x < m->w; x++) { auto &q = n[size_t(y / TS) * m->cols + x / TS]; if (!q) q = std::make_shared<Tile>(); q->d[(y % TS) * TS + x % TS] = uint16_t(r[x] * 65535 + .5f); } }
    for (size_t i = 0; i < n.size(); i++) m->t[i] = n[i];
    m->uid = uid; return m;
}
float Mask::at(double u, double v) const {
    const float fx = std::clamp(float(u * w) - .5f, 0.f, float(w - 1)), fy = std::clamp(float(v * h) - .5f, 0.f, float(h - 1)); const int x0 = int(fx), y0 = int(fy), x1 = std::min(x0 + 1, w - 1), y1 = std::min(y0 + 1, h - 1); const float tx = fx - x0, ty = fy - y0;
    auto g = [&](int x, int y) { const Tile *q = t[size_t(y / TS) * cols + x / TS].get(); return float(q ? q->d[(y % TS) * TS + x % TS] : base); }; const float a = g(x0, y0) + (g(x1, y0) - g(x0, y0)) * tx, b = g(x0, y1) + (g(x1, y1) - g(x0, y1)) * tx; return (a + (b - a) * ty) / 65535.f;
}
MaskPtr Mask::warped(QSize s, const QTransform &m) const {
    auto o = std::make_shared<Mask>(s, base); if (std::none_of(t.begin(), t.end(), [](auto &q) { return !!q; })) return o;
    parallelRows(int(o->t.size()), [&](int a, int e) { for (int i = a; i < e; i++) { auto q = std::make_shared<Tile>(); bool any = false; const int ox = i % o->cols * TS, oy = i / o->cols * TS;
        for (int y = 0; y < TS; y++) for (int x = 0; x < TS; x++) { const QPointF p = m.map(QPointF((ox + x + .5) / o->w, (oy + y + .5) / o->h)); uint16_t v = base; if (p.x() >= 0 && p.y() >= 0 && p.x() <= 1 && p.y() <= 1) v = uint16_t(at(p.x(), p.y()) * 65535 + .5f); q->d[y * TS + x] = v; any |= v != base; } if (any) o->t[i] = q; } });
    return o;
}
double Mask::mean() const { constexpr int N = 128; float r[N]; double s = 0; for (int y = 0; y < N; y++) { row(y, N, N, r); for (float v : r) s += v; } return s / (N * N); }
bool Mask::empty() const { for (auto &q : t) { if (!q) { if (base) return false; continue; } for (uint16_t v : q->d) if (v) return false; } return true; }
QImage Mask::thumb(int side) const {
    const QSize s = QSize(w, h).scaled(side, side, Qt::KeepAspectRatio).expandedTo({1, 1}); QImage o(s, QImage::Format_Grayscale8); std::vector<float> r(s.width());
    for (int y = 0; y < s.height(); y++) { row(y, s.width(), s.height(), r.data()); for (int x = 0; x < s.width(); x++) o.scanLine(y)[x] = uchar(r[x] * 255 + .5f); }
    return o;
}
static constexpr quint32 MAGIC = 0x4c4d534b; // "LMSK"
static void put(QDataStream &s, const Mask &m) { quint32 n = 0; for (auto &q : m.t) n += !!q; s << m.uid << qint32(m.w) << qint32(m.h) << quint16(m.base) << n;
    for (size_t i = 0; i < m.t.size(); i++) if (auto &q = m.t[i]) { if (q->packed.isEmpty()) q->packed = qCompress(reinterpret_cast<const uchar *>(q->d), sizeof q->d, 1); s << quint32(i) << q->packed; } }
static MaskPtr get(QDataStream &s) { QString id; qint32 w, h; quint16 b; quint32 k; s >> id >> w >> h >> b >> k; if (s.status() != QDataStream::Ok || w < 1 || h < 1 || w > 8192 || h > 8192) return nullptr;
    auto m = std::make_shared<Mask>(QSize(w, h), b); m->uid = id; if (k > m->t.size()) return nullptr;
    while (k--) { quint32 i; QByteArray z; s >> i >> z; auto q = std::make_shared<Mask::Tile>(); const QByteArray d = qUncompress(z); if (s.status() != QDataStream::Ok || i >= m->t.size() || d.size() != int(sizeof q->d)) return nullptr; memcpy(q->d, d.constData(), sizeof q->d); q->packed = z; m->t[i] = q; } return m; }
QByteArray Mask::pack() const { QByteArray b; QDataStream s(&b, QIODevice::WriteOnly); s.setVersion(QDataStream::Qt_6_5); put(s, *this); return b; }
MaskPtr Mask::unpack(const QByteArray &b) { QDataStream s(b); s.setVersion(QDataStream::Qt_6_5); return get(s); }
bool Mask::save(const QString &photo, const std::vector<MaskPtr> &ms) {
    const QString p = pathFor(photo); if (ms.empty()) { QFile f(p); return !f.exists() || f.remove(); }
    QSaveFile f(p); if (!f.open(QIODevice::WriteOnly)) return false;
    QDataStream s(&f); s.setVersion(QDataStream::Qt_6_5); s << MAGIC << quint32(1) << quint32(ms.size()); for (auto &m : ms) put(s, *m); return s.status() == QDataStream::Ok && f.commit();
}
QHash<QString, MaskPtr> Mask::load(const QString &photo) {
    QHash<QString, MaskPtr> o; QFile f(pathFor(photo)); if (!f.open(QIODevice::ReadOnly)) return o;
    QDataStream s(&f); s.setVersion(QDataStream::Qt_6_5); quint32 mg, v, n; s >> mg >> v >> n; if (mg != MAGIC || v != 1 || n > 256) return o;
    while (n--) { const auto m = get(s); if (!m) break; o[m->uid] = m; } return o;
}
void DabPath::to(QPointF p, double pr, std::vector<Dab> &d) {
    auto add = [&](QPointF q, double z) { d.push_back({float(q.x()), float(q.y()), float(std::max(.5, m_b.radius * (m_b.pressSize ? std::clamp(z, .05, 1.) : 1))), float(std::clamp(m_b.flow * (m_b.pressFlow ? z : 1), 0., 1.))}); };
    const double step = std::max(.5, m_b.radius * (m_b.pressSize ? std::clamp(pr, .05, 1.) : 1) * .2);
    if (!m_down) { m_down = true; add(p, pr); m_rest = step; }
    else { const QPointF v = p - m_last; const double l = std::hypot(v.x(), v.y()); double s = m_rest; for (; s <= l; s += step) add(m_last + v * (s / l), m_lp + (pr - m_lp) * (s / l)); m_rest = s - l; }
    m_last = p; m_lp = pr;
}
void stampDab(const Dab &q, float hard, int ox, int oy, int w, int ya, int yb, float *c) {
    const int x0 = std::max(0, int(std::floor(q.x - q.r - 1)) - ox), x1 = std::min(w, int(std::ceil(q.x + q.r + 1)) - ox + 1), y0 = std::max(ya, int(std::floor(q.y - q.r - 1)) - oy), y1 = std::min(yb, int(std::ceil(q.y + q.r + 1)) - oy + 1); const float in = std::min(q.r * hard, q.r - .7f), wd = q.r + .7f - in;
    for (int y = y0; y < y1; y++) { const float dy = oy + y + .5f - q.y; for (int x = x0; x < x1; x++) { const float dx = ox + x + .5f - q.x, r = std::sqrt(dx * dx + dy * dy); const float t = std::clamp((r - in) / wd, 0.f, 1.f); if (t >= 1) continue; float &v = c[size_t(y) * w + x]; v += (1 - v) * q.a * (1 - t * t * (3 - 2 * t)); } }
}
Stroke::Stroke(MaskPtr s, const BrushSet &b) : m_start(s), m_cur(s), m_b(b), m_path(b), m_cov(s->t.size()) {}
void Stroke::to(QPointF p, double pr) { std::vector<Dab> d; m_path.to(p, pr, d); if (!d.empty()) apply(d); }
void Stroke::apply(const std::vector<Dab> &d) {
    constexpr int TS = Mask::TS; auto n = std::make_shared<Mask>(*m_cur); std::vector<int> todo;
    for (int i = 0; i < int(n->t.size()); i++) { const int x = i % n->cols * TS, y = i / n->cols * TS; for (auto &q : d) if (q.x + q.r + 1 >= x && q.x - q.r - 1 < x + TS && q.y + q.r + 1 >= y && q.y - q.r - 1 < y + TS) { todo.push_back(i); break; } }
    const float hard = float(std::clamp(m_b.hardness, 0., 1.)), op = float(m_b.opacity), target = m_b.hide ? 0.f : 65535.f;
    auto work = [&](int a, int b) { for (int k = a; k < b; k++) { const int i = todo[k], ox = i % n->cols * TS, oy = i / n->cols * TS; if (!m_cov[i]) m_cov[i] = std::make_unique<float[]>(TS * TS); float *c = m_cov[i].get();
        int X0 = TS, Y0 = TS, X1 = 0, Y1 = 0;
        for (auto &q : d) { const int x0 = std::max(0, int(std::floor(q.x - q.r - 1)) - ox), x1 = std::min(TS, int(std::ceil(q.x + q.r + 1)) - ox + 1), y0 = std::max(0, int(std::floor(q.y - q.r - 1)) - oy), y1 = std::min(TS, int(std::ceil(q.y + q.r + 1)) - oy + 1); if (x0 >= x1 || y0 >= y1) continue;
            X0 = std::min(X0, x0); X1 = std::max(X1, x1); Y0 = std::min(Y0, y0); Y1 = std::max(Y1, y1); stampDab(q, hard, ox, oy, TS, 0, TS, c); }
        if (X0 >= X1) continue;
        auto o = std::make_shared<Mask::Tile>(); const auto &cur = n->t[i], &st = m_start->t[i]; if (cur) memcpy(o->d, cur->d, sizeof o->d); else std::fill_n(o->d, TS * TS, n->base);
        for (int y = Y0; y < Y1; y++) for (int x = X0; x < X1; x++) { const int j = y * TS + x; const float s = st ? st->d[j] : m_start->base; o->d[j] = uint16_t(std::clamp(s + (target - s) * c[j] * op, 0.f, 65535.f) + .5f); }
        n->t[i] = o; } };
    if (todo.size() > 2) parallelRows(int(todo.size()), work); else work(0, int(todo.size()));
    n->newUid(); m_cur = n;
}
