#pragma once
#include <QHash>
#include <QImage>
#include <QPointF>
#include <QSize>
#include <QString>
#include <memory>
#include <vector>
// Maska 16-bitowa z kafli. Kafle są niezmienne i współdzielone: krok historii pamięta tylko to, co się zmieniło,
// a podgląd wysyła do karty wyłącznie nowe kafle.
class Mask {
public:
    static constexpr int TS = 256;
    struct Tile { uint16_t d[TS * TS]; mutable QByteArray packed; }; // packed: używa tylko wątek zapisu
    using TilePtr = std::shared_ptr<const Tile>;
    int w = 0, h = 0, cols = 0, rows = 0; uint16_t base = 65535; // wartość pustych kafli
    std::vector<TilePtr> t; QString uid;
    Mask() = default;
    Mask(QSize s, uint16_t value);
    static QSize sizeFor(QSize photo); // dłuższy bok do 4096
    void row(int y, int W, int H, float *out) const; // wiersz maski rozciągniętej do W×H, próbkowanie jak na GPU
    std::shared_ptr<const Mask> inverted() const;
    std::shared_ptr<const Mask> resized(QSize s) const;
    QImage thumb(int side) const;
    void newUid();
    static QString pathFor(const QString &photo) { return photo + QStringLiteral(".lico-maski"); }
    static bool save(const QString &photo, const std::vector<std::shared_ptr<const Mask>> &m); // brak masek usuwa plik
    static QHash<QString, std::shared_ptr<const Mask>> load(const QString &photo);
};
using MaskPtr = std::shared_ptr<const Mask>;
struct BrushSet { double radius = 50, hardness = 0.3, opacity = 1, flow = 0.3; bool hide = false, pressFlow = true, pressSize = false; }; // promień w pikselach maski
// Jedno pociągnięcie: przepływ sumuje się do krycia, jak w Photoshopie.
class Stroke {
public:
    Stroke(MaskPtr start, const BrushSet &b);
    void to(QPointF p, double pressure = 1); // piksele maski
    MaskPtr mask() const { return m_cur; }
private:
    struct Dab { float x, y, r, a; };
    void apply(const std::vector<Dab> &d);
    MaskPtr m_start, m_cur; BrushSet m_b; QPointF m_last; double m_lp = 1, m_rest = 0; bool m_down = false;
    std::vector<std::unique_ptr<float[]>> m_cov;
};
