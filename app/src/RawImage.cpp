#include "RawImage.h"
#include "DodgeBurn.h"
#include <QColorSpace>
#include <QFile>
#include <QTransform>
#include <functional>
#include <libraw/libraw.h>
#include <qfloat16.h>
#include <thread>
void parallelRows(int h, const std::function<void(int, int)> &fn) {
    int n = std::clamp<int>(std::thread::hardware_concurrency(), 1, 32); std::vector<std::thread> t;
    for (int i = 0; i < n; i++) t.emplace_back(fn, int(int64_t(h) * i / n), int(int64_t(h) * (i + 1) / n));
    for (auto &x : t) x.join();
}
static int openRaw(LibRaw &r, const QString &p) {
#ifdef Q_OS_WIN
    return r.open_file(reinterpret_cast<const wchar_t *>(p.utf16())); // polskie znaki w ścieżkach
#else
    return r.open_file(QFile::encodeName(p).constData());
#endif
}
RawLoader::Meta RawLoader::meta(const QString &path) {
    auto r = std::make_unique<LibRaw>(); if (openRaw(*r, path)) return {};
    return {QString::fromUtf8(r->imgdata.idata.model), QDateTime::fromSecsSinceEpoch(r->imgdata.other.timestamp)};
}
static CameraColor colorOf(const LibRaw &r) {
    CameraColor c; auto &C = r.imgdata.color; double s = 0; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) s += std::abs(c.xyzToCam[i * 3 + j] = C.cam_xyz[i][j]);
    if (s < 0.01) c.xyzToCam = {3.2404542, -1.5371385, -0.4985314, -0.9692660, 1.8760108, 0.0415560, 0.0556434, -0.2040259, 1.0572252};
    const float *m = C.cam_mul[0] > 0 && C.cam_mul[1] > 0 && C.cam_mul[2] > 0 ? C.cam_mul : C.pre_mul; c.asShotMul = {m[0] / m[1], 1, m[2] / m[1]}; Color::estimateWhite(c); return c;
}
CameraColor RawLoader::color(const QString &path, bool *ok) { auto r = std::make_unique<LibRaw>(); const bool k = !openRaw(*r, path); if (ok) *ok = k; return k ? colorOf(*r) : CameraColor(); }
QImage RawLoader::embeddedPreview(const QString &path) {
    auto r = std::make_unique<LibRaw>();
    if (openRaw(*r, path) || r->unpack_thumb()) return {};
    auto &t = r->imgdata.thumbnail;
    if (t.tformat != LIBRAW_THUMBNAIL_JPEG) return {};
    QImage im = QImage::fromData(reinterpret_cast<const uchar *>(t.thumb), t.tlength);
    if (r->imgdata.color.ExifColorSpace == LIBRAW_COLORSPACE_AdobeRGB) { im.setColorSpace(QColorSpace::AdobeRgb); im.convertToColorSpace(QColorSpace::SRgb); } // Sony nie wpisuje profilu do podglądu
    int f = r->imgdata.sizes.flip; QTransform x;
    if (f == 3) x.rotate(180); else if (f == 5) x.rotate(270); else if (f == 6) x.rotate(90);
    return (f ? im.transformed(x) : im).convertToFormat(QImage::Format_RGBA8888);
}
RawPtr RawLoader::load(const QString &path, bool half, QString *error) {
    auto r = std::make_unique<LibRaw>(); auto &P = r->imgdata.params; auto &I = r->imgdata.idata;
    auto fail = [&](int e) -> RawPtr { if (error) *error = QString::fromUtf8(libraw_strerror(e)); return nullptr; };
    if (int e = openRaw(*r, path)) return fail(e);
    const auto &Z = r->imgdata.sizes; const QSize full = Z.flip & 4 ? QSize(Z.height, Z.width) : QSize(Z.width, Z.height);
    P.output_color = 0; P.gamm[0] = P.gamm[1] = 1; P.no_auto_bright = 1; P.output_bps = 16; P.use_camera_wb = 1;
    P.adjust_maximum_thr = 0; // stały poziom bieli: ta sama ekspozycja dla całej serii
    P.half_size = half; P.user_qual = 3; // AHD
    if (int e = r->unpack()) return fail(e);
    if (int e = r->dcraw_process()) return fail(e);
    auto out = std::make_shared<RawImage>(); out->half = half; out->full = full;
    out->color = colorOf(*r);
    auto &O = r->imgdata.other; out->camera = QString::fromUtf8(I.model);
    QStringList inf; const char *lens = r->imgdata.lens.Lens; if (lens[0]) inf << QString::fromUtf8(lens);
    if (O.focal_len > 0) inf << QStringLiteral("%1 mm").arg(std::lround(O.focal_len));
    if (O.aperture > 0) inf << QStringLiteral("f/%1").arg(O.aperture, 0, 'g', 2);
    if (O.shutter > 0) inf << (O.shutter < 0.4 ? QStringLiteral("1/%1 s").arg(std::lround(1 / O.shutter)) : QStringLiteral("%1 s").arg(O.shutter, 0, 'g', 2));
    if (O.iso_speed > 0) inf << QStringLiteral("ISO %1").arg(std::lround(O.iso_speed));
    auto text = [](const char *s, size_t n) { return QString::fromUtf8(s, qstrnlen(s, n)).trimmed(); }; const auto &L = r->imgdata.lens; auto &X = out->exif;
    X.make = text(I.make, sizeof I.make); X.model = out->camera; X.lens = text(L.Lens, sizeof L.Lens); X.artist = text(O.artist, sizeof O.artist); if (O.timestamp > 0) X.time = QDateTime::fromSecsSinceEpoch(O.timestamp); X.iso = O.iso_speed; X.shutter = O.shutter; X.aperture = O.aperture; X.focal = O.focal_len; X.focal35 = L.FocalLengthIn35mmFormat;
    out->info = inf.join(QStringLiteral("  "));
    int e = 0; libraw_processed_image_t *im = r->dcraw_make_mem_image(&e); if (!im) return fail(e);
    r.reset(); // zwalnia bufory RAW przed alokacją wyniku
    if (im->colors != 3 || im->bits != 16) { LibRaw::dcraw_clear_mem(im); if (error) *error = QStringLiteral("nieobsługiwany układ kolorów"); return nullptr; }
    out->width = im->width; out->height = im->height; out->px.resize(size_t(im->width) * im->height * 4);
    std::vector<uint16_t> h(65536); for (int i = 0; i < 65536; i++) { qfloat16 f(i / 65535.f); memcpy(&h[i], &f, 2); }
    auto *src = reinterpret_cast<const uint16_t *>(im->data); const uint16_t one = h[65535]; const int w = im->width;
    parallelRows(out->height, [&](int a, int b) { for (size_t i = size_t(a) * w; i < size_t(b) * w; i++) { for (int c = 0; c < 3; c++) out->px[i * 4 + c] = h[src[i * 3 + c]]; out->px[i * 4 + 3] = one; } });
    LibRaw::dcraw_clear_mem(im); buildTone(*out);
    return out;
}
