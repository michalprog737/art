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
struct Edit { // wszystko, co użytkownik zmienił w zdjęciu
    Develop dev; std::vector<Layer> layers;
    Edit() = default; Edit(const Develop &d) : dev(d) {}
    bool operator==(const Edit &) const = default;
};
struct LayerStack { // warstwy gotowe do liczenia: te same dane czyta GPU i eksport
    static constexpr int MAX = 32, LUT = 1024;
    std::vector<glsl::LayerP> p; std::vector<std::vector<float>> lut; std::vector<MaskPtr> masks; std::vector<QString> ids; // lut: LUT × RGB, puste gdy zbędne
    static LayerStack build(const std::vector<Layer> &l);
    void apply(int y, int W, int H, glsl::vec3 *px, std::vector<float> &tmp) const; // cały wiersz
};
