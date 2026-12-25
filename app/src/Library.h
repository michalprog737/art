#pragma once
#include <QAbstractListModel>
#include <QDateTime>
#include <QFileSystemWatcher>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <QtQml/qqmlregistration.h>
#include <atomic>
#include <memory>
// Zdjęcia RAW z jednego folderu: filtr, sortowanie, zaznaczenie, oceny.
class PhotoModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString folder READ folder NOTIFY folderChanged)
    Q_PROPERTY(QString folderName READ folderName NOTIFY folderChanged)
    Q_PROPERTY(int count READ rowsShown NOTIFY viewChanged)
    Q_PROPERTY(int total READ total NOTIFY viewChanged)
    Q_PROPERTY(int selected READ selected NOTIFY selectionChanged)
    Q_PROPERTY(int currentRow READ currentRow NOTIFY selectionChanged)
    Q_PROPERTY(QStringList cameras READ cameras NOTIFY camerasChanged)
    Q_PROPERTY(QString camera READ camera WRITE setCamera NOTIFY viewChanged)
    Q_PROPERTY(int minRating READ minRating WRITE setMinRating NOTIFY viewChanged)
    Q_PROPERTY(int sorting READ sorting WRITE setSorting NOTIFY viewChanged)
public:
    enum Role { Name = Qt::UserRole + 1, Path, Camera, Rating, Edited, Thumb, Selected };
    explicit PhotoModel(QObject *p = nullptr);
    ~PhotoModel() override;
    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : int(m_view.size()); }
    QVariant data(const QModelIndex &i, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    QString folder() const { return m_folder; }
    QString folderName() const;
    int rowsShown() const { return int(m_view.size()); }
    int total() const { return int(m_all.size()); }
    int selected() const;
    int currentRow() const { return rowOf(m_current); }
    QStringList cameras() const { return m_cameras; }
    QString camera() const { return m_camera; }
    int minRating() const { return m_min; }
    int sorting() const { return m_sort; }
    void setCamera(const QString &c) { if (c != m_camera) { m_camera = c; rebuild(); } }
    void setMinRating(int r) { if (r != m_min) { m_min = r; rebuild(); } }
    void setSorting(int s) { if (s != m_sort) { m_sort = s; rebuild(); } }

    Q_INVOKABLE void openFolder(const QString &path);
    Q_INVOKABLE void openUrl(const QUrl &url);           // folder albo plik (wtedy jego folder)
    Q_INVOKABLE void restore();                          // ostatnio używany folder
    Q_INVOKABLE void click(int row, int modifiers);      // Ctrl przełącza, Shift zaznacza zakres
    Q_INVOKABLE void pick(int row, int modifiers);       // pasek pod zdjęciem: otwarte zdjęcie zostaje otwarte
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE QStringList selectedPaths() const;       // w kolejności na ekranie
    Q_INVOKABLE QStringList visiblePaths() const;
    Q_INVOKABLE QString currentPath() const { return m_current; }
    Q_INVOKABLE int step(int delta, bool extend = false);
    Q_INVOKABLE void rate(int stars);                    // całe zaznaczenie
    Q_INVOKABLE void rateRow(int row, int stars);
    Q_INVOKABLE QUrl urlAt(int row) const { return row >= 0 && row < rowsShown() ? QUrl::fromLocalFile(m_all[m_view[row]].path) : QUrl(); }
    Q_INVOKABLE QString pathAt(int row) const { return urlAt(row).toLocalFile(); }
    Q_INVOKABLE void refresh(const QString &path);       // po zmianie ustawień zdjęcia
    int rowOf(const QString &path) const;
signals:
    void folderChanged(); void viewChanged(); void selectionChanged(); void camerasChanged(); void message(const QString &text);
private:
    struct Item { QString path, name, camera, key = QStringLiteral("0"); QDateTime time; int rating = 0; bool sel = false; };
    static QStringList list(const QString &folder);
    void scan(); void rebuild(); void touch(int all, const QList<int> &roles); void setRating(int all, int stars);
    QString m_folder, m_current, m_anchor, m_camera; QStringList m_cameras; std::vector<Item> m_all; std::vector<int> m_view; int m_min = 0, m_sort = 0;
    QFileSystemWatcher m_watch; QTimer m_rescan; QThreadPool m_pool; std::shared_ptr<std::atomic<int>> m_gen = std::make_shared<std::atomic<int>>(0);
};
// Drzewo folderów spłaszczone do listy; podfoldery czytamy dopiero po rozwinięciu.
class FolderModel : public QAbstractListModel {
    Q_OBJECT
    QML_ELEMENT
public:
    enum Role { Name = Qt::UserRole + 1, Path, Depth, Expanded };
    explicit FolderModel(QObject *p = nullptr);
    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : int(m_rows.size()); }
    QVariant data(const QModelIndex &i, int role) const override;
    QHash<int, QByteArray> roleNames() const override { return {{Name, "name"}, {Path, "path"}, {Depth, "depth"}, {Expanded, "expanded"}}; }
    Q_INVOKABLE void toggle(int row);
    Q_INVOKABLE int reveal(const QString &path); // rozwija drzewo do folderu, zwraca wiersz
private:
    struct Row { QString name, path; int depth; bool open; };
    std::vector<Row> m_rows;
};
