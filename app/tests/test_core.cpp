#include "Output.h"
#include "Sidecar.h"
#include <QColorSpace>
#include <QJsonArray>
#include <QtTest>
// Plik testowy: tests/make_dng.py; ścieżka w zmiennej LICO_TEST_RAW
class T : public QObject {
    Q_OBJECT
    RawPtr im;
    static glsl::vec3 patch(const QImage &q, int i, bool bottom) { const int x = (2 * i + 1) * q.width() / 12, y = q.height() * (bottom ? 3 : 1) / 4; auto *s = reinterpret_cast<const uint16_t *>(q.constScanLine(y)) + x * 4; return {s[0] / 65535.f, s[1] / 65535.f, s[2] / 65535.f}; }
private slots:
    void initTestCase() { const QString p = qEnvironmentVariable("LICO_TEST_RAW"); QVERIFY2(!p.isEmpty(), "ustaw LICO_TEST_RAW"); QString e; im = RawLoader::load(p, false, &e); QVERIFY2(im, qPrintable(e)); }
    void metadata() { QCOMPARE(im->camera, QStringLiteral("ILCE-6300")); QVERIFY(im->width > 1100 && im->height > 700); QCOMPARE(im->full, QSize(im->width, im->height)); QCOMPARE(RawLoader::load(qEnvironmentVariable("LICO_TEST_RAW"), true)->full, im->full); }
    void whiteBalanceEstimate() { QVERIFY2(std::abs(im->color.temp - 5500) < 150, qPrintable(QString::number(im->color.temp))); }
    void whiteBalanceRoundTrip() { auto m = Color::multipliers(im->color, im->color.temp, im->color.tint); QVERIFY(std::abs(m[0] / im->color.asShotMul[0] - 1) < .004); QVERIFY(std::abs(m[2] / im->color.asShotMul[2] - 1) < .004); }
    void greysNeutral() { auto q = Output::render(*im, Develop::defaults(im->color)); float last = -1; for (int i = 0; i < 6; i++) { auto v = patch(q, i, false); QVERIFY2(std::max({v.x, v.y, v.z}) - std::min({v.x, v.y, v.z}) < .012, qPrintable(QStringLiteral("%1: %2 %3 %4").arg(i).arg(v.x).arg(v.y).arg(v.z))); QVERIFY(v.y > last); last = v.y; } QVERIFY(last > .97); }
    void clippedStaysNeutral() { auto d = Develop::defaults(im->color); d.temp = 3500; auto v = patch(Output::render(*im, d), 5, false); QVERIFY(std::max({v.x, v.y, v.z}) - std::min({v.x, v.y, v.z}) < .03); }
    void temperatureDirection() { auto d = Develop::defaults(im->color); d.temp = 8000; auto w = patch(Output::render(*im, d), 3, false); QVERIFY(w.x > w.z + .05); d.temp = im->color.temp; d.tint += 40; w = patch(Output::render(*im, d), 3, false); QVERIFY(w.y < w.x && w.y < w.z); }
    void exposureDoubles() { auto d = Develop::defaults(im->color); auto a = patch(Output::render(*im, d), 0, false); d.exposure = 1; auto b = patch(Output::render(*im, d), 0, false); auto lin = [](double y, double pk) { const double K = .0752, q = std::pow(pk, 2.45); y *= q / (q + K); return std::pow(y * K / (1 - y), 2.2 / 2.45); }; const double k = lin(b.y, std::exp2(1 / 2.2)) / lin(a.y, 1); QVERIFY2(std::abs(k - 2) < .05, qPrintable(QString::number(k))); }
    void exportFiles() {
        QTemporaryDir t; const auto d = Develop::defaults(im->color);
        for (auto sp : {Output::SRGB, Output::AdobeRGB, Output::ProPhoto}) for (auto *ext : {"jpg", "tif"}) {
            const QString p = t.filePath(QStringLiteral("zażółć.%1").arg(QLatin1String(ext))); QCOMPARE(Output::save(*im, d, {p, 600, sp, 98}), QString());
            QImage q(p); if (QLatin1String(ext) == u"tif" && q.isNull()) { QVERIFY(QFileInfo(p).size() > 1000); continue; } // brak wtyczki TIFF w Qt
            QCOMPARE(std::max(q.width(), q.height()), 600); QVERIFY(q.colorSpace().isValid()); q.convertToColorSpace(QColorSpace::SRgb);
            QColor c = q.pixelColor(q.width() / 12, q.height() * 3 / 4); // odcień skóry: ten sam kolor w każdej przestrzeni
            static QColor ref; if (!ref.isValid()) ref = c; QVERIFY2(std::abs(c.red() - ref.red()) < 5 && std::abs(c.green() - ref.green()) < 5 && std::abs(c.blue() - ref.blue()) < 5, qPrintable(c.name() + ref.name()));
            QVERIFY(c.red() > c.green() && c.green() > c.blue());
        }
    }
    void sidecar() { QTemporaryDir t; const QString p = t.filePath("ą.ARW"); Sidecar s; s.root["przyszłe"] = QJsonArray{1, 2}; s.setRating(4); QVERIFY(s.save(p)); s = Sidecar::load(p); QCOMPARE(s.rating(), 4); QCOMPARE(s.root["przyszłe"].toArray().size(), 2); QCOMPARE(s.developKey(), QStringLiteral("0"));
        Develop d; d.exposure = 99; s.setDevelop(toJson(d)); QVERIFY(s.save(p)); s = Sidecar::load(p); QCOMPARE(s.rating(), 4); Develop e; applyJson(e, s.develop()); QCOMPARE(e.exposure, 5.0); QVERIFY(s.developKey() != u"0"); s.root = {}; QVERIFY(s.save(p)); QVERIFY(!QFile::exists(Sidecar::pathFor(p))); }
    void badFile() { QTemporaryFile f; QVERIFY(f.open()); f.write("nie raw"); f.flush(); QString e; QVERIFY(!RawLoader::load(f.fileName(), false, &e)); QVERIFY(!e.isEmpty()); QVERIFY(!RawLoader::load(QStringLiteral("/brak/pliku.arw"), true, &e)); }
};
QTEST_MAIN(T)
#include "test_core.moc"
