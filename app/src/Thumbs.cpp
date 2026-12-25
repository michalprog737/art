#include "Thumbs.h"
#include "Output.h"
#include "Sidecar.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QMutex>
#include <QSaveFile>
#include <QStandardPaths>
namespace Thumbs {
static QString cacheDir() { static const QString d = [] { const QString p = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/miniatury"); QDir().mkpath(p); return p; }(); return d; }
static QString cacheFile(const QString &photo, const QString &key) { const QFileInfo f(photo); const QString s = QStringLiteral("2|%1|%2|%3|%4").arg(f.absoluteFilePath()).arg(f.size()).arg(f.lastModified().toMSecsSinceEpoch()).arg(key); return cacheDir() + u'/' + QString::fromLatin1(QCryptographicHash::hash(s.toUtf8(), QCryptographicHash::Sha1).toHex()) + QStringLiteral(".jpg"); }
static void store(const QString &file, const QImage &im) { QSaveFile f(file); if (f.open(QIODevice::WriteOnly) && im.save(&f, "JPG", 88)) f.commit(); }
QString url(const QString &photo, const QString &key) { return QStringLiteral("image://thumb/%1/%2").arg(QString::fromLatin1(photo.toUtf8().toHex()), key); }
QImage render(const RawImage &im, const Develop &d) { return Output::toSrgb(Output::render(im, d, SIDE * 3).scaled(SIDE, SIDE, Qt::KeepAspectRatio, Qt::SmoothTransformation)); }
void put(const QString &photo, const QImage &im) { store(cacheFile(photo, Sidecar::load(photo).developKey()), im); }
QImage get(const QString &photo, const std::atomic<bool> *stop) {
    const Sidecar s = Sidecar::load(photo); const QString file = cacheFile(photo, s.developKey());
    if (QImage c(file); !c.isNull()) return c;
    if (stop && *stop) return {};
    QImage r; const auto d = s.develop();
    if (d.isEmpty()) { r = RawLoader::embeddedPreview(photo); if (!r.isNull()) r = r.scaled(SIDE, SIDE, Qt::KeepAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGB888); }
    if (r.isNull()) { // zdjęcie z edycją albo bez podglądu: wywołujemy z RAW, po jednym naraz ze względu na pamięć
        static QMutex one; QMutexLocker l(&one); if (stop && *stop) return {};
        auto im = RawLoader::load(photo, true); if (!im) return {};
        Develop v = Develop::defaults(im->color); applyJson(v, d); r = render(*im, v);
    }
    store(file, r); return r;
}
void trimCache(qint64 maxBytes) { qint64 sum = 0; for (const auto &f : QDir(cacheDir()).entryInfoList({"*.jpg"}, QDir::Files, QDir::Time)) if ((sum += f.size()) > maxBytes) QFile::remove(f.filePath()); }
}
class ThumbResponse : public QQuickImageResponse {
public:
    QImage im; std::shared_ptr<std::atomic<bool>> stop = std::make_shared<std::atomic<bool>>(false);
    QQuickTextureFactory *textureFactory() const override { return QQuickTextureFactory::textureFactoryForImage(im); }
    QString errorString() const override { return im.isNull() ? QStringLiteral("brak miniatury") : QString(); }
    void cancel() override { *stop = true; }
};
ThumbProvider::ThumbProvider() { m_pool.setMaxThreadCount(std::clamp(QThread::idealThreadCount() - 1, 2, 6)); m_pool.start([] { Thumbs::trimCache(500LL << 20); }, -1); }
ThumbProvider::~ThumbProvider() { m_pool.clear(); m_pool.waitForDone(); }
QQuickImageResponse *ThumbProvider::requestImageResponse(const QString &id, const QSize &) {
    auto *r = new ThumbResponse; const QString photo = QString::fromUtf8(QByteArray::fromHex(id.section('/', 0, 0).toLatin1())); auto stop = r->stop;
    // odpowiedź żyje do sygnału finished(), także po cancel()
    m_pool.start([r, photo, stop] { if (!*stop) r->im = Thumbs::get(photo, stop.get()); emit r->finished(); });
    return r;
}
