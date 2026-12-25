#include "Document.h"
#include "Library.h"
#include "Sidecar.h"
#include "Thumbs.h"
#include "Viewport.h"
#include <QSettings>
#include <QPainter>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QtTest>
// Klika w prawdziwe okno programu i sprawdza skutki.
class T : public QObject {
    Q_OBJECT
    QTemporaryDir dir{QDir::currentPath() + "/lico-test-XXXXXX"}; // nie w ukrytym AppData
    QString raw; std::unique_ptr<QQmlApplicationEngine> en; QQuickWindow *w = nullptr; Document *doc = nullptr; Viewport *view = nullptr; PhotoModel *lib = nullptr;
    static QQuickItem *find(QQuickItem *i, const QString &n) { if (i->objectName() == n) return i; for (auto *c : i->childItems()) if (auto *r = find(c, n)) return r; return nullptr; }
    QQuickItem *item(const char *n) { return find(w->contentItem(), QString::fromLatin1(n)); }
    QPoint at(QQuickItem *i, double fx, double fy) { return i->mapToScene({i->width() * fx, i->height() * fy}).toPoint(); }
    void start() { en = std::make_unique<QQmlApplicationEngine>(); en->addImageProvider("thumb", new ThumbProvider); en->loadFromModule("Lico", "Main"); QVERIFY(!en->rootObjects().isEmpty()); w = qobject_cast<QQuickWindow *>(en->rootObjects().first()); doc = w->findChild<Document *>(); QVERIFY(doc); lib = w->findChild<PhotoModel *>(); QVERIFY(lib); view = qobject_cast<Viewport *>(item("view")); QVERIFY(view); w->requestActivate(); QVERIFY(QTest::qWaitForWindowExposed(w)); }
    static bool gone(const QString &p) { return !QFile::exists(p) || QFile::remove(p); } // QTRY_VERIFY liczy wyrażenie także po sukcesie
    void openRaw() { QMetaObject::invokeMethod(w, "openAny", Q_ARG(QVariant, QUrl::fromLocalFile(raw))); QTRY_VERIFY_WITH_TIMEOUT(doc->fullLoaded() && !doc->busy(), 30000); }
private slots:
    void initTestCase() { QQuickStyle::setStyle("Basic"); QStandardPaths::setTestModeEnabled(true); QSettings::setDefaultFormat(QSettings::IniFormat); QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path()); QCoreApplication::setOrganizationName("LicoTest"); QCoreApplication::setApplicationName("LicoTest"); const QString src = qEnvironmentVariable("LICO_TEST_RAW"); QVERIFY(!src.isEmpty()); raw = dir.filePath(QStringLiteral("zdjęcie.dng")); QVERIFY(QFile::copy(src, raw)); start(); openRaw(); }
    void slidersShowPhotoValues() { QTRY_COMPARE(item("temp")->property("value").toDouble(), doc->param("temp")); QVERIFY(std::abs(doc->param("temp") - 5500) < 150); QCOMPARE(item("temp_text")->property("text").toString(), QString::number(doc->param("temp"))); }
    void dragSliderUndoRedo() {
        auto *s = item("exposure"); QTest::mousePress(w, Qt::LeftButton, {}, at(s, .5, .5)); for (double f : {.55, .6, .65}) QTest::mouseMove(w, at(s, f, .5), 20); QTest::mouseRelease(w, Qt::LeftButton, {}, at(s, .65, .5));
        const double e = doc->param("exposure"); QVERIFY2(e > 1 && e < 2, qPrintable(QString::number(e))); QCOMPARE(item("exposure_text")->property("text").toString(), QString::number(e, 'f', 2)); QVERIFY(QFile::exists(raw + ".lico"));
        QTest::keyClick(w, Qt::Key_Z, Qt::ControlModifier); QCOMPARE(doc->param("exposure"), 0.0); QTRY_COMPARE(s->property("value").toDouble(), 0.0); QTest::keyClick(w, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier); QCOMPARE(doc->param("exposure"), e);
    }
    void typeValue() { auto *t = item("contrast_text"); QTest::mouseClick(w, Qt::LeftButton, {}, at(t, .8, .5)); QTest::keyClick(w, Qt::Key_A, Qt::ControlModifier); for (char c : {'-', '2', '5'}) QTest::keyClick(w, c); QTest::keyClick(w, Qt::Key_Return); QCOMPARE(doc->param("contrast"), -25.0); QTRY_COMPARE(item("contrast")->property("value").toDouble(), -25.0); }
    void zoomAndPan() {
        QVERIFY(view->fitted()); view->zoomTo(1); QCOMPARE(view->zoom(), 1.0); const QRectF a = view->imageRect(); const QPoint c = at(view, .5, .5);
        QTest::mousePress(w, Qt::LeftButton, {}, c); QTest::mouseMove(w, c + QPoint(30, 20)); QTest::mouseRelease(w, Qt::LeftButton, {}, c + QPoint(30, 20)); const double r = w->effectiveDevicePixelRatio(); QCOMPARE(view->imageRect().topLeft() - a.topLeft(), QPointF(30, 20) * r); view->fit(); QVERIFY(view->fitted());
    }
    void previewMatchesExport() { // GPU kontra ścieżka eksportu
        if (QGuiApplication::platformName() == "offscreen") QSKIP("wymaga prawdziwego okna");
        QTest::qWait(400); const QImage g = w->grabWindow().convertToFormat(QImage::Format_RGB888); const QString p = dir.filePath("e.jpg"); QCOMPARE(Output::save(*doc->image(), doc->develop(), {p, 0, Output::SRGB, 100}), QString()); const QImage e(p); const QPointF o = view->mapToScene({0, 0}) * w->effectiveDevicePixelRatio(); const QRectF r = view->imageRect(); int mx = 0;
        for (double fy : {.25, .75}) for (int i = 0; i < 6; i++) { const double fx = (2 * i + 1) / 12.; QColor a = g.pixelColor((o + r.topLeft() + QPointF(fx * r.width(), fy * r.height())).toPoint()), b = e.pixelColor(int(fx * e.width()), int(fy * e.height())); mx = std::max({mx, std::abs(a.red() - b.red()), std::abs(a.green() - b.green()), std::abs(a.blue() - b.blue())}); }
        QVERIFY2(mx <= 5, qPrintable(QString::number(mx)));
    }
    void shotForReview() { const QString p = qEnvironmentVariable("LICO_SHOT"); if (p.isEmpty()) QSKIP("bez zrzutu"); auto *x = w->findChild<QObject *>("export"); QVERIFY(x); w->grabWindow().save(p + "_main.png"); QMetaObject::invokeMethod(x, "open"); QTest::qWait(500); w->grabWindow().save(p + "_export.png"); QMetaObject::invokeMethod(x, "close"); }
    void exportNeverOverwritesOriginal() { QFile f(raw); QVERIFY(f.open(QIODevice::ReadOnly)); const auto before = f.readAll(); QSignalSpy s(doc, &Document::message); doc->exportTo(QUrl::fromLocalFile(raw), 0, 0, 90); QCOMPARE(s.count(), 1); f.seek(0); QCOMPARE(f.readAll(), before); }
    void exportFromUi() { const QString p = dir.filePath("wynik.tif"); QSignalSpy s(doc, &Document::message); doc->exportTo(QUrl::fromLocalFile(p), 600, 2, 95); QVERIFY(s.wait(20000)); QCOMPARE(s.first().first().toString(), QStringLiteral("Zapisano wynik.tif")); QVERIFY(QFile::exists(p) && !QFile::exists(p + ".part")); }
    void settingsSurviveRestart() { const double e = doc->param("exposure"); en.reset(); start(); openRaw(); QCOMPARE(doc->param("exposure"), e); QCOMPARE(doc->param("contrast"), -25.0); QVERIFY(!doc->canUndo()); }
    void rapidSwitching() { for (int i = 0; i < 5; i++) doc->open(QUrl::fromLocalFile(raw)); QTRY_VERIFY_WITH_TIMEOUT(doc->fullLoaded() && !doc->busy(), 30000); doc->open(QUrl::fromLocalFile(dir.filePath("brak.arw"))); QTRY_VERIFY(!doc->busy()); QVERIFY(!doc->ready()); }
    // ——— eksplorator ———
    QPoint cell(int r, double fx = .5, double fy = .4) { auto *g = item("grid"); auto *t = item(qPrintable(QStringLiteral("thumb%1").arg(r))); Q_UNUSED(g) return at(t, fx, fy); }
    void click(int r, Qt::KeyboardModifiers m = {}) { QTest::mouseClick(w, Qt::LeftButton, m, cell(r)); }
    void browse() {
        const QString d = dir.filePath("sesja ślubna"); QVERIFY(QDir().mkpath(d)); for (int i : {10, 2, 1, 3, 4, 5}) QVERIFY(QFile::copy(qEnvironmentVariable("LICO_TEST_RAW"), d + QStringLiteral("/DSC%1.dng").arg(i))); QFile j(d + "/nie.jpg"); QVERIFY(j.open(QIODevice::WriteOnly));
        lib->openFolder(d); QTest::mouseClick(w, Qt::LeftButton, {}, at(item("tab_browse"), .5, .5)); QCOMPARE(w->property("mode").toString(), QStringLiteral("browse")); QCOMPARE(lib->rowsShown(), 6);
        QStringList n; for (int i = 0; i < 6; i++) n << lib->data(lib->index(i), PhotoModel::Name).toString(); QCOMPARE(n.join(','), QStringLiteral("DSC1.dng,DSC2.dng,DSC3.dng,DSC4.dng,DSC5.dng,DSC10.dng"));
        QTRY_COMPARE(lib->cameras().join(','), QStringLiteral("ILCE-6300")); for (int i = 0; i < 6; i++) QTRY_COMPARE_WITH_TIMEOUT(item(qPrintable(QStringLiteral("thumb%1").arg(i)))->property("status").toInt(), 1, 20000);
    }
    void selection() { click(1); QCOMPARE(lib->selected(), 1); click(3, Qt::ShiftModifier); QCOMPARE(lib->selected(), 3); click(5, Qt::ControlModifier); QCOMPARE(lib->selected(), 4); click(2, Qt::ControlModifier); QCOMPARE(lib->selected(), 3); QTest::keyClick(w, Qt::Key_A, Qt::ControlModifier); QCOMPARE(lib->selected(), 6); click(0); QTest::keyClick(w, Qt::Key_Right); QCOMPARE(lib->currentRow(), 1); QCOMPARE(lib->selected(), 1); }
    void ratingAndFilter() {
        click(1); click(2, Qt::ControlModifier); QTest::keyClick(w, Qt::Key_4); QCOMPARE(lib->data(lib->index(1), PhotoModel::Rating).toInt(), 4); QCOMPARE(Sidecar::load(lib->urlAt(2).toLocalFile()).rating(), 4); QCOMPARE(lib->data(lib->index(0), PhotoModel::Rating).toInt(), 0);
        lib->setMinRating(3); QCOMPARE(lib->rowsShown(), 2); QTest::keyClick(w, Qt::Key_A, Qt::ControlModifier); QCOMPARE(lib->selected(), 2); lib->setMinRating(0); QCOMPARE(lib->rowsShown(), 6); lib->setSorting(2); QCOMPARE(lib->data(lib->index(0), PhotoModel::Name).toString(), QStringLiteral("DSC2.dng")); lib->setSorting(0);
    }
    void openAndEditUpdatesThumb() {
        const auto before = lib->data(lib->index(2), PhotoModel::Thumb).toString(); QTest::qWait(500); QTest::mouseDClick(w, Qt::LeftButton, {}, cell(2)); QCOMPARE(w->property("mode").toString(), QStringLiteral("develop")); QCOMPARE(doc->name(), QStringLiteral("DSC3.dng")); QTRY_VERIFY_WITH_TIMEOUT(doc->fullLoaded() && !doc->busy(), 30000);
        doc->setParam("exposure", -3); doc->commit(); QTRY_VERIFY(lib->data(lib->index(2), PhotoModel::Edited).toBool()); QVERIFY(lib->data(lib->index(2), PhotoModel::Thumb).toString() != before); QCOMPARE(Sidecar::load(doc->path()).rating(), 4);
        const QImage dark = Thumbs::get(doc->path()), plain = Thumbs::get(lib->urlAt(0).toLocalFile()); QVERIFY(!dark.isNull()); QCOMPARE(dark.size(), plain.size()); const QPoint p(dark.width() * 3 / 4, dark.height() / 4); QVERIFY(qGray(dark.pixel(p)) + 40 < qGray(plain.pixel(p)));
    }
    void stripAndKeysSwitchPhotos() { QTest::keyClick(w, Qt::Key_PageDown); QCOMPARE(doc->name(), QStringLiteral("DSC4.dng")); QTest::keyClick(w, Qt::Key_PageUp); QCOMPARE(doc->name(), QStringLiteral("DSC3.dng")); auto *s = item("strip"); QTRY_VERIFY(!s->property("moving").toBool()); QTest::mouseClick(w, Qt::LeftButton, {}, s->mapToScene({20, 40}).toPoint()); QCOMPARE(doc->name(), QStringLiteral("DSC1.dng")); QTRY_VERIFY_WITH_TIMEOUT(!doc->busy(), 30000); QCOMPARE(doc->param("exposure"), 0.0); }
    void newFilesAppear() { QVERIFY(QFile::copy(raw, lib->folder() + "/DSC6.dng")); QTRY_COMPARE(lib->total(), 7); QTRY_VERIFY(gone(lib->folder() + "/DSC6.dng")); /* Windows: plik bywa chwilowo zajęty odczytem */ QTRY_COMPARE(lib->total(), 6); QCOMPARE(lib->data(lib->index(1), PhotoModel::Rating).toInt(), 4); }
    void folderRemembered() { const QString f = lib->folder(); en.reset(); start(); lib->restore(); QCOMPARE(lib->folder(), f); QTRY_COMPARE(lib->data(lib->index(1), PhotoModel::Rating).toInt(), 4); FolderModel t; const int r = t.reveal(f); QVERIFY(r >= 0); QCOMPARE(t.data(t.index(r), FolderModel::Path).toString(), f); }
    void unreadableFile() { const QString p = lib->folder() + "/zepsuty.arw"; { QFile f(p); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("to nie jest RAW"); } QTRY_COMPARE(lib->total(), 7); QVERIFY(Thumbs::get(p).isNull()); const int r = lib->rowOf(p); QVERIFY(r >= 0); QSignalSpy s(doc, &Document::message); QMetaObject::invokeMethod(w, "openRow", Q_ARG(QVariant, r)); QVERIFY(s.wait(5000)); QVERIFY(!doc->ready()); QTRY_VERIFY(gone(p)); }
    void cleanupTestCase() { en.reset(); }
};
QTEST_MAIN(T)
#include "test_ui.moc"
