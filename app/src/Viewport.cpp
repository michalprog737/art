#include "Viewport.h"
#include <QFile>
#include <QMouseEvent>
#include <QQuickWindow>
#include <rhi/qrhi.h>
struct Ubo { float ndc[16]; float rect[4]; glsl::DevParams p; float opt[4]; };
static_assert(sizeof(Ubo) == 192);
class ViewRenderer : public QQuickRhiItemRenderer {
    std::unique_ptr<QRhiBuffer> ubo; std::unique_ptr<QRhiTexture> tex, lut; std::unique_ptr<QRhiSampler> lin, near_, lutS;
    std::unique_ptr<QRhiShaderResourceBindings> srb; std::unique_ptr<QRhiGraphicsPipeline> pipe; QRhi *cur = nullptr;
    RawPtr img, up; QImage prev, upPrev; std::vector<uint16_t> lutData; int lutRev = 0, lutUp = 0; Ubo u{}; QRectF rect; bool sharp = false, srbSharp = false;
    void initialize(QRhiCommandBuffer *) override {
        if (cur != rhi()) { cur = rhi(); pipe.reset(); srb.reset(); tex.reset(); lut.reset(); ubo.reset(); up.reset(); upPrev = {}; lutUp = 0;
            ubo.reset(cur->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(Ubo))); ubo->create();
            using S = QRhiSampler; lin.reset(cur->newSampler(S::Linear, S::Linear, S::Linear, S::ClampToEdge, S::ClampToEdge)); lin->create();
            near_.reset(cur->newSampler(S::Nearest, S::Linear, S::Linear, S::ClampToEdge, S::ClampToEdge)); near_->create();
            lutS.reset(cur->newSampler(S::Linear, S::Linear, S::None, S::ClampToEdge, S::ClampToEdge, S::ClampToEdge)); lutS->create();
            lut.reset(cur->newTexture(QRhiTexture::RGBA16F, 33, 33, 33, 1, QRhiTexture::ThreeDimensional)); lut->create(); }
        if (pipe && pipe->renderPassDescriptor() != renderTarget()->renderPassDescriptor()) pipe.reset();
    }
    void synchronize(QQuickRhiItem *it) override {
        auto *v = static_cast<Viewport *>(it); auto *d = v->m_doc.data(); img = d ? d->image() : nullptr; prev = d && !img ? d->preview() : QImage();
        rect = v->imageRect(); sharp = v->m_zoom >= 2; if (img) u.p = Color::params(img->color, d->develop()); u.opt[0] = img ? 0 : 1;
        if (lutRev != v->m_lutRev) { lutData = v->m_lut; lutRev = v->m_lutRev; }
    }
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
            up = img; upPrev = prev;
        }
        if (lutUp != lutRev && !lutData.empty()) { std::vector<QRhiTextureUploadEntry> e; for (int z = 0; z < 33; z++) e.emplace_back(z, 0, QRhiTextureSubresourceUploadDescription(lutData.data() + z * 33 * 33 * 4, 33 * 33 * 8)); QRhiTextureUploadDescription d; d.setEntries(e.begin(), e.end()); b->uploadTexture(lut.get(), d); lutUp = lutRev; }
        if (tex && (!srb || srbSharp != sharp)) { srb.reset(cur->newShaderResourceBindings()); using B = QRhiShaderResourceBinding; const auto F = B::FragmentStage;
            srb->setBindings({B::uniformBuffer(0, B::VertexStage | F, ubo.get()), B::sampledTexture(1, F, tex.get(), sharp ? near_.get() : lin.get()), B::sampledTexture(2, F, lut.get(), lutS.get())}); srb->create(); srbSharp = sharp; }
        if (!pipe && srb) { pipe.reset(cur->newGraphicsPipeline()); auto sh = [](const char *n) { QFile f(QString::fromLatin1(n)); if (!f.open(QIODevice::ReadOnly)) qFatal("brak shadera %s", n); return QShader::fromSerialized(f.readAll()); };
            pipe->setTopology(QRhiGraphicsPipeline::TriangleStrip); pipe->setShaderStages({{QRhiShaderStage::Vertex, sh(":/shaders/view.vert.qsb")}, {QRhiShaderStage::Fragment, sh(":/shaders/view.frag.qsb")}});
            pipe->setVertexInputLayout({}); pipe->setSampleCount(renderTarget()->sampleCount()); pipe->setShaderResourceBindings(srb.get()); pipe->setRenderPassDescriptor(renderTarget()->renderPassDescriptor()); if (!pipe->create()) qWarning("Nie można utworzyć potoku GPU"); }
        const float W = out.width(), H = out.height(); memcpy(u.ndc, cur->clipSpaceCorrMatrix().constData(), 64);
        u.rect[0] = 2 * rect.left() / W - 1; u.rect[1] = 1 - 2 * rect.top() / H; u.rect[2] = 2 * rect.right() / W - 1; u.rect[3] = 1 - 2 * rect.bottom() / H;
        b->updateDynamicBuffer(ubo.get(), 0, sizeof u, &u);
        cb->beginPass(renderTarget(), QColor(0x14, 0x14, 0x14), {1, 0}, b);
        if (have && fits && tex && pipe) { cb->setGraphicsPipeline(pipe.get()); cb->setViewport({0, 0, W, H}); cb->setShaderResources(srb.get()); cb->draw(4); }
        cb->endPass();
    }
};
Viewport::Viewport(QQuickItem *p) : QQuickRhiItem(p) { setAcceptedMouseButtons(Qt::LeftButton | Qt::MiddleButton); setSampleCount(1); refreshLut(); }
QQuickRhiItemRenderer *Viewport::createRenderer() { return new ViewRenderer; }
double Viewport::dpr() const { return window() ? window()->effectiveDevicePixelRatio() : 1; }
void Viewport::setDocument(Document *d) {
    if (d == m_doc) return; if (m_doc) m_doc->disconnect(this); m_doc = d;
    if (d) { connect(d, &Document::imageChanged, this, &Viewport::layout); connect(d, &Document::paramsChanged, this, [this] { update(); }); }
    emit documentChanged(); layout();
}
// Rozmiar pełnego zdjęcia, także gdy na razie pokazujemy wersję połówkową: zoom się nie zmienia po doczytaniu.
QSize Viewport::fullSize() const {
    if (!m_doc) return {}; if (auto i = m_doc->image()) return QSize(i->width, i->height) * (i->half ? 2 : 1); return m_doc->preview().size();
}
QRectF Viewport::imageRect() const { return QRectF(m_pos, QSizeF(fullSize()) * m_zoom); }
void Viewport::layout() {
    const QSize s = fullSize(); const double r = dpr(), W = width() * r, H = height() * r;
    if (s.isEmpty() || W < 1) { m_last = {}; m_fit = true; update(); return; }
    if (m_last.isEmpty()) m_fit = true; m_last = s;
    if (m_fit) { const double m = 24 * r; m_zoom = std::max(0.01, std::min((W - 2 * m) / s.width(), (H - 2 * m - 20 * r) / s.height())); m_pos = {(W - s.width() * m_zoom) / 2, (H - s.height() * m_zoom) / 2 + 10 * r}; }
    m_pos = {std::round(m_pos.x()), std::round(m_pos.y())}; emit viewChanged(); update();
}
void Viewport::fit() { m_fit = true; layout(); }
void Viewport::zoomTo(double z, QPointF at) { const double r = dpr(); QPointF c = at.x() < 0 ? QPointF(width(), height()) * r / 2 : at * r; z = std::clamp(z, 0.02, 16.0); m_pos = c - (c - m_pos) * (z / m_zoom); m_zoom = z; m_fit = false; layout(); }
void Viewport::wheelEvent(QWheelEvent *e) { zoomTo(m_zoom * std::exp(e->angleDelta().y() * 0.0015), e->position()); }
void Viewport::mousePressEvent(QMouseEvent *e) { m_grab = m_pos - e->position() * dpr(); setCursor(Qt::ClosedHandCursor); }
void Viewport::mouseMoveEvent(QMouseEvent *e) { m_fit = false; m_pos = m_grab + e->position() * dpr(); layout(); }
void Viewport::mouseDoubleClickEvent(QMouseEvent *e) { m_fit ? zoomTo(1, e->position()) : fit(); }
void Viewport::geometryChange(const QRectF &n, const QRectF &o) { QQuickRhiItem::geometryChange(n, o); layout(); }
void Viewport::refreshLut() {
    const QByteArray icc = window() ? Output::monitorProfile(reinterpret_cast<void *>(window()->winId())) : QByteArray();
    if (m_lutRev && icc == m_icc) return; m_icc = icc; m_lut = Output::displayLut(icc); ++m_lutRev; update();
}
void Viewport::itemChange(ItemChange c, const ItemChangeData &d) {
    QQuickRhiItem::itemChange(c, d);
    if (c == ItemSceneChange) { disconnect(m_sc); if (d.window) { m_sc = connect(d.window, &QWindow::screenChanged, this, [this] { refreshLut(); layout(); }); QMetaObject::invokeMethod(this, &Viewport::refreshLut, Qt::QueuedConnection); } }
}
