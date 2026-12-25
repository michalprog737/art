#include "Document.h"
#include "Sidecar.h"
#include "Thumbs.h"
#include <QBuffer>
#include <QColor>
#include <QFileInfo>
#include <QPointer>
#include <QUuid>
// ——— lista warstw ———
LayerModel::LayerModel(Document *d) : QAbstractListModel(d), d(d) {}
int LayerModel::rowCount(const QModelIndex &p) const { return p.isValid() ? 0 : int(d->m_ed.layers.size()); }
QVariant LayerModel::data(const QModelIndex &i, int role) const {
    const int k = i.isValid() ? d->fromRow(i.row()) : -1; if (k < 0) return {}; const Layer &l = d->m_ed.layers[k];
    switch (role) { case Id: return l.id; case Name: return l.name; case Type: return int(l.type); case On: return l.on; case Opacity: return l.op;
    case MaskThumb: { if (!l.mask) return QString(); if (m_thumbs.size() > 200) m_thumbs.clear(); QString &u = m_thumbs[l.mask->uid]; if (u.isEmpty()) { QByteArray b; QBuffer f(&b); f.open(QIODevice::WriteOnly); l.mask->thumb(64).save(&f, "PNG"); u = QStringLiteral("data:image/png;base64,") + QString::fromLatin1(b.toBase64()); } return u; } }
    return {};
}
// ——— dokument ———
Document::Document(QObject *p) : QObject(p), m_layers(new LayerModel(this)) {
    m_pool.setMaxThreadCount(1); // jedno zdjęcie naraz: pełne a7R II to ok. 1 GB w szczycie
    m_io.setMaxThreadCount(1);   // zapisy zawsze w kolejności
    m_ht.setSingleShot(true); m_ht.setInterval(40); connect(&m_ht, &QTimer::timeout, this, &Document::updateHistogram);
    m_tt.setSingleShot(true); m_tt.setInterval(500); connect(&m_tt, &QTimer::timeout, this, &Document::updateThumb);
}
Document::~Document() { endStroke(); if (m_tt.isActive()) updateThumb(); ++*m_want; m_pool.waitForDone(); m_io.waitForDone(); }
void Document::jobs(int d) { m_jobs += d; emit busyChanged(); }
void Document::open(const QUrl &url) {
    endStroke(); if (m_tt.isActive()) { m_tt.stop(); updateThumb(); }
    m_io.waitForDone(); // to samo zdjęcie mogło być właśnie zapisywane
    m_path = url.isLocalFile() ? url.toLocalFile() : url.toString(); m_name = QFileInfo(m_path).fileName();
    m_img.reset(); m_preview = {}; m_hist.clear(); m_pos = -1; m_histo.clear(); m_label.clear(); setEdit({}); m_layers->m_thumbs.clear();
    const int gen = m_gen = ++*m_want; const QString path = m_path; auto want = m_want; QPointer<Document> self(this);
    emit imageChanged(); emit paramsChanged(); emit histogramChanged(); emit historyChanged(); jobs(1);
    m_pool.start([=] {
        auto post = [&](auto fn) { if (self) QMetaObject::invokeMethod(self.data(), fn, Qt::QueuedConnection); };
        if (*want == gen) { QImage im = RawLoader::embeddedPreview(path); post([=] { if (self->m_gen == gen && !self->m_img && !im.isNull()) { self->m_preview = im; emit self->imageChanged(); } }); }
        for (bool half : {true, false}) {
            if (*want != gen) break;
            QString err; RawPtr r = RawLoader::load(path, half, &err);
            post([=] { if (self->m_gen == gen) self->loaded(r, err); });
            if (!r) break;
        }
        post([=] { self->jobs(-1); });
    });
}
void Document::loaded(RawPtr img, const QString &err) {
    if (!img) { emit message(QStringLiteral("Nie można otworzyć %1: %2").arg(m_name, err)); return; }
    const bool first = !m_img; m_img = img; m_dbc = {}; m_preview = {};
    if (first) { m_def = Develop::defaults(img->color); Edit e = Sidecar::load(m_path).edit(m_path, m_def); const QSize s = Mask::sizeFor(img->full); for (auto *m : e.masks()) if (QSize((*m)->w, (*m)->h) != s) *m = (*m)->resized(s);
        setEdit(e); m_hist = {{m_ed, QStringLiteral("Otwarcie")}}; m_pos = 0; emit historyChanged(); }
    rebuildDb(); emit imageChanged(); changed();
}
// Podmienia cały stan i pilnuje, żeby lista i wybrana warstwa do niego pasowały.
void Document::setEdit(const Edit &e) {
    const bool same = e.layers.size() == m_ed.layers.size() && std::equal(e.layers.begin(), e.layers.end(), m_ed.layers.begin(), [](auto &a, auto &b) { return a.id == b.id; });
    if (same) { m_ed = e; if (!e.layers.empty()) emit m_layers->dataChanged(m_layers->index(0), m_layers->index(int(e.layers.size()) - 1)); }
    else { m_layers->beginResetModel(); m_ed = e; m_layers->endResetModel(); }
    rebuildDb();
    if (indexOf(m_active) < 0) { m_active = m_ed.layers.empty() ? QString() : m_ed.layers.back().id; emit activeChanged(); }
}
void Document::rebuildDb() { m_dbs = m_img && m_ed.db.painted() ? std::make_shared<const DbStack>(DbStack::build(m_ed.db, *m_img, &m_dbc)) : nullptr; }
void Document::changed() { ++m_rev; emit paramsChanged(); if (!m_ht.isActive()) m_ht.start(); }
void Document::touchLayer() { const int r = activeRow(); if (r >= 0) emit m_layers->dataChanged(m_layers->index(r), m_layers->index(r)); }
void Document::setActiveLayer(const QString &id) { if (id == m_active || indexOf(id) < 0) return; endStroke(); m_active = id; emit activeChanged(); changed(); }
double *Document::slot(const QString &n) {
    if (n.startsWith(u"D.")) return m_ed.db.field(n);
    if (!n.startsWith(u"L.")) return m_ed.dev.field(n);
    Layer *l = layer(); if (!l) return nullptr; if (n == u"L.op") return &l->op;
    bool ok; const int i = QStringView(n).mid(2).toInt(&ok); return ok && i >= 0 && i < Layer::VALUES ? &l->v[i] : nullptr;
}
double Document::param(const QString &n) const { auto *f = const_cast<Document *>(this)->slot(n); return f ? *f : 0; }
double Document::defaultParam(const QString &n) const {
    if (n.startsWith(u"L.")) { auto *l = layer(); return n == u"L.op" ? 100 : l ? Layer::defaultValue(l->type, QStringView(n).mid(2).toInt()) : 0; }
    if (n.startsWith(u"D.")) { DodgeBurn d; auto *f = d.field(n); return f ? *f : 0; }
    Develop d = m_def; auto *f = d.field(n); return f ? *f : 0;
}
static QString labelFor(const QString &n) {
    static const QHash<QString, QString> m{{"temp", "Temperatura"}, {"tint", "Tinta"}, {"exposure", "Ekspozycja"}, {"contrast", "Kontrast"}, {"highlights", QStringLiteral("Światła")}, {"shadows", "Cienie"}, {"whites", "Biele"}, {"blacks", "Czernie"}, {"vibrance", QStringLiteral("Jaskrawość")}, {"saturation", "Nasycenie"}, {"L.op", "Krycie"}, {"D.0", QStringLiteral("Siła: makro rozjaśnianie")}, {"D.1", QStringLiteral("Siła: makro przyciemnianie")}, {"D.2", QStringLiteral("Siła: mikro rozjaśnianie")}, {"D.3", QStringLiteral("Siła: mikro przyciemnianie")}, {"D.split", "Granica makro/mikro"}, {"D.protect", QStringLiteral("Ochrona bryły")}};
    return m.value(n);
}
void Document::setParam(const QString &n, double v) {
    auto *f = slot(n); if (!f || !m_img || !std::isfinite(v)) return;
    if (n.startsWith(u"D.")) { auto r = DodgeBurn::range(n); v = std::clamp(v, r.first, r.second); } else if (n == u"L.op") v = std::clamp(v, 0., 100.); else if (n.startsWith(u"L.")) { auto r = Layer::range(layer()->type, QStringView(n).mid(2).toInt()); v = std::clamp(v, r.first, r.second); } else v = limitedParam(n, v);
    if (*f == v) return; *f = v; m_label = labelFor(n); if (n == u"L.op") m_label += u": " + layerName(); else if (m_label.isEmpty()) m_label = layerName(); if (n == u"L.op") touchLayer(); if (n.startsWith(u"D.")) rebuildDb(); changed();
}
void Document::commit(const QString &label) {
    if (!m_img || m_pos < 0 || m_hist[m_pos].e == m_ed) return;
    m_hist.resize(m_pos + 1); m_hist.push_back({m_ed, !label.isEmpty() ? label : m_label.isEmpty() ? QStringLiteral("Zmiana") : m_label}); m_label.clear(); if (m_hist.size() > 200) m_hist.erase(m_hist.begin());
    m_pos = int(m_hist.size()) - 1; saveSidecar(); emit paramsChanged(); emit historyChanged();
}
void Document::reset() { if (!m_img) return; m_ed.dev = m_def; changed(); commit(QStringLiteral("Zerowanie wywołania")); }
void Document::jump(int n) { if (stroking() || n < 0 || n >= int(m_hist.size()) || n == m_pos) return; m_pos = n; m_label.clear(); setEdit(m_hist[n].e); saveSidecar(); changed(); emit historyChanged(); }
// ——— warstwy ———
void Document::addLayer(int type) {
    if (!m_img || type < 0 || type >= Layer::typeNames().size()) return; if (int(m_ed.layers.size()) >= LayerStack::MAX) { emit message(QStringLiteral("Można dodać najwyżej %1 warstwy").arg(LayerStack::MAX)); return; }
    Edit e = m_ed; Layer l = Layer::make(Layer::Type(type)); const QString b = l.name; auto used = [&](const QString &n) { return std::any_of(e.layers.begin(), e.layers.end(), [&](auto &x) { return x.name == n; }); }; for (int i = 2; used(l.name); i++) l.name = b + u' ' + QString::number(i);
    if (l.type == Layer::Fill) l.mask = std::make_shared<Mask>(Mask::sizeFor(m_img->full), 0); // kolor nakłada się pędzlem
    const int at = indexOf(m_active); e.layers.insert(at < 0 ? e.layers.end() : e.layers.begin() + at + 1, l); m_active = l.id; setEdit(e); emit activeChanged(); changed(); commit(QStringLiteral("Nowa warstwa: ") + l.name);
}
void Document::removeLayer() { const int i = indexOf(m_active); if (i < 0) return; endStroke(); Edit e = m_ed; const QString n = e.layers[i].name; e.layers.erase(e.layers.begin() + i); m_active = e.layers.empty() ? QString() : e.layers[std::max(0, i - 1)].id; setEdit(e); emit activeChanged(); changed(); commit(QStringLiteral("Usunięcie: ") + n); }
void Document::duplicateLayer() { const int i = indexOf(m_active); if (i < 0 || int(m_ed.layers.size()) >= LayerStack::MAX) return; Edit e = m_ed; Layer l = e.layers[i]; l.id = QUuid::createUuid().toString(QUuid::Id128).left(12); l.name += QStringLiteral(" kopia"); e.layers.insert(e.layers.begin() + i + 1, l); m_active = l.id; setEdit(e); emit activeChanged(); changed(); commit(QStringLiteral("Kopia warstwy")); }
void Document::moveLayer(int a, int b) {
    const int i = fromRow(a), j = fromRow(b); if (i < 0 || j < 0 || i == j) return;
    m_layers->beginMoveRows({}, a, a, {}, b > a ? b + 1 : b); Layer l = m_ed.layers[i]; m_ed.layers.erase(m_ed.layers.begin() + i); m_ed.layers.insert(m_ed.layers.begin() + j, l); m_layers->endMoveRows(); m_label = QStringLiteral("Kolejność warstw"); changed();
}
void Document::toggleLayer(int r) { const int i = fromRow(r); if (i < 0) return; auto &l = m_ed.layers[i]; l.on = !l.on; emit m_layers->dataChanged(m_layers->index(r), m_layers->index(r)); changed(); commit((l.on ? QStringLiteral("Włączenie: ") : QStringLiteral("Wyłączenie: ")) + l.name); }
void Document::renameLayer(int r, const QString &n) { const int i = fromRow(r); const QString s = n.trimmed().left(80); if (i < 0 || s.isEmpty() || s == m_ed.layers[i].name) return; m_ed.layers[i].name = s; emit m_layers->dataChanged(m_layers->index(r), m_layers->index(r)); changed(); commit(QStringLiteral("Zmiana nazwy")); }
void Document::setLayerMode(int m) { auto *l = layer(); if (!l || m < 0 || m >= Layer::modeNames().size() || l->mode == m) return; l->mode = m; changed(); commit(QStringLiteral("Tryb: ") + Layer::modeNames()[m]); }
void Document::setLayerColor(const QColor &c) { auto *l = layer(); if (!l || l->type != Layer::Fill) return; l->v[0] = c.redF(); l->v[1] = c.greenF(); l->v[2] = c.blueF(); changed(); commit(QStringLiteral("Kolor: ") + l->name); }
QColor Document::layerColor() const { auto *l = layer(); return l && l->type == Layer::Fill ? QColor::fromRgbF(float(l->v[0]), float(l->v[1]), float(l->v[2])) : QColor(); }
std::pair<Layer::Curve *, bool> Document::curveSlot(int c) { if (c >= 10 && c < 14) return {&m_ed.db.curve[c - 10], false}; auto *l = layer(); return {l && l->type == Layer::Curves && c >= 0 && c < 4 ? &l->curve[c] : nullptr, true}; }
QVariantList Document::curve(int c) const { QVariantList o; if (auto *k = const_cast<Document *>(this)->curveSlot(c).first) for (auto &p : *k) o << p; return o; }
void Document::setCurve(int c, const QVariantList &pts) {
    auto [k, mine] = curveSlot(c); if (!k) return; Layer::Curve q;
    for (auto &v : pts) { const QPointF p = v.toPointF(), n(std::clamp(p.x(), 0., 1.), std::clamp(p.y(), 0., 1.)); if (q.empty() || n.x() > q.back().x()) q.push_back(n); }
    if (q.size() < 2 || q.size() > 32 || q == *k) return; *k = q; m_label = mine ? layerName() : QStringLiteral("Krzywa dodge & burn"); if (!mine) rebuildDb(); changed();
}
QVariantList Document::curveLine(int c, int n) const { QVariantList o; if (auto *k = const_cast<Document *>(this)->curveSlot(c).first) for (int i = 0; i < n; i++) o << curveAt(*k, i / float(n - 1)); return o; }
// ——— dodge & burn ———
void Document::setDbOn(int l, bool on) { auto &v = m_ed.db.on[l == 1]; if (!m_img || v == on) return; v = on; rebuildDb(); changed(); commit((on ? QStringLiteral("Włączenie: ") : QStringLiteral("Wyłączenie: ")) + (l == 1 ? QStringLiteral("mikro") : QStringLiteral("makro"))); }
void Document::clearDb(int l) { if (!m_img || stroking()) return; const int i = l == 1 ? 2 : 0; if (!m_ed.db.mask[i] && !m_ed.db.mask[i + 1]) return; m_ed.db.mask[i].reset(); m_ed.db.mask[i + 1].reset(); rebuildDb(); changed(); commit(l == 1 ? QStringLiteral("Wyczyszczenie: mikro") : QStringLiteral("Wyczyszczenie: makro")); }
void Document::resetDbCurve(int i) { if (!m_img || i < 0 || i > 3) return; m_ed.db.curve[i] = DodgeBurn::defaultCurve(i); rebuildDb(); changed(); commit(QStringLiteral("Zerowanie krzywej")); }
// ——— maski ———
void Document::setMask(MaskPtr m, const QString &label) { auto *l = layer(); if (!l) return; l->mask = m; touchLayer(); changed(); if (!label.isEmpty()) commit(label); }
void Document::fillMask(bool white) { if (!layer() || !m_img || stroking()) return; setMask(white ? nullptr : std::make_shared<Mask>(Mask::sizeFor(m_img->full), 0), white ? QStringLiteral("Biała maska") : QStringLiteral("Czarna maska")); }
void Document::invertMask() { auto *l = layer(); if (!l || !m_img || stroking()) return; setMask(l->mask ? l->mask->inverted() : std::make_shared<Mask>(Mask::sizeFor(m_img->full), 0), QStringLiteral("Odwrócenie maski")); }
bool Document::beginStroke(QPointF uv, BrushSet b, double pr, int target) {
    if (!m_img || stroking() || target > 5) return false; std::vector<int> to;
    if (target < 0) {
        auto *l = layer(); if (!l) { emit message(QStringLiteral("Najpierw dodaj warstwę, której maskę chcesz malować")); return false; } if (!l->on) { emit message(QStringLiteral("Warstwa „%1” jest wyłączona").arg(l->name)); return false; }
        to = {-1}; m_strokeLabel = QStringLiteral("Pędzel: ") + l->name;
    } else {
        const int lev = target / 3, tool = target % 3; const QString n = lev ? QStringLiteral("mikro") : QStringLiteral("makro"); if (!m_ed.db.on[lev]) { emit message(QStringLiteral("Poziom %1 jest wyłączony").arg(n)); return false; }
        b.hide = tool == 2; if (tool < 2) to = {lev * 2 + tool}; else for (int i : {lev * 2, lev * 2 + 1}) if (m_ed.db.mask[i]) to.push_back(i); // gumka czyści tylko bieżący poziom
        if (to.empty()) return false; m_strokeLabel = (tool == 2 ? QStringLiteral("Gumka: ") : tool ? QStringLiteral("Burn: ") : QStringLiteral("Dodge: ")) + n;
    }
    for (int t : to) { MaskPtr *m = maskAt(t); // warstwa bez maski: odsłanianie zaczyna od czarnej, zasłanianie od białej, więc każde pociągnięcie od razu coś zmienia
        MaskPtr k = *m ? *m : std::make_shared<Mask>(Mask::sizeFor(m_img->full), t < 0 && b.hide ? 65535 : 0); BrushSet c = b; c.radius *= double(k->w) / m_img->full.width(); m_strokes.push_back({t, std::make_unique<Stroke>(k, c)}); }
    strokeTo(uv, pr); return true;
}
void Document::strokeTo(QPointF uv, double pr) { bool db = false; for (auto &a : m_strokes) { MaskPtr *m = maskAt(a.target); if (!m) continue; const auto k = a.s->mask(); a.s->to({uv.x() * k->w, uv.y() * k->h}, pr); *m = a.s->mask(); db |= a.target >= 0; } if (m_strokes.empty()) return; if (db) rebuildDb(); changed(); }
void Document::endStroke() { if (m_strokes.empty()) return; m_strokes.clear(); touchLayer(); commit(m_strokeLabel); }
// Ustawienia leżą obok zdjęcia (DSC1.ARW.lico, maski w DSC1.ARW.lico-maski); oryginał otwieramy wyłącznie do odczytu.
void Document::saveSidecar() {
    const int n = ++*m_save; auto cur = m_save; Edit e = m_ed; const Develop def = m_def; const QString p = m_path; QPointer<Document> self(this);
    m_io.start([=] {
        if (*cur != n) return; // czeka już nowszy zapis
        std::vector<MaskPtr> m; for (auto *x : Edit(e).masks()) m.push_back(*x);
        bool ok = !m.empty() ? Mask::save(p, m) : true, k = false; Sidecar::update(p, [&](Sidecar &s) { s.setEdit(e, def); }, &k); if (m.empty() && k) Mask::save(p, m); // plik masek usuwamy dopiero, gdy nic go nie używa
        if (!(ok && k) && self) QMetaObject::invokeMethod(self.data(), [=] { emit self->message(QStringLiteral("Nie można zapisać ustawień obok zdjęcia")); }, Qt::QueuedConnection);
    });
    m_tt.start();
}
void Document::updateThumb() { if (!m_img) return; m_io.waitForDone(); if (m_ed != Edit(m_def)) Thumbs::put(m_path, Thumbs::render(*m_img, m_ed)); emit saved(m_path); }
void Document::updateHistogram() {
    m_histo.clear(); if (m_img) {
        const QImage im = Output::render(*m_img, m_ed, 320, m_dbs.get()); std::array<std::array<int, 64>, 3> h{};
        for (int y = 0; y < im.height(); y++) { auto *s = reinterpret_cast<const uint16_t *>(im.constScanLine(y)); for (int x = 0; x < im.width(); x++) for (int c = 0; c < 3; c++) h[c][s[x * 4 + c] >> 10]++; }
        int mx = 1; for (auto &c : h) for (int i = 1; i < 63; i++) mx = std::max(mx, c[i]);
        for (auto &c : h) { QVariantList l; for (int v : c) l << std::pow(std::min(1.0, double(v) / mx), 0.6); m_histo << QVariant(l); }
    }
    emit histogramChanged();
}
QUrl Document::exportName(const QString &ext) const { QFileInfo f(m_path); return QUrl::fromLocalFile(f.path() + u'/' + f.completeBaseName() + u'.' + ext); }
void Document::exportTo(const QUrl &url, int side, int space, int q) {
    if (!fullLoaded()) { emit message(QStringLiteral("Poczekaj na wczytanie pełnej rozdzielczości")); return; }
    Output::Options o{url.toLocalFile(), side, Output::Space(std::clamp(space, 0, 2)), std::clamp(q, 1, 100)};
    if (QFileInfo(o.path) == QFileInfo(m_path)) { emit message(QStringLiteral("Wybierz inną nazwę: nie nadpisuję oryginału")); return; }
    auto img = m_img; auto ed = m_ed; QPointer<Document> self(this); jobs(1);
    m_pool.start([=] { const QString e = Output::save(*img, ed, o); if (self) QMetaObject::invokeMethod(self.data(), [=] { self->jobs(-1); emit self->message(e.isEmpty() ? QStringLiteral("Zapisano %1").arg(QFileInfo(o.path).fileName()) : e); }, Qt::QueuedConnection); });
}
