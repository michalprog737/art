#include "Pack.h"
#include <QFile>
#include <QSaveFile>
static QStringList fields(int g) {
    QStringList k; if (g & Pack::White) k << "temp" << "tint"; if (g & Pack::Exposure) k << "exposure"; if (g & Pack::Tone) k << "contrast" << "highlights" << "shadows" << "whites" << "blacks"; if (g & Pack::Colour) k << "vibrance" << "saturation"; return k;
}
static bool graphic(const std::vector<Layer> &l, size_t i) { return l[i].type == Layer::Image || Layer::clipped(l, int(i)); } // grafika i dopasowania, które działają tylko na nią
Pack Pack::from(const Edit &e, int g) {
    Pack p; p.groups = g; Develop d = e.dev; for (auto &k : fields(g)) p.develop[k] = *d.field(k);
    for (size_t i = 0; i < e.layers.size(); i++) { const Layer &l = e.layers[i]; if (l.type == Layer::Fill || !(g & (graphic(e.layers, i) ? Graphics : Layers))) continue; // jednolity kolor to makijaż malowany ręcznie, nie dopasowanie
        Item q{l, l.type != Layer::Image && l.mask && l.mask->mean() < .5}; if (!l.linked()) q.layer.mask.reset(); p.layers.push_back(q); } // maska związana z grafiką jest jej kształtem, więc idzie razem z nią
    if (g & Separation) { p.radius = e.rt.radius; p.smooth = e.rt.smooth; p.strength = e.rt.strength; }
    return p;
}
bool Pack::merge(std::vector<Layer> &own, QSize size) const {
    std::vector<Layer> r; auto mine = [&](const QString &id) { return std::find_if(own.begin(), own.end(), [&](auto &l) { return l.id == id; }); };
    for (auto &i : layers) { Layer l = i.layer; if (auto k = mine(l.id); k != own.end()) { l.mask = k->mask; if (l.type == Layer::Image) l.v[6] = k->v[6]; } else if (i.black) l.mask = std::make_shared<Mask>(size, 0); r.push_back(l); } // ponowna synchronizacja nie rusza masek domalowanych na tym zdjęciu
    std::vector<Layer> rest; for (size_t i = 0; i < own.size(); i++) { const Layer &l = own[i]; if (std::any_of(layers.begin(), layers.end(), [&](auto &x) { return x.layer.id == l.id; })) continue; if (!(groups & Layers) || l.type == Layer::Fill || graphic(own, i) || (l.mask && !l.mask->empty())) rest.push_back(l); } // ręcznie malowane warstwy i grafika zdjęcia zostają
    if (groups & Layers) r.insert(r.end(), rest.begin(), rest.end()); else r.insert(r.begin(), rest.begin(), rest.end()); // sama grafika trafia na wierzch
    if (int(r.size()) > LayerStack::MAX) return false; own = std::move(r); return true;
}
bool Pack::apply(Edit &e, QSize size) const {
    if ((groups & (Layers | Graphics)) && !merge(e.layers, size)) return false; applyJson(e.dev, develop);
    if (groups & Separation) { e.rt.radius = radius; e.rt.smooth = smooth; e.rt.strength = strength; } return true;
}
QJsonObject Pack::json() const {
    QJsonObject o{{"version", 1}, {"groups", groups}}; if (!develop.isEmpty()) o["develop"] = develop;
    if (groups & (Layers | Graphics)) { QJsonArray a; for (auto &i : layers) { auto l = i.layer.json(); if (i.black) l["startBlack"] = true; if (i.layer.pic) l["pictureData"] = QString::fromLatin1(i.layer.pic->pack().toBase64()); if (i.layer.mask) l["maskData"] = QString::fromLatin1(i.layer.mask->pack().toBase64()); a << l; } o["layers"] = a; } // preset z grafiką (np. logo) jest jednym plikiem
    if (groups & Separation) o["separation"] = QJsonObject{{"radius", radius}, {"smooth", smooth}, {"strength", strength}}; return o;
}
Pack Pack::fromJson(const QJsonObject &o) {
    Pack p; p.groups = o["groups"].toInt() & All; const auto d = o["develop"].toObject(); for (auto &k : fields(p.groups)) if (d[k].isDouble()) p.develop[k] = limitedParam(k, d[k].toDouble());
    if (p.groups & (Layers | Graphics)) for (const auto &v : o["layers"].toArray()) if (int(p.layers.size()) < LayerStack::MAX) { const auto l = v.toObject(); Layer q = Layer::fromJson(l, {}); auto raw = [&](const char *k) { return QByteArray::fromBase64(l[QLatin1String(k)].toString().toLatin1()); }; if (l.contains("pictureData")) q.pic = Picture::unpack(raw("pictureData")); if (l.contains("maskData")) q.mask = Mask::unpack(raw("maskData")); if (q.type != Layer::Image || q.pic) p.layers.push_back({q, l["startBlack"].toBool()}); }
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
        Edit e = s.edit(photo, Develop()); const bool ls = groups & (Layers | Graphics); if (ls && !merge(e.layers, {1024, 1024})) { r = TooMany; return; } // maskę dopasuje do zdjęcia pierwsze otwarcie
        s.setDevelop(d); if (groups & Separation) { e.rt.radius = radius; e.rt.smooth = smooth; e.rt.strength = strength; const auto j = e.rt.json(); if (j.isEmpty()) s.root.remove("retouch"); else s.root["retouch"] = j; }
        if (ls) { QJsonArray a; for (auto &l : e.layers) a << l.json(); if (a.isEmpty()) s.root.remove("layers"); else s.root["layers"] = a; }
        if (s.developKey() == before) { r = Same; return; }
        if (ls) { b.touched = true; b.pics = QFile::exists(Picture::pathFor(photo)); if (const auto g = e.pics(); !g.empty()) ok = Picture::save(photo, g, true); /* stare grafiki zostają w pliku do następnego zapisu, więc cofnięcie ich nie traci */ b.masks = maskFile(photo); for (auto *m : e.masks()) masks.push_back(*m); if (ok && !masks.empty()) ok = Mask::save(photo, masks); if (!ok) { s.root = b.root; } }
    }, &saved);
    if (r != Done) return r; if (!ok || !saved) { if (b.touched && ok) putMaskFile(photo, b.masks); return NoWrite; }
    if (b.touched && masks.empty()) Mask::save(photo, masks); b.after = s.developKey(); if (out) *out = b; return Done;
}
bool Pack::restore(const Backup &b) {
    bool same = false, ok = false; Sidecar::update(b.photo, [&](Sidecar &s) { if (s.developKey() != b.after) return; same = !b.touched || b.masks.isEmpty() || putMaskFile(b.photo, b.masks); if (same) for (auto *k : KEYS) { if (b.root.contains(k)) s.root[k] = b.root[k]; else s.root.remove(k); } }, &ok);
    if (same && ok && b.touched && b.masks.isEmpty()) putMaskFile(b.photo, {}); if (same && ok && b.touched && !b.pics) QFile::remove(Picture::pathFor(b.photo)); return same && ok;
}
