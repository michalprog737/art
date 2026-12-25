#include "Sidecar.h"
#include <QCryptographicHash>
#include <QFile>
#include <QJsonDocument>
#include <QMutex>
#include <QSaveFile>
static const char *FIELDS[] = {"temp", "tint", "exposure", "contrast", "highlights", "shadows", "whites", "blacks", "vibrance", "saturation"};
double limitedParam(const QString &n, double v) {
    if (!std::isfinite(v)) return 0;
    if (n == u"temp") return std::clamp(v, 2000.0, 15000.0);
    if (n == u"tint") return std::clamp(v, -150.0, 150.0);
    if (n == u"exposure") return std::clamp(v, -5.0, 5.0);
    return std::clamp(v, -100.0, 100.0);
}
void applyJson(Develop &d, const QJsonObject &o) { for (auto *k : FIELDS) { const QString n = QLatin1String(k); if (o[n].isDouble()) *d.field(n) = limitedParam(n, o[n].toDouble()); } }
QJsonObject toJson(const Develop &d) { Develop c = d; QJsonObject o; for (auto *k : FIELDS) o[QLatin1String(k)] = *c.field(QLatin1String(k)); return o; }
Sidecar Sidecar::load(const QString &p) { Sidecar s; QFile f(pathFor(p)); if (f.open(QIODevice::ReadOnly)) s.root = QJsonDocument::fromJson(f.readAll()).object(); return s; }
bool Sidecar::save(const QString &p) const {
    QJsonObject r = root; r.remove("version");
    if (r.isEmpty()) { QFile f(pathFor(p)); return !f.exists() || f.remove(); }
    r["version"] = 1; const QByteArray b = QJsonDocument(r).toJson(); QSaveFile f(pathFor(p));
    return f.open(QIODevice::WriteOnly) && f.write(b) == b.size() && f.commit();
}
Sidecar Sidecar::update(const QString &p, const std::function<void(Sidecar &)> &fn, bool *ok) { static QMutex m; QMutexLocker l(&m); Sidecar s = load(p); fn(s); const bool r = s.save(p); if (ok) *ok = r; return s; }
void Sidecar::setEdit(const Edit &e, const Develop &def) { setDevelop(e.dev == def ? QJsonObject() : toJson(e.dev)); QJsonArray a; for (auto &l : e.layers) a << l.json(); if (a.isEmpty()) root.remove("layers"); else root["layers"] = a; const auto d = e.db.json(); if (d.isEmpty()) root.remove("dodgeBurn"); else root["dodgeBurn"] = d; const auto r = e.rt.json(); if (r.isEmpty()) root.remove("retouch"); else root["retouch"] = r; }
Edit Sidecar::edit(const QString &p, const Develop &def) const { Edit e(def); applyJson(e.dev, develop()); const auto a = root["layers"].toArray(); const auto d = root["dodgeBurn"].toObject(); const auto r = root["retouch"].toObject(); if (!a.isEmpty() || !d.isEmpty() || !r.isEmpty()) { const auto m = Mask::load(p); const bool pics = std::any_of(a.begin(), a.end(), [](const auto &l) { return l.toObject().contains("picture"); }); const auto g = pics ? Picture::load(p) : QHash<QString, PicturePtr>(); e.rt = Retouch::fromJson(r, m); e.db = DodgeBurn::fromJson(d, m); for (const auto &l : a) if (int(e.layers.size()) < LayerStack::MAX) e.layers.push_back(Layer::fromJson(l.toObject(), m, g)); } return e; }
QString Sidecar::developKey() const { QJsonObject d; for (auto *k : {"develop", "dodgeBurn", "layers", "retouch"}) if (root.contains(k)) d[k] = root[k]; return d.isEmpty() ? QStringLiteral("0") : QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(d).toJson(QJsonDocument::Compact), QCryptographicHash::Sha1).toHex().left(12)); }
