#include "Sidecar.h"
#include "Develop.h"
#include <QCryptographicHash>
#include <QFile>
#include <QJsonDocument>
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
QString Sidecar::developKey() const { const auto d = develop(); return d.isEmpty() ? QStringLiteral("0") : QString::fromLatin1(QCryptographicHash::hash(QJsonDocument(d).toJson(QJsonDocument::Compact), QCryptographicHash::Sha1).toHex().left(12)); }
