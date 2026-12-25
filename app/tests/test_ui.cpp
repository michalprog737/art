#include "Document.h"
#include "Viewport.h"
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QtTest>
// Klika w prawdziwe okno programu i sprawdza skutki.
class T : public QObject {
    Q_OBJECT
    QTemporaryDir dir; QString raw; std::unique_ptr<QQmlApplicationEngine> en; QQuickWindow *w = nullptr; Document *doc = nullptr; Viewport *view = nullptr;
    static QQuickItem *find(QQuickItem *i, const QString &n) { if (i->objectName() == n) return i; for (auto *c : i->childItems()) if (auto *r = find(c, n)) return r; return nullptr; }
    QQuickItem *item(const char *n) { return find(w->contentItem(), QString::fromLatin1(n)); }
    QPoint at(QQuickItem *i, double fx, double fy) { return i->mapToScene({i->width() * fx, i->height() * fy}).toPoint(); }
    void start() { en = std::make_unique<QQmlApplicationEngine>(); en->loadFromModule("Lico", "Main"); QVERIFY(!en->rootObjects().isEmpty()); w = qobject_cast<QQuickWindow *>(en->rootObjects().first()); doc = w->findChild<Document *>(); QVERIFY(doc); view = qobject_cast<Viewport *>(item("view")); QVERIFY(view); w->requestActivate(); QVERIFY(QTest::qWaitForWindowExposed(w)); }
    void openRaw() { doc->open(QUrl::fromLocalFile(raw)); QTRY_VERIFY_WITH_TIMEOUT(doc->fullLoaded() && !doc->busy(), 30000); }
private slots:
    void initTestCase() { QQuickStyle::setStyle("Basic"); const QString src = qEnvironmentVariable("LICO_TEST_RAW"); QVERIFY(!src.isEmpty()); raw = dir.filePath(QStringLiteral("zdjęcie.dng")); QVERIFY(QFile::copy(src, raw)); start(); openRaw(); }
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
    void cleanupTestCase() { en.reset(); }
};
QTEST_MAIN(T)
#include "test_ui.moc"
