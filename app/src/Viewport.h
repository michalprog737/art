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
    Q_PROPERTY(int target MEMBER m_target NOTIFY toolChanged) // -1 maska warstwy, 0..2 makro, 3..5 mikro, 10..14 retusz, 20 malowanie grafiki, 21 zmazywanie
    Q_PROPERTY(int fsView MEMBER m_fsView NOTIFY toolChanged) // 0 całość, 1 ton, 2 faktura
    Q_PROPERTY(int helper MEMBER m_helper NOTIFY toolChanged) // 0 kolor, 1 kontrast, 2 bryła
    Q_PROPERTY(bool pen READ pen NOTIFY toolChanged) // użyto już pióra
    Q_PROPERTY(bool pressFlow MEMBER m_pf NOTIFY toolChanged)
    Q_PROPERTY(bool pressSize MEMBER m_ps NOTIFY toolChanged)
    Q_PROPERTY(int maskView MEMBER m_maskView NOTIFY toolChanged) // 0 ukryta, 1 nakładka, 2 sama maska
    Q_PROPERTY(bool space READ space NOTIFY toolChanged) // spacja chwilowo przesuwa zdjęcie
    Q_PROPERTY(bool panning READ panning NOTIFY toolChanged)
    Q_PROPERTY(QPointF cursor MEMBER m_cursor NOTIFY cursorChanged) // środek obrysu pędzla; w trakcie pociągnięcia Qt nie wysyła zdarzeń najechania
    Q_PROPERTY(bool stroking READ stroking NOTIFY cursorChanged)
    Q_PROPERTY(int revision READ revision NOTIFY viewChanged)
    Q_PROPERTY(bool fitted READ fitted NOTIFY viewChanged)
public:
    explicit Viewport(QQuickItem *p = nullptr);
    Document *document() const { return m_doc; }
    void setDocument(Document *d);
    double zoom() const { return m_zoom; }
    bool fitted() const { return m_fit; }
    bool pen() const { return m_penSeen; }
    bool space() const { return m_space; }
    bool stroking() const { return m_doc && m_doc->stroking(); }
    bool panning() const { return !m_brush || m_space; }
    QRectF imageRect() const; // w pikselach urządzenia
    Q_INVOKABLE QSize fullSize() const;
    Q_INVOKABLE QRectF photoRect() const { const QRectF r = imageRect(); const double k = dpr(); return {r.topLeft() / k, r.size() / k}; } // we współrzędnych elementu
    int revision() const { return m_rev; } // rośnie przy każdym ruchu widoku
    Q_INVOKABLE void fit();
    Q_INVOKABLE void zoomTo(double z, QPointF at = QPointF(-1, -1));
signals:
    void documentChanged(); void viewChanged(); void toolChanged(); void cursorChanged();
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
    bool eventFilter(QObject *o, QEvent *e) override; // pióro: nacisk i gumka
private:
    QPointF toUv(QPointF p) const; void follow(QPointF p) { m_cursor = p; emit cursorChanged(); }
    void layout(); void refreshLut(); double dpr() const;
    friend class ViewRenderer;
    QPointer<Document> m_doc; double m_zoom = 1; bool m_fit = true; QPointF m_pos, m_grab, m_cursor; QSize m_last;
    QByteArray m_icc; Output::Display m_disp; int m_lutRev = 0, m_rev = 0; QMetaObject::Connection m_sc;
    bool m_brush = false, m_hide = false, m_space = false, m_drag = false; double m_size = 400, m_hard = .2, m_op = 1, m_flow = .3; int m_maskView = 0, m_target = -1, m_helper = 0, m_fsView = 0; bool m_penSeen = false, m_penDown = false, m_eraser = false, m_pf = true, m_ps = false; double m_pressure = 1; QPointer<QQuickWindow> m_win;
};
