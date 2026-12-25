#pragma once
#include "Output.h"
#include <QObject>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <QVariant>
#include <QtQml/qqmlregistration.h>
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
    const Develop &develop() const { return m_dev; }
    bool fullLoaded() const { return m_img && !m_img->half; }

    Q_INVOKABLE void open(const QUrl &url);
    Q_INVOKABLE double param(const QString &n) { auto *f = m_dev.field(n); return f ? *f : 0; }
    Q_INVOKABLE double defaultParam(const QString &n) { Develop d = m_def; auto *f = d.field(n); return f ? *f : 0; }
    Q_INVOKABLE void setParam(const QString &n, double v);
    Q_INVOKABLE void commit();
    Q_INVOKABLE void reset();
    Q_INVOKABLE void undo() { step(-1); }
    Q_INVOKABLE void redo() { step(1); }
    Q_INVOKABLE QUrl exportName(const QString &ext) const;
    Q_INVOKABLE void exportTo(const QUrl &url, int longSide, int space, int quality);
signals:
    void imageChanged(); void busyChanged(); void paramsChanged(); void histogramChanged();
    void saved(const QString &path); // zmieniły się ustawienia lub miniatura
    void message(const QString &text);
private:
    void step(int d); void changed(); void updateHistogram(); void jobs(int d); void saveSidecar(); void updateThumb();
    void loaded(RawPtr img, const QString &err);
    QString m_path, m_name; RawPtr m_img; QImage m_preview; Develop m_dev, m_def; std::vector<Develop> m_hist; int m_pos = -1, m_rev = 0, m_jobs = 0, m_gen = 0;
    std::shared_ptr<std::atomic<int>> m_want = std::make_shared<std::atomic<int>>(0);
    QVariantList m_histo; QTimer m_ht, m_tt; QThreadPool m_pool;
};
