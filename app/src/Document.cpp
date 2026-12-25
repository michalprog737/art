#include "Document.h"
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QSaveFile>
static const char *FIELDS[] = {"temp", "tint", "exposure", "contrast", "highlights", "shadows", "whites", "blacks", "vibrance", "saturation"};
static double limited(const QString &n, double v) {
    if (!std::isfinite(v)) return 0;
    if (n == u"temp") return std::clamp(v, 2000.0, 15000.0);
    if (n == u"tint") return std::clamp(v, -150.0, 150.0);
    if (n == u"exposure") return std::clamp(v, -5.0, 5.0);
    return std::clamp(v, -100.0, 100.0);
}
Document::Document(QObject *p) : QObject(p) {
    m_pool.setMaxThreadCount(1); // jedno zdjęcie naraz: pełne a7R II to ok. 1 GB w szczycie
    m_ht.setSingleShot(true); m_ht.setInterval(40); connect(&m_ht, &QTimer::timeout, this, &Document::updateHistogram);
}
Document::~Document() { ++*m_want; m_pool.waitForDone(); }
void Document::jobs(int d) { m_jobs += d; emit busyChanged(); }
void Document::open(const QUrl &url) {
    m_path = url.isLocalFile() ? url.toLocalFile() : url.toString(); m_name = QFileInfo(m_path).fileName();
    m_img.reset(); m_preview = {}; m_hist.clear(); m_pos = -1; m_histo.clear();
    const int gen = m_gen = ++*m_want; const QString path = m_path; auto want = m_want; QPointer<Document> self(this);
    emit imageChanged(); emit paramsChanged(); emit histogramChanged(); jobs(1);
    m_pool.start([=] {
        auto post = [&](auto fn) { if (self) QMetaObject::invokeMethod(self.data(), fn, Qt::QueuedConnection); };
        if (*want == gen) { QImage im = RawLoader::embeddedPreview(path); post([=] { if (self->m_gen == gen && !self->m_img && !im.isNull()) { self->m_preview = im; emit self->imageChanged(); } }); }
        for (bool half : {true, false}) {
            if (*want != gen) break;
            QString err; RawPtr r = RawLoader::load(path, half, &err);
            post([=] { if (self->m_gen == gen) self->loaded(r, err); });
            if (!r) break;
        }
        post([=] { self->jobs(-1); });
    });
}
void Document::loaded(RawPtr img, const QString &err) {
    if (!img) { emit message(QStringLiteral("Nie można otworzyć %1: %2").arg(m_name, err)); return; }
    const bool first = !m_img; m_img = img; m_preview = {};
    if (first) { m_dev = m_def = Develop::defaults(img->color); readSidecar(); m_hist = {m_dev}; m_pos = 0; }
    emit imageChanged(); changed();
}
void Document::changed() { ++m_rev; emit paramsChanged(); if (!m_ht.isActive()) m_ht.start(); }
void Document::setParam(const QString &n, double v) { auto *f = m_dev.field(n); if (!f || !m_img) return; v = limited(n, v); if (*f == v) return; *f = v; changed(); }
void Document::commit() { if (!m_img || m_pos < 0 || m_hist[m_pos] == m_dev) return; m_hist.resize(m_pos + 1); m_hist.push_back(m_dev); if (m_hist.size() > 200) m_hist.erase(m_hist.begin()); m_pos = int(m_hist.size()) - 1; saveSidecar(); emit paramsChanged(); }
void Document::reset() { if (!m_img) return; m_dev = m_def; changed(); commit(); }
void Document::step(int d) { int n = m_pos + d; if (n < 0 || n >= int(m_hist.size())) return; m_pos = n; m_dev = m_hist[n]; saveSidecar(); changed(); }
// Ustawienia leżą obok zdjęcia (DSC1.ARW.lico); oryginał otwieramy wyłącznie do odczytu.
void Document::saveSidecar() {
    QJsonObject d; for (auto *k : FIELDS) d[QLatin1String(k)] = *m_dev.field(QLatin1String(k));
    QSaveFile f(m_path + QStringLiteral(".lico")); const QByteArray b = QJsonDocument(QJsonObject{{"version", 1}, {"develop", d}}).toJson();
    if (!f.open(QIODevice::WriteOnly) || f.write(b) != b.size() || !f.commit()) emit message(QStringLiteral("Nie można zapisać ustawień obok zdjęcia"));
}
bool Document::readSidecar() {
    QFile f(m_path + QStringLiteral(".lico")); if (!f.open(QIODevice::ReadOnly)) return false;
    const auto d = QJsonDocument::fromJson(f.readAll()).object()["develop"].toObject();
    for (auto *k : FIELDS) if (d[QLatin1String(k)].isDouble()) *m_dev.field(QLatin1String(k)) = limited(QLatin1String(k), d[QLatin1String(k)].toDouble());
    return !d.isEmpty();
}
void Document::updateHistogram() {
    m_histo.clear(); if (m_img) {
        const QImage im = Output::render(*m_img, m_dev, 320); std::array<std::array<int, 64>, 3> h{};
        for (int y = 0; y < im.height(); y++) { auto *s = reinterpret_cast<const uint16_t *>(im.constScanLine(y)); for (int x = 0; x < im.width(); x++) for (int c = 0; c < 3; c++) h[c][s[x * 4 + c] >> 10]++; }
        int mx = 1; for (auto &c : h) for (int i = 1; i < 63; i++) mx = std::max(mx, c[i]);
        for (auto &c : h) { QVariantList l; for (int v : c) l << std::pow(std::min(1.0, double(v) / mx), 0.6); m_histo << QVariant(l); }
    }
    emit histogramChanged();
}
QUrl Document::exportName(const QString &ext) const { QFileInfo f(m_path); return QUrl::fromLocalFile(f.path() + u'/' + f.completeBaseName() + u'.' + ext); }
void Document::exportTo(const QUrl &url, int side, int space, int q) {
    if (!fullLoaded()) { emit message(QStringLiteral("Poczekaj na wczytanie pełnej rozdzielczości")); return; }
    Output::Options o{url.toLocalFile(), side, Output::Space(std::clamp(space, 0, 2)), std::clamp(q, 1, 100)};
    if (QFileInfo(o.path) == QFileInfo(m_path)) { emit message(QStringLiteral("Wybierz inną nazwę: nie nadpisuję oryginału")); return; }
    auto img = m_img; auto dev = m_dev; QPointer<Document> self(this); jobs(1);
    m_pool.start([=] { const QString e = Output::save(*img, dev, o); if (self) QMetaObject::invokeMethod(self.data(), [=] { self->jobs(-1); emit self->message(e.isEmpty() ? QStringLiteral("Zapisano %1").arg(QFileInfo(o.path).fileName()) : e); }, Qt::QueuedConnection); });
}
