#pragma once
#include "DodgeBurn.h"
#include <QRect>
struct RawImage;
// Retusz liczymy na liniowych danych aparatu, przed dodge & burn i wywołaniem. Oryginał zostaje nietknięty:
// zmienione fragmenty leżą w kaflach, a lista pociągnięć (Spot) pozwala je odtworzyć w każdej rozdzielczości.
struct Retouched {
    static constexpr int TS = 256;
    struct Tile { uint16_t d[TS * TS * 4]; }; // RGBA half, jak RawImage::px
    using TilePtr = std::shared_ptr<const Tile>;
    int w = 0, h = 0, cols = 0, rows = 0; std::vector<TilePtr> t; // pusty kafel = oryginał
    std::vector<float> tone;                                      // mapa jasności dla dodge & burn, po retuszu
    explicit Retouched(const RawImage &im);
    const uint16_t *px(const RawImage &im, int x, int y) const;
};
using RetouchedPtr = std::shared_ptr<const Retouched>;
// Separacja częstotliwości: log2 warstwy tonu i jej wygładzenie, w komórkach 4×4 piksele pełnego zdjęcia.
// Wygładzanie mnoży piksel przez 2^(delta × maska), więc kontrast porów (warstwa faktury) się nie zmienia.
struct FsMap {
    static constexpr int CELL = 4;
    int w = 0, h = 0; float sx = 1, sy = 1; std::vector<float> low, delta; // po 3 na komórkę
    static FsMap build(const RawImage &im, const Retouched *r, double radius, double smooth); // promienie w % dłuższego boku
    void row(int y, int W, int H, glsl::vec3 *out) const; // delta dla wiersza
};
struct PrepCache { std::vector<std::pair<std::vector<SpotPtr>, RetouchedPtr>> shots; RetouchedPtr fsFor; double radius = -1, smooth = -1; std::shared_ptr<const FsMap> fs; DbCache db;
    bool defer = false, stale = false; // defer: nie licz mapy tonu na miejscu, tylko zaznacz, że jest nieaktualna
    bool fresh(const RetouchedPtr &r, const Retouch &t) const { return fs && fsFor == r && radius == t.radius && smooth == t.smooth; }
    void setFs(std::shared_ptr<const FsMap> m, const RetouchedPtr &r, double a, double b) { fs = m; fsFor = r; radius = a; smooth = b; } };
struct Prepared { // wszystko, co trzeba policzyć przed pikselami; to samo czyta podgląd i eksport
    RetouchedPtr rt; std::shared_ptr<const FsMap> fs; MaskPtr tone; float strength = 0; std::shared_ptr<const DbStack> db; // puste = nieużywane
    static Prepared build(const RawImage &im, const Edit &e, PrepCache *c = nullptr);
};
namespace Heal {
RetouchedPtr apply(const RawImage &im, RetouchedPtr before, const Spot &s); // before może być puste
bool findSource(const RawImage &im, const Retouched *r, Spot &s);          // szuka podobnej, gładkiej skóry w pobliżu; ustawia s.off
QRect bounds(const Spot &s);                                                // w pikselach pełnego zdjęcia
}
