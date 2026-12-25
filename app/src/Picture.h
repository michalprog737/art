#pragma once
#include "Mask.h"
#include <array>
#include <mutex>
class QTransform;
// Grafika wstawiona na warstwę: przestrzeń robocza (gamma 2.2), 16 bitów RGBA z kolorem przemnożonym przez krycie.
// Kafle są niezmienne i współdzielone, jak w masce. Oryginalny plik trzymamy w całości, a na dysk trafia on i tylko zamalowane kafle.
class Picture {
public:
    static constexpr int TS = 256, LEVELS = 9, MAX_SIDE = 8192;
    struct Tile { uint16_t d[TS * TS * 4]; mutable QByteArray packed; const uint16_t *level(int k) const; private: mutable std::once_flag f; mutable std::vector<uint16_t> m; }; // level: pomniejszenia 2×2, 0 = pełny rozmiar
    using TilePtr = std::shared_ptr<const Tile>; using Tiles = std::vector<TilePtr>;
    int w = 0, h = 0, cols = 0, rows = 0; Tiles t; QString uid;
    std::shared_ptr<const Tiles> orig; QByteArray source; // kafle zaraz po wczytaniu (wspólne dla kolejnych wersji tej samej grafiki) i plik, z którego powstały
    explicit Picture(QSize s); // przezroczysta
    static std::shared_ptr<const Picture> decode(const QByteArray &file, QString *err = nullptr); // plik graficzny; profil kolorów i obrót z EXIF są uwzględnione
    static bool canRead(const QString &path);
    static const QStringList &suffixes();
    // Kolor bez przemnożenia i krycie w punkcie (piksele grafiki); f: ile jej pikseli przypada na piksel wyniku, dx, dy: krok wyniku. Tak samo liczy view.frag.
    void sample(float x, float y, float f, const float *dx, const float *dy, float *rgba) const;
    QImage thumb(int side) const; // RGBA na ekran
    void newUid();
    QByteArray pack() const;
    static std::shared_ptr<const Picture> unpack(const QByteArray &b);
    static QString pathFor(const QString &photo) { return photo + QStringLiteral(".lico-grafika"); }
    static bool save(const QString &photo, const std::vector<std::shared_ptr<const Picture>> &p, bool keepOld = false); // brak grafik usuwa plik; bez zmian nie zapisuje
    static QHash<QString, std::shared_ptr<const Picture>> load(const QString &photo);
private:
    void tap(float x, float y, float lod, float *o) const;
};
using PicturePtr = std::shared_ptr<const Picture>;
std::array<float, 3> workColor(double r, double g, double b); // sRGB 0..1 -> przestrzeń robocza
// Pociągnięcie pędzlem po samej grafice: malowanie kolorem albo zmazywanie.
class PicStroke {
public:
    PicStroke(PicturePtr start, const BrushSet &b, std::array<float, 3> color, bool erase) : m_start(start), m_cur(start), m_b(b), m_path(b), m_c(color), m_erase(erase), m_cov(start->t.size()) {}
    void to(QPointF p, double pressure = 1); // piksele grafiki
    PicturePtr picture() const { return m_cur; }
private:
    PicturePtr m_start, m_cur; BrushSet m_b; DabPath m_path; std::array<float, 3> m_c; bool m_erase; std::vector<std::unique_ptr<float[]>> m_cov;
};
