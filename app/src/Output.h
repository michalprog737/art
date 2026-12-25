#pragma once
#include "Layers.h"
#include "RawImage.h"
namespace Output {
enum Space { SRGB, AdobeRGB, ProPhoto };
QByteArray iccProfile(Space s);
QByteArray workProfile();
std::vector<uint16_t> displayLut(const QByteArray &monitorIcc); // 33^3 RGBA half
struct Options { QString path; int longSide = 0; Space space = SRGB; int quality = 95; };
QImage render(const RawImage &im, const Edit &e, int maxSide = 0); // RGBX64, przestrzeń robocza
QImage toSrgb(QImage work);                                         // RGB888 na ekran i do miniatur
QString save(const RawImage &im, const Edit &e, const Options &o);  // pusty = sukces; format wg rozszerzenia
QByteArray monitorProfile(void *nativeWindow);                         // pusty = brak (użyj sRGB)
}
