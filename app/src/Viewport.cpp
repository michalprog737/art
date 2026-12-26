#include "Viewport.h"
#include <QFile>
#include <QMouseEvent>
#include <QQuickWindow>
#include <qfloat16.h>
#include <rhi/qrhi.h>
struct Ubo { float ndc[16]; float rect[4]; glsl::DevParams p; float opt[4]; float d[3][4]; float dbs[4], dbm[4], dbo[4]; float fs[4], fss[4]; };
static_assert(sizeof(Ubo) == 320);
struct LayerUbo { float stack[4]; float pic[4]; glsl::LayerP l[LayerStack::MAX]; };
static_assert(Output::Display::TRC == LayerStack::LUT && DbStack::LUT == LayerStack::LUT);
static_assert(sizeof(glsl::LayerP) == 176 && sizeof(LayerUbo) == 32 + 176 * 32);
class ViewRenderer : public QQuickRhiItemRenderer {
    struct PicArray { std::unique_ptr<QRhiTexture> tex; std::vector<PicturePtr> slot; }; std::array<PicArray, 2> pics; // małe i duże grafiki
    std::unique_ptr<QRhiBuffer> ubo, lbo; std::unique_ptr<QRhiTexture> tex, lut, curves, masks, low, fsLow, fsDelta; std::shared_ptr<const DbStack> db, dbUp; std::shared_ptr<const FsMap> fs, fsUp; RetouchedPtr rt, rtUp; std::vector<MaskPtr> onGpu; std::vector<std::vector<float>> lutsUp; LayerStack stack; LayerUbo lu{}; int maskShow = 0, dbShow = -1; bool layerMode = true; QString maskId; std::shared_ptr<const DbStack> plain; RawPtr plainFor; std::unique_ptr<QRhiSampler> lin, near_, lutS;
    std::unique_ptr<QRhiShaderResourceBindings> srb; std::unique_ptr<QRhiGraphicsPipeline> pipe; QRhi *cur = nullptr;
    RawPtr img, up; QImage prev, upPrev; Output::Display disp; int lutRev = 0, lutUp = 0; Ubo u{}; QRectF rect; bool sharp = false, srbSharp = false;
    void initialize(QRhiCommandBuffer *) override {
        if (cur != rhi()) { cur = rhi(); pipe.reset(); srb.reset(); tex.reset(); lut.reset(); ubo.reset(); lbo.reset(); curves.reset(); masks.reset(); pics = {}; low.reset(); fsLow.reset(); fsDelta.reset(); fsUp.reset(); rtUp.reset(); dbUp.reset(); onGpu.clear(); lutsUp.clear(); up.reset(); upPrev = {}; lutUp = 0;
            ubo.reset(cur->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(Ubo))); ubo->create(); lbo.reset(cur->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(LayerUbo))); lbo->create();
            curves.reset(cur->newTexture(QRhiTexture::RGBA16F, QSize(LayerStack::LUT, LayerStack::MAX + 2))); curves->create();
            using S = QRhiSampler; lin.reset(cur->newSampler(S::Linear, S::Linear, S::Linear, S::ClampToEdge, S::ClampToEdge)); lin->create();
            near_.reset(cur->newSampler(S::Nearest, S::Linear, S::Linear, S::ClampToEdge, S::ClampToEdge)); near_->create();
            lutS.reset(cur->newSampler(S::Linear, S::Linear, S::None, S::ClampToEdge, S::ClampToEdge, S::ClampToEdge)); lutS->create();
            lut.reset(cur->newTexture(QRhiTexture::RGBA16F, Output::LUT3D, Output::LUT3D, Output::LUT3D, 1, QRhiTexture::ThreeDimensional)); lut->create(); }
        if (pipe && pipe->renderPassDescriptor() != renderTarget()->renderPassDescriptor()) pipe.reset();
    }
    void synchronize(QQuickRhiItem *it) override {
        auto *v = static_cast<Viewport *>(it); auto *d = v->m_doc.data(); img = d ? d->image() : nullptr; prev = d && !img ? d->preview() : QImage();
        rect = v->imageRect(); sharp = v->m_zoom >= 2; if (img) { u.p = Color::params(img->color, d->edit().dev); stack = LayerStack::build(d->edit().layers, img->full); } else stack = {};
        maskShow = v->m_maskView; maskId = d ? d->activeLayer() : QString(); u.opt[2] = img ? float(v->m_helper) : 0; dbShow = -1;
        const Prepared none; const Prepared &pre = img ? d->prepared() : none; rt = pre.rt; fs = img && v->m_fsView ? d->fsForView() : pre.fs; db = pre.db; const bool on = db && db->on; u.dbo[3] = on ? 1 : 0; std::vector<MaskPtr> first;
        u.fs[0] = 0; u.fs[1] = pre.strength; u.fs[2] = fs ? 1 : 0; u.fs[3] = fs ? float(v->m_fsView) : 0; if (fs) { u.fss[0] = fs->sx; u.fss[1] = fs->sy; if (pre.tone) { first.push_back(pre.tone); u.fs[0] = 1; } }
        for (int i = 0; i < 4; i++) { u.dbs[i] = on ? db->strength[i] : 0; u.dbm[i] = 0; if (on && db->mask[i]) { first.push_back(db->mask[i]); u.dbm[i] = float(first.size()); } }
        if (img && v->m_target >= 0 && v->m_target < 6 && v->m_target % 3 < 2) dbShow = v->m_target / 3 * 2 + v->m_target % 3; if (v->m_target >= 10 && v->m_target < 20 && u.fs[0] > 0) dbShow = 4; layerMode = v->m_target < 0 || v->m_target >= 20;
        for (auto &l : stack.p) if (l.h.w > 0) l.h.w += float(first.size()); stack.masks.insert(stack.masks.begin(), first.begin(), first.end());
        if (on) { u.dbo[0] = db->sx; u.dbo[1] = db->sy; u.dbo[2] = db->protect; } else if (img && v->m_helper == 2) { if (!plain || plainFor != img) { DodgeBurn n; n.mask[0] = std::make_shared<Mask>(Mask::sizeFor(img->full), 0); plain = std::make_shared<const DbStack>(DbStack::build(n, *img)); plainFor = img; } db = plain; u.dbo[0] = db->sx; u.dbo[1] = db->sy; } else db.reset(); u.opt[0] = img ? 0 : 1;
        if (lutRev != v->m_lutRev) { disp = v->m_disp; lutRev = v->m_lutRev; u.opt[1] = disp.matrix ? 1 : 0; for (int i = 0; i < 9; i++) u.d[i / 3][i % 3] = disp.m[i]; }
    }
    void uploadDb(QRhiResourceUpdateBatch *b) {
        const QSize z(db->lw, db->lh); if (low->pixelSize() != z) { srb.reset(); low.reset(cur->newTexture(QRhiTexture::RGBA16F, z)); low->create(); }
        auto half = [](float f) { qfloat16 h(f); uint16_t v; memcpy(&v, &h, 2); return v; }; std::vector<uint16_t> px(size_t(db->lw) * db->lh * 4); for (size_t i = 0; i < px.size() / 4; i++) { px[i * 4] = half(db->low[i * 2]); px[i * 4 + 1] = half(db->low[i * 2 + 1]); }
        b->uploadTexture(low.get(), QRhiTextureUploadEntry(0, 0, QRhiTextureSubresourceUploadDescription(px.data(), quint32(px.size() * 2))));
        if (!dbUp || dbUp->ev != db->ev) { std::vector<uint16_t> c(db->ev.size()); for (size_t i = 0; i < c.size(); i++) c[i] = half(db->ev[i]); QRhiTextureSubresourceUploadDescription s(c.data(), quint32(c.size() * 2)); s.setSourceSize({LayerStack::LUT, 1}); s.setDestinationTopLeft({0, LayerStack::MAX + 1}); b->uploadTexture(curves.get(), QRhiTextureUploadEntry(0, 0, s)); }
        dbUp = db;
    }
    void uploadTiles(QRhiResourceUpdateBatch *b) { // tylko kafle, które się zmieniły; cofnięte wracają do oryginału
        constexpr int TS = Retouched::TS; const int cols = (img->width + TS - 1) / TS, rows = (img->height + TS - 1) / TS; std::vector<QRhiTextureUploadEntry> e;
        for (int i = 0; i < cols * rows; i++) { const auto a = rt ? rt->t[i] : nullptr, o = rtUp ? rtUp->t[i] : nullptr; if (a == o) continue; const int x = i % cols * TS, y = i / cols * TS; const QSize s(std::min(TS, img->width - x), std::min(TS, img->height - y)); QByteArray d;
            if (a) d = QByteArray(reinterpret_cast<const char *>(a->d), sizeof a->d); else { d.resize(sizeof(Retouched::Tile)); for (int r = 0; r < s.height(); r++) memcpy(d.data() + r * TS * 8, &img->px[(size_t(y + r) * img->width + x) * 4], size_t(s.width()) * 8); }
            QRhiTextureSubresourceUploadDescription u(d); u.setDataStride(TS * 8); u.setSourceSize(s); u.setDestinationTopLeft({x, y}); e.emplace_back(0, 0, u); }
        if (!e.empty()) { QRhiTextureUploadDescription d; d.setEntries(e.begin(), e.end()); b->uploadTexture(tex.get(), d); b->generateMips(tex.get()); } rtUp = rt;
    }
    void uploadFs(QRhiResourceUpdateBatch *b) {
        const QSize z = fs ? QSize(fs->w, fs->h) : QSize(1, 1); if (!fsLow || (fs && fsLow->pixelSize() != z)) { srb.reset(); fsUp.reset(); for (auto *t : {&fsLow, &fsDelta}) { t->reset(cur->newTexture(QRhiTexture::RGBA16F, z)); (*t)->create(); } }
        if (!fs || fs == fsUp) return; const size_t n = size_t(fs->w) * fs->h;
        for (auto &[t, v] : {std::pair{fsLow.get(), &fs->low}, std::pair{fsDelta.get(), &fs->delta}}) { QByteArray d(qsizetype(n * 8), 0); auto *p = reinterpret_cast<qfloat16 *>(d.data()); const auto *s = v->data(); parallelRows(fs->h, [&](int a, int e) { for (size_t i = size_t(a) * fs->w; i < size_t(e) * fs->w; i++) for (int c = 0; c < 3; c++) p[i * 4 + c] = qfloat16(s[i * 3 + c]); }); b->uploadTexture(t, QRhiTextureUploadEntry(0, 0, QRhiTextureSubresourceUploadDescription(d))); }
        fsUp = fs;
    }
    void uploadLayers(QRhiResourceUpdateBatch *b) {
        if (lutsUp != stack.lut) { // krzywe i poziomy
            std::vector<uint16_t> px(LayerStack::LUT * 4); lutsUp.resize(std::max(lutsUp.size(), stack.lut.size()));
            for (size_t r = 0; r < stack.lut.size(); r++) { const auto &t = stack.lut[r]; if (t.empty() || lutsUp[r] == t) continue; for (int i = 0; i < LayerStack::LUT; i++) for (int c = 0; c < 4; c++) { qfloat16 h(c < 3 ? t[i * 3 + c] : 1.f); memcpy(&px[i * 4 + c], &h, 2); }
                QRhiTextureSubresourceUploadDescription s(px.data(), quint32(px.size() * 2)); s.setSourceSize({LayerStack::LUT, 1}); s.setDestinationTopLeft({0, int(r)}); b->uploadTexture(curves.get(), QRhiTextureUploadEntry(0, 0, s)); }
            lutsUp = stack.lut; }
        const int n = int(stack.masks.size()); if (!n) return; const QSize sz(stack.masks[0]->w, stack.masks[0]->h);
        if (!masks || masks->pixelSize() != sz || masks->arraySize() < n) { srb.reset(); onGpu.clear(); masks.reset(cur->newTextureArray(QRhiTexture::R16, (n + 3) / 4 * 4, sz)); if (!masks->create()) { qWarning("Brak pamięci karty na maski"); masks.reset(); return; } }
        onGpu.resize(n);
        for (int i = 0; i < n; i++) { const auto &m = stack.masks[i]; auto &o = onGpu[i]; if (m == o) continue; constexpr int TS = Mask::TS; std::vector<QRhiTextureUploadEntry> e;
            const bool all = !o || o->base != m->base || o->t.size() != m->t.size();
            for (size_t k = 0; k < m->t.size(); k++) { if (!all && m->t[k] == o->t[k]) continue; const int x = int(k) % m->cols * TS, y = int(k) / m->cols * TS; const QSize s(std::min(TS, m->w - x), std::min(TS, m->h - y));
                QByteArray d; if (m->t[k]) d = QByteArray(reinterpret_cast<const char *>(m->t[k]->d), sizeof m->t[k]->d); else { static const auto plain = [](uint16_t v) { QByteArray a(TS * TS * 2, 0); std::fill_n(reinterpret_cast<uint16_t *>(a.data()), TS * TS, v); return a; }; static const QByteArray w = plain(65535), z = plain(0); d = m->base == 65535 ? w : m->base == 0 ? z : plain(m->base); }
                QRhiTextureSubresourceUploadDescription u(d); u.setDataStride(TS * 2); u.setSourceSize(s); u.setDestinationTopLeft({x, y}); e.emplace_back(i, 0, u); }
            if (!e.empty()) { QRhiTextureUploadDescription d; d.setEntries(e.begin(), e.end()); b->uploadTexture(masks.get(), d); } o = m; }
    }
    // Wysyłamy tylko zmienione kafle, od razu z pomniejszeniami policzonymi tak samo jak w eksporcie.
    void uploadPics(QRhiResourceUpdateBatch *b) {
        constexpr int TS = Picture::TS; static const std::vector<uint16_t> half = [] { std::vector<uint16_t> o(65536); for (int i = 0; i < 65536; i++) { const qfloat16 h(i / 65535.f); memcpy(&o[i], &h, 2); } return o; }(); std::vector<int> place(stack.pics.size(), 0);
        for (int big = 0; big < 2; big++) { auto &A = pics[big]; std::vector<PicturePtr> want; int W = 0, H = 0; for (auto &p : stack.pics) if ((std::max(p->w, p->h) > 2048) == !!big && std::find(want.begin(), want.end(), p) == want.end()) { want.push_back(p); W = std::max(W, p->cols * TS); H = std::max(H, p->rows * TS); }
            if (want.empty()) { if (!A.tex || A.tex->pixelSize() != QSize(1, 1)) { srb.reset(); A.slot.clear(); A.tex.reset(cur->newTextureArray(QRhiTexture::RGBA16F, 1, {1, 1})); A.tex->create(); } continue; }
            if (const QSize s = A.tex ? A.tex->pixelSize() : QSize(); s.width() < W || s.height() < H || A.tex->arraySize() < int(want.size())) { srb.reset(); A.slot.clear(); A.tex.reset(); A.tex.reset(cur->newTextureArray(QRhiTexture::RGBA16F, int(want.size()), {W, H}, 1, QRhiTexture::MipMapped)); if (!A.tex->create()) { qWarning("Brak pamięci karty na grafikę"); A.tex.reset(cur->newTextureArray(QRhiTexture::RGBA16F, 1, {1, 1})); A.tex->create(); continue; } A.slot.resize(want.size()); }
            const int cols = A.tex->pixelSize().width() / TS, rows = A.tex->pixelSize().height() / TS; std::vector<int> at(want.size(), -1); std::vector<bool> used(A.slot.size()); auto take = [&](auto fits) { for (size_t i = 0; i < want.size(); i++) for (size_t k = 0; at[i] < 0 && k < A.slot.size(); k++) if (!used[k] && fits(A.slot[k], want[i])) { at[i] = int(k); used[k] = true; } };
            take([](auto &a, auto &b) { return a == b; }); take([](auto &a, auto &b) { return a && a->orig == b->orig; }); take([](auto &a, auto &) { return !a; }); take([](auto &, auto &) { return true; });
            struct Job { int slot, x, y; Picture::TilePtr t; }; std::vector<Job> jobs;
            for (size_t i = 0; i < want.size(); i++) { auto &old = A.slot[at[i]]; const auto &p = want[i]; if (old == p) continue; for (int y = 0; y < rows; y++) for (int x = 0; x < cols; x++) { auto get = [&](const PicturePtr &q) { return q && x < q->cols && y < q->rows ? q->t[size_t(y) * q->cols + x] : nullptr; }; const auto t = get(p); if (!old || get(old) != t) jobs.push_back({at[i], x, y, t}); } old = p; }
            static const std::vector<QByteArray> zero = [] { std::vector<QByteArray> z; for (int k = 0; k < Picture::LEVELS; k++) z.emplace_back(qsizetype(TS >> k) * (TS >> k) * 8, '\0'); return z; }(); std::vector<std::vector<QByteArray>> px(jobs.size());
            parallelRows(int(jobs.size()), [&](int a, int e) { for (int j = a; j < e; j++) { if (!jobs[j].t) { px[j] = zero; continue; } for (int k = 0; k < Picture::LEVELS; k++) { QByteArray d(zero[k].size(), Qt::Uninitialized); auto *o = reinterpret_cast<uint16_t *>(d.data()); const uint16_t *s = jobs[j].t->level(k); for (qsizetype i = 0; i < d.size() / 2; i++) o[i] = half[s[i]]; px[j].push_back(d); } } });
            std::vector<QRhiTextureUploadEntry> e; for (size_t j = 0; j < jobs.size(); j++) for (int k = 0; k < Picture::LEVELS; k++) { QRhiTextureSubresourceUploadDescription u(px[j][k]); u.setSourceSize({TS >> k, TS >> k}); u.setDestinationTopLeft({jobs[j].x * (TS >> k), jobs[j].y * (TS >> k)}); e.emplace_back(jobs[j].slot, k, u); }
            if (!e.empty()) { QRhiTextureUploadDescription d; d.setEntries(e.begin(), e.end()); b->uploadTexture(A.tex.get(), d); }
            for (size_t i = 0; i < stack.pics.size(); i++) for (size_t k = 0; k < want.size(); k++) if (want[k] == stack.pics[i]) place[i] = big ? -at[k] - 1 : at[k] + 1; }
        for (auto &l : stack.p) if (l.h.x > 4.5f) { const int i = int(l.p[0].w) - 1; picSlot(l, i < int(place.size()) ? place[i] : 0); }
        for (int i = 0; i < 2; i++) { const QSize s = pics[i].tex->pixelSize(); lu.pic[i * 2] = 1.f / s.width(); lu.pic[i * 2 + 1] = 1.f / s.height(); }
    }
    std::vector<float> m_at; void picSlot(const glsl::LayerP &l, int v) { m_at[size_t(&l - stack.p.data())] = float(v); } // stack zostaje bez zmian: to samo może rysować się ponownie
    void render(QRhiCommandBuffer *cb) override {
        auto *b = cur->nextResourceUpdateBatch(); const QSize out = renderTarget()->pixelSize();
        const bool have = img || !prev.isNull(); const QSize sz = img ? QSize(img->width, img->height) : prev.size();
        const int mx = cur->resourceLimit(QRhi::TextureSizeMax);
        const bool fits = sz.width() <= mx && sz.height() <= mx;
        if (have && fits && (img != up || prev.cacheKey() != upPrev.cacheKey())) {
            const auto fmt = img ? QRhiTexture::RGBA16F : QRhiTexture::RGBA8;
            if (!tex || tex->pixelSize() != sz || tex->format() != fmt) { srb.reset(); tex.reset(cur->newTexture(fmt, sz, 1, QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips)); if (!tex->create()) { tex.reset(); qWarning("Brak pamięci karty na zdjęcie"); } }
            if (tex) { if (img) { QRhiTextureSubresourceUploadDescription s(QByteArray::fromRawData(reinterpret_cast<const char *>(img->px.data()), qsizetype(img->px.size() * 2))); s.setDataStride(sz.width() * 8); b->uploadTexture(tex.get(), QRhiTextureUploadEntry(0, 0, s)); } else b->uploadTexture(tex.get(), prev);
                b->generateMips(tex.get()); }
            up = img; upPrev = prev; rtUp.reset();
        }
        if (tex && img && img == up && rt != rtUp) uploadTiles(b);
        if (lutUp != lutRev && disp.matrix) { std::vector<uint16_t> px(LayerStack::LUT * 4); for (int i = 0; i < LayerStack::LUT; i++) for (int c = 0; c < 4; c++) { qfloat16 h(c < 3 ? disp.trc[i * 3 + c] : 1.f); memcpy(&px[i * 4 + c], &h, 2); }
            QRhiTextureSubresourceUploadDescription s(px.data(), quint32(px.size() * 2)); s.setSourceSize({LayerStack::LUT, 1}); s.setDestinationTopLeft({0, LayerStack::MAX}); b->uploadTexture(curves.get(), QRhiTextureUploadEntry(0, 0, s)); lutUp = lutRev; }
        if (lutUp != lutRev && !disp.lut.empty()) { constexpr int N = Output::LUT3D; std::vector<QRhiTextureUploadEntry> e; for (int z = 0; z < N; z++) e.emplace_back(z, 0, QRhiTextureSubresourceUploadDescription(disp.lut.data() + z * N * N * 4, N * N * 8)); QRhiTextureUploadDescription d; d.setEntries(e.begin(), e.end()); b->uploadTexture(lut.get(), d); lutUp = lutRev; }
        if (img && stack.masks.empty() && !masks) { masks.reset(cur->newTextureArray(QRhiTexture::R16, 1, QSize(1, 1))); masks->create(); }
        uploadLayers(b); m_at.assign(stack.p.size(), 0); uploadPics(b);
        if (!low) { low.reset(cur->newTexture(QRhiTexture::RGBA16F, QSize(1, 1))); low->create(); }
        if (db && db != dbUp) uploadDb(b);
        uploadFs(b);
        if (tex && masks && (!srb || srbSharp != sharp)) { srb.reset(cur->newShaderResourceBindings()); using B = QRhiShaderResourceBinding; const auto F = B::FragmentStage;
            srb->setBindings({B::uniformBuffer(0, B::VertexStage | F, ubo.get()), B::sampledTexture(1, F, tex.get(), sharp ? near_.get() : lin.get()), B::sampledTexture(2, F, lut.get(), lutS.get()), B::uniformBuffer(3, F, lbo.get()), B::sampledTexture(4, F, curves.get(), lutS.get()), B::sampledTexture(5, F, masks.get(), lutS.get()), B::sampledTexture(6, F, low.get(), lutS.get()), B::sampledTexture(7, F, fsLow.get(), lutS.get()), B::sampledTexture(8, F, fsDelta.get(), lutS.get()), B::sampledTexture(9, F, pics[0].tex.get(), lin.get()), B::sampledTexture(10, F, pics[1].tex.get(), lin.get())}); srb->create(); srbSharp = sharp; }
        if (!pipe && srb) { pipe.reset(cur->newGraphicsPipeline()); auto sh = [](const char *n) { QFile f(QString::fromLatin1(n)); if (!f.open(QIODevice::ReadOnly)) qFatal("brak shadera %s", n); return QShader::fromSerialized(f.readAll()); };
            pipe->setTopology(QRhiGraphicsPipeline::TriangleStrip); pipe->setShaderStages({{QRhiShaderStage::Vertex, sh(":/shaders/view.vert.qsb")}, {QRhiShaderStage::Fragment, sh(":/shaders/view.frag.qsb")}});
            pipe->setVertexInputLayout({}); pipe->setSampleCount(renderTarget()->sampleCount()); pipe->setShaderResourceBindings(srb.get()); pipe->setRenderPassDescriptor(renderTarget()->renderPassDescriptor()); if (!pipe->create()) qWarning("Nie można utworzyć potoku GPU"); }
        const float W = out.width(), H = out.height(); memcpy(u.ndc, cur->clipSpaceCorrMatrix().constData(), 64);
        u.rect[0] = 2 * rect.left() / W - 1; u.rect[1] = 1 - 2 * rect.top() / H; u.rect[2] = 2 * rect.right() / W - 1; u.rect[3] = 1 - 2 * rect.bottom() / H;
        b->updateDynamicBuffer(ubo.get(), 0, sizeof u, &u);
        const int n = int(stack.p.size()); lu.stack[0] = float(n); lu.stack[1] = lu.stack[2] = lu.stack[3] = 0; for (int i = 0; i < n; i++) { lu.l[i] = stack.p[i]; if (stack.p[i].h.x > 4.5f) { lu.l[i].p[0].w = m_at[i]; if (m_at[i] == 0) lu.l[i].h.z = 0; } if (maskShow && layerMode && stack.ids[i] == maskId && stack.p[i].h.w > 0) { lu.stack[1] = stack.p[i].h.w; lu.stack[2] = float(maskShow); if (stack.p[i].h.x > 4.5f && stack.p[i].p[2].z > 0) lu.stack[3] = float(i + 1); } }
        if (const float slot = dbShow < 0 ? 0 : dbShow == 4 ? u.fs[0] : u.dbm[dbShow]; maskShow && !layerMode && slot > 0) { lu.stack[1] = slot; lu.stack[2] = float(maskShow); }
        b->updateDynamicBuffer(lbo.get(), 0, quint32(32 + n * sizeof(glsl::LayerP)), &lu);
        cb->beginPass(renderTarget(), QColor(0x14, 0x14, 0x14), {1, 0}, b);
        if (have && fits && tex && pipe && srb) { cb->setGraphicsPipeline(pipe.get()); cb->setViewport({0, 0, W, H}); cb->setShaderResources(srb.get()); cb->draw(4); }
        cb->endPass();
    }
};
Viewport::Viewport(QQuickItem *p) : QQuickRhiItem(p) { setAcceptedMouseButtons(Qt::LeftButton | Qt::MiddleButton); connect(this, &Viewport::toolChanged, this, [this] { setCursor(m_brush && !m_space ? Qt::CrossCursor : Qt::ArrowCursor); update(); }); setSampleCount(1); refreshLut(); }
QQuickRhiItemRenderer *Viewport::createRenderer() { return new ViewRenderer; }
double Viewport::dpr() const { return window() ? window()->effectiveDevicePixelRatio() : 1; }
void Viewport::setDocument(Document *d) {
    if (d == m_doc) return; if (m_doc) m_doc->disconnect(this); m_doc = d;
    if (d) { connect(d, &Document::imageChanged, this, &Viewport::layout); connect(d, &Document::paramsChanged, this, [this] { update(); }); }
    emit documentChanged(); layout();
}
// Rozmiar pełnego zdjęcia, także gdy na razie pokazujemy wersję połówkową: zoom się nie zmienia po doczytaniu.
QSize Viewport::fullSize() const {
    if (!m_doc) return {}; if (auto i = m_doc->image()) return i->full; return m_doc->preview().size();
}
QRectF Viewport::imageRect() const { return QRectF(m_pos, QSizeF(fullSize()) * m_zoom); }
void Viewport::layout() {
    const QSize s = fullSize(); const double r = dpr(), W = width() * r, H = height() * r;
    if (s.isEmpty() || W < 1) { m_last = {}; m_fit = true; update(); return; }
    if (m_last.isEmpty()) m_fit = true; m_last = s;
    if (m_fit) { const double m = 24 * r; m_zoom = std::max(0.01, std::min((W - 2 * m) / s.width(), (H - 2 * m - 20 * r) / s.height())); m_pos = {(W - s.width() * m_zoom) / 2, (H - s.height() * m_zoom) / 2 + 10 * r}; }
    m_pos = {std::round(m_pos.x()), std::round(m_pos.y())}; ++m_rev; emit viewChanged(); update();
}
void Viewport::fit() { m_fit = true; layout(); }
void Viewport::zoomTo(double z, QPointF at) { const double r = dpr(); QPointF c = at.x() < 0 ? QPointF(width(), height()) * r / 2 : at * r; z = std::clamp(z, 0.02, 16.0); m_pos = c - (c - m_pos) * (z / m_zoom); m_zoom = z; m_fit = false; layout(); }
void Viewport::wheelEvent(QWheelEvent *e) { zoomTo(m_zoom * std::exp(e->angleDelta().y() * 0.0015), e->position()); }
QPointF Viewport::toUv(QPointF p) const { const QRectF r = imageRect(); const QPointF q = p * dpr() - r.topLeft(); return {q.x() / r.width(), q.y() / r.height()}; }
void Viewport::mousePressEvent(QMouseEvent *e) {
    forceActiveFocus(Qt::MouseFocusReason); m_drag = false;
    if (!panning() && e->button() == Qt::LeftButton) { if (m_doc && e->modifiers() & Qt::AltModifier && (m_target == 10 || m_target == 11 || m_target == 13)) { m_doc->pickSource(toUv(e->position())); return; } if (m_doc && e->modifiers() & Qt::AltModifier && m_target == 20) { m_doc->pickColor(toUv(e->position())); return; } if (m_doc) { int t = m_target; bool hide = m_hide; if (m_penDown && m_eraser) { if (t >= 20) t = 21; else if (t >= 10) t = 14; else if (t >= 0) t = t / 3 * 3 + 2; else hide = true; } m_doc->beginStroke(toUv(e->position()), {m_size / 2, m_hard, m_op, m_flow, hide, m_pf, m_ps}, m_penDown ? m_pressure : 1, t); } follow(e->position()); return; }
    m_drag = true; m_grab = m_pos - e->position() * dpr(); setCursor(Qt::ClosedHandCursor); }
void Viewport::mouseReleaseEvent(QMouseEvent *e) { m_drag = false; if (m_doc) m_doc->endStroke(); follow(e->position()); emit toolChanged(); }
void Viewport::mouseUngrabEvent() { m_drag = false; if (m_doc) m_doc->endStroke(); emit cursorChanged(); }
void Viewport::keyPressEvent(QKeyEvent *e) { if (e->key() == Qt::Key_Space) { if (!e->isAutoRepeat() && !(m_doc && m_doc->stroking())) { m_space = true; emit toolChanged(); } } else e->ignore(); }
void Viewport::keyReleaseEvent(QKeyEvent *e) { if (e->key() == Qt::Key_Space) { if (!e->isAutoRepeat()) { m_space = false; emit toolChanged(); } } else e->ignore(); }
void Viewport::focusOutEvent(QFocusEvent *) { if (m_space) { m_space = false; emit toolChanged(); } }
void Viewport::mouseMoveEvent(QMouseEvent *e) { follow(e->position()); if (m_doc && m_doc->stroking()) { m_doc->strokeTo(toUv(e->position()), m_penDown ? m_pressure : 1); return; } if (!m_drag) return; m_fit = false; m_pos = m_grab + e->position() * dpr(); layout(); }
void Viewport::mouseDoubleClickEvent(QMouseEvent *e) { if (!panning()) { mousePressEvent(e); return; } m_fit ? zoomTo(1, e->position()) : fit(); }
void Viewport::geometryChange(const QRectF &n, const QRectF &o) { QQuickRhiItem::geometryChange(n, o); layout(); }
void Viewport::refreshLut() {
    const QByteArray icc = window() ? Output::monitorProfile(reinterpret_cast<void *>(window()->winId())) : QByteArray();
    if (m_lutRev && icc == m_icc) return; m_icc = icc; m_disp = Output::display(icc); ++m_lutRev; update();
}
// Naciśnięcie i puszczenie idą zwykłą drogą (Qt zamienia je na mysz, więc przyciski działają); ruch w trakcie malowania bierzemy
// wprost ze zdarzeń pióra: pełna częstotliwość tabletu, dokładna pozycja i nacisk.
bool Viewport::eventFilter(QObject *o, QEvent *e) {
    if (o == m_win && (e->type() == QEvent::TabletPress || e->type() == QEvent::TabletMove || e->type() == QEvent::TabletRelease)) {
        auto *t = static_cast<QTabletEvent *>(e); m_pressure = std::clamp(t->pressure(), 0., 1.);
        if (e->type() == QEvent::TabletPress) { m_penDown = true; m_eraser = t->pointerType() == QPointingDevice::PointerType::Eraser; if (!m_penSeen) { m_penSeen = true; emit toolChanged(); } }
        if (e->type() == QEvent::TabletRelease) m_penDown = false;
        if (e->type() == QEvent::TabletMove && m_penDown && m_doc && m_doc->stroking()) { const QPointF p = mapFromScene(t->position()); follow(p); m_doc->strokeTo(toUv(p), m_pressure); e->accept(); return true; }
        e->ignore();
    }
    return QQuickRhiItem::eventFilter(o, e);
}
void Viewport::itemChange(ItemChange c, const ItemChangeData &d) {
    QQuickRhiItem::itemChange(c, d);
    if (c == ItemSceneChange) { if (m_win) m_win->removeEventFilter(this); m_win = d.window; if (m_win) m_win->installEventFilter(this); disconnect(m_sc); if (d.window) { m_sc = connect(d.window, &QWindow::screenChanged, this, [this] { refreshLut(); layout(); }); QMetaObject::invokeMethod(this, &Viewport::refreshLut, Qt::QueuedConnection); } }
}
