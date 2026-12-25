#pragma once
#include "Layers.h"
struct RawImage;
// Pomniejszone dane (1 komórka = 8×8 pikseli maski) liczone na procesorze i czytane tak samo przez podgląd i eksport.
// Dzięki nim poziomy są niezależne:
//  makro: EV zależy od wygładzonej jasności, więc faktura skóry dostaje wszędzie ten sam mnożnik;
//  mikro: od EV odejmujemy jego rozmytą część, więc malowanie nie przesuwa bryły twarzy.
struct Retouched;
void boxBlur(std::vector<float> &v, int w, int h, int r); // średnia w oknie, przy brzegach okno mniejsze
struct DbCache { // przyspiesza malowanie: liczymy tylko zmienione kafle
    const void *image = nullptr; std::shared_ptr<const Retouched> rt; double split = -1; std::vector<float> smooth; std::array<MaskPtr, 2> src; std::array<std::vector<float>, 2> small;
};
struct DbStack {
    static constexpr int LUT = 1024, CELL = 8;
    bool on = false; std::array<float, 4> strength{}; std::array<MaskPtr, 4> mask; float protect = 0; // siła 0, gdy maski nie ma
    std::vector<float> ev;                   // LUT × 4 krzywe: EV w funkcji jasności
    int lw = 0, lh = 0; float sx = 1, sy = 1; std::vector<float> low; // wygładzona jasność, rozmyte EV mikro
    static DbStack build(const DodgeBurn &d, const RawImage &im, DbCache *c = nullptr, std::shared_ptr<const Retouched> rt = nullptr);
    void row(int y, int W, int H, const glsl::vec3 *cam, const glsl::DevParams &p, float *gain, std::vector<float> &tmp) const;
};
void buildTone(RawImage &im); // przy wczytywaniu: mapa jasności do obliczeń makro
