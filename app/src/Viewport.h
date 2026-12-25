#pragma once
#include "Document.h"
#include <QPointer>
#include <QQuickRhiItem>
class Viewport : public QQuickRhiItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Document *document READ document WRITE setDocument NOTIFY documentChanged)
    Q_PROPERTY(double zoom READ zoom NOTIFY viewChanged) // 1 = piksel zdjęcia na piksel ekranu
    Q_PROPERTY(bool fitted READ fitted NOTIFY viewChanged)
public:
    explicit Viewport(QQuickItem *p = nullptr);
    Document *document() const { return m_doc; }
    void setDocument(Document *d);
    double zoom() const { return m_zoom; }
    bool fitted() const { return m_fit; }
    QRectF imageRect() const; // w pikselach urządzenia
    QSize fullSize() const;
    Q_INVOKABLE void fit();
    Q_INVOKABLE void zoomTo(double z, QPointF at = QPointF(-1, -1));
signals:
    void documentChanged(); void viewChanged();
protected:
    QQuickRhiItemRenderer *createRenderer() override;
    void wheelEvent(QWheelEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *) override { unsetCursor(); }
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void geometryChange(const QRectF &n, const QRectF &o) override;
    void itemChange(ItemChange c, const ItemChangeData &d) override;
private:
    void layout(); void refreshLut(); double dpr() const;
    friend class ViewRenderer;
    QPointer<Document> m_doc; double m_zoom = 1; bool m_fit = true; QPointF m_pos, m_grab; QSize m_last;
    QByteArray m_icc; std::vector<uint16_t> m_lut; int m_lutRev = 0; QMetaObject::Connection m_sc;
};
