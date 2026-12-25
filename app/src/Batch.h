#pragma once
#include "Document.h"
#include "Library.h"
// Praca na wielu zdjęciach: synchronizacja, presety, eksport. Wszystko w tle, okno się nie zacina.
class Batch : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Document *document MEMBER m_doc NOTIFY changed)
    Q_PROPERTY(PhotoModel *photos MEMBER m_lib NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)         // trwa synchronizacja
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool exporting READ exporting NOTIFY progress)
    Q_PROPERTY(int done READ done NOTIFY progress)
    Q_PROPERTY(int total READ total NOTIFY progress)
    Q_PROPERTY(QString current READ current NOTIFY progress)
    Q_PROPERTY(QStringList presets READ presets NOTIFY presetsChanged)
public:
    explicit Batch(QObject *p = nullptr);
    ~Batch() override;
    bool busy() const { return m_busy; }
    bool canUndo() const { return !m_busy && !m_undo.empty(); }
    bool exporting() const { return m_total > 0; }
    int done() const { return m_done; }
    int total() const { return m_total; }
    QString current() const { return m_now; }
    QStringList presets() const { QStringList n; for (auto &p : m_presets) n << p.name; return n; }
    static QString presetDir();

    // groups: suma Pack::Group
    Q_INVOKABLE void sync(const QString &source, const QStringList &targets, int groups);
    Q_INVOKABLE void undoSync();
    Q_INVOKABLE bool savePreset(const QString &name, int groups); // z otwartego zdjęcia; ta sama nazwa zastępuje
    Q_INVOKABLE void applyPreset(int i, const QStringList &targets = {}); // bez listy: otwarte zdjęcie
    Q_INVOKABLE void removePreset(int i);
    Q_INVOKABLE void restorePreset();
    Q_INVOKABLE QString exportFolder(const QString &photo) const;
    Q_INVOKABLE static QString localPath(const QUrl &u) { return u.toLocalFile(); }
    Q_INVOKABLE static QString shownPath(const QString &p);
    // options: folder, ext ("jpg"/"tif"/"psd"), side, space, quality, replace, camera
    Q_INVOKABLE void exportPhotos(const QStringList &photos, const QVariantMap &options);
    Q_INVOKABLE void cancelExport() { *m_stop = true; }
    Q_INVOKABLE static QVariant setting(const QString &key, const QVariant &def);
    Q_INVOKABLE static void setSetting(const QString &key, const QVariant &v);
    void wait() { m_quick.waitForDone(); m_slow.waitForDone(); }
signals:
    void changed(); void progress(); void presetsChanged();
    void message(const QString &text, const QString &undo); // undo: "", "sync" albo "preset"
private:
    struct Preset { QString name, file; Pack pack; };
    void run(std::function<Pack()> make, const QStringList &targets, const QString &label); void finish(const QStringList &touched, const QString &label); void readPresets();
    Document *m_doc = nullptr; PhotoModel *m_lib = nullptr; bool m_busy = false; std::vector<Pack::Backup> m_undo; std::vector<Preset> m_presets; QByteArray m_removed; QString m_removedFile;
    int m_done = 0, m_total = 0; QString m_now; std::shared_ptr<std::atomic<bool>> m_stop = std::make_shared<std::atomic<bool>>(false); QThreadPool m_quick, m_slow;
};
