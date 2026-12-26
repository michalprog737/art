#include "Document.h"
#include "Sidecar.h"
#include "Thumbs.h"
#include <QBuffer>
#include <QClipboard>
#include <QColor>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMimeData>
#include <QPointer>
#include <QUuid>
// ——— lista warstw ———
LayerModel::LayerModel(Document *d) : QAbstractListModel(d), d(d) {}
int LayerModel::rowCount(const QModelIndex &p) const { return p.isValid() ? 0 : int(d->m_ed.layers.size()); }
QVariant LayerModel::data(const QModelIndex &i, int role) const {
    const int k = i.isValid() ? d->fromRow(i.row()) : -1; if (k < 0) return {}; const Layer &l = d->m_ed.layers[k];
    switch (role) { case Id: return l.id; case Name: return l.name; case Type: return int(l.type); case On: return l.on; case Opacity: return l.op;
    case MaskThumb: { // brak maski = biała, więc miniatura jest zawsze
        if (m_thumbs.size() > 200) m_thumbs.clear(); const QSize z = l.mask ? QSize() : (l.type == Layer::Image && l.pic && l.linked() ? QSize(l.pic->w, l.pic->h) : d->m_img ? d->m_img->full : QSize(3, 2)).scaled(64, 64, Qt::KeepAspectRatio).expandedTo({4, 4});
        QString &u = m_thumbs[l.mask ? l.mask->uid : QStringLiteral("biała %1 %2").arg(z.width()).arg(z.height())]; if (u.isEmpty()) { QByteArray b; QBuffer f(&b); f.open(QIODevice::WriteOnly); QImage w(z, QImage::Format_Grayscale8); w.fill(255); (l.mask ? l.mask->thumb(64) : w).save(&f, "PNG"); u = QStringLiteral("data:image/png;base64,") + QString::fromLatin1(b.toBase64()); } return u; } }
    if (role == Clipped) return Layer::clipped(d->m_ed.layers, k);
    if (role == PicThumb) { if (!l.pic) return QString(); QString &u = m_thumbs[l.pic->uid]; if (u.isEmpty()) { QByteArray b; QBuffer f(&b); f.open(QIODevice::WriteOnly); l.pic->thumb(56).save(&f, "PNG"); u = QStringLiteral("data:image/png;base64,") + QString::fromLatin1(b.toBase64()); } return u; }
    return {};
}
// ——— dokument ———
Document::Document(QObject *p) : QObject(p), m_layers(new LayerModel(this)) {
    m_pool.setMaxThreadCount(1); // jedno zdjęcie naraz: pełne a7R II to ok. 1 GB w szczycie
    m_fsPool.setMaxThreadCount(1); m_pc.defer = true; m_io.setMaxThreadCount(1);   // zapisy zawsze w kolejności
    m_ht.setSingleShot(true); m_ht.setInterval(40); connect(&m_ht, &QTimer::timeout, this, &Document::updateHistogram);
    m_st.setSingleShot(true); m_st.setInterval(0); connect(&m_st, &QTimer::timeout, this, &Document::applySpot); // najwyżej raz na obieg zdarzeń
    m_tt.setSingleShot(true); m_tt.setInterval(500); connect(&m_tt, &QTimer::timeout, this, &Document::updateThumb);
}
Document::~Document() { endStroke(); if (m_tt.isActive()) updateThumb(); ++*m_want; m_pool.waitForDone(); m_fsPool.waitForDone(); m_io.waitForDone(); }
void Document::jobs(int d) { m_jobs += d; emit busyChanged(); }
void Document::open(const QUrl &url) {
    endStroke(); if (m_tt.isActive()) { m_tt.stop(); updateThumb(); }
    m_io.waitForDone(); // to samo zdjęcie mogło być właśnie zapisywane
    m_path = url.isLocalFile() ? url.toLocalFile() : url.toString(); m_name = QFileInfo(m_path).fileName();
    m_img.reset(); m_pc = {}; m_pc.defer = true; m_srcMode = 0; m_src = {}; emit sourceChanged(); m_preview = {}; m_hist.clear(); m_pos = -1; m_histo.clear(); m_label.clear(); setEdit({}); m_layers->m_thumbs.clear();
    const int gen = m_gen = ++*m_want; const QString path = m_path; auto want = m_want; QPointer<Document> self(this);
    emit imageChanged(); emit paramsChanged(); emit histogramChanged(); emit historyChanged(); jobs(1);
    m_pool.start([=] {
        auto post = [&](auto fn) { if (self) QMetaObject::invokeMethod(self.data(), fn, Qt::QueuedConnection); };
        if (*want == gen) { QImage im = RawLoader::embeddedPreview(path); post([=] { if (self->m_gen == gen && !self->m_img && !im.isNull()) { self->m_preview = im; emit self->imageChanged(); } }); }
        const auto pics = Picture::load(path); // dekodowanie grafiki poza wątkiem okna
        for (bool half : {true, false}) {
            if (*want != gen) break;
            QString err; RawPtr r = RawLoader::load(path, half, &err);
            post([=] { Q_UNUSED(pics); if (self->m_gen == gen) self->loaded(r, err); });
            if (!r) break;
        }
        post([=] { self->jobs(-1); });
    });
}
void Document::loaded(RawPtr img, const QString &err) {
    if (!img) { emit message(QStringLiteral("Nie można otworzyć %1: %2").arg(m_name, err)); return; }
    const bool first = !m_img; endStroke(); m_img = img; m_pc = {}; m_pc.defer = true; m_preview = {};
    if (first) { m_def = Develop::defaults(img->color); Edit e = Sidecar::load(m_path).edit(m_path, m_def); fitMasks(e, img->full);
        setEdit(e); m_hist = {{m_ed, QStringLiteral("Otwarcie")}}; m_pos = 0; emit historyChanged(); if (std::any_of(m_ed.layers.begin(), m_ed.layers.end(), [](auto &l) { return l.type == Layer::Image && !l.pic; })) emit message(QStringLiteral("Brakuje grafiki: obok zdjęcia nie ma pliku %1").arg(QFileInfo(Picture::pathFor(m_name)).fileName())); }
    rebuild(); emit imageChanged(); changed();
}
// Podmienia cały stan i pilnuje, żeby lista i wybrana warstwa do niego pasowały.
void Document::setEdit(const Edit &e) {
    const bool same = e.layers.size() == m_ed.layers.size() && std::equal(e.layers.begin(), e.layers.end(), m_ed.layers.begin(), [](auto &a, auto &b) { return a.id == b.id; });
    if (same) { m_ed = e; if (!e.layers.empty()) emit m_layers->dataChanged(m_layers->index(0), m_layers->index(int(e.layers.size()) - 1)); }
    else { m_layers->beginResetModel(); m_ed = e; m_layers->endResetModel(); }
    rebuild();
    if (indexOf(m_active) < 0) { m_active = m_ed.layers.empty() ? QString() : m_ed.layers.back().id; emit activeChanged(); }
}
void Document::rebuild() { m_prep = m_img ? Prepared::build(*m_img, m_ed, &m_pc) : Prepared(); if (m_pc.stale) startFs(); }
// Mapa tonu to ok. 0,2 s liczenia: robimy ją w tle, a do tego czasu pokazujemy poprzednią. Suwaki nie czekają.
void Document::startFs() {
    if (m_fsBusy || !m_img) return; m_fsBusy = true; m_pc.stale = false; auto img = m_img; auto rt = m_prep.rt; const double a = m_ed.rt.radius, b = m_ed.rt.smooth; QPointer<Document> self(this);
    m_fsPool.start([=] { auto m = std::make_shared<const FsMap>(FsMap::build(*img, rt.get(), a, b)); if (self) QMetaObject::invokeMethod(self.data(), [=] { self->m_fsBusy = false; if (self->m_img == img) { self->m_pc.setFs(m, rt, a, b); if (!self->m_live) self->rebuild(); } else self->rebuild(); self->changed(); }, Qt::QueuedConnection); });
}
void Document::changed() { ++m_rev; emit paramsChanged(); if (!m_ht.isActive()) m_ht.start(); }
void Document::touchLayer() { const int r = activeRow(); if (r >= 0) emit m_layers->dataChanged(m_layers->index(r), m_layers->index(r)); }
void Document::setActiveLayer(const QString &id) { if (id == m_active || indexOf(id) < 0) return; endStroke(); m_active = id; emit activeChanged(); changed(); }
double *Document::slot(const QString &n) {
    if (n.startsWith(u"D.")) return m_ed.db.field(n);
    if (n.startsWith(u"R.")) return m_ed.rt.field(n);
    if (!n.startsWith(u"L.")) return m_ed.dev.field(n);
    Layer *l = layer(); if (!l) return nullptr; if (n == u"L.op") return &l->op;
    bool ok; const int i = QStringView(n).mid(2).toInt(&ok); return ok && i >= 0 && i < Layer::VALUES ? &l->v[i] : nullptr;
}
double Document::param(const QString &n) const { auto *f = const_cast<Document *>(this)->slot(n); return f ? *f : 0; }
double Document::defaultParam(const QString &n) const {
    if (n.startsWith(u"L.")) { auto *l = layer(); return n == u"L.op" ? 100 : l ? Layer::defaultValue(l->type, QStringView(n).mid(2).toInt()) : 0; }
    if (n.startsWith(u"D.")) { DodgeBurn d; auto *f = d.field(n); return f ? *f : 0; }
    if (n.startsWith(u"R.")) { Retouch d; auto *f = d.field(n); return f ? *f : 0; }
    Develop d = m_def; auto *f = d.field(n); return f ? *f : 0;
}
static QString labelFor(const QString &n) {
    static const QHash<QString, QString> m{{"temp", "Temperatura"}, {"tint", "Tinta"}, {"exposure", "Ekspozycja"}, {"contrast", "Kontrast"}, {"highlights", QStringLiteral("Światła")}, {"shadows", "Cienie"}, {"whites", "Biele"}, {"blacks", "Czernie"}, {"vibrance", QStringLiteral("Jaskrawość")}, {"saturation", "Nasycenie"}, {"L.op", "Krycie"}, {"D.0", QStringLiteral("Siła: makro rozjaśnianie")}, {"D.1", QStringLiteral("Siła: makro przyciemnianie")}, {"D.2", QStringLiteral("Siła: mikro rozjaśnianie")}, {"D.3", QStringLiteral("Siła: mikro przyciemnianie")}, {"R.strength", QStringLiteral("Siła retuszu tonu")}, {"R.smooth", QStringLiteral("Wygładzenie tonu")}, {"R.radius", "Granica faktury"}, {"D.split", "Granica makro/mikro"}, {"D.protect", QStringLiteral("Ochrona bryły")}};
    return m.value(n);
}
void Document::setParam(const QString &n, double v) {
    auto *f = slot(n); if (!f || !m_img || !std::isfinite(v)) return;
    if (n.startsWith(u"D.")) { auto r = DodgeBurn::range(n); v = std::clamp(v, r.first, r.second); } else if (n.startsWith(u"R.")) { auto r = Retouch::range(n); v = std::clamp(v, r.first, r.second); } else if (n == u"L.op") v = std::clamp(v, 0., 100.); else if (n.startsWith(u"L.")) { auto r = Layer::range(layer()->type, QStringView(n).mid(2).toInt()); v = std::clamp(v, r.first, r.second); } else v = limitedParam(n, v);
    if (*f == v) return; *f = v; m_label = labelFor(n); if (n == u"L.op") m_label += u": " + layerName(); else if (m_label.isEmpty()) m_label = layerName(); if (n == u"L.op") touchLayer(); if (n.startsWith(u"D.") || n.startsWith(u"R.")) rebuild(); changed();
}
void Document::commit(const QString &label) { if (remember(label)) saveSidecar(); }
bool Document::remember(const QString &label) {
    if (!m_img || m_pos < 0 || m_hist[m_pos].e == m_ed) return false;
    m_hist.resize(m_pos + 1); m_hist.push_back({m_ed, !label.isEmpty() ? label : m_label.isEmpty() ? QStringLiteral("Zmiana") : m_label}); m_label.clear(); if (m_hist.size() > 200) m_hist.erase(m_hist.begin());
    m_pos = int(m_hist.size()) - 1; emit paramsChanged(); emit historyChanged(); return true;
}
void Document::fitMasks(Edit &e, QSize full) { const QSize s = Mask::sizeFor(full); for (auto &l : e.layers) if (l.mask && l.pic && l.linked() && QSize(l.mask->w, l.mask->h) != s) { const auto a = Layer::linkScale(*l.pic, s), b = Layer::linkScale(*l.pic, {l.mask->w, l.mask->h}); auto m = std::make_shared<Mask>(*l.mask->warped(s, QTransform::fromScale(b.x() / a.x(), b.y() / a.y()))); m->uid = l.mask->uid; l.mask = m; }
    for (auto *m : e.masks()) if (QSize((*m)->w, (*m)->h) != s) *m = (*m)->resized(s); }
void Document::applyPack(const Pack &p, const QString &label) {
    if (!m_img) return; endStroke(); Edit e = m_ed; if (!p.apply(e, Mask::sizeFor(m_img->full))) { emit message(QStringLiteral("Można dodać najwyżej %1 warstwy").arg(LayerStack::MAX)); return; }
    setEdit(e); changed(); commit(label);
}
void Document::reloadEdit(const QString &label) { if (!m_img) return; endStroke(); flush(); Edit e = Sidecar::load(m_path).edit(m_path, m_def); fitMasks(e, m_img->full); setEdit(e); changed(); remember(label); }
void Document::reset() { if (!m_img) return; m_ed.dev = m_def; changed(); commit(QStringLiteral("Zerowanie wywołania")); }
void Document::jump(int n) { if (stroking() || n < 0 || n >= int(m_hist.size()) || n == m_pos) return; m_pos = n; m_label.clear(); setEdit(m_hist[n].e); saveSidecar(); changed(); emit historyChanged(); }
// ——— warstwy ———
bool Document::roomForLayer() { if (int(m_ed.layers.size()) < LayerStack::MAX) return true; emit message(QStringLiteral("Można dodać najwyżej %1 warstwy").arg(LayerStack::MAX)); return false; }
QString Document::freeName(const QString &b) const { QString s = b; for (int i = 2; std::any_of(m_ed.layers.begin(), m_ed.layers.end(), [&](auto &x) { return x.name == s; }); i++) s = b + u' ' + QString::number(i); return s; }
void Document::addLayer(int type) {
    if (!m_img || type < 0 || type >= Layer::Image || !roomForLayer()) return;
    Edit e = m_ed; Layer l = Layer::make(Layer::Type(type)); l.name = freeName(l.name);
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
// ——— grafika ———
QStringList Document::pictureFilters() { QStringList p; for (auto &s : Picture::suffixes()) p << QStringLiteral("*.") + s; return {QStringLiteral("Obrazy (") + p.join(u' ') + u')', QStringLiteral("Wszystkie pliki (*)")}; }
bool Document::addPicture(PicturePtr p, const QString &name) {
    if (!m_img || !p || stroking() || !roomForLayer()) return false; const double L = std::max(m_img->full.width(), m_img->full.height()), k = std::min({1., double(m_img->full.width()) / p->w, double(m_img->full.height()) / p->h}); // w skali 1:1, a większa od zdjęcia dopasowana do niego
    Edit e = m_ed; Layer l = Layer::make(Layer::Image); l.name = freeName(name); l.pic = p; l.v[2] = std::max(p->w, p->h) * k / L * 100; int at = indexOf(m_active); while (at >= 0 && at + 1 < int(e.layers.size()) && Layer::clipped(e.layers, at + 1)) at++; // nie rozdzielamy grafiki od jej dopasowań
    e.layers.insert(at < 0 ? e.layers.end() : e.layers.begin() + at + 1, l); m_active = l.id; setEdit(e); emit activeChanged(); changed(); commit(QStringLiteral("Nowa warstwa: ") + l.name); emit pictureAdded(); return true;
}
void Document::readPicture(std::function<QByteArray()> bytes, const QString &name) {
    if (!m_img || !roomForLayer()) return; endStroke(); const int gen = m_gen; QPointer<Document> self(this); jobs(1);
    m_fsPool.start([=] { QString err; PicturePtr p; const QByteArray b = bytes(); if (b.size() > 300 << 20) err = QStringLiteral("plik jest za duży"); else p = Picture::decode(b, &err); if (self) QMetaObject::invokeMethod(self.data(), [=] { self->jobs(-1); if (self->m_gen != gen) return; if (!p) emit self->message(QStringLiteral("Nie można wstawić „%1”: %2").arg(name, err)); else self->addPicture(p, name); }, Qt::QueuedConnection); });
}
void Document::insertPicture(const QUrl &u) { if (!m_img) { emit message(QStringLiteral("Najpierw otwórz zdjęcie, na którym ma się znaleźć grafika")); return; } const QString f = u.toLocalFile(); readPicture([f] { QFile q(f); return q.open(QIODevice::ReadOnly) ? q.readAll() : QByteArray(); }, QFileInfo(f).completeBaseName().left(80)); }
void Document::pastePicture() {
    const auto *m = QGuiApplication::clipboard()->mimeData(); if (!m_img || !m) return; if (m->hasUrls()) for (auto &u : m->urls()) if (isPicture(u)) { insertPicture(u); return; }
    for (auto &f : m->formats()) if (f == u"image/png" || f.contains(u"\"PNG\"")) if (const QByteArray b = m->data(f); b.startsWith("\x89PNG")) { readPicture([b] { return b; }, QStringLiteral("Wklejona grafika")); return; } // przezroczystość przechodzi tylko tędy
    const QImage im = m->hasImage() ? qvariant_cast<QImage>(m->imageData()) : QImage(); if (im.isNull()) { emit message(QStringLiteral("W schowku nie ma obrazu")); return; }
    readPicture([im] { QByteArray b; QBuffer q(&b); q.open(QIODevice::WriteOnly); im.save(&q, "PNG", 80); return b; }, QStringLiteral("Wklejona grafika"));
}
void Document::addBlank() { if (m_img) addPicture(std::make_shared<Picture>(Mask::sizeFor(m_img->full)), QStringLiteral("Malowanie")); }
void Document::place(double x, double y, double size, double a) {
    auto *l = layer(); if (!l || l->type != Layer::Image || !std::isfinite(x + y + size + a)) return; a = std::remainder(a, 360.); const double v[] = {x, y, size, a}; bool any = false; for (int i = 0; i < 4; i++) { const auto r = Layer::range(Layer::Image, i); const double n = std::clamp(v[i], r.first, r.second); any |= n != l->v[i]; l->v[i] = n; }
    if (any) { m_label = QStringLiteral("Ustawienie: ") + l->name; changed(); }
}
void Document::fitPicture(bool cover) {
    auto *l = layer(); if (!m_img || !l || !l->pic) return; const double W = m_img->full.width(), H = m_img->full.height(), a = W / l->pic->w, b = H / l->pic->h, k = cover ? std::max(a, b) : std::min(a, b); place(.5, .5, std::max(l->pic->w, l->pic->h) * k / std::max(W, H) * 100, 0); commit();
}
void Document::flipPicture(bool vert) { auto *l = layer(); if (!l || l->type != Layer::Image) return; auto &v = l->v[vert ? 5 : 4]; v = v > .5 ? 0 : 1; changed(); commit(vert ? QStringLiteral("Odbicie w pionie") : QStringLiteral("Odbicie w poziomie")); }
QSizeF Document::picSize() const { auto *l = layer(); if (!l || !l->pic) return {}; const double k = l->v[2] / 100 / std::max(l->pic->w, l->pic->h); return {l->pic->w * k, l->pic->h * k}; }
void Document::setClip(bool on) { auto *l = layer(); if (!l || stroking() || clip() == on || (on && !canClip())) return; l->clip = on; emit m_layers->dataChanged(m_layers->index(0), m_layers->index(m_layers->rowCount() - 1)); changed(); commit(on ? QStringLiteral("Tylko na grafikę: ") + l->name : QStringLiteral("Na całe zdjęcie: ") + l->name); }
void Document::setMaskLinked(bool on) { auto *l = layer(); if (!m_img || !l || stroking() || l->type != Layer::Image || l->linked() == on) return; l->setLinked(on, m_img->full); touchLayer(); changed(); commit(on ? QStringLiteral("Maska związana z grafiką") : QStringLiteral("Maska związana ze zdjęciem")); }
void Document::pickColor(QPointF uv) {
    if (!m_img || uv.x() < 0 || uv.y() < 0 || uv.x() >= 1 || uv.y() >= 1) return; const QImage a = Output::render(*m_img, m_ed, 1600, &m_prep); const int x = int(uv.x() * a.width()), y = int(uv.y() * a.height()); setPaintColor(Output::toSrgb(a.copy(x, y, 1, 1)).pixelColor(0, 0));
}
std::pair<Layer::Curve *, bool> Document::curveSlot(int c) { if (c >= 10 && c < 14) return {&m_ed.db.curve[c - 10], false}; auto *l = layer(); return {l && l->type == Layer::Curves && c >= 0 && c < 4 ? &l->curve[c] : nullptr, true}; }
QVariantList Document::curve(int c) const { QVariantList o; if (auto *k = const_cast<Document *>(this)->curveSlot(c).first) for (auto &p : *k) o << p; return o; }
void Document::setCurve(int c, const QVariantList &pts) {
    auto [k, mine] = curveSlot(c); if (!k) return; Layer::Curve q;
    for (auto &v : pts) { const QPointF p = v.toPointF(), n(std::clamp(p.x(), 0., 1.), std::clamp(p.y(), 0., 1.)); if (q.empty() || n.x() > q.back().x()) q.push_back(n); }
    if (q.size() < 2 || q.size() > 32 || q == *k) return; *k = q; m_label = mine ? layerName() : QStringLiteral("Krzywa dodge & burn"); if (!mine) rebuild(); changed();
}
QVariantList Document::curveLine(int c, int n) const { QVariantList o; if (auto *k = const_cast<Document *>(this)->curveSlot(c).first) for (int i = 0; i < n; i++) o << curveAt(*k, i / float(n - 1)); return o; }
// ——— dodge & burn ———
void Document::setDbOn(int l, bool on) { auto &v = m_ed.db.on[l == 1]; if (!m_img || v == on) return; v = on; rebuild(); changed(); commit((on ? QStringLiteral("Włączenie: ") : QStringLiteral("Wyłączenie: ")) + (l == 1 ? QStringLiteral("mikro") : QStringLiteral("makro"))); }
void Document::clearDb(int l) { if (!m_img || stroking()) return; const int i = l == 1 ? 2 : 0; if (!m_ed.db.mask[i] && !m_ed.db.mask[i + 1]) return; m_ed.db.mask[i].reset(); m_ed.db.mask[i + 1].reset(); rebuild(); changed(); commit(l == 1 ? QStringLiteral("Wyczyszczenie: mikro") : QStringLiteral("Wyczyszczenie: makro")); }
void Document::resetDbCurve(int i) { if (!m_img || i < 0 || i > 3) return; m_ed.db.curve[i] = DodgeBurn::defaultCurve(i); rebuild(); changed(); commit(QStringLiteral("Zerowanie krzywej")); }
// ——— retusz ———
void Document::setRetouchOn(bool on) { if (!m_img || stroking() || m_ed.rt.on == on) return; m_ed.rt.on = on; rebuild(); changed(); commit(on ? QStringLiteral("Włączenie retuszu") : QStringLiteral("Wyłączenie retuszu")); }
void Document::clearRetouch() { if (!m_img || stroking() || !m_ed.rt.used()) return; m_ed.rt.spots.clear(); m_ed.rt.tone.reset(); rebuild(); changed(); commit(QStringLiteral("Wyczyszczenie retuszu")); }
std::shared_ptr<const FsMap> Document::fsForView() {
    if (!m_img) return nullptr; if (!m_live && !m_pc.fresh(m_prep.rt, m_ed.rt)) startFs(); return m_pc.fs;
}
QPointF Document::source() const { if (!healing() || !m_img) return m_src; return {m_live->off.x() / m_img->full.width(), m_live->off.y() / m_img->full.height()}; }
void Document::pickSource(QPointF uv) { if (!m_img || stroking() || uv.x() < 0 || uv.y() < 0 || uv.x() > 1 || uv.y() > 1) return; m_srcMode = 1; m_src = uv; emit sourceChanged(); }
void Document::clearSource() { m_srcMode = 0; m_src = {}; emit sourceChanged(); }
void Document::askSource() { if (!m_srcMode) emit message(QStringLiteral("Przytrzymaj Alt i kliknij miejsce, z którego pobrać skórę")); }
void Document::beginSpot(Spot::Type t, QPointF uv, const BrushSet &b, double pr) {
    const QSizeF F = m_img->full; auto s = std::make_shared<Spot>(); s->type = t; s->radius = b.radius; s->hardness = b.hardness; s->opacity = b.opacity; s->flow = b.flow; s->pressFlow = b.pressFlow; s->pressSize = b.pressSize; s->split = m_ed.rt.radius / 100 * std::max(F.width(), F.height());
    s->pts.push_back({Spot::round1(uv.x() * F.width()), Spot::round1(uv.y() * F.height()), std::round(pr * 100) / 100}); m_auto = t != Spot::Erase && !m_srcMode;
    if (m_auto) { if (!Heal::findSource(*m_img, m_prep.rt.get(), *s)) { emit message(QStringLiteral("Nie znalazłem podobnej skóry obok. Przytrzymaj Alt i wskaż źródło")); return; } }
    else if (t != Spot::Erase) { if (m_srcMode == 1) { m_src -= uv; m_srcMode = 2; } s->off = {std::round(m_src.x() * F.width()), std::round(m_src.y() * F.height())}; }
    m_before = m_prep.rt; m_live = s; m_ed.rt.spots.push_back(s); emit sourceChanged();
}
void Document::applySpot() { if (!m_live) return; m_dirty = false; m_ed.rt.spots.back() = std::make_shared<const Spot>(*m_live); m_prep.rt = Heal::apply(*m_img, m_before, *m_live); changed(); }
// ——— maski ———
void Document::setMask(MaskPtr m, const QString &label) { auto *l = layer(); if (!l) return; l->mask = m; touchLayer(); changed(); if (!label.isEmpty()) commit(label); }
void Document::fillMask(bool white) { if (!layer() || !m_img || stroking()) return; setMask(white ? nullptr : std::make_shared<Mask>(Mask::sizeFor(m_img->full), 0), white ? QStringLiteral("Biała maska") : QStringLiteral("Czarna maska")); }
void Document::invertMask() { auto *l = layer(); if (!l || !m_img || stroking()) return; setMask(l->mask ? l->mask->inverted() : std::make_shared<Mask>(Mask::sizeFor(m_img->full), 0), QStringLiteral("Odwrócenie maski")); }
bool Document::beginStroke(QPointF uv, BrushSet b, double pr, int target) {
    if (target == 20 || target == 21) {
        auto *l = layer(); if (!m_img || stroking() || !l || !l->pic) return false; if (!l->on) { emit message(QStringLiteral("Warstwa „%1” jest wyłączona").arg(l->name)); return false; }
        b.radius *= std::max(l->pic->w, l->pic->h) / (l->v[2] / 100 * std::max(m_img->full.width(), m_img->full.height())); m_strokeLabel = (target == 21 ? QStringLiteral("Zmazywanie: ") : QStringLiteral("Malowanie: ")) + l->name; m_paint = std::make_unique<PicStroke>(l->pic, b, workColor(m_color.redF(), m_color.greenF(), m_color.blueF()), target == 21); strokeTo(uv, pr); return true;
    }
    if (!m_img || stroking() || target > 14 || (target > 5 && target < 10)) return false; std::vector<int> to; int spot = -1;
    if (target < 0) {
        auto *l = layer(); if (!l) { emit message(QStringLiteral("Najpierw dodaj warstwę, której maskę chcesz malować")); return false; } if (!l->on) { emit message(QStringLiteral("Warstwa „%1” jest wyłączona").arg(l->name)); return false; }
        if (l->type == Layer::Image && !l->mask && !b.hide) { emit message(QStringLiteral("Grafika jest już cała odsłonięta. Wybierz „Zasłaniaj”, aby ukryć jej część")); return false; }
        to = {-1}; m_strokeLabel = QStringLiteral("Pędzel: ") + l->name;
    } else if (target >= 10) {
        static const QString L[] = {QStringLiteral("Korekta skóry"), QStringLiteral("Klonowanie"), QStringLiteral("Retusz tonu"), QStringLiteral("Retusz faktury"), QStringLiteral("Gumka: retusz")}; if (!m_ed.rt.on) { emit message(QStringLiteral("Retusz jest wyłączony")); return false; }
        if (target == 11 && !m_srcMode) { askSource(); return false; } b.hide = target == 14; if (target == 12 || (target == 14 && m_ed.rt.tone)) to = {12}; if (target != 12 && (target != 14 || !m_ed.rt.spots.empty())) spot = target == 10 ? Spot::Heal : target == 11 ? Spot::Clone : target == 13 ? Spot::Texture : Spot::Erase;
        if (to.empty() && spot < 0) return false; m_strokeLabel = L[target - 10]; if (spot >= 0) { beginSpot(Spot::Type(spot), uv, b, pr); if (!m_live) return false; m_dirty = true; m_st.start(); }
    } else {
        const int lev = target / 3, tool = target % 3; const QString n = lev ? QStringLiteral("mikro") : QStringLiteral("makro"); if (!m_ed.db.on[lev]) { emit message(QStringLiteral("Poziom %1 jest wyłączony").arg(n)); return false; }
        b.hide = tool == 2; if (tool < 2) to = {lev * 2 + tool}; else for (int i : {lev * 2, lev * 2 + 1}) if (m_ed.db.mask[i]) to.push_back(i); // gumka czyści tylko bieżący poziom
        if (to.empty()) return false; m_strokeLabel = (tool == 2 ? QStringLiteral("Gumka: ") : tool ? QStringLiteral("Burn: ") : QStringLiteral("Dodge: ")) + n;
    }
    for (int t : to) { MaskPtr *m = maskAt(t); // warstwa bez maski: odsłanianie zaczyna od czarnej, zasłanianie od białej, więc każde pociągnięcie od razu coś zmienia
        MaskPtr k = *m ? *m : std::make_shared<Mask>(Mask::sizeFor(m_img->full), t < 0 && b.hide ? 65535 : 0); BrushSet c = b; if (const Layer *l = layer(); t < 0 && l->linked() && l->pic) c.radius *= std::max(l->pic->w, l->pic->h) / (l->v[2] / 100 * std::max(m_img->full.width(), m_img->full.height())) * Layer::linkScale(*l->pic, {k->w, k->h}).x() * k->w; else c.radius *= double(k->w) / m_img->full.width(); m_strokes.push_back({t, std::make_unique<Stroke>(k, c)}); }
    strokeTo(uv, pr); return true;
}
void Document::strokeTo(QPointF uv, double pr) {
    if (m_live) { const std::array<double, 3> p{Spot::round1(uv.x() * m_img->full.width()), Spot::round1(uv.y() * m_img->full.height()), std::round(pr * 100) / 100}; auto &q = m_live->pts.back(); if (std::hypot(p[0] - q[0], p[1] - q[1]) >= std::max(1., m_live->radius * .05)) { m_live->pts.push_back(p); m_dirty = true; if (!m_st.isActive()) m_st.start(); } }
    if (m_paint) { if (auto *l = layer(); l && l->pic) { m_paint->to(l->toPicture(m_img->full).map(uv), pr); l->pic = m_paint->picture(); changed(); } return; }
    if (m_strokes.empty()) return; bool pre = false; for (auto &a : m_strokes) { MaskPtr *m = maskAt(a.target); if (!m) continue; const auto k = a.s->mask(); QPointF q = uv; if (const Layer *l = layer(); a.target < 0 && l && l->linked() && l->pic) { const auto z = Layer::linkScale(*l->pic, {k->w, k->h}); q = l->toPicture(m_img->full).map(uv); q = {q.x() * z.x(), q.y() * z.y()}; } a.s->to({q.x() * k->w, q.y() * k->h}, pr); *m = a.s->mask(); pre |= a.target >= 0; }
    if (pre && m_live) { m_prep.tone = m_ed.rt.tone; } else if (pre) rebuild(); changed();
}
void Document::endStroke() {
    if (!stroking()) return; m_st.stop();
    if (m_live) { // po puszczeniu znamy cały kształt, więc źródło dobieramy jeszcze raz
        if (m_auto && m_live->pts.size() > 1) { Spot s = *m_live; if (Heal::findSource(*m_img, m_before.get(), s) && s.off != m_live->off) { m_live->off = s.off; m_dirty = true; } }
        if (m_dirty) applySpot(); m_pc.shots.push_back({m_ed.rt.spots, m_prep.rt}); m_live.reset(); m_before.reset(); emit sourceChanged(); rebuild(); changed(); }
    m_strokes.clear(); m_paint.reset(); touchLayer(); commit(m_strokeLabel);
}
// Ustawienia leżą obok zdjęcia (DSC1.ARW.lico, maski w DSC1.ARW.lico-maski, grafika w DSC1.ARW.lico-grafika); oryginał otwieramy wyłącznie do odczytu.
void Document::saveSidecar() {
    const int n = ++*m_save; auto cur = m_save; Edit e = m_ed; const Develop def = m_def; const QString p = m_path; QPointer<Document> self(this);
    m_io.start([=] {
        if (*cur != n) return; // czeka już nowszy zapis
        std::vector<MaskPtr> m; for (auto *x : Edit(e).masks()) m.push_back(*x); const auto g = e.pics();
        bool ok = (m.empty() || Mask::save(p, m)) && (g.empty() || Picture::save(p, g)), k = false; Sidecar::update(p, [&](Sidecar &s) { s.setEdit(e, def); }, &k); if (m.empty() && k) Mask::save(p, m); if (g.empty() && k) Picture::save(p, g); // plik masek usuwamy dopiero, gdy nic go nie używa
        if (!(ok && k) && self) QMetaObject::invokeMethod(self.data(), [=] { emit self->message(QStringLiteral("Nie można zapisać ustawień obok zdjęcia")); }, Qt::QueuedConnection);
    });
    m_tt.start();
}
void Document::updateThumb() { if (!m_img) return; m_io.waitForDone(); if (m_ed != Edit(m_def)) Thumbs::put(m_path, Thumbs::render(*m_img, m_ed, settled() ? &m_prep : nullptr)); emit saved(m_path); }
void Document::updateHistogram() {
    m_histo.clear(); if (m_img) {
        const QImage im = Output::render(*m_img, m_ed, 320, &m_prep); std::array<std::array<int, 64>, 3> h{};
        for (int y = 0; y < im.height(); y++) { auto *s = reinterpret_cast<const uint16_t *>(im.constScanLine(y)); for (int x = 0; x < im.width(); x++) for (int c = 0; c < 3; c++) h[c][s[x * 4 + c] >> 10]++; }
        int mx = 1; for (auto &c : h) for (int i = 1; i < 63; i++) mx = std::max(mx, c[i]);
        for (auto &c : h) { QVariantList l; for (int v : c) l << std::pow(std::min(1.0, double(v) / mx), 0.6); m_histo << QVariant(l); }
    }
    emit histogramChanged();
}
QUrl Document::exportName(const QString &ext) const { QFileInfo f(m_path); return QUrl::fromLocalFile(f.path() + u'/' + f.completeBaseName() + u'.' + ext); }
void Document::exportTo(const QUrl &url, int side, int space, int q, bool camera) {
    if (!fullLoaded()) { emit message(QStringLiteral("Poczekaj na wczytanie pełnej rozdzielczości")); return; }
    Output::Options o{url.toLocalFile(), side, Output::Space(std::clamp(space, 0, 2)), std::clamp(q, 1, 100), camera};
    if (QFileInfo(o.path) == QFileInfo(m_path)) { emit message(QStringLiteral("Wybierz inną nazwę: nie nadpisuję oryginału")); return; }
    endStroke(); auto img = m_img; auto ed = m_ed; auto prep = m_prep; const bool ok = settled(); QPointer<Document> self(this); jobs(1);
    m_pool.start([=] { const QString e = Output::save(*img, ed, o, ok ? &prep : nullptr); if (self) QMetaObject::invokeMethod(self.data(), [=] { self->jobs(-1); emit self->message(e.isEmpty() ? QStringLiteral("Zapisano %1").arg(QFileInfo(o.path).fileName()) : e); }, Qt::QueuedConnection); });
}
