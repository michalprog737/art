#include "Output.h"
#include "Psd.h"
#include <QBuffer>
#include <QColorSpace>
#include <QFileInfo>
#include <QSaveFile>
#include <QFile>
#include <lcms2.h>
#include <qfloat16.h>
#include <tiffio.h>
#ifdef Q_OS_WIN
#include <windows.h>
#include <icm.h>
#endif
namespace Output {
static QByteArray dump(cmsHPROFILE p) { cmsUInt32Number n = 0; cmsSaveProfileToMem(p, nullptr, &n); QByteArray b(n, 0); cmsSaveProfileToMem(p, b.data(), &n); cmsCloseProfile(p); return b; }
static QByteArray rgbProfile(const char *name, cmsCIExyY w, cmsCIExyYTRIPLE pr, double g) {
    cmsToneCurve *c = cmsBuildGamma(nullptr, g), *t[3] = {c, c, c}; cmsHPROFILE p = cmsCreateRGBProfile(&w, &pr, t); cmsFreeToneCurve(c);
    cmsMLU *m = cmsMLUalloc(nullptr, 1); cmsMLUsetASCII(m, "en", "US", name); cmsWriteTag(p, cmsSigProfileDescriptionTag, m); cmsMLUfree(m); return dump(p);
}
static const cmsCIExyY D65{0.3127, 0.3290, 1}, D50{0.3457, 0.3585, 1};
QByteArray workProfile() { return rgbProfile("Lico work", D65, {{0.708, 0.292, 1}, {0.170, 0.797, 1}, {0.131, 0.046, 1}}, 2.2); }
QByteArray iccProfile(Space s) {
    if (s == AdobeRGB) return rgbProfile("Adobe RGB (1998) compatible", D65, {{0.64, 0.33, 1}, {0.21, 0.71, 1}, {0.15, 0.06, 1}}, 2.19921875);
    if (s == ProPhoto) return rgbProfile("ProPhoto RGB compatible", D50, {{0.7347, 0.2653, 1}, {0.1596, 0.8404, 1}, {0.0366, 0.0001, 1}}, 1.8);
    return dump(cmsCreate_sRGBProfile());
}
struct Xf { // przekształcenie barw; NOCACHE = bezpieczne wielowątkowo, NOOPTIMIZE = bez uproszczenia do tablicy, które psuło nasycone kolory
    cmsHTRANSFORM t = nullptr;
    Xf(const QByteArray &dst, cmsUInt32Number in, cmsUInt32Number out) {
        QByteArray w = workProfile(); auto a = cmsOpenProfileFromMem(w.constData(), w.size()), b = cmsOpenProfileFromMem(dst.constData(), dst.size());
        if (a && b && cmsGetColorSpace(b) == cmsSigRgbData) t = cmsCreateTransform(a, in, b, out, INTENT_RELATIVE_COLORIMETRIC, cmsFLAGS_NOCACHE | cmsFLAGS_BLACKPOINTCOMPENSATION | cmsFLAGS_NOOPTIMIZE);
        if (a) cmsCloseProfile(a); if (b) cmsCloseProfile(b);
    }
    ~Xf() { if (t) cmsDeleteTransform(t); }
};
std::vector<uint16_t> displayLut(const QByteArray &icc) {
    constexpr int N = LUT3D; std::vector<float> in(N * N * N * 3), out(in.size());
    for (int b = 0, i = 0; b < N; b++) for (int g = 0; g < N; g++) for (int r = 0; r < N; r++) { in[i++] = r / float(N - 1); in[i++] = g / float(N - 1); in[i++] = b / float(N - 1); }
    auto x = std::make_unique<Xf>(icc.isEmpty() ? iccProfile(SRGB) : icc, TYPE_RGB_FLT, TYPE_RGB_FLT);
    if (!x->t) x = std::make_unique<Xf>(iccProfile(SRGB), TYPE_RGB_FLT, TYPE_RGB_FLT); // uszkodzony profil monitora
    cmsDoTransform(x->t, in.data(), out.data(), N * N * N);
    std::vector<uint16_t> o(N * N * N * 4); auto put = [&](size_t i, float f) { qfloat16 h(std::isfinite(f) ? std::clamp(f, -1.f, 2.f) : 0.f); memcpy(&o[i], &h, 2); };
    for (size_t i = 0; i < out.size() / 3; i++) { for (int c = 0; c < 3; c++) put(i * 4 + c, out[i * 3 + c]); put(i * 4 + 3, 1); }
    return o;
}
using M3 = std::array<double, 9>;
static bool colorants(cmsHPROFILE p, M3 &m) { const cmsTagSignature t[] = {cmsSigRedColorantTag, cmsSigGreenColorantTag, cmsSigBlueColorantTag}; for (int i = 0; i < 3; i++) { auto *c = static_cast<cmsCIEXYZ *>(cmsReadTag(p, t[i])); if (!c) return false; m[i] = c->X; m[3 + i] = c->Y; m[6 + i] = c->Z; } return true; }
Display display(const QByteArray &icc) {
    Display d; const QByteArray mon = icc.isEmpty() ? iccProfile(SRGB) : icc, wrk = workProfile(); auto a = cmsOpenProfileFromMem(wrk.constData(), wrk.size()), b = cmsOpenProfileFromMem(mon.constData(), mon.size()); M3 W, B;
    if (b && cmsGetColorSpace(b) == cmsSigRgbData && cmsGetPCS(b) == cmsSigXYZData && cmsIsMatrixShaper(b) && !cmsIsTag(b, cmsSigBToA0Tag) && !cmsIsTag(b, cmsSigBToA1Tag) && colorants(a, W) && colorants(b, B)) {
        auto c = [&](int i, int j, int k, int l) { return B[i] * B[l] - B[j] * B[k]; }; const double det = B[0] * c(4, 5, 7, 8) - B[1] * c(3, 5, 6, 8) + B[2] * c(3, 4, 6, 7);
        const M3 I{c(4, 5, 7, 8), -c(1, 2, 7, 8), c(1, 2, 4, 5), -c(3, 5, 6, 8), c(0, 2, 6, 8), -c(0, 2, 3, 5), c(3, 4, 6, 7), -c(0, 1, 6, 7), c(0, 1, 3, 4)}; d.matrix = std::abs(det) > 1e-6; d.trc.resize(Display::TRC * 3);
        for (int i = 0; i < 3 && d.matrix; i++) for (int j = 0; j < 3; j++) d.m[i * 3 + j] = float((I[i * 3] * W[j] + I[i * 3 + 1] * W[3 + j] + I[i * 3 + 2] * W[6 + j]) / det);
        const cmsTagSignature t[] = {cmsSigRedTRCTag, cmsSigGreenTRCTag, cmsSigBlueTRCTag};
        for (int i = 0; i < 3 && d.matrix; i++) { auto *k = static_cast<cmsToneCurve *>(cmsReadTag(b, t[i])); cmsToneCurve *r = k ? cmsReverseToneCurve(k) : nullptr; if (!r) { d.matrix = false; break; } for (int n = 0; n < Display::TRC; n++) d.trc[n * 3 + i] = std::clamp(cmsEvalToneCurveFloat(r, std::pow(n / float(Display::TRC - 1), 2.2f)), 0.f, 1.f); cmsFreeToneCurve(r); }
    }
    if (a) cmsCloseProfile(a); if (b) cmsCloseProfile(b); if (!d.matrix) d.lut = displayLut(icc); return d;
}
QImage render(const RawImage &im, const Edit &e, int maxSide, const Prepared *pre) {
    const int step = maxSide > 0 ? std::max(1, std::max(im.width, im.height) / maxSide) : 1, w = im.width / step, h = im.height / step;
    QImage o(w, h, QImage::Format_RGBX64); if (o.isNull()) return o;
    const auto p = Color::params(im.color, e.dev); const LayerStack ls = LayerStack::build(e.layers, im.full); const Prepared own = pre ? *pre : Prepared::build(im, e); const DbStack *db = own.db && own.db->on ? own.db.get() : nullptr; const Retouched *rt = own.rt.get(); const FsMap *fs = own.fs.get(); uchar *bits = o.bits(); const auto bpl = o.bytesPerLine();
    std::vector<float> f(65536); for (int i = 0; i < 65536; i++) { qfloat16 q; uint16_t u = i; memcpy(&q, &u, 2); f[i] = q; }
    parallelRows(h, [&](int a, int b) { std::vector<glsl::vec3> r(w); std::vector<glsl::vec3> dl(fs ? w : 0); std::vector<float> tmp, tm(fs ? w : 0), gain(w, 1.f); for (int y = a; y < b; y++) { auto *q = reinterpret_cast<uint16_t *>(bits + bpl * y); const uint16_t *s = &im.px[size_t(y) * step * im.width * 4];
        for (int x = 0; x < w; x++, s += step * 4) { const uint16_t *z = rt ? rt->px(im, x * step, y * step) : s; r[x] = {f[z[0]], f[z[1]], f[z[2]]}; }
        if (fs) { fs->row(y, w, h, dl.data()); own.tone->row(y, w, h, tm.data()); for (int x = 0; x < w; x++) r[x] = glsl::toneMix(r[x], dl[x], tm[x] * own.strength); }
        if (db) db->row(y, w, h, r.data(), p, gain.data(), tmp);
        for (int x = 0; x < w; x++) r[x] = glsl::developPixel(r[x], gain[x], p);
        ls.apply(y, w, h, r.data(), tmp);
        for (int x = 0; x < w; x++, q += 4) { const auto &v = r[x]; q[0] = uint16_t(v.x * 65535 + .5f); q[1] = uint16_t(v.y * 65535 + .5f); q[2] = uint16_t(v.z * 65535 + .5f); q[3] = 65535; } } });
    return o;
}
QImage toSrgb(QImage r) {
    if (r.isNull()) return r; r.convertTo(QImage::Format_RGBX64); static const Xf x(iccProfile(SRGB), TYPE_RGBA_16, TYPE_RGB_8); QImage o(r.size(), QImage::Format_RGB888);
    for (int y = 0; y < r.height(); y++) cmsDoTransform(x.t, r.constScanLine(y), o.scanLine(y), r.width()); return o;
}
QImage toWork(QImage r) {
    if (r.isNull()) return r; if (r.colorSpace().isValid() && r.colorSpace().colorModel() != QColorSpace::ColorModel::Rgb) r = r.convertedToColorSpace(QColorSpace::SRgb); // CMYK i szarości z profilem
    QByteArray icc = r.colorSpace().isValid() ? r.colorSpace().iccProfile() : QByteArray(); if (icc.isEmpty()) icc = iccProfile(SRGB); r.convertTo(QImage::Format_RGBA64); if (r.isNull()) return r; const QByteArray wk = workProfile(), std = iccProfile(SRGB); auto b = cmsOpenProfileFromMem(wk.constData(), wk.size()); cmsHTRANSFORM t = nullptr;
    for (auto &p : {icc, std}) if (!t) if (auto a = cmsOpenProfileFromMem(p.constData(), p.size())) { if (cmsGetColorSpace(a) == cmsSigRgbData) t = cmsCreateTransform(a, TYPE_RGBA_16, b, TYPE_RGBA_16, INTENT_RELATIVE_COLORIMETRIC, cmsFLAGS_NOCACHE | cmsFLAGS_BLACKPOINTCOMPENSATION | cmsFLAGS_NOOPTIMIZE | cmsFLAGS_COPY_ALPHA); cmsCloseProfile(a); }
    cmsCloseProfile(b); if (!t) return {}; uchar *q = r.bits(); const auto bpl = r.bytesPerLine(); const int w = r.width(); parallelRows(r.height(), [&](int a, int e) { for (int y = a; y < e; y++) cmsDoTransform(t, q + bpl * y, q + bpl * y, w); }); cmsDeleteTransform(t); r.setColorSpace({}); return r;
}
static bool writeTiff(const QImage &im, const QByteArray &icc, const QString &path, const ExifInfo &x) {
#ifdef Q_OS_WIN
    TIFF *t = TIFFOpenW(reinterpret_cast<const wchar_t *>(path.utf16()), "w");
#else
    TIFF *t = TIFFOpen(QFile::encodeName(path).constData(), "w");
#endif
    if (!t) return false;
    const int w = im.width(), h = im.height();
    TIFFSetField(t, TIFFTAG_IMAGEWIDTH, w); TIFFSetField(t, TIFFTAG_IMAGELENGTH, h); TIFFSetField(t, TIFFTAG_SAMPLESPERPIXEL, 3); TIFFSetField(t, TIFFTAG_BITSPERSAMPLE, 16);
    TIFFSetField(t, TIFFTAG_PHOTOMETRIC, PHOTOMETRIC_RGB); TIFFSetField(t, TIFFTAG_PLANARCONFIG, PLANARCONFIG_CONTIG); TIFFSetField(t, TIFFTAG_COMPRESSION, COMPRESSION_LZW); TIFFSetField(t, TIFFTAG_PREDICTOR, 2);
    TIFFSetField(t, TIFFTAG_ROWSPERSTRIP, 64); TIFFSetField(t, TIFFTAG_ICCPROFILE, uint32_t(icc.size()), icc.constData());
    TIFFSetField(t, TIFFTAG_XRESOLUTION, 300.f); TIFFSetField(t, TIFFTAG_YRESOLUTION, 300.f); TIFFSetField(t, TIFFTAG_RESOLUTIONUNIT, RESUNIT_INCH); TIFFSetField(t, TIFFTAG_SOFTWARE, "Lico");
    const bool shot = x.shutter > 0 || x.aperture > 0 || x.focal > 0 || x.iso > 0 || x.time.isValid() || !x.lens.isEmpty(); /* pustego katalogu EXIF nie da się zapisać */ const QByteArray when = x.time.isValid() ? x.time.toString(QStringLiteral("yyyy:MM:dd HH:mm:ss")).toUtf8() : QByteArray(); auto str = [&](uint32_t tag, const QByteArray &s) { if (!s.isEmpty()) TIFFSetField(t, tag, s.constData()); };
    str(TIFFTAG_MAKE, x.make.toUtf8()); str(TIFFTAG_MODEL, x.model.toUtf8()); str(TIFFTAG_ARTIST, x.artist.toUtf8()); str(TIFFTAG_DATETIME, when); if (shot) TIFFSetField(t, TIFFTAG_EXIFIFD, uint64_t(0)); // miejsce na adres, uzupełniany niżej
    std::vector<uint16_t> row(size_t(w) * 3); bool ok = true;
    for (int y = 0; y < h && ok; y++) { auto *s = reinterpret_cast<const uint16_t *>(im.constScanLine(y)); for (int x = 0; x < w; x++) for (int c = 0; c < 3; c++) row[x * 3 + c] = s[x * 4 + c]; ok = TIFFWriteScanline(t, row.data(), y) == 1; }
    if (ok && shot) { uint64_t at = 0; ok = TIFFWriteDirectory(t) && !TIFFCreateEXIFDirectory(t);
        if (x.shutter > 0) TIFFSetField(t, EXIFTAG_EXPOSURETIME, x.shutter); if (x.aperture > 0) TIFFSetField(t, EXIFTAG_FNUMBER, x.aperture); if (x.focal > 0) TIFFSetField(t, EXIFTAG_FOCALLENGTH, x.focal); if (x.focal35 > 0) TIFFSetField(t, EXIFTAG_FOCALLENGTHIN35MMFILM, x.focal35);
        if (x.iso > 0) { const uint16_t v = uint16_t(std::min(65535., x.iso)); TIFFSetField(t, EXIFTAG_ISOSPEEDRATINGS, 1, &v); } str(EXIFTAG_DATETIMEORIGINAL, when); str(EXIFTAG_LENSMODEL, x.lens.toUtf8());
        ok = ok && TIFFWriteCustomDirectory(t, &at) && TIFFSetDirectory(t, 0) && TIFFSetField(t, TIFFTAG_EXIFIFD, at) && TIFFWriteDirectory(t); }
    ok = TIFFFlush(t) && ok; TIFFClose(t); return ok;
}
QString save(const RawImage &im, const Edit &e, const Options &o, const Prepared *prep) {
    const QString suf = QFileInfo(o.path).suffix().toLower(), tmp = o.path + QStringLiteral(".part"); const ExifInfo meta = o.camera ? im.exif : ExifInfo();
    auto swap = [&](bool ok) { if (ok) { QFile::remove(o.path); ok = QFile::rename(tmp, o.path); } if (!ok) QFile::remove(tmp); return ok; }; // zapis do pliku tymczasowego i podmiana: przerwany eksport nie niszczy istniejącego pliku
    if (suf == u"psd") { const QString err = Psd::write(im, e, tmp, prep, meta.tiff(im.width, im.height, false)); return !swap(err.isEmpty()) ? err.isEmpty() ? QStringLiteral("Nie udało się zapisać pliku") : err : QString(); }
    QImage r = render(im, e, 0, prep); if (r.isNull()) return QStringLiteral("Za mało pamięci");
    if (o.longSide > 0 && std::max(r.width(), r.height()) > o.longSide) r = r.scaled(o.longSide, o.longSide, Qt::KeepAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_RGBX64);
    const QByteArray icc = iccProfile(o.space); Xf x(icc, TYPE_RGBA_16, TYPE_RGBA_16); if (!x.t) return QStringLiteral("Błąd profilu kolorów");
    uchar *b = r.bits(); const auto bpl = r.bytesPerLine(); const int w = r.width();
    parallelRows(r.height(), [&](int p, int q) { for (int y = p; y < q; y++) { cmsDoTransform(x.t, b + bpl * y, b + bpl * y, w); auto *l = reinterpret_cast<uint16_t *>(b + bpl * y); for (int i = 0; i < w; i++) l[i * 4 + 3] = 65535; } });
    bool ok;
    if (suf == u"tif" || suf == u"tiff") ok = writeTiff(r, icc, tmp, meta);
    else { QImage j = r.convertToFormat(QImage::Format_RGB888); r = {}; j.setColorSpace(QColorSpace::fromIccProfile(icc)); j.setDotsPerMeterX(11811); j.setDotsPerMeterY(11811); QByteArray b; QBuffer q(&b); q.open(QIODevice::WriteOnly); QFile f(tmp);
        ok = j.save(&q, "JPG", o.quality); if (ok) b = ExifInfo::intoJpeg(b, meta.tiff(j.width(), j.height(), o.space == SRGB)); ok = ok && f.open(QIODevice::WriteOnly) && f.write(b) == b.size() && f.flush(); f.close(); }
    return swap(ok) ? QString() : QStringLiteral("Nie udało się zapisać pliku");
}
QByteArray monitorProfile([[maybe_unused]] void *win) {
#ifdef Q_OS_WIN
    MONITORINFOEXW mi{}; mi.cbSize = sizeof mi; if (!GetMonitorInfoW(MonitorFromWindow(HWND(win), MONITOR_DEFAULTTONEAREST), &mi)) return {};
    HDC dc = CreateDCW(L"DISPLAY", mi.szDevice, nullptr, nullptr); if (!dc) return {};
    wchar_t p[MAX_PATH]; DWORD n = MAX_PATH; QByteArray b;
    if (GetICMProfileW(dc, &n, p)) { QFile f(QString::fromWCharArray(p)); if (f.open(QIODevice::ReadOnly)) b = f.readAll(); }
    DeleteDC(dc); return b;
#else
    return {};
#endif
}
}
