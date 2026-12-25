#include "Pack.h"
#include <QFile>
#include <QSaveFile>
static QStringList fields(int g) {
    QStringList k; if (g & Pack::White) k << "temp" << "tint"; if (g & Pack::Exposure) k << "exposure"; if (g & Pack::Tone) k << "contrast" << "highlights" << "shadows" << "whites" << "blacks"; if (g & Pack::Colour) k << "vibrance" << "saturation"; return k;
}
Pack Pack::from(const Edit &e, int g) {
    Pack p; p.groups = g; Develop d = e.dev; for (auto &k : fields(g)) p.develop[k] = *d.field(k);
    if (g & Layers) for (auto &l : e.layers) if (l.type != Layer::Fill) { p.layers.push_back({l, l.mask && l.mask->mean() < .5}); p.layers.back().layer.mask.reset(); } // jednolity kolor to makijaż malowany ręcznie, nie dopasowanie
    if (g & Separation) { p.radius = e.rt.radius; p.smooth = e.rt.smooth; p.strength = e.rt.strength; }
    return p;
}
bool Pack::merge(std::vector<Layer> &own, QSize size) const {
    std::vector<Layer> r; auto mine = [&](const QString &id) { return std::find_if(own.begin(), own.end(), [&](auto &l) { return l.id == id; }); };
    for (auto &i : layers) { Layer l = i.layer; if (auto k = mine(l.id); k != own.end()) l.mask = k->mask; else if (i.black) l.mask = std::make_shared<Mask>(size, 0); r.push_back(l); } // ponowna synchronizacja nie rusza masek domalowanych na tym zdjęciu
    for (auto &l : own) if (std::none_of(layers.begin(), layers.end(), [&](auto &i) { return i.layer.id == l.id; }) && (l.type == Layer::Fill || (l.mask && !l.mask->empty()))) r.push_back(l); // ręcznie malowane warstwy zdjęcia zostają na wierzchu
    if (int(r.size()) > LayerStack::MAX) return false; own = std::move(r); return true;
}
bool Pack::apply(Edit &e, QSize size) const {
    if ((groups & Layers) && !merge(e.layers, size)) return false; applyJson(e.dev, develop);
    if (groups & Separation) { e.rt.radius = radius; e.rt.smooth = smooth; e.rt.strength = strength; } return true;
}
QJsonObject Pack::json() const {
    QJsonObject o{{"version", 1}, {"groups", groups}}; if (!develop.isEmpty()) o["develop"] = develop;
    if (groups & Layers) { QJsonArray a; for (auto &i : layers) { auto l = i.layer.json(); if (i.black) l["startBlack"] = true; a << l; } o["layers"] = a; }
    if (groups & Separation) o["separation"] = QJsonObject{{"radius", radius}, {"smooth", smooth}, {"strength", strength}}; return o;
}
Pack Pack::fromJson(const QJsonObject &o) {
    Pack p; p.groups = o["groups"].toInt() & 63; const auto d = o["develop"].toObject(); for (auto &k : fields(p.groups)) if (d[k].isDouble()) p.develop[k] = limitedParam(k, d[k].toDouble());
    if (p.groups & Layers) for (const auto &l : o["layers"].toArray()) if (int(p.layers.size()) < LayerStack::MAX) p.layers.push_back({Layer::fromJson(l.toObject(), {}), l.toObject()["startBlack"].toBool()});
    const auto s = o["separation"].toObject(); auto num = [&](const char *k, double def) { const auto r = Retouch::range(QStringLiteral("R.") + QLatin1String(k)); return std::clamp(s[QLatin1String(k)].toDouble(def), r.first, r.second); };
    p.radius = num("radius", p.radius); p.smooth = num("smooth", p.smooth); p.strength = num("strength", p.strength); return p;
}
static const char *KEYS[] = {"develop", "layers", "retouch"};
static QByteArray maskFile(const QString &photo) { QFile f(Mask::pathFor(photo)); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray(); }
static bool putMaskFile(const QString &photo, const QByteArray &b) { const QString p = Mask::pathFor(photo); if (b.isEmpty()) return !QFile::exists(p) || QFile::remove(p); QSaveFile f(p); return f.open(QIODevice::WriteOnly) && f.write(b) == b.size() && f.commit(); }
Pack::Result Pack::save(const QString &photo, Backup *out) const {
    Backup b; b.photo = photo; Result r = Done; std::vector<MaskPtr> masks; bool ok = true, saved = false;
    const Sidecar s = Sidecar::update(photo, [&](Sidecar &s) { // brakujące pola znaczą „jak w aparacie”, więc nie trzeba otwierać pliku RAW
        b.root = s.root; const QString before = s.developKey(); QJsonObject d = s.develop(); for (auto k = develop.begin(); k != develop.end(); ++k) if (k->toDouble() == 0 && k.key() != u"temp" && k.key() != u"tint") d.remove(k.key()); else d[k.key()] = *k;
        Edit e = s.edit(photo, Develop()); if ((groups & Layers) && !merge(e.layers, {1024, 1024})) { r = TooMany; return; } // maskę dopasuje do zdjęcia pierwsze otwarcie
        s.setDevelop(d); if (groups & Separation) { e.rt.radius = radius; e.rt.smooth = smooth; e.rt.strength = strength; const auto j = e.rt.json(); if (j.isEmpty()) s.root.remove("retouch"); else s.root["retouch"] = j; }
        if (groups & Layers) { QJsonArray a; for (auto &l : e.layers) a << l.json(); if (a.isEmpty()) s.root.remove("layers"); else s.root["layers"] = a; }
        if (s.developKey() == before) { r = Same; return; }
        if (groups & Layers) { b.touched = true; b.masks = maskFile(photo); for (auto *m : e.masks()) masks.push_back(*m); if (!masks.empty()) ok = Mask::save(photo, masks); if (!ok) { s.root = b.root; } }
    }, &saved);
    if (r != Done) return r; if (!ok || !saved) { if (b.touched && ok) putMaskFile(photo, b.masks); return NoWrite; }
    if (b.touched && masks.empty()) Mask::save(photo, masks); b.after = s.developKey(); if (out) *out = b; return Done;
}
bool Pack::restore(const Backup &b) {
    bool same = false, ok = false; Sidecar::update(b.photo, [&](Sidecar &s) { if (s.developKey() != b.after) return; same = !b.touched || b.masks.isEmpty() || putMaskFile(b.photo, b.masks); if (same) for (auto *k : KEYS) { if (b.root.contains(k)) s.root[k] = b.root[k]; else s.root.remove(k); } }, &ok);
    if (same && ok && b.touched && b.masks.isEmpty()) putMaskFile(b.photo, {}); return same && ok;
}
