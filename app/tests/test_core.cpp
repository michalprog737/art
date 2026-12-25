#include "Output.h"
#include "Pack.h"
#include <QJsonDocument>
#include "Sidecar.h"
#include <QColorSpace>
#include <QJsonArray>
#include <QRandomGenerator>
#include <QtTest>
#include <qfloat16.h>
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
    // ——— warstwy ———
    static glsl::vec3 run(const Layer &l, glsl::vec3 c) { std::vector<float> t; LayerStack::build({l}).apply(0, 1, 1, &c, t); return c; }
    static bool near(glsl::vec3 a, glsl::vec3 b, float e = .002f) { return std::abs(a.x - b.x) < e && std::abs(a.y - b.y) < e && std::abs(a.z - b.z) < e; }
    void neutralLayersChangeNothing() { for (auto t : {Layer::Curves, Layer::Levels, Layer::Selective}) for (glsl::vec3 c : {glsl::vec3{.1f, .5f, .9f}, {0, 0, 0}, {1, 1, 1}, {.7f, .55f, .45f}}) QVERIFY2(near(run(Layer::make(t), c), c), qPrintable(Layer::typeNames()[t])); }
    void blendModes() { // wartości z definicji trybów dla b = 0,4 i s = 0,7
        const float want[] = {.7f, .4f, .28f, 1 - .6f / .7f, .1f, .7f, .82f, 1, 1, .56f, 0, .64f, .8f, .3f}; const float b = .4f, s = .7f; QCOMPARE(Layer::modeNames().size(), 18);
        for (int m = 0; m < 14; m++) { const float w = m == 10 ? b + (2 * s - 1) * (std::sqrt(b) - b) : want[m], g = std::clamp(glsl::blend1(m, b, s), 0.f, 1.f); QVERIFY2(std::abs(g - w) < 1e-4, qPrintable(QStringLiteral("%1: %2, oczekiwano %3").arg(Layer::modeNames()[m]).arg(g).arg(w))); }
        const glsl::vec3 B{.6f, .4f, .3f}, S{.2f, .3f, .7f}; for (int m : {14, 15, 16}) QVERIFY(std::abs(glsl::lum(glsl::blendPixel(m, B, S)) - glsl::lum(B)) < .002); QVERIFY(std::abs(glsl::lum(glsl::blendPixel(17, B, S)) - glsl::lum(S)) < .002);
        for (int m = 0; m < 18; m++) for (float x : {0.f, 1.f}) for (float y : {0.f, 1.f}) { auto v = glsl::blendPixel(m, {x, y, x}, {y, x, x}); QVERIFY(std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z)); }
    }
    void curvesAndLevels() {
        Layer l = Layer::make(Layer::Curves); l.curve[0] = {{0, 0}, {.5, .7}, {1, 1}}; QVERIFY(near(run(l, {.5f, .5f, .5f}), {.7f, .7f, .7f})); l.op = 50; QVERIFY(near(run(l, {.5f, .5f, .5f}), {.6f, .6f, .6f})); l.op = 100; l.curve[0] = {{0, 0}, {1, 1}}; l.curve[1] = {{0, .2}, {1, 1}}; auto v = run(l, {0, 0, 0}); QVERIFY(near(v, {.2f, 0, 0}));
        const Layer::Curve steep{{0, 0}, {.3, .02}, {.35, .95}, {1, 1}}; float last = 0; for (int i = 0; i <= 500; i++) { const float y = curveAt(steep, i / 500.f); QVERIFY(y >= last - 1e-5 && y <= 1); last = y; }
        l = Layer::make(Layer::Levels); l.v[0] = 51; l.v[2] = 204; QVERIFY(near(run(l, {.2f, .5f, .8f}), {0, .5f, 1})); l.v[1] = 2; QVERIFY(near(run(l, {.5f, .5f, .5f}), {.7071f, .7071f, .7071f}));
    }
    void blackWhiteAndSelective() {
        Layer l = Layer::make(Layer::BlackWhite); auto v = run(l, {.8f, .2f, .2f}); QVERIFY(near(v, {.44f, .44f, .44f})); l.v[0] = 100; v = run(l, {.8f, .2f, .2f}); QVERIFY(near(v, {.8f, .8f, .8f})); QVERIFY(near(run(l, {.5f, .5f, .5f}), {.5f, .5f, .5f})); l.v[7] = 100; l.v[6] = 30; v = run(l, {.5f, .5f, .5f}); QVERIFY(v.x > v.y && v.y > v.z);
        l = Layer::make(Layer::Selective); l.v[0] = 50; const glsl::vec3 red{.8f, .3f, .3f}, blue{.3f, .3f, .8f}; v = run(l, red); QVERIFY(v.x < .8f - .02f && std::abs(v.y - .3f) < 1e-3); QVERIFY(near(run(l, blue), blue)); const float rel = v.x; l.v[36] = 1; QVERIFY(run(l, red).x < rel);
    }
    void fillKeepsColor() { Layer l = Layer::make(Layer::Fill); l.mode = 0; l.v[0] = 1; l.v[1] = 1; l.v[2] = 1; QVERIFY(near(run(l, {.2f, .2f, .2f}), {1, 1, 1})); l.v[0] = 200 / 255.; l.v[1] = 80 / 255.; l.v[2] = 40 / 255.; Edit e(Develop::defaults(im->color)); e.layers = {l}; const QImage q = Output::toSrgb(Output::render(*im, e, 300)); const QColor c = q.pixelColor(20, 20); QVERIFY2(std::abs(c.red() - 200) < 3 && std::abs(c.green() - 80) < 3 && std::abs(c.blue() - 40) < 3, qPrintable(c.name())); }
    void maskLimitsLayer() { Layer l = Layer::make(Layer::Fill); l.mode = 0; for (int i = 0; i < 3; i++) l.v[i] = 1; const QSize s = Mask::sizeFor(im->full); Stroke k(std::make_shared<Mask>(s, 0), {60, 1, 1, 1, false}); k.to(QPointF(s.width() / 2., s.height() / 2.)); l.mask = k.mask(); Edit e(Develop::defaults(im->color)); const QImage a = Output::render(*im, e); e.layers = {l}; const QImage b = Output::render(*im, e); QCOMPARE(b.pixelColor(b.width() / 2, b.height() / 2), QColor(Qt::white)); QCOMPARE(b.pixel(5, 5), a.pixel(5, 5)); QCOMPARE(b.pixel(b.width() / 2 + 64, b.height() / 2), a.pixel(b.width() / 2 + 64, b.height() / 2)); }
    void brushBuildsUpToOpacity() {
        const auto m0 = std::make_shared<Mask>(QSize(600, 500), 0); Stroke k(m0, {40, .2, .5, .3, false}); for (int i = 0; i < 40; i++) k.to(QPointF(100 + (i % 2) * 300, 250)); std::vector<float> r(600); k.mask()->row(250, 600, 500, r.data()); QVERIFY2(std::abs(r[250] - .5) < .01, qPrintable(QString::number(r[250]))); QVERIFY(r[20] == 0 && r[560] == 0); QVERIFY(!m0->t[0]); // stara maska nietknięta
        Stroke one(m0, {40, 0, 1, .1, false}); one.to({250, 250}); one.mask()->row(250, 600, 500, r.data()); QVERIFY(std::abs(r[250] - .1) < .01); QVERIFY(r[230] < r[250] && r[215] < r[230]);
        Stroke hide(k.mask(), {40, 1, 1, 1, true}); hide.to({250, 250}); hide.mask()->row(250, 600, 500, r.data()); QVERIFY(r[250] == 0); QVERIFY(std::abs(r[330] - .5) < .01);
        k.mask()->inverted()->row(250, 600, 500, r.data()); QVERIFY(std::abs(r[250] - .5) < .01 && r[20] == 1);
    }
    void layersRoundTrip() {
        QTemporaryDir t; const QString p = t.filePath("ą.ARW"); Edit e; e.dev.exposure = 1; for (int i = 0; i < 5; i++) e.layers.push_back(Layer::make(Layer::Type(i))); e.layers[0].curve[2] = {{0, .1}, {.4, .6}, {1, .9}}; e.layers[1].v[1] = 1.5; e.layers[2].op = 37; e.layers[3].v[35] = -20; e.layers[4].name = QStringLiteral("Róż \"policzki\"");
        Stroke k(std::make_shared<Mask>(QSize(1000, 700), 0), {90, .3, 1, .4, false}); k.to({100, 100}); k.to({800, 600}); e.layers[4].mask = k.mask(); QVERIFY(Mask::save(p, {k.mask()})); bool ok; Sidecar::update(p, [&](Sidecar &s) { s.setRating(3); s.setEdit(e, Develop()); }, &ok); QVERIFY(ok);
        const Sidecar s = Sidecar::load(p); QCOMPARE(s.rating(), 3); Edit g = s.edit(p, Develop()); QVERIFY(g.layers[4].mask); std::vector<float> a(1000), b(1000); for (int y : {100, 350, 600}) { k.mask()->row(y, 1000, 700, a.data()); g.layers[4].mask->row(y, 1000, 700, b.data()); QVERIFY(a == b); } g.layers[4].mask = e.layers[4].mask; QVERIFY(g == e);
        { QFile f(Mask::pathFor(p)); QVERIFY(f.open(QIODevice::ReadWrite)); f.resize(f.size() / 2); } g = s.edit(p, Develop()); QCOMPARE(g.layers.size(), size_t(5)); QVERIFY(!g.layers[4].mask); // uszkodzony plik masek nie psuje reszty
        const auto big = k.mask()->resized({500, 350}); big->row(50, 500, 350, a.data()); QVERIFY(a[50] > .3); QVERIFY(Mask::save(p, {})); QVERIFY(!QFile::exists(Mask::pathFor(p)));
    }
    void displayMatchesExport() { // kolory na monitorze liczone jak w eksporcie, także nasycone
        const auto D = Output::display({}); QVERIFY(D.matrix); QRandomGenerator r(7); const int K = 20000; QImage q(K, 1, QImage::Format_RGBX64); auto *p = reinterpret_cast<quint16 *>(q.bits()); for (int i = 0; i < K; i++) { const double a = r.generateDouble(); for (int c = 0; c < 3; c++) p[i * 4 + c] = quint16(65535 * std::min(1., a * (i % 2 ? .75 + .5 * r.generateDouble() : 1.2 * r.generateDouble()))); p[i * 4 + 3] = 65535; }
        const QImage e = Output::toSrgb(q); double worst = 0; for (int i = 0; i < K; i++) for (int c = 0; c < 3; c++) { double l = 0; for (int k = 0; k < 3; k++) l += D.m[c * 3 + k] * std::pow(p[i * 4 + k] / 65535., 2.2); const double f = std::pow(std::clamp(l, 0., 1.), 1 / 2.2) * (D.TRC - 1); const int j = std::min(int(f), D.TRC - 2); const double s = D.trc[j * 3 + c] + (D.trc[j * 3 + 3 + c] - D.trc[j * 3 + c]) * (f - j); worst = std::max(worst, std::abs(s * 255 - e.constScanLine(0)[i * 3 + c])); } QVERIFY2(worst < 1.5, qPrintable(QString::number(worst)));
        QVERIFY(Output::display(Output::iccProfile(Output::AdobeRGB)).matrix); const auto bad = Output::display("uszkodzony profil"); QVERIFY(!bad.matrix && bad.lut.size() == size_t(Output::LUT3D) * Output::LUT3D * Output::LUT3D * 4);
    }
    // ——— dodge & burn: niezależność makro i mikro ———
private:
    static constexpr int W = 1200, H = 800;
    RawImage skin() { // szeroki światłocień i pory ±8%, okres 5 px
        RawImage r; r.width = W; r.height = H; r.full = {W, H}; r.color = im->color; r.px.resize(size_t(W) * H * 4); auto h = [](double v) { qfloat16 f{float(v)}; uint16_t u; memcpy(&u, &f, 2); return u; };
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { const double v = (.06 + .05 * std::sin(x / 190.)) * (1 + .08 * std::sin(x * 1.2566) * std::sin(y * 1.2566)); for (int c = 0; c < 4; c++) r.px[(size_t(y) * W + x) * 4 + c] = h(c < 3 ? v : 1); } buildTone(r); return r;
    }
    static MaskPtr dab(double x, double y, double r, double hard = .5) { Stroke k(std::make_shared<Mask>(QSize(W, H), 0), {r, hard, 1, 1, false}); k.to({x, y}); return k.mask(); }
    static std::vector<float> evRow(const DodgeBurn &d, const RawImage &r, int y) { std::vector<glsl::vec3> c(W); for (int x = 0; x < W; x++) { qfloat16 f; memcpy(&f, &r.px[(size_t(y) * W + x) * 4], 2); c[x] = {f, f, f}; } std::vector<float> g(W), t; const auto s = DbStack::build(d, r); if (!s.on) return std::vector<float>(W, 0); s.row(y, W, H, c.data(), Color::params(r.color, Develop::defaults(r.color)), g.data(), t); for (auto &v : g) v = std::log2(v); return g; }
private slots:
    void macroKeepsTexture() { // pełne pokrycie: pory (różnica sąsiednich szczytów i dołków) mają ten sam kontrast
        const RawImage r = skin(); DodgeBurn d; d.mask[0] = std::make_shared<Mask>(QSize(W, H), 65535); const auto e = evRow(d, r, 401); double ripple = 0, mean = 0; for (int x = 100; x < W - 100; x++) { ripple = std::max(ripple, double(std::abs(e[x] - e[x + 2]))); mean += e[x] / (W - 200); } QVERIFY2(mean > .4, qPrintable(QString::number(mean))); QVERIFY2(ripple < .01, qPrintable(QString::number(ripple))); qInfo("makro: srednio %.2f EV, zmiana kontrastu porow najwyzej %.4f EV", mean, ripple);
        DodgeBurn m; m.protect = 0; m.mask[2] = d.mask[0]; const auto f = evRow(m, r, 401); double plain = 0; for (int x = 100; x < W - 100; x++) plain = std::max(plain, double(std::abs(f[x] - f[x + 2]))); QVERIFY2(plain > ripple * 5, qPrintable(QString::number(plain))); // zwykła krzywa na pikselach zmienia fakturę
    }
    void microKeepsShape() {
        const RawImage r = skin(); DodgeBurn d; d.mask[2] = dab(600, 401, 9); auto e = evRow(d, r, 401); const double spot = e[600]; QVERIFY2(spot > .45, qPrintable(QString::number(spot))); double halo = 0; for (int x = 0; x < W; x++) if (std::abs(x - 600) > 11) halo = std::max(halo, double(std::abs(e[x]))); QVERIFY2(halo < .06, qPrintable(QString::number(halo))); // plamka poprawiona, otoczenie nietknięte
        d.mask[2] = std::make_shared<Mask>(QSize(W, H), 65535); e = evRow(d, r, 401); double shape = 0; for (int x = 150; x < W - 150; x += 10) { double m = 0; for (int i = -60; i <= 60; i++) m += e[x + i] / 121; shape = std::max(shape, std::abs(m)); } QVERIFY2(shape < .03, qPrintable(QString::number(shape))); qInfo("mikro: plamka %.2f EV, otoczenie %.3f EV, zamalowanie calosci przesuwa bryle o %.3f EV", spot, halo, shape);
    }
    void levelsAddUp() { // razem = makro + mikro, w dowolnej kolejności i po wyłączeniu jednego
        const RawImage r = skin(); DodgeBurn a, b, both; a.mask[0] = both.mask[0] = dab(500, 401, 300, 0); a.mask[1] = both.mask[1] = dab(900, 401, 200, 0); b.mask[2] = both.mask[2] = dab(520, 401, 12); b.mask[3] = both.mask[3] = dab(610, 401, 15); const auto x = evRow(a, r, 401), y = evRow(b, r, 401), z = evRow(both, r, 401); double worst = 0; for (int i = 0; i < W; i++) worst = std::max(worst, double(std::abs(x[i] + y[i] - z[i]))); QVERIFY2(worst < .001, qPrintable(QString::number(worst))); QVERIFY(x[450] > .2 && x[950] < -.2 && y[520] > .2 && y[610] < -.2);
        both.on[1] = false; QVERIFY(evRow(both, r, 401) == x); both.on = {false, true}; QVERIFY(evRow(both, r, 401) == y); both.on = {false, false}; QVERIFY(!DbStack::build(both, r).on);
    }
    void dodgeKeepsHueAndWhite() { Edit e(Develop::defaults(im->color)); const QImage a = Output::render(*im, e); e.db.mask[0] = std::make_shared<Mask>(Mask::sizeFor(im->full), 65535); const QImage b = Output::render(*im, e); const auto s0 = patch(a, 0, true), s1 = patch(b, 0, true); QVERIFY(s1.y > s0.y + .03); const auto w = patch(b, 5, false); QVERIFY(std::max({w.x, w.y, w.z}) - std::min({w.x, w.y, w.z}) < .02); const auto g = patch(b, 2, false); QVERIFY(std::max({g.x, g.y, g.z}) - std::min({g.x, g.y, g.z}) < .012); e.db.mask[0].reset(); QVERIFY(Output::render(*im, e) == a); }
    void dodgeBurnRoundTrip() { QTemporaryDir t; const QString p = t.filePath("a.ARW"); Edit e; e.db.mask[0] = dab(300, 300, 100); e.db.mask[3] = dab(700, 300, 20); e.db.strength = {80, 100, 150, 60}; e.db.curve[2] = {{0, 0}, {.4, .6}, {1, 1}}; e.db.split = 3.5; e.db.protect = 70; e.db.on[1] = false; std::vector<MaskPtr> m; for (auto *x : e.masks()) m.push_back(*x); QCOMPARE(m.size(), size_t(2)); QVERIFY(Mask::save(p, m)); Sidecar s; s.setEdit(e, Develop()); QVERIFY(s.hasEdit()); QVERIFY(s.developKey() != u"0"); QVERIFY(s.save(p)); Edit g = Sidecar::load(p).edit(p, Develop()); QVERIFY(g.db.mask[0] && !g.db.mask[1] && !g.db.mask[2] && g.db.mask[3]); g.db.mask = e.db.mask; QVERIFY(g == e); s.setEdit(Edit(), Develop()); QVERIFY(!s.hasEdit()); }
    void paintingSpeed() { RawImage r = skin(); r.full = {7952, 5304}; buildTone(r); const QSize z = Mask::sizeFor(r.full); DbCache c; DodgeBurn d; d.mask[0] = d.mask[1] = d.mask[3] = std::make_shared<Mask>(z, 30000); Stroke k(std::make_shared<Mask>(z, 0), {60, .2, 1, .03, false}); k.to({500, 900}); d.mask[2] = k.mask(); DbStack::build(d, r, &c); QElapsedTimer t; t.start(); for (int i = 1; i <= 30; i++) { k.to(QPointF(500 + i * 40, 900 + i * 5)); d.mask[2] = k.mask(); DbStack::build(d, r, &c); } const double ms = t.nsecsElapsed() / 3e7; qInfo("ruch pedzla: %.1f ms", ms); QVERIFY(ms < 40); }
    // ——— retusz i separacja częstotliwości ———
private:
    static float val(const RawImage &r, const Retouched *q, int x, int y, int c) { const uint16_t *p = q ? q->px(r, x, y) : &r.px[(size_t(y) * r.width + x) * 4]; qfloat16 f; memcpy(&f, &p[c], 2); return f; }
    static void paint(RawImage &r, const std::function<void(int, int, float *)> &fn) { for (int y = 0; y < r.height; y++) for (int x = 0; x < r.width; x++) { float v[3]; for (int c = 0; c < 3; c++) v[c] = val(r, nullptr, x, y, c); fn(x, y, v); for (int c = 0; c < 3; c++) { qfloat16 h(v[c]); memcpy(&r.px[(size_t(y) * r.width + x) * 4 + c], &h, 2); } } buildTone(r); }
    struct Stat { double mean = 0, sd = 0; };
    static Stat stat(const RawImage &r, const Retouched *q, QRect a, int c, const RawImage *ref = nullptr) { double s = 0, s2 = 0; int n = 0; for (int y = a.top(); y <= a.bottom(); y++) for (int x = a.left(); x <= a.right(); x++) { double v = std::log2(val(r, q, x, y, c)); if (ref) v -= std::log2(val(*ref, nullptr, x, y, c)); s += v; s2 += v * v; n++; } return {s / n, std::sqrt(std::max(0., s2 / n - s * s / n / n))}; }
    static Spot spot(Spot::Type t, double x, double y, double rad, QPointF off = {}) { Spot s; s.type = t; s.radius = rad; s.hardness = .7; s.off = off; s.pts = {{x, y, 1}}; return s; }
    static void mole(int x, int y, float *v) { const double d = std::hypot(x - 600, y - 400); if (d < 12) { const float k = float(std::min(1., (12 - d) / 4)); v[0] *= 1 - .3f * k; v[1] *= 1 - .6f * k; v[2] *= 1 - .65f * k; } }
private slots:
    void healRemovesBlemish() {
        const RawImage clean = skin(); RawImage r = clean; paint(r, mole); const auto raw = r.px; const QRect in(592, 392, 17, 17); QVERIFY(stat(r, nullptr, in, 1, &clean).mean < -.9); Spot s = spot(Spot::Heal, 600, 400, 18); QVERIFY(Heal::findSource(r, nullptr, s)); QVERIFY(std::hypot(s.off.x(), s.off.y()) > 30); const auto q = Heal::apply(r, nullptr, s);
        for (int c = 0; c < 3; c++) { const auto d = stat(r, q.get(), in, c, &clean); QVERIFY2(std::abs(d.mean) < .04, qPrintable(QStringLiteral("%1: %2").arg(c).arg(d.mean))); const double k = stat(r, q.get(), in, c).sd / stat(clean, nullptr, in, c).sd; QVERIFY2(k > .7 && k < 1.3, qPrintable(QString::number(k))); }
        QVERIFY(r.px == raw); for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (std::hypot(x + .5 - 600, y + .5 - 400) > 20) QCOMPARE(val(r, q.get(), x, y, 1), val(r, nullptr, x, y, 1)); // oryginał i otoczenie nietknięte
        const auto &t0 = r.tone, &t1 = q->tone; const size_t cell = size_t(400 / 8) * r.lw + 600 / 8; QVERIFY(t1[cell] > t0[cell] + .02 && std::abs(t1[cell] - clean.tone[cell]) < .02); // dodge & burn widzi skórę po korekcie
    }
    void healAvoidsEdges() { RawImage r = skin(); paint(r, [](int x, int y, float *v) { mole(x, y, v); if (x > 640) for (int c = 0; c < 3; c++) v[c] *= .1f; }); Spot s = spot(Spot::Heal, 600, 400, 18); QVERIFY(Heal::findSource(r, nullptr, s)); QVERIFY2(600 + s.off.x() + 18 < 640, qPrintable(QString::number(s.off.x()))); }
    void cloneCopiesExactly() { RawImage r = skin(); Spot s = spot(Spot::Clone, 300, 300, 20, {250, 40}); const auto q = Heal::apply(r, nullptr, s); for (int d = -8; d <= 8; d++) QCOMPARE(val(r, q.get(), 300 + d, 300, 0), val(r, nullptr, 550 + d, 340, 0)); Spot h = s; h.opacity = .5; const auto p = Heal::apply(r, nullptr, h); QVERIFY(std::abs(val(r, p.get(), 300, 300, 0) - (val(r, nullptr, 300, 300, 0) + val(r, nullptr, 550, 340, 0)) / 2) < 1e-4); }
    void textureKeepsTone() { // rozmyta plama bez porów, jaśniejsza i cieplejsza
        const RawImage clean = skin(); RawImage r = clean; paint(r, [](int x, int y, float *v) { if (std::hypot(x - 600, y - 400) < 40) { const double b = (.06 + .05 * std::sin(x / 190.)) * 1.3; v[0] = float(b * 1.2); v[1] = float(b); v[2] = float(b); } }); Spot s = spot(Spot::Texture, 600, 400, 25, {-120, 0}); s.split = 6; const auto q = Heal::apply(r, nullptr, s); const QRect in(590, 390, 20, 20);
        for (int c = 0; c < 3; c++) QVERIFY(std::abs(stat(r, q.get(), in, c, &r).mean) < .02); const double k = stat(r, q.get(), in, 1, &r).sd / (.08 / 2 * 1.4427); /* pory dodane do gładkiej plamy, w stosunku do porów skóry */ QVERIFY2(k > .75 && k < 1.25, qPrintable(QString::number(k))); }
    void eraserRestoresOriginal() { RawImage r = skin(); auto q = Heal::apply(r, nullptr, spot(Spot::Clone, 300, 300, 30, {250, 40})); QVERIFY(val(r, q.get(), 300, 300, 0) != val(r, nullptr, 300, 300, 0)); Spot e = spot(Spot::Erase, 300, 300, 60); e.hardness = 1; q = Heal::apply(r, q, e); for (int y = 250; y < 350; y++) for (int x = 250; x < 350; x++) QCOMPARE(val(r, q.get(), x, y, 0), val(r, nullptr, x, y, 0)); QVERIFY(q->tone == r.tone); }
    void toneSmoothingKeepsPores() { // plamy ±0,15 EV co 60 px, obok krawędź 3 EV
        RawImage r = skin(); paint(r, [](int x, int y, float *v) { const double pores = v[0] / (.06 + .05 * std::sin(x / 190.)); /* światłocień jak na twarzy: 1,2 EV */ for (int c = 0; c < 3; c++) v[c] = float(.1 * pores * std::exp2(.6 * std::sin(x / 190.) + .15 * std::sin(x * .105) * std::sin(y * .105)) * (x > 900 ? .125 : 1)); }); const FsMap f = FsMap::build(r, nullptr, .12, 3); std::vector<glsl::vec3> d(W); double before = 0, after = 0, step = 0, halo = 0; int n = 0;
        for (int y = 300; y < 500; y += 7) { f.row(y, W, H, d.data()); for (int x = 300; x < 700; x++) { const double b = .15 * std::sin(x * .105) * std::sin(y * .105); before += b * b; after += (b + d[x].y) * (b + d[x].y); step = std::max(step, double(std::abs(d[x].y - d[x + 2].y))); n++; } for (int x = 880; x < 920; x++) if (std::abs(x - 900) > 4) halo = std::max(halo, double(std::abs(d[x].y))); }
        const double left = std::sqrt(after / before); qInfo("ton: zostaje %.0f%% plam, kontrast porow zmienia sie najwyzej o %.3f EV, przy konturze %.2f EV", left * 100, step, halo); QVERIFY2(left < .3, qPrintable(QString::number(left))); QVERIFY2(step < .03, qPrintable(QString::number(step))); QVERIFY2(halo < .15, qPrintable(QString::number(halo)));
        Edit e(Develop::defaults(r.color)); e.rt.tone = std::make_shared<Mask>(Mask::sizeFor(r.full), 0); QVERIFY(Output::render(r, e) == Output::render(r, Edit(e.dev))); // niezamalowane = bez zmian
    }
    void toneStopsAtColourEdge() { // skóra i niebo o tej samej jasności, inna barwa: kolor nie może się rozlać
        RawImage r = skin(); paint(r, [](int x, int, float *v) { const float k = .1f; v[0] = k * (x < 600 ? 1.5f : .75f); v[1] = k; v[2] = k * (x < 600 ? .6f : 1.6f); }); const FsMap f = FsMap::build(r, nullptr, .12, 1.5); std::vector<glsl::vec3> d(W); f.row(400, W, H, d.data()); double bleed = 0; for (int x = 0; x < W; x++) if (std::abs(x - 600) > 6) bleed = std::max({bleed, double(std::abs(d[x].x)), double(std::abs(d[x].z))}); qInfo("barwa przy konturze: %.2f EV", bleed); QVERIFY2(bleed < .2, qPrintable(QString::number(bleed))); }
    void sourceKeepsTexture() { // obok plamy czyste, ale rozmyte tło tej samej barwy: źródło ma mieć pory
        RawImage r = skin(); paint(r, [](int x, int y, float *v) { mole(x, y, v); if (y < 350) { const float b = float(.06 + .05 * std::sin(x / 190.)); v[0] = v[1] = v[2] = b; } }); Spot s = spot(Spot::Heal, 600, 400, 18); QVERIFY(Heal::findSource(r, nullptr, s)); QVERIFY2(400 + s.off.y() - 18 > 345, qPrintable(QString::number(s.off.y()))); }
    void retouchReplayIsExact() { // cofanie, wczytanie z pliku i eksport dają te same piksele co malowanie
        RawImage r = skin(); paint(r, mole); QTemporaryDir t; const QString p = t.filePath("a.ARW"); PrepCache c; Edit e(Develop::defaults(r.color)); std::vector<QImage> shots; for (int i = 0; i < 4; i++) { Spot s = spot(Spot::Type(i), 590 + 8 * i, 400, 14 + i, {-90, 31}); s.pts.push_back({Spot::round1(633.33 + i), 411.7, .64}); s.pressSize = i == 1; if (!i) QVERIFY(Heal::findSource(r, nullptr, s)); e.rt.spots.push_back(std::make_shared<const Spot>(s)); const auto q = Prepared::build(r, e, &c); shots.push_back(Output::render(r, e, 0, &q)); }
        e.rt.tone = dab(500, 401, 200); e.rt.strength = 65; e.rt.radius = .2; e.rt.smooth = 1.15; const auto q = Prepared::build(r, e, &c); const QImage a = Output::render(r, e, 0, &q); QVERIFY(a == Output::render(r, e)); QVERIFY(a != shots[3]); Sidecar s; s.setEdit(e, Develop()); QVERIFY(s.hasEdit() && s.developKey() != u"0"); std::vector<MaskPtr> m{e.rt.tone}; QVERIFY(s.save(p) && Mask::save(p, m)); const Edit g = Sidecar::load(p).edit(p, Develop()); QCOMPARE(g.rt.spots.size(), size_t(4)); QVERIFY(Output::render(r, g) == a);
        Edit u = e; u.rt.tone.reset(); while (u.rt.spots.size() > 1) { u.rt.spots.pop_back(); const auto z = Prepared::build(r, u, &c); QVERIFY(Output::render(r, u, 0, &z) == shots[u.rt.spots.size() - 1]); } u = e; u.rt.on = false; QVERIFY(Output::render(r, u) == Output::render(r, Edit(e.dev))); s.setEdit(Edit(), Develop()); QVERIFY(!s.hasEdit());
        QVERIFY(!Spot::fromJson({{"path", "nan 1 2 3"}})); QVERIFY(!Spot::fromJson({}));
    }
    void retouchAtImageEdge() { const RawImage r = skin(); for (int t = 0; t < 4; t++) for (QPointF p : {QPointF(0, 0), QPointF(W - 1, H - 1), QPointF(-300, 50), QPointF(W / 2, H + 5)}) { Spot s = spot(Spot::Type(t), p.x(), p.y(), 25, {-4000, 900}); QVERIFY(Heal::apply(r, nullptr, s)); if (t == 0) Heal::findSource(r, nullptr, s); } }
    void halfResolutionMatches() { // szybki podgląd w połowie rozdzielczości pokazuje tę samą korektę
        RawImage r = skin(); paint(r, mole); RawImage h; h.width = W / 2; h.height = H / 2; h.full = r.full; h.color = r.color; h.px.resize(size_t(W / 2) * (H / 2) * 4); for (int y = 0; y < H / 2; y++) for (int x = 0; x < W / 2; x++) for (int c = 0; c < 4; c++) { float s = 0; for (int i = 0; i < 4; i++) s += val(r, nullptr, 2 * x + i % 2, 2 * y + i / 2, c) / 4; qfloat16 f(s); memcpy(&h.px[(size_t(y) * W / 2 + x) * 4 + c], &f, 2); } buildTone(h);
        Spot s = spot(Spot::Heal, 600, 400, 18); QVERIFY(Heal::findSource(r, nullptr, s)); const auto a = Heal::apply(r, nullptr, s), b = Heal::apply(h, nullptr, s); const double d = stat(r, a.get(), {592, 392, 16, 16}, 1).mean - stat(h, b.get(), {296, 196, 8, 8}, 1).mean; QVERIFY2(std::abs(d) < .03, qPrintable(QString::number(d))); }
    void badFile() { QTemporaryFile f; QVERIFY(f.open()); f.write("nie raw"); f.flush(); QString e; QVERIFY(!RawLoader::load(f.fileName(), false, &e)); QVERIFY(!e.isEmpty()); QVERIFY(!RawLoader::load(QStringLiteral("/brak/pliku.arw"), true, &e)); }
    // ——— synchronizacja i presety ———
    static MaskPtr dot(QSize z, double x, double y) { BrushSet b; b.radius = 40; b.flow = 1; b.pressFlow = false; Stroke k(std::make_shared<Mask>(z, 0), b); k.to({x, y}); return k.mask(); }
    static Edit rich() { Edit e; e.dev.temp = 6100; e.dev.tint = 7; e.dev.exposure = .8; e.dev.contrast = 20; e.dev.saturation = -10; for (auto t : {Layer::Curves, Layer::BlackWhite, Layer::Levels, Layer::Fill}) e.layers.push_back(Layer::make(t)); e.layers[0].curve[0] = {{0, 0}, {.5, .6}, {1, 1}}; e.layers[1].mask = dot({800, 600}, 200, 200); e.layers[2].mask = dot({800, 600}, 200, 200)->inverted(); e.layers[3].mask = dot({800, 600}, 100, 100); e.rt.smooth = 1.5; return e; }
    void packTakesOnlyChosenGroups() {
        QTemporaryDir d; const QString p = d.filePath("a.arw"); Sidecar::update(p, [](Sidecar &s) { s.setRating(3); s.root["cudze"] = 5; s.setDevelop({{"shadows", 30}, {"exposure", -2}}); });
        QCOMPARE(Pack::from(rich(), Pack::Exposure | Pack::Colour).save(p), Pack::Done); auto s = Sidecar::load(p); QCOMPARE(s.rating(), 3); QCOMPARE(s.root["cudze"].toInt(), 5); QCOMPARE(s.develop(), (QJsonObject{{"shadows", 30}, {"exposure", .8}, {"saturation", -10}})); QVERIFY(!s.root.contains("layers"));
        Develop def; def.temp = 4000; Edit e = s.edit(p, def); QCOMPARE(e.dev.temp, 4000.); /* balans bieli dalej jak w aparacie */ QCOMPARE(Pack::from(rich(), Pack::Exposure).save(p), Pack::Same);
        QCOMPARE(Pack::from(rich(), Pack::White | Pack::Separation).save(p), Pack::Done); e = Sidecar::load(p).edit(p, def); QCOMPARE(e.dev.temp, 6100.); QCOMPARE(e.rt.smooth, 1.5); QCOMPARE(e.dev.shadows, 30.); QVERIFY(!QFile::exists(Mask::pathFor(p)));
        const QString q = d.filePath("b.arw"); QCOMPARE(Pack::from(Edit(), Pack::Exposure | Pack::Tone | Pack::Colour | Pack::Layers | Pack::Separation).save(q), Pack::Same); QVERIFY(!QFile::exists(Sidecar::pathFor(q))); // zera na czystym zdjęciu nie robią z niego edytowanego
    }
    void packKeepsPaintedMasks() {
        QTemporaryDir d; const QString p = d.filePath("a.arw"); Edit own; Layer eyes = Layer::make(Layer::Curves), plain = Layer::make(Layer::Levels), make = Layer::make(Layer::Fill); eyes.name = "oczy"; eyes.mask = dot({800, 600}, 300, 300); own.layers = {eyes, plain, make}; own.db.mask[1] = dot({800, 600}, 50, 50);
        QVERIFY(Mask::save(p, {eyes.mask, own.db.mask[1]})); Sidecar::update(p, [&](Sidecar &s) { s.setEdit(own, Develop()); });
        const Edit src = rich(); QCOMPARE(Pack::from(src, Pack::Layers).save(p), Pack::Done); Edit e = Sidecar::load(p).edit(p, Develop()); QStringList n; for (auto &l : e.layers) n << l.id;
        QCOMPARE(n, (QStringList{src.layers[0].id, src.layers[1].id, src.layers[2].id, eyes.id, make.id})); QVERIFY(!e.layers[0].mask); QVERIFY(e.layers[1].mask && e.layers[1].mask->empty()); QVERIFY(!e.layers[2].mask); QVERIFY(e.layers[3].mask && !e.layers[3].mask->empty()); QVERIFY(e.db.mask[1]); QCOMPARE(e.layers[0].curve[0].size(), size_t(3));
        // domalowana maska przetrwa kolejną synchronizację, a parametry się zmienią
        e.layers[1].mask = dot({1024, 1024}, 500, 500); std::vector<MaskPtr> m; for (auto *x : e.masks()) m.push_back(*x); QVERIFY(Mask::save(p, m)); Sidecar::update(p, [&](Sidecar &s) { s.setEdit(e, Develop()); }); Edit src2 = src; src2.layers[1].v[0] = 90; QCOMPARE(Pack::from(src2, Pack::Layers).save(p), Pack::Done); const Edit g = Sidecar::load(p).edit(p, Develop()); QCOMPARE(g.layers.size(), size_t(5)); QCOMPARE(g.layers[1].v[0], 90.); QCOMPARE(g.layers[1].mask->uid, e.layers[1].mask->uid);
    }
    void packUndo() {
        QTemporaryDir d; const QString p = d.filePath("a.arw"), q = d.filePath("b.arw"); Edit own; Layer l = Layer::make(Layer::Curves); l.mask = dot({800, 600}, 300, 300); own.layers = {l}; own.dev.exposure = 1; QVERIFY(Mask::save(p, {l.mask})); Sidecar::update(p, [&](Sidecar &s) { s.setEdit(own, Develop()); }); const auto before = Sidecar::load(p).root;
        const Pack k = Pack::from(rich(), Pack::Exposure | Pack::Layers); Pack::Backup a, b; QCOMPARE(k.save(p, &a), Pack::Done); QCOMPARE(k.save(q, &b), Pack::Done); QVERIFY(QFile::exists(Mask::pathFor(q)));
        Sidecar::update(p, [](Sidecar &s) { s.setRating(5); }); QVERIFY(Pack::restore(a)); auto r = Sidecar::load(p); QCOMPARE(r.rating(), 5); r.setRating(0); QCOMPARE(r.root, before); QVERIFY(Mask::load(p).contains(l.mask->uid)); QVERIFY(Pack::restore(b)); QVERIFY(!QFile::exists(Sidecar::pathFor(q))); QVERIFY(!QFile::exists(Mask::pathFor(q)));
        QCOMPARE(k.save(p, &a), Pack::Done); Sidecar::update(p, [](Sidecar &s) { auto o = s.develop(); o["contrast"] = 5; s.setDevelop(o); }); QVERIFY(!Pack::restore(a)); QCOMPARE(Sidecar::load(p).develop()["contrast"].toInt(), 5); // późniejsza praca jest ważniejsza
    }
    void packLimitAndJson() {
        Edit many; for (int i = 0; i < LayerStack::MAX; i++) many.layers.push_back(Layer::make(Layer::Fill)); const Edit was = many; const Pack k = Pack::from(rich(), 63); QVERIFY(!k.apply(many, {100, 100})); QVERIFY(many == was);
        const Pack r = Pack::fromJson(QJsonDocument::fromJson(QJsonDocument(k.json()).toJson()).object()); QCOMPARE(r.groups, 63); QCOMPARE(r.develop, k.develop); QVERIFY(r.layers == k.layers); QCOMPARE(r.smooth, 1.5); QVERIFY(r.layers[1].black && !r.layers[2].black);
        const Pack bad = Pack::fromJson({{"groups", 63}, {"develop", QJsonObject{{"exposure", 900}, {"obce", 1}}}, {"separation", QJsonObject{{"smooth", -4}}}}); QCOMPARE(bad.develop["exposure"].toDouble(), 5.); QVERIFY(!bad.develop.contains("obce")); QCOMPARE(bad.smooth, .1);
    }
    void whiteBalanceWithoutDecoding() { for (const QString &f : QStringList{qEnvironmentVariable("LICO_TEST_RAW")} + qEnvironmentVariable("LICO_REAL_RAW").split(u';', Qt::SkipEmptyParts)) { bool ok = false; const auto c = RawLoader::color(f, &ok); QVERIFY(ok); const auto im = RawLoader::load(f, true); QVERIFY(im); QCOMPARE(c.temp, im->color.temp); QCOMPARE(c.tint, im->color.tint); } }
};
QTEST_MAIN(T)
#include "test_core.moc"
