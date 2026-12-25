#pragma once
#include <QByteArray>
#include <QDateTime>
#include <QString>
// Dane aparatu przepisywane do eksportu. Numerów seryjnych i położenia GPS celowo nie zapisujemy.
struct ExifInfo {
    QString make, model, lens, artist; QDateTime time; double iso = 0, shutter = 0, aperture = 0, focal = 0; int focal35 = 0;
    bool empty() const { return model.isEmpty(); }
    QByteArray tiff(int w, int h, bool srgb) const;       // blok EXIF bez nagłówka „Exif\0\0”
    static QByteArray intoJpeg(const QByteArray &jpeg, const QByteArray &tiff);
};
