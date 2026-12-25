#pragma once
#include <QJsonObject>
#include <functional>
#include "Layers.h"
#include <QString>
// Plik ustawień obok zdjęcia (DSC1.ARW.lico). Nieznane pola zostają zachowane.
struct Sidecar {
    QJsonObject root;
    static QString pathFor(const QString &photo) { return photo + QStringLiteral(".lico"); }
    static Sidecar load(const QString &photo);
    bool save(const QString &photo) const; // pusty zestaw ustawień usuwa plik
    int rating() const { return std::clamp(root["rating"].toInt(), 0, 5); }
    void setRating(int r) { if (r > 0) root["rating"] = r; else root.remove("rating"); }
    QJsonObject develop() const { return root["develop"].toObject(); }
    void setDevelop(const QJsonObject &d) { if (d.isEmpty()) root.remove("develop"); else root["develop"] = d; }
    static Sidecar update(const QString &photo, const std::function<void(Sidecar &)> &fn, bool *ok = nullptr); // odczyt i zapis pod blokadą: oceny i edycja nie nadpisują się nawzajem
    bool hasEdit() const { return root.contains("develop") || root.contains("layers") || root.contains("dodgeBurn") || root.contains("retouch"); }
    void setEdit(const Edit &e, const Develop &def);
    Edit edit(const QString &photo, const Develop &def) const; // razem z maskami i grafiką z plików .lico-maski i .lico-grafika
    QString developKey() const; // zmienia się tylko, gdy zmienia się wygląd zdjęcia
};
void applyJson(Develop &d, const QJsonObject &o);
QJsonObject toJson(const Develop &d);
double limitedParam(const QString &name, double v);
