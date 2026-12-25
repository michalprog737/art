#include "Picture.h"
#include "Output.h"
#include <QBuffer>
#include <QColorSpace>
#include <QDataStream>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QMutex>
#include <QSaveFile>
#include <QUuid>
std::array<float, 3> workColor(double r, double g, double b) {
    static const double M[] = {.6274039, .3292830, .0433131, .0690973, .9195404, .0113623, .0163914, .0880133, .8955953}; const double v[] = {r, g, b}; double k[3]; std::array<float, 3> o;
    for (int i = 0; i < 3; i++) { const double x = v[i]; k[i] = x <= .04045 ? x / 12.92 : std::pow((x + .055) / 1.055, 2.4); }
    for (int i = 0; i < 3; i++) o[i] = float(std::pow(M[i * 3] * k[0] + M[i * 3 + 1] * k[1] + M[i * 3 + 2] * k[2], 1 / 2.2)); return o;
}
const uint16_t *Picture::Tile::level(int k) const {
    if (k <= 0) return d;
    std::call_once(f, [&] { std::vector<uint16_t> o; o.reserve(size_t(TS) * TS * 4 / 3 + 16); size_t from = 0; const uint16_t *s = d;
        for (int n = TS / 2; n; n /= 2) { const size_t at = o.size(); o.resize(at + size_t(n) * n * 4); if (n < TS / 2) s = &o[from]; const int S = n * 2;
            for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) for (int c = 0; c < 4; c++) { const uint16_t *p = s + (size_t(y) * 2 * S + x * 2) * 4 + c; o[at + (size_t(y) * n + x) * 4 + c] = uint16_t((p[0] + p[4] + p[S * 4] + p[S * 4 + 4] + 2) / 4); }
            from = at; }
        m = std::move(o); });
    size_t at = 0; for (int i = 1; i < k; i++) at += size_t(TS >> i) * (TS >> i) * 4; return m.data() + at;
}
Picture::Picture(QSize s) : w(s.width()), h(s.height()), cols((w + TS - 1) / TS), rows((h + TS - 1) / TS), t(size_t(cols) * rows) { newUid(); orig = std::make_shared<const Tiles>(t); }
void Picture::newUid() { uid = QUuid::createUuid().toString(QUuid::Id128).left(16); }
const QStringList &Picture::suffixes() { static const QStringList l = [] { QStringList o; for (auto &f : QImageReader::supportedImageFormats()) if (f != "ico" && f != "cur" && f != "icns" && f != "tga" && f != "wbmp") o << QString::fromLatin1(f); return o; }(); return l; }
bool Picture::canRead(const QString &p) { return suffixes().contains(QFileInfo(p).suffix().toLower()); }
PicturePtr Picture::decode(const QByteArray &file, QString *err) {
    static const bool once = [] { QImageReader::setAllocationLimit(1200); return true; }(); Q_UNUSED(once);
    QBuffer b; b.setData(file); b.open(QIODevice::ReadOnly); QImageReader r(&b); r.setAutoTransform(true); if (r.format().startsWith("svg")) { const QSize s = r.size(); if (!s.isEmpty()) r.setScaledSize(s.scaled(3000, 3000, Qt::KeepAspectRatio)); } // rysunek wektorowy: z zapasem na powiększanie
    QImage im = r.read(); if (im.isNull()) { if (err) *err = file.isEmpty() ? QStringLiteral("nie można odczytać pliku") : r.error() == QImageReader::UnsupportedFormatError ? QStringLiteral("to nie jest obraz w obsługiwanym formacie") : QStringLiteral("plik jest uszkodzony albo za duży"); return nullptr; }
    if (std::max(im.width(), im.height()) > MAX_SIDE) im = im.scaled(MAX_SIDE, MAX_SIDE, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    im = Output::toWork(std::move(im)); if (im.isNull()) { if (err) *err = QStringLiteral("za mało pamięci"); return nullptr; }
    auto p = std::make_shared<Picture>(im.size()); p->source = file;
    parallelRows(int(p->t.size()), [&](int a, int e) { for (int i = a; i < e; i++) { auto q = std::make_shared<Tile>(); const int ox = i % p->cols * TS, oy = i / p->cols * TS; bool any = false;
        for (int y = 0; y < TS; y++) { auto *s = reinterpret_cast<const uint16_t *>(im.constScanLine(std::min(oy + y, p->h - 1))); uint16_t *d = q->d + y * TS * 4; for (int x = 0; x < TS; x++, d += 4) { const uint16_t *k = s + std::min(ox + x, p->w - 1) * 4; const uint32_t al = k[3]; for (int c = 0; c < 3; c++) d[c] = uint16_t((k[c] * al + 32767) / 65535); d[3] = uint16_t(al); any |= al > 0; } } // poza brzegiem powtarzamy ostatni piksel, żeby pomniejszenia nie zanikały na krawędzi
        if (any) p->t[i] = q; } });
    p->orig = std::make_shared<const Tiles>(p->t); return p;
}
void Picture::tap(float x, float y, float lod, float *o) const {
    const int k0 = int(lod); const float tk = lod - k0; for (int c = 0; c < 4; c++) o[c] = 0;
    for (int k = k0; k <= k0 + (tk > 0 ? 1 : 0); k++) { const float wk = (k == k0 ? 1 - tk : tk) / 65535.f, s = 1.f / float(1 << k); const int n = TS >> k; const float fx = x * s - .5f, fy = y * s - .5f; const int x0 = int(std::floor(fx)), y0 = int(std::floor(fy)); const float tx = fx - x0, ty = fy - y0;
        for (int j = 0; j < 4; j++) { const float q = wk * (j & 1 ? tx : 1 - tx) * (j & 2 ? ty : 1 - ty); if (q <= 0) continue; const int X = std::clamp(x0 + (j & 1), 0, cols * n - 1), Y = std::clamp(y0 + (j >> 1), 0, rows * n - 1); const Tile *g = t[size_t(Y / n) * cols + X / n].get(); if (!g) continue; const uint16_t *v = g->level(k) + (size_t(Y % n) * n + X % n) * 4; for (int c = 0; c < 4; c++) o[c] += q * v[c]; } }
}
void Picture::sample(float x, float y, float f, const float *dx, const float *dy, float *o) const {
    const float e = std::clamp(std::min(std::min(x, w - x), std::min(y, h - y)) / std::max(f, 1e-6f) + .5f, 0.f, 1.f); if (e <= 0) { o[0] = o[1] = o[2] = o[3] = 0; return; }
    const float lod = std::clamp(std::log2(std::max(f, 1e-6f)) - 1, 0.f, float(LEVELS - 1)), in = std::exp2(std::ceil(lod)) * .5f, s = .25f * std::clamp(f - 1, 0.f, 1.f), hx = std::min(in, w * .5f), hy = std::min(in, h * .5f);
    auto at = [&](float a, float b, float *v) { tap(std::clamp(x + a, hx, w - hx), std::clamp(y + b, hy, h - hy), lod, v); }; float v[4];
    if (s <= 0) at(0, 0, v); else { v[0] = v[1] = v[2] = v[3] = 0; for (int j = 0; j < 4; j++) { const float i = j & 1 ? s : -s, k = j & 2 ? s : -s; float q[4]; at(dx[0] * i + dy[0] * k, dx[1] * i + dy[1] * k, q); for (int c = 0; c < 4; c++) v[c] += q[c] * .25f; } }
    const float a = std::max(v[3], 1e-4f); for (int c = 0; c < 3; c++) o[c] = std::min(v[c] / a, 1.f); o[3] = v[3] * e;
}
QImage Picture::thumb(int side) const {
    const QSize s = QSize(w, h).scaled(side, side, Qt::KeepAspectRatio).expandedTo({1, 1}); QImage o(s, QImage::Format_RGBX64), a(s, QImage::Format_ARGB32); const float f = float(w) / s.width(), dx[] = {f, 0}, dy[] = {0, f};
    for (int y = 0; y < s.height(); y++) { auto *d = reinterpret_cast<uint16_t *>(o.scanLine(y)); auto *k = reinterpret_cast<QRgb *>(a.scanLine(y)); for (int x = 0; x < s.width(); x++) { float v[4]; sample((x + .5f) * f, std::min((y + .5f) * f, h - .5f), f, dx, dy, v); for (int c = 0; c < 3; c++) d[x * 4 + c] = uint16_t(v[c] * 65535 + .5f); d[x * 4 + 3] = 65535; k[x] = qRgba(0, 0, 0, int(v[3] * 255 + .5f)); } }
    const QImage g = Output::toSrgb(o); for (int y = 0; y < s.height(); y++) { auto *k = reinterpret_cast<QRgb *>(a.scanLine(y)); const uchar *q = g.constScanLine(y); for (int x = 0; x < s.width(); x++) k[x] = qRgba(q[x * 3], q[x * 3 + 1], q[x * 3 + 2], qAlpha(k[x])); } return a;
}
// ——— plik ———
static constexpr quint32 MAGIC = 0x4c504943; // "LPIC"
static QMutex g_lock; static QHash<QString, std::weak_ptr<const Picture>> g_open; // ta sama grafika na wielu zdjęciach i w miniaturach jest w pamięci raz
static void remember(const PicturePtr &p) { QMutexLocker l(&g_lock); if (g_open.size() > 500) g_open.removeIf([](auto i) { return i.value().expired(); }); g_open[p->uid] = p; }
static PicturePtr known(const QString &uid) { QMutexLocker l(&g_lock); return g_open.value(uid).lock(); }
QByteArray Picture::pack() const {
    QByteArray b; QDataStream s(&b, QIODevice::WriteOnly); s.setVersion(QDataStream::Qt_6_5); std::vector<quint32> diff; for (size_t i = 0; i < t.size(); i++) if (source.isEmpty() ? !!t[i] : t[i] != (*orig)[i]) diff.push_back(quint32(i));
    s << uid << qint32(w) << qint32(h) << source << quint32(diff.size());
    parallelRows(int(diff.size()), [&](int a, int e) { for (int i = a; i < e; i++) if (auto &q = t[diff[i]]; q && q->packed.isEmpty()) q->packed = qCompress(reinterpret_cast<const uchar *>(q->d), sizeof q->d, 1); });
    for (quint32 i : diff) s << i << (t[i] ? t[i]->packed : QByteArray()); return b;
}
PicturePtr Picture::unpack(const QByteArray &b) {
    QDataStream s(b); s.setVersion(QDataStream::Qt_6_5); QString id; qint32 w, h; s >> id; if (s.status() != QDataStream::Ok || id.isEmpty()) return nullptr; if (auto k = known(id)) return k;
    QByteArray src; quint32 n; s >> w >> h >> src >> n; if (s.status() != QDataStream::Ok || w < 1 || h < 1 || w > MAX_SIDE || h > MAX_SIDE) return nullptr;
    std::shared_ptr<Picture> p; if (src.isEmpty()) p = std::make_shared<Picture>(QSize(w, h)); else { auto o = decode(src); if (!o || o->w != w || o->h != h) return nullptr; p = std::make_shared<Picture>(*o); }
    p->uid = id; while (n--) { quint32 i; QByteArray z; s >> i >> z; if (s.status() != QDataStream::Ok || i >= p->t.size()) return nullptr; if (z.isEmpty()) { p->t[i].reset(); continue; } auto q = std::make_shared<Tile>(); const QByteArray d = qUncompress(z); if (d.size() != qsizetype(sizeof q->d)) return nullptr; memcpy(q->d, d.constData(), sizeof q->d); q->packed = z; p->t[i] = q; }
    remember(p); return p;
}
static std::vector<std::pair<QString, QByteArray>> records(const QString &photo, bool data) { // najpierw spis, żeby porównać zawartość bez czytania obrazów
    std::vector<std::pair<QString, QByteArray>> o; QFile f(Picture::pathFor(photo)); if (!f.open(QIODevice::ReadOnly)) return o; QDataStream s(&f); s.setVersion(QDataStream::Qt_6_5); quint32 mg, v; QStringList ids; s >> mg >> v >> ids; if (mg != MAGIC || v != 1 || s.status() != QDataStream::Ok || ids.size() > 256) return o;
    for (auto &i : ids) { QByteArray b; if (data) { s >> b; if (s.status() != QDataStream::Ok) break; } o.push_back({i, b}); } return o;
}
bool Picture::save(const QString &photo, const std::vector<PicturePtr> &ps, bool keepOld) {
    const QString p = pathFor(photo); QHash<QString, PicturePtr> want; for (auto &x : ps) want[x->uid] = x; auto have = records(photo, false);
    if (want.isEmpty() && !keepOld) { QFile f(p); return !f.exists() || f.remove(); }
    bool same = true; for (auto k = want.cbegin(); k != want.cend(); ++k) same = same && std::any_of(have.begin(), have.end(), [&](auto &h) { return h.first == k.key(); }); if (same && (keepOld || qsizetype(have.size()) == want.size())) return true;
    have = records(photo, true); QStringList ids; std::vector<QByteArray> body; for (auto &h : have) if (keepOld || want.contains(h.first)) { ids << h.first; body.push_back(h.second); want.remove(h.first); }
    for (auto &x : want) { ids << x->uid; body.push_back(x->pack()); remember(x); }
    QSaveFile f(p); if (!f.open(QIODevice::WriteOnly)) return false; QDataStream s(&f); s.setVersion(QDataStream::Qt_6_5); s << MAGIC << quint32(1) << ids; for (auto &b : body) s << b; return s.status() == QDataStream::Ok && f.commit();
}
QHash<QString, PicturePtr> Picture::load(const QString &photo) {
    QHash<QString, PicturePtr> o; bool all = true; for (auto &r : records(photo, false)) if (auto k = known(r.first)) o[r.first] = k; else all = false;
    if (!all) for (auto &r : records(photo, true)) if (!o.contains(r.first)) if (auto p = unpack(r.second)) o[r.first] = p; return o;
}
// ——— malowanie ———
void PicStroke::to(QPointF pt, double pr) {
    std::vector<Dab> d; m_path.to(pt, pr, d); if (d.empty()) return; constexpr int TS = Picture::TS; auto n = std::make_shared<Picture>(*m_cur); std::vector<int> todo;
    for (int i = 0; i < int(n->t.size()); i++) { const int x = i % n->cols * TS, y = i / n->cols * TS; if (m_erase && !m_start->t[i]) continue; for (auto &q : d) if (q.x + q.r + 1 >= x && q.x - q.r - 1 < x + TS && q.y + q.r + 1 >= y && q.y - q.r - 1 < y + TS) { todo.push_back(i); break; } }
    if (todo.empty()) return; const float hard = float(std::clamp(m_b.hardness, 0., 1.)), op = float(m_b.opacity);
    auto work = [&](int a, int b) { for (int k = a; k < b; k++) { const int i = todo[k], ox = i % n->cols * TS, oy = i / n->cols * TS; if (!m_cov[i]) m_cov[i] = std::make_unique<float[]>(TS * TS); float *c = m_cov[i].get(); for (auto &q : d) stampDab(q, hard, ox, oy, TS, 0, TS, c);
        auto o = std::make_shared<Picture::Tile>(); const auto &st = m_start->t[i]; if (st) memcpy(o->d, st->d, sizeof o->d); else memset(o->d, 0, sizeof o->d);
        for (int j = 0; j < TS * TS; j++) { const float al = c[j] * op; if (al <= 0) continue; for (int z = 0; z < 4; z++) { const float to = m_erase ? 0.f : (z < 3 ? m_c[z] : 1.f) * 65535.f; o->d[j * 4 + z] = uint16_t(std::clamp(o->d[j * 4 + z] * (1 - al) + to * al, 0.f, 65535.f) + .5f); } }
        n->t[i] = o; } };
    if (todo.size() > 2) parallelRows(int(todo.size()), work); else work(0, int(todo.size())); n->newUid(); m_cur = n;
}
