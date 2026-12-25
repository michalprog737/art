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
class QTransform;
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
    float at(double u, double v) const; // jedna wartość, u i v w 0..1
    std::shared_ptr<const Mask> warped(QSize s, const QTransform &toOld) const; // nowa maska, której punkt (0..1) bierze wartość ze wskazanego miejsca starej; poza nią jak puste kafle
    double mean() const;  // jaka część zdjęcia jest odsłonięta
    bool empty() const;   // cała czarna
    QImage thumb(int side) const;
    void newUid();
    static QString pathFor(const QString &photo) { return photo + QStringLiteral(".lico-maski"); }
    QByteArray pack() const; static std::shared_ptr<const Mask> unpack(const QByteArray &b);
    static bool save(const QString &photo, const std::vector<std::shared_ptr<const Mask>> &m); // brak masek usuwa plik
    static QHash<QString, std::shared_ptr<const Mask>> load(const QString &photo);
};
using MaskPtr = std::shared_ptr<const Mask>;
struct BrushSet { double radius = 50, hardness = 0.3, opacity = 1, flow = 0.3; bool hide = false, pressFlow = true, pressSize = false; }; // promień w pikselach maski
struct Dab { float x, y, r, a; };
class DabPath { // równe odstępy śladów wzdłuż ruchu, niezależnie od liczby zdarzeń
public:
    explicit DabPath(const BrushSet &b) : m_b(b) {}
    void to(QPointF p, double pressure, std::vector<Dab> &out);
private:
    BrushSet m_b; QPointF m_last; double m_lp = 1, m_rest = 0; bool m_down = false;
};
// Dokłada ślad do pokrycia c (szerokość w, wiersze y0..y1-1) w oknie zaczynającym się w (ox, oy).
void stampDab(const Dab &d, float hardness, int ox, int oy, int w, int y0, int y1, float *c);
// Jedno pociągnięcie: przepływ sumuje się do krycia, jak w Photoshopie.
class Stroke {
public:
    Stroke(MaskPtr start, const BrushSet &b);
    void to(QPointF p, double pressure = 1); // piksele maski
    MaskPtr mask() const { return m_cur; }
private:
    void apply(const std::vector<Dab> &d);
    MaskPtr m_start, m_cur; BrushSet m_b; DabPath m_path;
    std::vector<std::unique_ptr<float[]>> m_cov;
};
