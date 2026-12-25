#pragma once
#include "Output.h"
#include <QAbstractListModel>
#include <QObject>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <QtQml/qqmlregistration.h>
class Document;
class LayerModel : public QAbstractListModel { // od góry do dołu, jak na liście
    Q_OBJECT
    QML_ANONYMOUS
public:
    enum Role { Id = Qt::UserRole + 1, Name, Type, On, Opacity, MaskThumb };
    explicit LayerModel(Document *d);
    int rowCount(const QModelIndex &p = {}) const override;
    QVariant data(const QModelIndex &i, int role) const override;
    QHash<int, QByteArray> roleNames() const override { return {{Id, "layerId"}, {Name, "name"}, {Type, "type"}, {On, "on"}, {Opacity, "op"}, {MaskThumb, "maskThumb"}}; }
private:
    friend class Document; Document *d;
    mutable QHash<QString, QString> m_thumbs; // uid maski -> obrazek
};
class Document : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString name READ name NOTIFY imageChanged)
    Q_PROPERTY(QString path READ path NOTIFY imageChanged)
    Q_PROPERTY(QString info READ info NOTIFY imageChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY imageChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY paramsChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY paramsChanged)
    Q_PROPERTY(int revision READ revision NOTIFY paramsChanged)
    Q_PROPERTY(QVariantList histogram READ histogram NOTIFY histogramChanged)
    Q_PROPERTY(LayerModel *layers READ layers CONSTANT)
    Q_PROPERTY(QString activeLayer READ activeLayer WRITE setActiveLayer NOTIFY activeChanged)
    Q_PROPERTY(int activeRow READ activeRow NOTIFY paramsChanged)
    Q_PROPERTY(int layerType READ layerType NOTIFY paramsChanged) // -1: brak warstwy
    Q_PROPERTY(int layerMode READ layerMode NOTIFY paramsChanged)
    Q_PROPERTY(QString layerName READ layerName NOTIFY paramsChanged)
    Q_PROPERTY(bool hasMask READ hasMask NOTIFY paramsChanged)
    Q_PROPERTY(bool dbPainted READ dbPainted NOTIFY paramsChanged)
    Q_PROPERTY(QStringList modeNames READ modeNames CONSTANT)
    Q_PROPERTY(QStringList typeNames READ typeNames CONSTANT)
    Q_PROPERTY(QStringList history READ history NOTIFY historyChanged)
    Q_PROPERTY(int historyPos READ historyPos NOTIFY historyChanged)
public:
    explicit Document(QObject *p = nullptr);
    ~Document() override;
    QString name() const { return m_name; }
    QString path() const { return m_path; }
    QString info() const { return m_img ? m_img->camera + QStringLiteral("   ") + m_img->info : QString(); }
    bool ready() const { return !!m_img; }
    bool busy() const { return m_jobs > 0; }
    bool canUndo() const { return m_pos > 0; }
    bool canRedo() const { return m_pos + 1 < int(m_hist.size()); }
    int revision() const { return m_rev; }
    QVariantList histogram() const { return m_histo; }
    RawPtr image() const { return m_img; }
    QImage preview() const { return m_preview; }
    const Edit &edit() const { return m_ed; }
    bool fullLoaded() const { return m_img && !m_img->half; }
    LayerModel *layers() const { return m_layers; }
    QString activeLayer() const { return m_active; }
    void setActiveLayer(const QString &id);
    int activeRow() const { const int i = indexOf(m_active); return i < 0 ? -1 : int(m_ed.layers.size()) - 1 - i; }
    int layerType() const { auto *l = layer(); return l ? int(l->type) : -1; }
    int layerMode() const { auto *l = layer(); return l ? l->mode : 0; }
    QString layerName() const { auto *l = layer(); return l ? l->name : QString(); }
    bool hasMask() const { auto *l = layer(); return l && l->mask; }
    QStringList modeNames() const { return Layer::modeNames(); }
    QStringList typeNames() const { return Layer::typeNames(); }
    QStringList history() const { QStringList s; for (auto &h : m_hist) s << h.label; return s; }
    int historyPos() const { return m_pos; }

    Q_INVOKABLE void open(const QUrl &url);
    // klucze: parametry wywołania (np. "exposure") albo wybrana warstwa: "L.op", "L.0".."L.36"
    Q_INVOKABLE double param(const QString &n) const;
    Q_INVOKABLE double defaultParam(const QString &n) const;
    Q_INVOKABLE void setParam(const QString &n, double v);
    Q_INVOKABLE void commit(const QString &label = QString());
    Q_INVOKABLE void reset();
    Q_INVOKABLE void undo() { jump(m_pos - 1); }
    Q_INVOKABLE void redo() { jump(m_pos + 1); }
    Q_INVOKABLE void jump(int step);
    Q_INVOKABLE void addLayer(int type);
    Q_INVOKABLE void removeLayer();
    Q_INVOKABLE void duplicateLayer();
    Q_INVOKABLE void moveLayer(int fromRow, int toRow); // bez wpisu do historii: commit() po upuszczeniu
    Q_INVOKABLE void toggleLayer(int row);
    Q_INVOKABLE void renameLayer(int row, const QString &name);
    Q_INVOKABLE void setLayerMode(int mode);
    Q_INVOKABLE void setLayerColor(const QColor &c);
    Q_INVOKABLE QColor layerColor() const;
    Q_INVOKABLE QVariantList curve(int channel) const;
    Q_INVOKABLE void setCurve(int channel, const QVariantList &points);
    Q_INVOKABLE QVariantList curveLine(int channel, int samples) const;
    Q_INVOKABLE void fillMask(bool white);
    Q_INVOKABLE void invertMask();
    Q_INVOKABLE QUrl exportName(const QString &ext) const;
    Q_INVOKABLE void exportTo(const QUrl &url, int longSide, int space, int quality);
    // dodge & burn: krzywe mają kanały 10..13, parametry klucze "D.0".."D.3", "D.split", "D.protect"
    bool dbPainted() const { return m_ed.db.painted(); }
    Q_INVOKABLE bool dbOn(int level) const { return m_ed.db.on[level == 1]; }
    Q_INVOKABLE void setDbOn(int level, bool on);
    Q_INVOKABLE bool dbHasMask(int i) const { return i >= 0 && i < 4 && m_ed.db.mask[i]; }
    Q_INVOKABLE void clearDb(int level);
    Q_INVOKABLE void resetDbCurve(int i);
    std::shared_ptr<const DbStack> dbStack() const { return m_dbs; }
    // cel: -1 maska warstwy, 0..2 makro (rozjaśnianie, przyciemnianie, gumka), 3..5 mikro; promień w pikselach zdjęcia
    bool beginStroke(QPointF uv, BrushSet b, double pressure = 1, int target = -1);
    void strokeTo(QPointF uv, double pressure = 1);
    void endStroke();
    bool stroking() const { return !m_strokes.empty(); }
    void flush() { m_io.waitForDone(); } // czeka na zapis ustawień
signals:
    void imageChanged(); void busyChanged(); void paramsChanged(); void histogramChanged(); void activeChanged(); void historyChanged();
    void saved(const QString &path); // zmieniły się ustawienia lub miniatura
    void message(const QString &text);
private:
    friend class LayerModel;
    struct Step { Edit e; QString label; };
    MaskPtr *maskAt(int t) { if (t >= 0) return &m_ed.db.mask[t]; auto *l = layer(); return l ? &l->mask : nullptr; }
    std::pair<Layer::Curve *, bool> curveSlot(int c); // krzywa i czy należy do warstwy
    void rebuildDb();
    Layer *layer() { const int i = indexOf(m_active); return i < 0 ? nullptr : &m_ed.layers[i]; }
    const Layer *layer() const { return const_cast<Document *>(this)->layer(); }
    int indexOf(const QString &id) const { for (size_t i = 0; i < m_ed.layers.size(); i++) if (m_ed.layers[i].id == id) return int(i); return -1; }
    int fromRow(int r) const { const int n = int(m_ed.layers.size()); return r < 0 || r >= n ? -1 : n - 1 - r; }
    double *slot(const QString &n); void touchLayer(); void changed(); void updateHistogram(); void jobs(int d); void saveSidecar(); void updateThumb();
    void setEdit(const Edit &e); void setMask(MaskPtr m, const QString &label); void loaded(RawPtr img, const QString &err);
    QString m_path, m_name, m_active, m_label; RawPtr m_img; QImage m_preview; Edit m_ed; Develop m_def; std::vector<Step> m_hist; int m_pos = -1, m_rev = 0, m_jobs = 0, m_gen = 0;
    struct Active { int target; std::unique_ptr<Stroke> s; }; std::vector<Active> m_strokes; QString m_strokeLabel; std::shared_ptr<const DbStack> m_dbs; DbCache m_dbc; LayerModel *m_layers;
    std::shared_ptr<std::atomic<int>> m_want = std::make_shared<std::atomic<int>>(0), m_save = std::make_shared<std::atomic<int>>(0);
    QVariantList m_histo; QTimer m_ht, m_tt; QThreadPool m_pool, m_io;
};
