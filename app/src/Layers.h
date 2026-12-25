#pragma once
#include "Develop.h"
#include "Mask.h"
#include <QJsonArray>
#include <QJsonObject>
struct Layer {
    enum Type { Curves, Levels, BlackWhite, Selective, Fill };
    static constexpr int VALUES = 37;
    using Curve = std::vector<QPointF>;
    QString id, name; Type type = Curves; bool on = true; double op = 100; int mode = 0;
    std::array<double, VALUES> v{}; // poziomy: 5 na kanał (RGB, R, G, B); cz-b: 6 barw, odcień, siła; selektywny: 9 grup × CMYK, bezwzględnie; kolor: sRGB 0..1
    std::array<Curve, 4> curve{Curve{{0, 0}, {1, 1}}, Curve{{0, 0}, {1, 1}}, Curve{{0, 0}, {1, 1}}, Curve{{0, 0}, {1, 1}}};
    MaskPtr mask; // brak = cała warstwa działa
    bool operator==(const Layer &) const = default;
    static Layer make(Type t);
    static double defaultValue(Type t, int i);
    static std::pair<double, double> range(Type t, int i);
    static const QStringList &typeNames();
    static const QStringList &modeNames();
    QJsonObject json() const;
    static Layer fromJson(const QJsonObject &o, const QHash<QString, MaskPtr> &masks);
};
float curveAt(const Layer::Curve &c, float x); // monotoniczna między punktami, bez przestrzeleń
struct DodgeBurn { // 0 makro rozjaśnianie, 1 makro przyciemnianie, 2 mikro rozjaśnianie, 3 mikro przyciemnianie
    std::array<MaskPtr, 4> mask; std::array<Layer::Curve, 4> curve{defaultCurve(0), defaultCurve(1), defaultCurve(2), defaultCurve(3)}; std::array<double, 4> strength{100, 100, 100, 100}; std::array<bool, 2> on{true, true};
    double split = 2.5, protect = 100; // granica makro/mikro w % dłuższego boku; ochrona bryły przed mikro w %
    static Layer::Curve defaultCurve(int i) { return {{0, 0}, {.5, i % 2 ? .36 : .64}, {1, 1}}; }
    bool operator==(const DodgeBurn &) const = default;
    bool painted() const { return mask[0] || mask[1] || mask[2] || mask[3]; }
    double *field(const QString &n) { if (n == u"D.split") return &split; if (n == u"D.protect") return &protect; const int i = n.size() == 3 ? n[2].digitValue() : -1; return i >= 0 && i < 4 ? &strength[i] : nullptr; }
    static std::pair<double, double> range(const QString &n) { return n == u"D.split" ? std::pair{.8, 8.} : n == u"D.protect" ? std::pair{0., 100.} : std::pair{0., 200.}; }
    QJsonObject json() const;
    static DodgeBurn fromJson(const QJsonObject &o, const QHash<QString, MaskPtr> &masks);
};
struct Spot { // jedno pociągnięcie retuszu; współrzędne w pikselach pełnego zdjęcia
    enum Type { Heal, Clone, Texture, Erase }; // korekta, kopia, sama faktura, powrót do oryginału
    Type type = Heal; double radius = 30, hardness = .5, opacity = 1, flow = 1, split = 7; bool pressFlow = true, pressSize = false;
    QPointF off; std::vector<std::array<double, 3>> pts; // przesunięcie do źródła; x, y, nacisk
    static double round1(double v) { return std::round(v * 10) / 10; }
    QJsonObject json() const;
    static std::shared_ptr<const Spot> fromJson(const QJsonObject &o); // puste = uszkodzone
};
using SpotPtr = std::shared_ptr<const Spot>;
struct Retouch {
    std::vector<SpotPtr> spots; MaskPtr tone; bool on = true; double radius = .12, smooth = .7, strength = 80; // promienie w % dłuższego boku
    bool operator==(const Retouch &) const = default;
    bool used() const { return !spots.empty() || tone; }
    double *field(const QString &n) { return n == u"R.radius" ? &radius : n == u"R.smooth" ? &smooth : n == u"R.strength" ? &strength : nullptr; }
    static std::pair<double, double> range(const QString &n) { return n == u"R.radius" ? std::pair{.05, .5} : n == u"R.smooth" ? std::pair{.1, 3.} : std::pair{0., 100.}; }
    QJsonObject json() const;
    static Retouch fromJson(const QJsonObject &o, const QHash<QString, MaskPtr> &masks);
};
struct Edit { // wszystko, co użytkownik zmienił w zdjęciu
    Develop dev; Retouch rt; DodgeBurn db; std::vector<Layer> layers;
    Edit() = default; Edit(const Develop &d) : dev(d) {}
    bool operator==(const Edit &) const = default;
    std::vector<MaskPtr *> masks() { std::vector<MaskPtr *> m; if (rt.tone) m.push_back(&rt.tone); for (auto &x : db.mask) if (x) m.push_back(&x); for (auto &l : layers) if (l.mask) m.push_back(&l.mask); return m; }
};
struct LayerStack { // warstwy gotowe do liczenia: te same dane czyta GPU i eksport
    static constexpr int MAX = 32, LUT = 1024;
    std::vector<glsl::LayerP> p; std::vector<std::vector<float>> lut; std::vector<MaskPtr> masks; std::vector<QString> ids; // lut: LUT × RGB, puste gdy zbędne
    static LayerStack build(const std::vector<Layer> &l);
    void apply(int y, int W, int H, glsl::vec3 *px, std::vector<float> &tmp) const; // cały wiersz
};
