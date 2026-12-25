#pragma once
#include "Develop.h"
#include "Exif.h"
#include <QByteArray>
#include <QDateTime>
#include <QImage>
#include <functional>
#include <memory>
#include <vector>
struct RawImage {
    int width = 0, height = 0;
    QSize full;                    // wymiary pełnego zdjęcia, także gdy wczytano połówkę
    std::vector<uint16_t> px;      // RGBA, half float, liniowe RGB aparatu
    CameraColor color;
    int lw = 0, lh = 0; std::vector<float> tone; // pomniejszona mapa jasności dla dodge & burn
    QString camera, info; ExifInfo exif;
    bool half = false;
    QImage preview;                // osadzony JPEG (tylko na czas wczytywania)
};
using RawPtr = std::shared_ptr<const RawImage>;
namespace RawLoader {
struct Meta { QString camera; QDateTime time; };
Meta meta(const QString &path);                                      // bez dekodowania obrazu
CameraColor color(const QString &path, bool *ok = nullptr);           // balans bieli z aparatu, też bez dekodowania
QImage embeddedPreview(const QString &path);                         // milisekundy
RawPtr load(const QString &path, bool half, QString *error = nullptr); // half: ćwierć pikseli, szybko
}
void parallelRows(int h, const std::function<void(int, int)> &fn);
