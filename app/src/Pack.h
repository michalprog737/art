#pragma once
#include "Sidecar.h"
// Wybrane ustawienia jednego zdjęcia: to, co przenosi synchronizacja i zapisuje preset.
// Malowanie (maski, dodge & burn, retusz) zostaje przy zdjęciu, bo twarz jest za każdym razem gdzie indziej.
struct Pack {
    enum Group { White = 1, Exposure = 2, Tone = 4, Colour = 8, Layers = 16, Separation = 32, Graphics = 64, All = 127 };
    struct Item { Layer layer; bool black = false; bool operator==(const Item &) const = default; }; // black: maska zakrywała większość zdjęcia, więc na nowym warstwa zaczyna od czarnej
    int groups = 0; QJsonObject develop; std::vector<Item> layers; double radius = .12, smooth = .7, strength = 80;
    static Pack from(const Edit &e, int groups);
    bool apply(Edit &e, QSize mask) const; // false: za dużo warstw, nic nie zmieniono
    QJsonObject json() const;
    static Pack fromJson(const QJsonObject &o);
    struct Backup { QString photo, after; QJsonObject root; QByteArray masks; bool touched = false, pics = false; }; // stan sprzed zmiany; after: wygląd zaraz po niej
    enum Result { Done, Same, TooMany, NoWrite };
    Result save(const QString &photo, Backup *b = nullptr) const; // zdjęcie, które nie jest otwarte
    static bool restore(const Backup &b); // false: zdjęcie zmieniono później albo nie da się zapisać
private:
    bool merge(std::vector<Layer> &own, QSize mask) const;
};
