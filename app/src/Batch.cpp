#include "Batch.h"
#include <QCollator>
#include <QDir>
#include <QJsonDocument>
#include <QPointer>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
Batch::Batch(QObject *p) : QObject(p) { m_quick.setMaxThreadCount(1); m_slow.setMaxThreadCount(1); readPresets(); }
Batch::~Batch() { *m_stop = true; wait(); }
static QString files(const QStringList &n) { QStringList s; for (auto &x : n.mid(0, 3)) s << QFileInfo(x).fileName(); return s.join(QStringLiteral(", ")) + (n.size() > 3 ? QStringLiteral(" i %1 inne").arg(n.size() - 3) : QString()); }
// ——— synchronizacja ———
void Batch::run(std::function<Pack()> make, const QStringList &targets, const QString &label) {
    if (m_busy || targets.isEmpty()) return; if (m_doc) { m_doc->endStroke(); m_doc->flush(); } m_busy = true; emit changed(); QPointer<Batch> self(this);
    m_quick.start([=] {
        const Pack p = make(); std::vector<Pack::Backup> undo; if (!p.groups) { if (self) QMetaObject::invokeMethod(self.data(), [=] { self->finish({}, {}); emit self->message(QStringLiteral("Nie można odczytać zdjęcia, z którego mają pochodzić ustawienia"), QString()); }, Qt::QueuedConnection); return; } QStringList full, bad, touched;
        for (auto &t : targets) { Pack::Backup b; switch (p.save(t, &b)) { case Pack::Done: undo.push_back(b); touched << t; break; case Pack::TooMany: full << t; break; case Pack::NoWrite: bad << t; break; case Pack::Same: break; } }
        if (self) QMetaObject::invokeMethod(self.data(), [=] {
            if (!undo.empty()) self->m_undo = undo; self->finish(touched, label);
            QString m = QStringLiteral("%1: %2 z %3 zdj.").arg(label).arg(targets.size() - full.size() - bad.size()).arg(targets.size());
            if (!bad.isEmpty()) m += QStringLiteral(" Nie można zapisać: ") + files(bad) + u'.'; if (!full.isEmpty()) m += QStringLiteral(" Za dużo warstw: ") + files(full) + u'.';
            emit self->message(m, undo.empty() ? QString() : QStringLiteral("sync")); }, Qt::QueuedConnection);
    });
}
void Batch::finish(const QStringList &touched, const QString &label) { for (auto &t : touched) { if (m_doc && m_doc->path() == t) m_doc->reloadEdit(label); if (m_lib) m_lib->refresh(t); } m_busy = false; emit changed(); }
void Batch::sync(const QString &src, const QStringList &targets, int groups) {
    QStringList t = targets; t.removeAll(src); std::function<Pack()> make; if (src.isEmpty() || !groups) return;
    if (m_doc && m_doc->path() == src && m_doc->ready()) { const Pack p = Pack::from(m_doc->edit(), groups); make = [p] { return p; }; }
    else make = [=] { bool ok; const auto c = RawLoader::color(src, &ok); return ok ? Pack::from(Sidecar::load(src).edit(src, Develop::defaults(c)), groups) : Pack(); };
    run(make, t, QStringLiteral("Synchronizacja"));
}
void Batch::undoSync() {
    if (!canUndo()) return; if (m_doc) { m_doc->endStroke(); m_doc->flush(); } m_busy = true; auto u = std::move(m_undo); m_undo.clear(); emit changed(); QPointer<Batch> self(this);
    m_quick.start([=] { QStringList ok, skip; for (auto &b : u) (Pack::restore(b) ? ok : skip) << b.photo; if (self) QMetaObject::invokeMethod(self.data(), [=] { self->finish(ok, QStringLiteral("Cofnięcie synchronizacji")); emit self->message(QStringLiteral("Cofnięto na %1 zdj.").arg(ok.size()) + (skip.isEmpty() ? QString() : QStringLiteral(" Bez zmian, bo edytowano je później: ") + files(skip)), QString()); }, Qt::QueuedConnection); });
}
// ——— presety: jeden plik na preset, więc można je kopiować między komputerami ———
QString Batch::presetDir() { return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/presety"); }
void Batch::readPresets() {
    m_presets.clear(); for (auto &f : QDir(presetDir()).entryInfoList({"*.lico-preset"}, QDir::Files)) { QFile q(f.absoluteFilePath()); if (!q.open(QIODevice::ReadOnly)) continue; const auto o = QJsonDocument::fromJson(q.readAll()).object(); const Pack p = Pack::fromJson(o); if (p.groups) m_presets.push_back({o["name"].toString(f.completeBaseName()), f.absoluteFilePath(), p}); }
    QCollator c{QLocale{QLocale::Polish}}; c.setNumericMode(true); c.setCaseSensitivity(Qt::CaseInsensitive); std::stable_sort(m_presets.begin(), m_presets.end(), [&](auto &a, auto &b) { return c.compare(a.name, b.name) < 0; }); emit presetsChanged();
}
bool Batch::savePreset(const QString &raw, int groups) {
    const QString name = raw.simplified().left(60); if (name.isEmpty() || !groups || !m_doc || !m_doc->ready()) return false; QString file; for (auto &p : m_presets) if (p.name.compare(name, Qt::CaseInsensitive) == 0) file = p.file;
    if (file.isEmpty()) { QString s; for (QChar c : name) s += c.isLetterOrNumber() || c == u' ' || c == u'-' || c == u'_' ? c : QChar(u'_'); const QString base = presetDir() + u'/' + s.trimmed(); file = base + QStringLiteral(".lico-preset"); for (int i = 2; QFile::exists(file); i++) file = base + QStringLiteral(" %1.lico-preset").arg(i); }
    QJsonObject o = Pack::from(m_doc->edit(), groups).json(); o["name"] = name; const QByteArray b = QJsonDocument(o).toJson(); QSaveFile f(file);
    const bool ok = QDir().mkpath(presetDir()) && f.open(QIODevice::WriteOnly) && f.write(b) == b.size() && f.commit(); readPresets(); emit message(ok ? QStringLiteral("Zapisano preset „%1”").arg(name) : QStringLiteral("Nie można zapisać presetu"), QString()); return ok;
}
void Batch::applyPreset(int i, const QStringList &targets) {
    if (i < 0 || i >= int(m_presets.size())) return; const Pack p = m_presets[i].pack; const QString l = QStringLiteral("Preset „%1”").arg(m_presets[i].name);
    if (targets.isEmpty()) { if (m_doc) m_doc->applyPack(p, l); } else run([p] { return p; }, targets, l);
}
void Batch::removePreset(int i) {
    if (i < 0 || i >= int(m_presets.size())) return; const Preset p = m_presets[i]; QFile f(p.file); if (!f.open(QIODevice::ReadOnly)) return; const QByteArray b = f.readAll(); f.close(); if (!f.remove()) { emit message(QStringLiteral("Nie można usunąć presetu"), QString()); return; }
    m_removed = b; m_removedFile = p.file; readPresets(); emit message(QStringLiteral("Usunięto preset „%1”").arg(p.name), QStringLiteral("preset"));
}
void Batch::restorePreset() { if (m_removed.isEmpty() || QFile::exists(m_removedFile)) return; QSaveFile f(m_removedFile); if (f.open(QIODevice::WriteOnly) && f.write(m_removed) == m_removed.size() && f.commit()) m_removed.clear(); readPresets(); }
// ——— eksport ———
QVariant Batch::setting(const QString &k, const QVariant &def) { return QSettings().value(k, def); }
void Batch::setSetting(const QString &k, const QVariant &v) { QSettings().setValue(k, v); }
QString Batch::exportFolder(const QString &photo) const { return photo.isEmpty() ? QString() : QFileInfo(photo).absolutePath() + QStringLiteral("/Eksport"); }
QString Batch::shownPath(const QString &p) { return QDir::toNativeSeparators(p); }
void Batch::exportPhotos(const QStringList &photos, const QVariantMap &o) {
    const QString dir = o["folder"].toString(), x = o["ext"].toString(), ext = x == u"tif" || x == u"psd" ? x : QStringLiteral("jpg"); if (exporting() || photos.isEmpty() || dir.isEmpty()) return;
    if (!QDir().mkpath(dir)) { emit message(QStringLiteral("Nie można utworzyć folderu %1").arg(shownPath(dir)), QString()); return; }
    if (m_doc) { m_doc->endStroke(); m_doc->flush(); } *m_stop = false; m_done = 0; m_total = int(photos.size()); m_now.clear(); emit progress();
    Output::Options base; base.longSide = std::max(0, o["side"].toInt()); base.space = Output::Space(std::clamp(o["space"].toInt(), 0, 2)); base.quality = std::clamp(o.value("quality", 95).toInt(), 1, 100); base.camera = o.value("camera", true).toBool(); const bool replace = o["replace"].toBool(); auto stop = m_stop; QPointer<Batch> self(this);
    m_slow.start([=] {
        auto post = [&](auto fn) { if (self) QMetaObject::invokeMethod(self.data(), fn, Qt::QueuedConnection); }; QSet<QString> used; QStringList bad; QString why; int good = 0, n = 0;
        for (auto &p : photos) { // po jednym naraz: pełne a7R II to ok. 1 GB pamięci
            if (*stop) break; const QString name = QFileInfo(p).fileName(); post([=] { self->m_done = n; self->m_now = name; emit self->progress(); }); n++;
            const QString b = dir + u'/' + QFileInfo(p).completeBaseName(); Output::Options q = base; q.path = b + u'.' + ext; for (int i = 2; used.contains(q.path.toLower()) || (!replace && QFile::exists(q.path)); i++) q.path = b + QStringLiteral("-%1.").arg(i) + ext; used << q.path.toLower();
            QString e; if (auto im = RawLoader::load(p, false, &e)) e = Output::save(*im, Sidecar::load(p).edit(p, Develop::defaults(im->color)), q); else if (e.isEmpty()) e = QStringLiteral("nie można odczytać"); if (e.isEmpty()) good++; else { bad << p; why = e; } }
        const bool cut = *stop; post([=] { self->m_total = self->m_done = 0; self->m_now.clear(); emit self->progress();
            emit self->message((cut ? QStringLiteral("Przerwano. Zapisano %1 z %2 zdj.") : QStringLiteral("Zapisano %1 z %2 zdj.")).arg(good).arg(photos.size()) + (bad.isEmpty() ? QString() : QStringLiteral(" Nie udało się: ") + files(bad) + QStringLiteral(" (") + why + u')'), QString()); });
    });
}
