#pragma once
#include "Retouch.h"
#include <QImage>
#include <QQuickAsyncImageProvider>
#include <QThreadPool>
#include <atomic>
struct RawImage;
namespace Thumbs {
constexpr int SIDE = 480;
QString url(const QString &photo, const QString &developKey);
QImage get(const QString &photo, const std::atomic<bool> *cancelled = nullptr); // pamięć podręczna, podgląd z pliku albo wywołanie
QImage render(const RawImage &im, const Edit &e, const Prepared *prep = nullptr);
void put(const QString &photo, const QImage &im); // gotowa miniatura otwartego zdjęcia
void trimCache(qint64 maxBytes);
}
class ThumbProvider : public QQuickAsyncImageProvider {
public:
    ThumbProvider(); ~ThumbProvider() override;
    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &size) override;
private:
    QThreadPool m_pool;
};
