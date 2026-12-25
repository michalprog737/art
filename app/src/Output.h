#pragma once
#include "Retouch.h"
#include "RawImage.h"
namespace Output {
enum Space { SRGB, AdobeRGB, ProPhoto };
QByteArray iccProfile(Space s);
QByteArray workProfile();
constexpr int LUT3D = 65;
std::vector<uint16_t> displayLut(const QByteArray &monitorIcc); // LUT3D^3 RGBA half; wartości spoza 0..1 obcina dopiero shader, po interpolacji
struct Options { QString path; int longSide = 0; Space space = SRGB; int quality = 95; bool camera = true; }; // camera: dołącz dane aparatu (EXIF)
QImage render(const RawImage &im, const Edit &e, int maxSide = 0, const Prepared *prep = nullptr); // RGBX64, przestrzeń robocza
QImage toWork(QImage any); // dowolny obraz -> RGBA64 w przestrzeni roboczej, z zachowaniem krycia
QImage toSrgb(QImage work);                                         // RGB888 na ekran i do miniatur
QString save(const RawImage &im, const Edit &e, const Options &o, const Prepared *prep = nullptr);  // pusty = sukces; format wg rozszerzenia
struct Display { // jak pokazać przestrzeń roboczą na monitorze
    bool matrix = false; std::array<float, 9> m{}; std::vector<float> trc; // zwykły profil: macierz (liniowo) i krzywe wyjścia, TRC × RGB, indeks = wartość^(1/2.2); wynik dokładnie jak w eksporcie
    std::vector<uint16_t> lut;                                              // profil tablicowy: przybliżenie 3D
    static constexpr int TRC = 1024;
};
Display display(const QByteArray &monitorIcc);
QByteArray monitorProfile(void *nativeWindow);                         // pusty = brak (użyj sRGB)
}
