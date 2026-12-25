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
#include <qpa/qwindowsysteminterface.h>
// Klika w prawdziwe okno programu i sprawdza skutki.
class T : public QObject {
    Q_OBJECT
    QTemporaryDir dir{QDir::currentPath() + "/lico-test-XXXXXX"}; // nie w ukrytym AppData
    QString raw; std::unique_ptr<QQmlApplicationEngine> en; QQuickWindow *w = nullptr; Document *doc = nullptr; Viewport *view = nullptr; PhotoModel *lib = nullptr;
    static QQuickItem *find(QQuickItem *i, const QString &n) { if (i->objectName() == n) return i; for (auto *c : i->childItems()) if (auto *r = find(c, n)) return r; return nullptr; }
    QQuickItem *item(const char *n) { return find(w->contentItem(), QString::fromLatin1(n)); }
    QPoint at(QQuickItem *i, double fx, double fy) { return i->mapToScene({i->width() * fx, i->height() * fy}).toPoint(); }
    void start() { en = std::make_unique<QQmlApplicationEngine>(); en->addImageProvider("thumb", new ThumbProvider); en->loadFromModule("Lico", "Main"); QVERIFY(!en->rootObjects().isEmpty()); w = qobject_cast<QQuickWindow *>(en->rootObjects().first()); const auto z = qEnvironmentVariable("LICO_SIZE").split('x'); if (z.size() == 2) w->resize(z[0].toInt(), z[1].toInt()); /* mały ekran, jak na maszynie CI */ doc = w->findChild<Document *>(); QVERIFY(doc); lib = w->findChild<PhotoModel *>(); QVERIFY(lib); view = qobject_cast<Viewport *>(item("view")); QVERIFY(view); w->requestActivate(); QVERIFY(QTest::qWaitForWindowExposed(w)); }
    static bool gone(const QString &p) { return !QFile::exists(p) || QFile::remove(p); } // QTRY_VERIFY liczy wyrażenie także po sukcesie
    void openRaw() { QMetaObject::invokeMethod(w, "openAny", Q_ARG(QVariant, QUrl::fromLocalFile(raw))); QTRY_VERIFY_WITH_TIMEOUT(doc->fullLoaded() && !doc->busy(), 30000); }
private slots:
    void initTestCase() { QQuickStyle::setStyle("Basic"); QStandardPaths::setTestModeEnabled(true); QSettings::setDefaultFormat(QSettings::IniFormat); QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dir.path()); QCoreApplication::setOrganizationName("LicoTest"); QCoreApplication::setApplicationName("LicoTest"); const QString src = qEnvironmentVariable("LICO_TEST_RAW"); QVERIFY(!src.isEmpty()); raw = dir.filePath(QStringLiteral("zdjęcie.dng")); QVERIFY(QFile::copy(src, raw)); start(); openRaw(); }
    void slidersShowPhotoValues() { QTRY_COMPARE(item("temp")->property("value").toDouble(), doc->param("temp")); QVERIFY(std::abs(doc->param("temp") - 5500) < 150); QCOMPARE(item("temp_text")->property("text").toString(), QString::number(doc->param("temp"))); }
    void dragSliderUndoRedo() {
        auto *s = item("exposure"); QTest::mousePress(w, Qt::LeftButton, {}, at(s, .5, .5)); for (double f : {.55, .6, .65}) QTest::mouseMove(w, at(s, f, .5), 20); QTest::mouseRelease(w, Qt::LeftButton, {}, at(s, .65, .5));
        const double e = doc->param("exposure"); QVERIFY2(e > 1 && e < 2, qPrintable(QString::number(e))); QCOMPARE(item("exposure_text")->property("text").toString(), QString::number(e, 'f', 2)); doc->flush(); QVERIFY(QFile::exists(raw + ".lico"));
        QTest::keyClick(w, Qt::Key_Z, Qt::ControlModifier); QCOMPARE(doc->param("exposure"), 0.0); QTRY_COMPARE(s->property("value").toDouble(), 0.0); QTest::keyClick(w, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier); QCOMPARE(doc->param("exposure"), e);
    }
    void typeValue() { auto *t = item("contrast_text"); QTest::mouseClick(w, Qt::LeftButton, {}, at(t, .8, .5)); QTest::keyClick(w, Qt::Key_A, Qt::ControlModifier); for (char c : {'-', '2', '5'}) QTest::keyClick(w, c); QTest::keyClick(w, Qt::Key_Return); QCOMPARE(doc->param("contrast"), -25.0); QTRY_COMPARE(item("contrast")->property("value").toDouble(), -25.0); }
    void zoomAndPan() {
        QVERIFY(view->fitted()); view->zoomTo(1); QCOMPARE(view->zoom(), 1.0); const QRectF a = view->imageRect(); const QPoint c = at(view, .5, .5);
        QTest::mousePress(w, Qt::LeftButton, {}, c); QTest::mouseMove(w, c + QPoint(30, 20)); QTest::mouseRelease(w, Qt::LeftButton, {}, c + QPoint(30, 20)); const double r = w->effectiveDevicePixelRatio(); QCOMPARE(view->imageRect().topLeft() - a.topLeft(), QPointF(30, 20) * r); view->fit(); QVERIFY(view->fitted());
    }
    int previewVsExport() { // GPU kontra ścieżka eksportu: największa różnica
        QTest::mouseMove(w, QPoint(3, 3)); /* obrys pędzla nie może wejść w punkt pomiaru */ if (!QTest::qWaitFor([&] { return doc->settled(); }, 10000)) return 998; QTest::qWait(120); w->grabWindow(); const QImage g = w->grabWindow().convertToFormat(QImage::Format_RGB888); const QString p = dir.filePath("e.jpg"); if (!Output::save(*doc->image(), doc->edit(), {p, 0, Output::SRGB, 100}).isEmpty()) return 999; const QImage e(p); const QPointF o = view->mapToScene({0, 0}) * w->effectiveDevicePixelRatio(); const QRectF r = view->imageRect(); int mx = 0;
        for (double fy : {.25, .75}) for (int i = 0; i < 6; i++) { const double fx = (2 * i + 1) / 12.; QColor a = g.pixelColor((o + r.topLeft() + QPointF(fx * r.width(), fy * r.height())).toPoint()), b = e.pixelColor(int(fx * e.width()), int(fy * e.height())); mx = std::max({mx, std::abs(a.red() - b.red()), std::abs(a.green() - b.green()), std::abs(a.blue() - b.blue())}); }
        return mx;
    }
    void previewMatchesExport() { if (QGuiApplication::platformName() == "offscreen") QSKIP("wymaga prawdziwego okna"); QTest::qWait(300); const int d = previewVsExport(); QVERIFY2(d <= 5, qPrintable(QString::number(d))); }
    void shotForReview() { const QString p = qEnvironmentVariable("LICO_SHOT"); if (p.isEmpty()) QSKIP("bez zrzutu"); auto *x = w->findChild<QObject *>("export"); QVERIFY(x); w->grabWindow().save(p + "_main.png"); QMetaObject::invokeMethod(x, "open"); QTest::qWait(500); w->grabWindow().save(p + "_export.png"); QMetaObject::invokeMethod(x, "close"); }
    void exportNeverOverwritesOriginal() { QFile f(raw); QVERIFY(f.open(QIODevice::ReadOnly)); const auto before = f.readAll(); QSignalSpy s(doc, &Document::message); doc->exportTo(QUrl::fromLocalFile(raw), 0, 0, 90); QCOMPARE(s.count(), 1); f.seek(0); QCOMPARE(f.readAll(), before); }
    void exportFromUi() { const QString p = dir.filePath("wynik.tif"); QSignalSpy s(doc, &Document::message); doc->exportTo(QUrl::fromLocalFile(p), 600, 2, 95); QVERIFY(s.wait(20000)); QCOMPARE(s.first().first().toString(), QStringLiteral("Zapisano wynik.tif")); QVERIFY(QFile::exists(p) && !QFile::exists(p + ".part")); }
    void settingsSurviveRestart() { const double e = doc->param("exposure"); en.reset(); start(); openRaw(); QCOMPARE(doc->param("exposure"), e); QCOMPARE(doc->param("contrast"), -25.0); QVERIFY(!doc->canUndo()); }
    void rapidSwitching() { for (int i = 0; i < 5; i++) doc->open(QUrl::fromLocalFile(raw)); QTRY_VERIFY_WITH_TIMEOUT(doc->fullLoaded() && !doc->busy(), 30000); doc->open(QUrl::fromLocalFile(dir.filePath("brak.arw"))); QTRY_VERIFY(!doc->busy()); QVERIFY(!doc->ready()); }
    // ——— warstwy ———
    void clickItem(const char *n, double fx = .5, double fy = .5) { auto *i = item(n); QVERIFY2(i, n); QTest::mouseClick(w, Qt::LeftButton, {}, at(i, fx, fy)); }
    QQuickItem *popItem(const char *n) { return find(w->contentItem()->parentItem() ? w->contentItem()->parentItem() : w->contentItem(), QString::fromLatin1(n)); }
    void addVia(int type) { clickItem("addLayer"); QQuickItem *i = nullptr; QTRY_VERIFY((i = popItem(qPrintable(QStringLiteral("add%1").arg(type)))) && i->isVisible()); QTest::qWait(80); QTest::mouseClick(w, Qt::LeftButton, {}, at(i, .5, .5)); }
    void editTab() {
        openRaw(); doc->reset(); clickItem("tab_edit"); QCOMPARE(w->property("mode").toString(), QStringLiteral("edit")); QVERIFY(doc->ready()); QCOMPARE(doc->layerType(), -1);
        addVia(0); QCOMPARE(doc->layerType(), 0); QCOMPARE(doc->layers()->rowCount(), 1); QTest::qWait(150);
        auto *c = item("curve"); QVERIFY(c); QTest::mousePress(w, Qt::LeftButton, {}, at(c, .5, .5)); QTest::mouseMove(w, at(c, .5, .3), 20); QTest::mouseRelease(w, Qt::LeftButton, {}, at(c, .5, .3)); QCOMPARE(doc->curve(0).size(), 3); QVERIFY(std::abs(doc->curve(0)[1].toPointF().y() - .7) < .02); const int d = previewVsExport(); QVERIFY2(d <= 5, qPrintable(QString::number(d)));
        QTest::keyClick(w, Qt::Key_Z, Qt::ControlModifier); QCOMPARE(doc->curve(0).size(), 2); QTest::keyClick(w, Qt::Key_Y, Qt::ControlModifier); QCOMPARE(doc->curve(0).size(), 3);
        QTest::qWait(500); QTest::mouseDClick(w, Qt::LeftButton, {}, at(c, .5, .3)); QCOMPARE(doc->curve(0).size(), 2); QTest::keyClick(w, Qt::Key_Z, Qt::ControlModifier); QCOMPARE(doc->curve(0).size(), 3);
    }
    void allBlendModesMatchExport() {
        addVia(4); QCOMPARE(doc->layerType(), 4); QVERIFY(doc->hasMask()); doc->fillMask(true); doc->setLayerColor(QColor(200, 110, 90)); int worst = 0; for (int m = 0; m < 18; m++) { doc->setLayerMode(m); const int d = previewVsExport(); QVERIFY2(d <= 5, qPrintable(Layer::modeNames()[m] + u' ' + QString::number(d))); worst = std::max(worst, d); } qInfo("najwieksza roznica %d/255", worst); doc->setLayerMode(10); doc->setParam("L.op", 40); doc->commit(); }
    void allTypesTogetherMatchExport() {
        addVia(1); doc->setParam("L.0", 20); doc->setParam("L.1", 1.3); doc->setParam("L.7", 230); doc->commit(); addVia(3); for (int i = 0; i < 36; i++) doc->setParam(QStringLiteral("L.%1").arg(i), (i * 37) % 60 - 30); doc->commit(); int d = previewVsExport(); QVERIFY2(d <= 5, qPrintable(QString::number(d))); addVia(2); doc->setParam("L.7", 60); doc->setParam("L.op", 70); doc->commit(); d = previewVsExport(); QVERIFY2(d <= 5, qPrintable(QString::number(d))); QCOMPARE(doc->layers()->rowCount(), 5);
    }
    void paintMask() { // malowanie myszą po zdjęciu, na warstwie czarno-białej bez maski
        QVERIFY(!doc->hasMask()); QTest::keyClick(w, Qt::Key_B); QVERIFY(view->property("brush").toBool()); view->setProperty("brushSize", 260.); view->setProperty("brushFlow", 1.); view->setProperty("brushHardness", .5); view->setProperty("brushOpacity", 1.); const QRectF r = view->imageRect(); const double k = w->effectiveDevicePixelRatio(); auto pt = [&](double fx, double fy) { return view->mapToScene({(r.x() + fx * r.width()) / k, (r.y() + fy * r.height()) / k}).toPoint(); };
        QTest::mousePress(w, Qt::LeftButton, {}, pt(.1, .25)); for (int i = 1; i <= 8; i++) QTest::mouseMove(w, pt(.1 + i * .05, .25), 5); QVERIFY(doc->stroking()); QTest::mouseRelease(w, Qt::LeftButton, {}, pt(.5, .25)); QVERIFY(!doc->stroking()); QVERIFY(doc->hasMask());
        const auto &m = doc->edit().layers.back().mask; std::vector<float> l(1000); m->row(250, 1000, 1000, l.data()); QVERIFY(l[250] > .99 && l[900] == 0); m->row(900, 1000, 1000, l.data()); QVERIFY(l[250] == 0); int d = previewVsExport(); QVERIFY2(d <= 5, qPrintable(QString::number(d)));
        QTest::keyClick(w, Qt::Key_X); QVERIFY(view->property("brushHide").toBool()); QTest::mousePress(w, Qt::LeftButton, {}, pt(.25, .25)); QTest::mouseRelease(w, Qt::LeftButton, {}, pt(.25, .25)); doc->edit().layers.back().mask->row(250, 1000, 1000, l.data()); QVERIFY(l[250] == 0 && l[450] > .9); d = previewVsExport(); QVERIFY2(d <= 5, qPrintable(QString::number(d)));
        QTest::keyClick(w, Qt::Key_Z, Qt::ControlModifier); doc->edit().layers.back().mask->row(250, 1000, 1000, l.data()); QVERIFY(l[250] > .99); d = previewVsExport(); QVERIFY2(d <= 5, qPrintable(QString::number(d))); QTest::keyClick(w, Qt::Key_I, Qt::ControlModifier); doc->edit().layers.back().mask->row(250, 1000, 1000, l.data()); QVERIFY(l[250] < .01 && l[900] == 1); d = previewVsExport(); QVERIFY2(d <= 5, qPrintable(QString::number(d))); QTest::keyClick(w, Qt::Key_X);
        const QRectF a = view->imageRect(); QTest::keyPress(w, Qt::Key_Space); QTest::mousePress(w, Qt::LeftButton, {}, pt(.5, .5)); QTest::mouseMove(w, pt(.5, .5) + QPoint(25, 0)); QTest::mouseRelease(w, Qt::LeftButton, {}, pt(.5, .5) + QPoint(25, 0)); QTest::keyRelease(w, Qt::Key_Space); QVERIFY(view->imageRect().x() > a.x() + 20); view->fit(); QVERIFY(!view->panning());
    }
    void layerListActions() {
        auto name = [&](int r) { return doc->layers()->data(doc->layers()->index(r), LayerModel::Name).toString(); }; const QString top = name(0), second = name(1); const QPoint a = at(item("layer0"), .5, .5), b = at(item("layer1"), .5, .8); QTest::mousePress(w, Qt::LeftButton, {}, a); for (int i = 1; i <= 6; i++) QTest::mouseMove(w, a + (b - a) * i / 6, 15); QTest::mouseRelease(w, Qt::LeftButton, {}, b); QCOMPARE(name(0), second); QCOMPARE(name(1), top); QTest::keyClick(w, Qt::Key_Z, Qt::ControlModifier); QCOMPARE(name(0), top);
        const int n = doc->layers()->rowCount(); QTest::keyClick(w, Qt::Key_J, Qt::ControlModifier); QCOMPARE(doc->layers()->rowCount(), n + 1); QTest::keyClick(w, Qt::Key_Delete); QCOMPARE(doc->layers()->rowCount(), n); QTest::qWait(150); clickItem("eye0"); QVERIFY(!doc->layers()->data(doc->layers()->index(0), LayerModel::On).toBool()); int d = previewVsExport(); QVERIFY2(d <= 5, qPrintable(QString::number(d)));
        const int pos = doc->historyPos(); QVERIFY(pos > 8); QCOMPARE(doc->history().size(), pos + 1); doc->jump(1); QCOMPARE(doc->layers()->rowCount(), 0); doc->jump(pos); QCOMPARE(doc->layers()->rowCount(), n); QTest::qWait(150); clickItem("eye0"); QTest::keyClick(w, Qt::Key_5); QCOMPARE(view->property("brushOpacity").toDouble(), .5);
    }
    void shotEdit() { const QString p = qEnvironmentVariable("LICO_SHOT"); if (p.isEmpty()) QSKIP("bez zrzutu"); QTest::qWait(300); w->grabWindow().save(p + "_edit.png"); const QSize z = w->size(); w->resize(980, 700); QTest::qWait(400); w->grabWindow().save(p + "_small.png"); w->resize(z); QTest::qWait(300); }
    void layersSurviveRestart() { const Edit e = doc->edit(); doc->flush(); QVERIFY(QFile::exists(raw + ".lico-maski")); en.reset(); start(); openRaw(); QCOMPARE(doc->edit().layers.size(), e.layers.size()); for (size_t i = 0; i < e.layers.size(); i++) { QCOMPARE(doc->edit().layers[i].name, e.layers[i].name); QVERIFY(doc->edit().layers[i].v == e.layers[i].v && doc->edit().layers[i].curve == e.layers[i].curve); QCOMPARE(!!doc->edit().layers[i].mask, !!e.layers[i].mask); }
        clickItem("tab_edit"); int d = previewVsExport(); QVERIFY2(d <= 5, qPrintable(QString::number(d))); while (doc->layers()->rowCount()) doc->removeLayer(); doc->flush(); QVERIFY(!QFile::exists(raw + ".lico-maski")); clickItem("tab_develop"); }
    // ——— dodge & burn ———
    QPoint onPhoto(double fx, double fy) { const QRectF r = view->imageRect(); const double k = w->effectiveDevicePixelRatio(); return view->mapToScene({(r.x() + fx * r.width()) / k, (r.y() + fy * r.height()) / k}).toPoint(); }
    void drag(double x0, double y0, double x1, double y1) { QTest::mousePress(w, Qt::LeftButton, {}, onPhoto(x0, y0)); for (int i = 1; i <= 8; i++) QTest::mouseMove(w, onPhoto(x0 + (x1 - x0) * i / 8, y0 + (y1 - y0) * i / 8), 4); QTest::mouseRelease(w, Qt::LeftButton, {}, onPhoto(x1, y1)); }
    static float maskAt(const MaskPtr &m, double fx, double fy) { if (!m) return -1; std::vector<float> l(1000); m->row(int(fy * 1000), 1000, 1000, l.data()); return l[size_t(fx * 1000)]; }
#define SAME() do { const int d_ = previewVsExport(); QVERIFY2(d_ <= 5, qPrintable(QString::number(d_))); } while (0)
    void dbMacroAndMicro() {
        clickItem("tab_db"); QCOMPARE(w->property("mode").toString(), QStringLiteral("db")); QVERIFY(view->property("brush").toBool()); QCOMPARE(view->property("target").toInt(), 0); QCOMPARE(view->property("brushFlow").toDouble(), .02); view->setProperty("brushSize", 300.); view->setProperty("brushFlow", .5);
        drag(.1, .25, .4, .25); const auto &db = doc->edit().db; QVERIFY(db.mask[0] && !db.mask[1] && !db.mask[2]); QVERIFY(maskAt(db.mask[0], .25, .25) > .9); SAME();
        QTest::keyClick(w, Qt::Key_X); QCOMPARE(view->property("target").toInt(), 1); drag(.6, .75, .9, .75); QVERIFY(db.mask[1]); QCOMPARE(maskAt(db.mask[1], .25, .25), 0.f); SAME();
        clickItem("level1"); QCOMPARE(view->property("target").toInt(), 4); QCOMPARE(view->property("brushSize").toDouble(), 70.); const auto macro = db.mask; clickItem("dbTool0"); view->setProperty("brushSize", 90.); view->setProperty("brushFlow", 1.); drag(.25, .25, .26, .25); QVERIFY(db.mask[2]); QVERIFY(db.mask[0] == macro[0] && db.mask[1] == macro[1]); SAME();
        clickItem("dbTool2"); drag(.2, .25, .3, .25); QVERIFY(maskAt(db.mask[2], .25, .25) < .01); QVERIFY(db.mask[0] == macro[0] && db.mask[1] == macro[1]); SAME(); // gumka mikro nie rusza makro
        QTest::keyClick(w, Qt::Key_Z, Qt::ControlModifier); QVERIFY(maskAt(db.mask[2], .25, .25) > .9); SAME(); clickItem("level0"); QCOMPARE(view->property("brushSize").toDouble(), 300.);
    }
    void dbPanel() {
        doc->setParam("D.0", 150); doc->setParam("D.split", 4); doc->commit(); SAME(); clickItem("dbOn"); QVERIFY(!doc->dbOn(0)); SAME(); QSignalSpy s(doc, &Document::message); const auto before = doc->edit().db.mask[0]; drag(.5, .5, .6, .5); QVERIFY(doc->edit().db.mask[0] == before); QCOMPARE(s.count(), 1); clickItem("dbOn"); QVERIFY(doc->dbOn(0));
        clickItem("dbTool0"); auto *c = item("dbCurve"); QVERIFY(c); QTest::mousePress(w, Qt::LeftButton, {}, at(c, .5, .36)); QTest::mouseMove(w, at(c, .5, .25), 20); QTest::mouseRelease(w, Qt::LeftButton, {}, at(c, .5, .25)); QVERIFY(std::abs(doc->edit().db.curve[0][1].y() - .75) < .03); SAME();
        clickItem("tab_develop"); doc->setParam("exposure", .7); doc->setParam("temp", 6500); doc->commit(); SAME(); doc->undo(); clickItem("tab_db");
        const QString p = qEnvironmentVariable("LICO_SHOT"); for (int h : {1, 2}) { clickItem(h == 1 ? "helper1" : "helper2"); QTest::qWait(150); const QImage g = w->grabWindow(); const QColor k = g.pixelColor((QPointF(onPhoto(.75, .75)) * w->effectiveDevicePixelRatio()).toPoint()); QVERIFY(std::abs(k.red() - k.blue()) <= 2); if (!p.isEmpty()) g.save(p + QStringLiteral("_db%1.png").arg(h)); } clickItem("helper0");
    }
    void penPressure() { // symulowane pióro: słaby nacisk maluje słabiej, odwrócone pióro to gumka
        const QPointingDevice pen("pioro", 77, QInputDevice::DeviceType::Stylus, QPointingDevice::PointerType::Pen, QInputDevice::Capability::Position | QInputDevice::Capability::Pressure, 1, 1, QString(), QPointingDeviceUniqueId::fromNumericId(5)), rub("gumka", 78, QInputDevice::DeviceType::Stylus, QPointingDevice::PointerType::Eraser, QInputDevice::Capability::Position | QInputDevice::Capability::Pressure, 1, 1, QString(), QPointingDeviceUniqueId::fromNumericId(6));
        auto send = [&](const QPointingDevice &d, QPoint q, Qt::MouseButtons b, double pr) { QWindowSystemInterface::handleTabletEvent(w, &d, q, w->mapToGlobal(QPointF(q)), b, pr, 0, 0, 0, 0, 0, {}); QCoreApplication::processEvents(); }; auto line = [&](const QPointingDevice &d, double y, double pr) { send(d, onPhoto(.55, y), Qt::LeftButton, pr); for (int i = 1; i <= 10; i++) send(d, onPhoto(.55 + i * .03, y), Qt::LeftButton, pr); QVERIFY(doc->stroking()); send(d, onPhoto(.85, y), Qt::NoButton, 0); QVERIFY(!doc->stroking()); };
        doc->clearDb(0); view->setProperty("brushSize", 120.); view->setProperty("brushFlow", .2); QCOMPARE(view->property("target").toInt(), 0); line(pen, .2, .15); line(pen, .5, 1); const auto &m = doc->edit().db.mask; const float weak = maskAt(m[0], .7, .2), strong = maskAt(m[0], .7, .5); QVERIFY2(weak > .02 && strong > weak * 2.5, qPrintable(QStringLiteral("%1 %2").arg(weak).arg(strong))); QVERIFY(view->property("pen").toBool()); view->setProperty("brushFlow", 1.); line(rub, .5, 1); QVERIFY(maskAt(m[0], .7, .5) < .01); QVERIFY(maskAt(m[0], .7, .2) > .02); SAME();
        QTest::qWait(100); const QString p = qEnvironmentVariable("LICO_SHOT"); if (!p.isEmpty()) w->grabWindow().save(p + "_db.png");
    }
    void dbSurvivesRestart() { const auto e = doc->edit().db; doc->flush(); en.reset(); start(); openRaw(); const auto &g = doc->edit().db; QVERIFY(g.strength == e.strength && g.curve == e.curve && g.split == e.split); for (int i = 0; i < 4; i++) QCOMPARE(!!g.mask[i], !!e.mask[i]); SAME(); doc->clearDb(0); doc->clearDb(1); SAME(); clickItem("tab_develop"); }
    // ——— retusz ———
    QImage own(double fx, double fy) { doc->flush(); const auto &p = doc->prepared(); const auto &im = *doc->image(); QImage o(1, 1, QImage::Format_RGBA16FPx4); memcpy(o.bits(), p.rt ? p.rt->px(im, int(fx * im.width), int(fy * im.height)) : &im.px[(size_t(fy * im.height) * im.width + int(fx * im.width)) * 4], 8); return o; }
    void rtHealAndClone() {
        clickItem("tab_retouch"); QCOMPARE(w->property("mode").toString(), QStringLiteral("retouch")); QCOMPARE(view->property("target").toInt(), 10); const int n0 = doc->historyPos(); drag(.24, .3, .26, .3); QCOMPARE(doc->edit().rt.spots.size(), size_t(1)); QCOMPARE(doc->historyPos(), n0 + 1); SAME();
        QTest::keyClick(w, Qt::Key_S); QCOMPARE(view->property("target").toInt(), 11); QSignalSpy s(doc, &Document::message); drag(.7, .25, .72, .25); QCOMPARE(s.count(), 1); QCOMPARE(doc->edit().rt.spots.size(), size_t(1)); // klon bez źródła tylko podpowiada
        QTest::mouseClick(w, Qt::LeftButton, Qt::AltModifier, onPhoto(1 / 12., .25)); QCOMPARE(doc->sourceMode(), 1); const QImage dark = own(1 / 12., .25), light = own(9 / 12., .25); QVERIFY(dark != light); QTest::mouseMove(w, onPhoto(.7, .25)); QVERIFY(item("sourceMark")->isVisible()); drag(9 / 12., .25, 9 / 12. + .01, .25); QCOMPARE(doc->sourceMode(), 2); const QImage now = own(9 / 12., .25); QVERIFY(std::abs(now.pixelColor(0, 0).greenF() - dark.pixelColor(0, 0).greenF()) < .01); SAME();
        QTest::qWait(100); const QString p = qEnvironmentVariable("LICO_SHOT"); if (!p.isEmpty()) w->grabWindow().save(p + "_rt.png");
        QTest::keyClick(w, Qt::Key_Z, Qt::ControlModifier); QVERIFY(own(9 / 12., .25) == light); SAME(); QTest::keyClick(w, Qt::Key_Y, Qt::ControlModifier); QVERIFY(own(9 / 12., .25) == now); SAME();
        clickItem("rtTool4"); view->setProperty("brushSize", 400.); drag(.7, .25, .8, .25); QVERIFY(own(9 / 12., .25) == light); SAME(); clickItem("rtOn"); QVERIFY(!doc->retouchOn()); SAME(); clickItem("rtOn");
    }
    void rtToneAndTexture() {
        clickItem("rtTool2"); view->setProperty("brushFlow", 1.); drag(.1, .5, .9, .5); QVERIFY(doc->edit().rt.tone); QVERIFY(maskAt(doc->edit().rt.tone, .5, .5) > .9); doc->setParam("R.smooth", 2.5); doc->setParam("R.strength", 100); doc->commit(); SAME(); clickItem("rtTool3"); drag(.55, .75, .6, .75); QCOMPARE(int(doc->edit().rt.spots.back()->type), int(Spot::Texture)); SAME();
        const QString p = qEnvironmentVariable("LICO_SHOT"); for (int i : {1, 2}) { clickItem(i == 1 ? "fsView1" : "fsView2"); QTest::qWait(150); QTRY_VERIFY(doc->settled()); QTest::qWait(150); const QImage g = w->grabWindow(); if (!p.isEmpty()) g.save(p + QStringLiteral("_fs%1.png").arg(i)); const QColor k = g.pixelColor((QPointF(onPhoto(.25, .75)) * w->effectiveDevicePixelRatio()).toPoint()); if (i == 2) QVERIFY2(std::abs(k.red() - 128) < 12 && k.red() == k.green(), qPrintable(k.name())); } clickItem("fsView0"); SAME();
        clickItem("rtTool4"); const size_t n = doc->edit().rt.spots.size(); drag(.4, .5, .6, .5); QVERIFY(maskAt(doc->edit().rt.tone, .5, .5) < .01); QCOMPARE(doc->edit().rt.spots.size(), n + 1); SAME(); QTest::keyClick(w, Qt::Key_Z, Qt::ControlModifier); QVERIFY(maskAt(doc->edit().rt.tone, .5, .5) > .9); QCOMPARE(doc->edit().rt.spots.size(), n);
    }
    void rtWithOtherSteps() { clickItem("tab_db"); view->setProperty("brushFlow", 1.); drag(.2, .4, .8, .4); SAME(); clickItem("tab_develop"); doc->setParam("exposure", .4); doc->commit(); SAME(); clickItem("tab_edit"); addVia(1); doc->setParam("L.1", 1.2); doc->commit(); SAME(); }
    void rtSurvivesRestart() { const auto e = doc->edit().rt; doc->flush(); en.reset(); start(); openRaw(); const auto &g = doc->edit().rt; QCOMPARE(g.spots.size(), e.spots.size()); QVERIFY(g.tone && g.smooth == e.smooth); SAME(); clickItem("tab_retouch"); clickItem("rtClear"); QVERIFY(!doc->retouchUsed()); doc->clearDb(0); while (doc->layers()->rowCount()) doc->removeLayer(); doc->reset(); SAME(); doc->flush(); QVERIFY(!Sidecar::load(raw).root["retouch"].toObject()["spots"].toArray().size()); QVERIFY(Mask::load(raw).isEmpty()); clickItem("tab_develop"); }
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
