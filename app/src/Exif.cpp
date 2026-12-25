#include "Exif.h"
#include <cmath>
#include <vector>
namespace {
using Rat = std::pair<quint32, quint32>;
struct Entry { quint16 tag, type; quint32 count; QByteArray data; };
struct Ifd { // little endian; wpisy muszą rosnąć wg numeru
    std::vector<Entry> e;
    static void u16(QByteArray &b, quint32 v) { b.append(char(v & 255)); b.append(char(v >> 8 & 255)); }
    static void u32(QByteArray &b, quint32 v) { u16(b, v & 65535); u16(b, v >> 16); }
    void text(quint16 t, const QString &s) { if (s.isEmpty()) return; QByteArray b = s.toUtf8(); b.append('\0'); e.push_back({t, 2, quint32(b.size()), b}); }
    void raw(quint16 t, const char *s) { e.push_back({t, 7, 4, QByteArray(s, 4)}); }
    void num(quint16 t, quint32 v, bool wide = false) { QByteArray b; if (wide) u32(b, v); else u16(b, v); e.push_back({t, quint16(wide ? 4 : 3), 1, b}); }
    void rat(quint16 t, Rat r) { QByteArray b; u32(b, r.first); u32(b, r.second); e.push_back({t, 5, 1, b}); }
    QByteArray bytes(quint32 at) const { // at: położenie katalogu w pliku
        QByteArray h, d; u16(h, quint32(e.size())); const quint32 data = at + 2 + quint32(e.size()) * 12 + 4;
        for (auto &x : e) { u16(h, x.tag); u16(h, x.type); u32(h, x.count); if (x.data.size() <= 4) h += x.data + QByteArray(4 - x.data.size(), '\0'); else { u32(h, data + quint32(d.size())); d += x.data; if (d.size() & 1) d.append('\0'); } }
        u32(h, 0); return h + d;
    }
};
}
QByteArray ExifInfo::tiff(int w, int h, bool srgb) const {
    if (empty()) return {}; const QString when = time.isValid() ? time.toString(QStringLiteral("yyyy:MM:dd HH:mm:ss")) : QString(); auto r = [](double v, quint32 d) { return Rat(quint32(std::lround(v * d)), d); };
    Ifd x; if (shutter > 0) x.rat(0x829A, shutter < .4 ? Rat(1, quint32(std::lround(1 / shutter))) : r(shutter, 10)); if (aperture > 0) x.rat(0x829D, r(aperture, 10)); if (iso > 0) x.num(0x8827, quint32(std::min(65535., iso))); x.raw(0x9000, "0232"); x.text(0x9003, when); x.text(0x9004, when);
    if (focal > 0) x.rat(0x920A, r(focal, 10)); x.num(0xA001, srgb ? 1 : 65535); x.num(0xA002, quint32(w), true); x.num(0xA003, quint32(h), true); if (focal35 > 0) x.num(0xA405, quint32(focal35)); x.text(0xA434, lens);
    Ifd m; m.text(0x010F, make); m.text(0x0110, model); m.num(0x0112, 1); m.rat(0x011A, {300, 1}); m.rat(0x011B, {300, 1}); m.num(0x0128, 2); m.text(0x0131, QStringLiteral("Lico")); m.text(0x0132, when); m.text(0x013B, artist); m.num(0x8769, 0, true);
    const quint32 at = 8 + quint32(m.bytes(8).size()); m.e.back().data.clear(); Ifd::u32(m.e.back().data, at);
    QByteArray o("II*\0\x08\0\0\0", 8); return o + m.bytes(8) + x.bytes(at);
}
QByteArray ExifInfo::intoJpeg(const QByteArray &j, const QByteArray &t) {
    if (t.isEmpty() || t.size() > 65000 || !j.startsWith("\xFF\xD8")) return j; const int n = int(t.size()) + 8; QByteArray a("\xFF\xE1"); a.append(char(n >> 8)); a.append(char(n & 255)); a.append("Exif\0\0", 6); QByteArray o = j; o.insert(2, a + t); return o;
}
