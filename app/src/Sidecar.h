#pragma once
#include <QJsonObject>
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
    QString developKey() const; // zmienia się tylko, gdy zmienia się wygląd zdjęcia
};
struct Develop;
void applyJson(Develop &d, const QJsonObject &o);
QJsonObject toJson(const Develop &d);
double limitedParam(const QString &name, double v);
