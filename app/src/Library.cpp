#include "Library.h"
#include "RawImage.h"
#include "Sidecar.h"
#include "Thumbs.h"
#include <QCollator>
#include <QDir>
#include <QPointer>
#include <QSettings>
#include <QStandardPaths>
#include <QStorageInfo>
static const QStringList RAW_EXT{"*.arw", "*.sr2", "*.srf", "*.dng", "*.cr2", "*.cr3", "*.nef", "*.raf", "*.orf", "*.rw2"};
static const QCollator &collator() { static const QCollator c = [] { QCollator k{QLocale{QLocale::Polish}}; k.setNumericMode(true); k.setCaseSensitivity(Qt::CaseInsensitive); return k; }(); return c; }
PhotoModel::PhotoModel(QObject *p) : QAbstractListModel(p) {
    m_pool.setMaxThreadCount(1); m_rescan.setSingleShot(true); m_rescan.setInterval(700);
    connect(&m_watch, &QFileSystemWatcher::directoryChanged, this, [this] { m_rescan.start(); });
    connect(&m_rescan, &QTimer::timeout, this, [this] { // przebudowa tylko, gdy przybyło lub ubyło zdjęć (nasz zapis .lico też budzi obserwatora)
        const auto now = list(m_folder); QStringList old; for (auto &i : m_all) old << i.path; if (now == old) return;
        QHash<QString, Item> keep; for (auto &i : m_all) keep[i.path] = i; m_all.clear();
        for (auto &f : now) { Item i = keep.value(f); i.path = f; i.name = QFileInfo(f).fileName(); m_all.push_back(i); } rebuild(); scan(); });
}
PhotoModel::~PhotoModel() { ++*m_gen; m_pool.waitForDone(); }
QHash<int, QByteArray> PhotoModel::roleNames() const { return {{Name, "name"}, {Path, "path"}, {Camera, "camera"}, {Rating, "rating"}, {Edited, "edited"}, {Thumb, "thumb"}, {Selected, "isSelected"}}; }
QVariant PhotoModel::data(const QModelIndex &i, int role) const {
    if (!i.isValid() || i.row() >= rowsShown()) return {}; const Item &t = m_all[m_view[i.row()]];
    switch (role) { case Name: return t.name; case Path: return t.path; case Camera: return t.camera; case Rating: return t.rating; case Edited: return t.key != u"0"; case Thumb: return Thumbs::url(t.path, t.key); case Selected: return t.sel; }
    return {};
}
QString PhotoModel::folderName() const { const QString n = QDir(m_folder).dirName(); return n.isEmpty() ? QDir::toNativeSeparators(m_folder) : n; }
QStringList PhotoModel::list(const QString &f) { QStringList o; for (auto &i : QDir(f).entryInfoList(RAW_EXT, QDir::Files)) o << i.absoluteFilePath(); std::sort(o.begin(), o.end(), [](auto &a, auto &b) { return collator().compare(a, b) < 0; }); return o; }
void PhotoModel::openFolder(const QString &path) {
    const QFileInfo fi(path); if (!fi.isDir()) { emit message(QStringLiteral("Nie ma takiego folderu: %1").arg(QDir::toNativeSeparators(path))); return; }
    const QString p = fi.absoluteFilePath(); if (p == m_folder) return;
    if (!m_watch.directories().isEmpty()) m_watch.removePaths(m_watch.directories());
    m_folder = p; m_watch.addPath(p); QSettings().setValue("folder", p); m_all.clear(); m_current.clear(); m_anchor.clear(); m_camera.clear(); m_min = 0; m_cameras.clear();
    for (auto &f : list(p)) { Item i; i.path = f; i.name = QFileInfo(f).fileName(); m_all.push_back(i); }
    emit folderChanged(); emit camerasChanged(); rebuild(); scan();
}
void PhotoModel::openUrl(const QUrl &u) {
    const QFileInfo f(u.toLocalFile()); openFolder(f.isDir() ? f.absoluteFilePath() : f.absolutePath());
    if (f.isFile()) { int r = rowOf(f.absoluteFilePath()); if (r >= 0) click(r, 0); }
}
void PhotoModel::restore() { const QString f = QSettings().value("folder").toString(); if (!f.isEmpty() && QFileInfo(f).isDir()) openFolder(f); }
void PhotoModel::scan() { // aparat, data, ocena i edycja: w tle, partiami
    const int gen = ++*m_gen; auto cur = m_gen; QStringList files; for (auto &i : m_all) files << i.path; QPointer<PhotoModel> self(this);
    m_pool.start([=] {
        std::vector<Item> batch;
        auto flush = [&](bool last) { auto b = batch; batch.clear(); if (self) QMetaObject::invokeMethod(self.data(), [=] {
            if (*self->m_gen != gen) return; QHash<QString, int> at; for (int i = 0; i < self->total(); i++) at[self->m_all[i].path] = i;
            for (auto &n : b) { auto k = at.find(n.path); if (k == at.end()) continue; Item &t = self->m_all[*k]; t.camera = n.camera; t.time = n.time; t.rating = n.rating; t.key = n.key; self->touch(*k, {}); if (!n.camera.isEmpty() && !self->m_cameras.contains(n.camera)) { self->m_cameras << n.camera; self->m_cameras.sort(); emit self->camerasChanged(); } }
            if (last && (self->m_sort || self->m_min || !self->m_camera.isEmpty())) self->rebuild(); }, Qt::QueuedConnection); };
        for (auto &f : files) { if (*cur != gen) return; Item i; i.path = f; const auto m = RawLoader::meta(f); i.camera = m.camera; i.time = m.time; const auto s = Sidecar::load(f); i.rating = s.rating(); i.key = s.developKey(); batch.push_back(i); if (batch.size() >= 24) flush(false); }
        flush(true);
    });
}
void PhotoModel::rebuild() {
    beginResetModel(); m_view.clear();
    for (int i = 0; i < total(); i++) { auto &t = m_all[i]; if (t.rating >= m_min && (m_camera.isEmpty() || t.camera == m_camera)) m_view.push_back(i); else t.sel = false; } // ukryte zdjęcia nie mogą zostać zaznaczone
    if (m_sort == 1) std::stable_sort(m_view.begin(), m_view.end(), [this](int a, int b) { return m_all[a].time < m_all[b].time; });
    if (m_sort == 2) std::stable_sort(m_view.begin(), m_view.end(), [this](int a, int b) { return m_all[a].rating > m_all[b].rating; });
    endResetModel(); emit viewChanged(); emit selectionChanged();
}
int PhotoModel::rowOf(const QString &p) const { for (int r = 0; r < rowsShown(); r++) if (m_all[m_view[r]].path == p) return r; return -1; }
int PhotoModel::selected() const { return int(std::count_if(m_all.begin(), m_all.end(), [](auto &i) { return i.sel; })); }
void PhotoModel::touch(int a, const QList<int> &roles) { for (int r = 0; r < rowsShown(); r++) if (m_view[r] == a) { emit dataChanged(index(r), index(r), roles); return; } }
void PhotoModel::click(int row, int mod) {
    if (row < 0 || row >= rowsShown()) return; Item &t = m_all[m_view[row]]; const int a = rowOf(m_anchor);
    if ((mod & Qt::ShiftModifier) && a >= 0) { for (int r = 0; r < rowsShown(); r++) m_all[m_view[r]].sel = r >= std::min(a, row) && r <= std::max(a, row); }
    else if (mod & Qt::ControlModifier) { if (!t.sel || selected() > 1) t.sel = !t.sel; m_anchor = t.path; }
    else { for (auto &i : m_all) i.sel = false; t.sel = true; m_anchor = t.path; }
    m_current = t.path; emit dataChanged(index(0), index(rowsShown() - 1), {Selected}); emit selectionChanged();
}
void PhotoModel::pick(int row, int mod) {
    if (row < 0 || row >= rowsShown()) return; Item &t = m_all[m_view[row]]; const int c = currentRow();
    if ((mod & Qt::ShiftModifier) && c >= 0) { for (int r = 0; r < rowsShown(); r++) m_all[m_view[r]].sel = r >= std::min(c, row) && r <= std::max(c, row); }
    else if ((mod & Qt::ControlModifier) && c >= 0) { if (row != c) t.sel = !t.sel; m_all[m_view[c]].sel = true; }
    else if (t.sel && selected() > 1) m_current = m_anchor = t.path; // przejście między zaznaczonymi nie gubi zaznaczenia
    else { click(row, 0); return; }
    emit dataChanged(index(0), index(rowsShown() - 1), {Selected}); emit selectionChanged();
}
QStringList PhotoModel::selectedPaths() const { QStringList o; for (int i : m_view) if (m_all[i].sel) o << m_all[i].path; return o; }
QStringList PhotoModel::visiblePaths() const { QStringList o; for (int i : m_view) o << m_all[i].path; return o; }
void PhotoModel::selectAll() { if (!rowsShown()) return; for (int i : m_view) m_all[i].sel = true; emit dataChanged(index(0), index(rowsShown() - 1), {Selected}); emit selectionChanged(); }
int PhotoModel::step(int d, bool extend) { if (!rowsShown()) return -1; const int c = currentRow(), r = c < 0 ? 0 : std::clamp(c + d, 0, rowsShown() - 1); click(r, extend ? Qt::ShiftModifier : 0); return r; }
void PhotoModel::setRating(int a, int n) { Item &t = m_all[a]; bool ok; Sidecar::update(t.path, [n](Sidecar &s) { s.setRating(n); }, &ok); if (!ok) { emit message(QStringLiteral("Nie można zapisać oceny obok zdjęcia")); return; } t.rating = n; touch(a, {Rating}); }
void PhotoModel::rate(int n) { for (int i = 0; i < total(); i++) if (m_all[i].sel) setRating(i, n); }
void PhotoModel::rateRow(int r, int n) { if (r >= 0 && r < rowsShown()) setRating(m_view[r], m_all[m_view[r]].rating == n ? 0 : n); }
void PhotoModel::refresh(const QString &p) { for (int i = 0; i < total(); i++) if (m_all[i].path == p) { m_all[i].key = Sidecar::load(p).developKey(); touch(i, {Edited, Thumb}); return; } }

FolderModel::FolderModel(QObject *p) : QAbstractListModel(p) {
    const QString pic = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation); if (QFileInfo(pic).isDir()) m_rows.push_back({QStringLiteral("Obrazy"), pic, 0, false});
    for (auto &d : QDir::drives()) { const QString path = d.absoluteFilePath(); QString n = QDir::toNativeSeparators(path);
#ifdef Q_OS_WIN
        const QStorageInfo s(path); if (!s.isReady()) continue; n = n.left(2) + (s.name().isEmpty() ? QString() : u' ' + s.name());
#endif
        m_rows.push_back({n, path, 0, false}); }
}
QVariant FolderModel::data(const QModelIndex &i, int role) const { if (!i.isValid() || i.row() >= int(m_rows.size())) return {}; auto &r = m_rows[i.row()]; switch (role) { case Name: return r.name; case Path: return r.path; case Depth: return r.depth; case Expanded: return r.open; } return {}; }
void FolderModel::toggle(int row) {
    if (row < 0 || row >= int(m_rows.size())) return; const int depth = m_rows[row].depth;
    if (m_rows[row].open) { int e = row + 1; while (e < int(m_rows.size()) && m_rows[e].depth > depth) e++; if (e > row + 1) { beginRemoveRows({}, row + 1, e - 1); m_rows.erase(m_rows.begin() + row + 1, m_rows.begin() + e); endRemoveRows(); } m_rows[row].open = false; }
    else { std::vector<Row> n; for (auto &d : QDir(m_rows[row].path).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) n.push_back({d.fileName(), d.absoluteFilePath(), depth + 1, false});
        std::sort(n.begin(), n.end(), [](auto &a, auto &b) { return collator().compare(a.name, b.name) < 0; });
        if (!n.empty()) { beginInsertRows({}, row + 1, row + int(n.size())); m_rows.insert(m_rows.begin() + row + 1, n.begin(), n.end()); endInsertRows(); } m_rows[row].open = true; }
    emit dataChanged(index(row), index(row), {Expanded});
}
int FolderModel::reveal(const QString &path) {
#ifdef Q_OS_WIN
    constexpr auto CS = Qt::CaseInsensitive;
#else
    constexpr auto CS = Qt::CaseSensitive;
#endif
    for (int guard = 0; guard < 64; guard++) { int best = -1; // najgłębszy widoczny przodek
        for (int i = 0; i < int(m_rows.size()); i++) { const QString &p = m_rows[i].path; if (p.compare(path, CS) == 0) return i; const QString pre = p.endsWith('/') ? p : p + u'/'; if (path.startsWith(pre, CS) && (best < 0 || p.size() > m_rows[best].path.size())) best = i; }
        if (best < 0 || m_rows[best].open) return -1; toggle(best); }
    return -1;
}
