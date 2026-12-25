#pragma once
#include "Document.h"
#include <QPointer>
#include <QQuickRhiItem>
class Viewport : public QQuickRhiItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Document *document READ document WRITE setDocument NOTIFY documentChanged)
    Q_PROPERTY(double zoom READ zoom NOTIFY viewChanged) // 1 = piksel zdjęcia na piksel ekranu
    Q_PROPERTY(bool brush MEMBER m_brush NOTIFY toolChanged) // pędzel maski zamiast przesuwania
    Q_PROPERTY(double brushSize MEMBER m_size NOTIFY toolChanged) // średnica w pikselach zdjęcia
    Q_PROPERTY(double brushHardness MEMBER m_hard NOTIFY toolChanged)
    Q_PROPERTY(double brushOpacity MEMBER m_op NOTIFY toolChanged)
    Q_PROPERTY(double brushFlow MEMBER m_flow NOTIFY toolChanged)
    Q_PROPERTY(bool brushHide MEMBER m_hide NOTIFY toolChanged)
    Q_PROPERTY(int maskView MEMBER m_maskView NOTIFY toolChanged) // 0 ukryta, 1 nakładka, 2 sama maska
    Q_PROPERTY(bool panning READ panning NOTIFY toolChanged)
    Q_PROPERTY(bool fitted READ fitted NOTIFY viewChanged)
public:
    explicit Viewport(QQuickItem *p = nullptr);
    Document *document() const { return m_doc; }
    void setDocument(Document *d);
    double zoom() const { return m_zoom; }
    bool fitted() const { return m_fit; }
    bool panning() const { return !m_brush || m_space; }
    QRectF imageRect() const; // w pikselach urządzenia
    QSize fullSize() const;
    Q_INVOKABLE void fit();
    Q_INVOKABLE void zoomTo(double z, QPointF at = QPointF(-1, -1));
signals:
    void documentChanged(); void viewChanged(); void toolChanged();
protected:
    QQuickRhiItemRenderer *createRenderer() override;
    void wheelEvent(QWheelEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseUngrabEvent() override;
    void keyPressEvent(QKeyEvent *e) override;
    void keyReleaseEvent(QKeyEvent *e) override;
    void focusOutEvent(QFocusEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void geometryChange(const QRectF &n, const QRectF &o) override;
    void itemChange(ItemChange c, const ItemChangeData &d) override;
private:
    QPointF toUv(QPointF p) const;
    void layout(); void refreshLut(); double dpr() const;
    friend class ViewRenderer;
    QPointer<Document> m_doc; double m_zoom = 1; bool m_fit = true; QPointF m_pos, m_grab; QSize m_last;
    QByteArray m_icc; std::vector<uint16_t> m_lut; int m_lutRev = 0; QMetaObject::Connection m_sc;
    bool m_brush = false, m_hide = false, m_space = false, m_drag = false; double m_size = 400, m_hard = .2, m_op = 1, m_flow = .3; int m_maskView = 0;
};
