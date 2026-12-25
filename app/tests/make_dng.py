"""Tworzy sztuczny plik RAW (DNG, Bayer RGGB, 14 bit) o znanych kolorach: testy nie wymagają prawdziwych zdjęć.
Użycie: make_dng.py plik.dng [szerokość wysokość [podgląd.jpg [model]]]"""
import struct, sys, array
W, H = (int(sys.argv[2]), int(sys.argv[3])) if len(sys.argv) > 3 else (1200, 800)
JPG = open(sys.argv[4], 'rb').read() if len(sys.argv) > 4 else b''
MODEL = (sys.argv[5] if len(sys.argv) > 5 else 'ILCE-6300').encode() + b'\0'
# macierz XYZ->aparat (przykładowa, rząd wielkości jak dla matryc Sony) i balans "as shot" ~D55
CM = [0.5973, -0.1695, -0.0419, -0.3826, 1.1797, 0.2293, -0.0639, 0.1398, 0.5789]
XYZ = [0.9568, 1.0, 0.9214]
neutral = [sum(CM[i * 3 + j] * XYZ[j] for j in range(3)) for i in range(3)]
neutral = [n / neutral[1] for n in neutral]
BL, WL = 512, 15360
# pola: 6 odcieni szarości (liniowo) na górze, na dole kolory liniowe sRGB
S2X = [.4124, .3576, .1805, .2126, .7152, .0722, .0193, .1192, .9505]
greys = [0.02, 0.05, 0.18 / 1.6245, 0.25, 0.5, 1.3]
cols = [(.45, .25, .18), (.3, .02, .02), (.02, .2, .03), (.02, .04, .3), (.35, .3, .02), (.2, .1, .07)]
def cam(c):
    x = [sum(S2X[i * 3 + j] * c[j] for j in range(3)) for i in range(3)]
    x = [x[0] / .9505 * XYZ[0], x[1], x[2] / 1.089 * XYZ[2]]
    return [sum(CM[i * 3 + j] * x[j] for j in range(3)) for i in range(3)]
y1 = sum(CM[3 + j] * XYZ[j] for j in range(3))
def patch(p): return [max(0, min(WL, round(BL + v * (WL - BL) / y1))) for v in p]
top = [patch(cam((g, g, g))) for g in greys]; bot = [patch(cam(c)) for c in cols]
def row(P, a, b): # a,b: kanały dla parzystej/nieparzystej kolumny
    r = array.array('H'); 
    for x in range(W): r.append(P[min(5, x * 6 // W)][b if x & 1 else a])
    return r
rows = {(t, o): row(top if t else bot, *((0, 1) if o == 0 else (1, 2))).tobytes() for t in (1, 0) for o in (0, 1)}
data = b''.join(rows[(1 if y < H // 2 else 0, y & 1)] for y in range(H))
sr = lambda v: struct.pack('<%di' % (2 * len(v)), *[k for f in v for k in (round(f * 10000), 10000)])
ur = lambda v: struct.pack('<%dI' % (2 * len(v)), *[k for f in v for k in (round(f * 1000000), 1000000)])
T = [(254, 4, 1, struct.pack('<I', 0)), (256, 4, 1, struct.pack('<I', W)), (257, 4, 1, struct.pack('<I', H)), (258, 3, 1, struct.pack('<H', 16)), (259, 3, 1, struct.pack('<H', 1)),
     (262, 3, 1, struct.pack('<H', 32803)), (271, 2, 5, b'SONY\0'), (272, 2, len(MODEL), MODEL), (273, 4, 1, None), (274, 3, 1, struct.pack('<H', 1)), (277, 3, 1, struct.pack('<H', 1)),
     (278, 4, 1, struct.pack('<I', H)), (279, 4, 1, struct.pack('<I', len(data))), (33421, 3, 2, struct.pack('<2H', 2, 2)), (33422, 1, 4, bytes([0, 1, 1, 2])),
     (50706, 1, 4, bytes([1, 4, 0, 0])), (50708, 2, 5 + len(MODEL), b'Sony ' + MODEL), (50714, 3, 1, struct.pack('<H', BL)), (50717, 4, 1, struct.pack('<I', WL)),
     (50721, 10, 9, sr(CM)), (50728, 5, 3, ur(neutral)), (50778, 3, 1, struct.pack('<H', 21))]
if JPG: T.insert([t[0] for t in T].index(33421), (330, 4, 1, None))
base = 8 + 2 + 12 * len(T) + 4; extra = b''; sizes = {}
for t in T:
    if t[3] and len(t[3]) > 4: extra += b'\0' * (len(extra) % 2); sizes[t[0]] = base + len(extra); extra += t[3]
off = base + len(extra); off += -off % 16
out = struct.pack('<2sHIH', b'II', 42, 8, len(T))
for tag, ty, n, v in T:
    if tag == 330: v = struct.pack('<I', off + len(data) + len(data) % 2)
    if tag == 273: v = struct.pack('<I', off)
    out += struct.pack('<HHI', tag, ty, n) + (struct.pack('<I', sizes[tag]) if tag in sizes else v.ljust(4, b'\0'))
out += struct.pack('<I', 0) + extra
out = out.ljust(off, b'\0') + data
if JPG: # osadzony podgląd jako SubIFD
    out += b'\0' * (len(data) % 2); i = JPG.index(b'\xff\xc0'); h, w = struct.unpack('>HH', JPG[i + 5:i + 9])
    S = [(254, 4, 1, 1), (256, 4, 1, w), (257, 4, 1, h), (258, 3, 1, 8), (259, 3, 1, 7), (262, 3, 1, 6), (273, 4, 1, len(out) + 2 + 120 + 4), (277, 3, 1, 3), (278, 4, 1, h), (279, 4, 1, len(JPG))]
    out += struct.pack('<H', len(S)) + b''.join(struct.pack('<HHII', *e) for e in S) + struct.pack('<I', 0) + JPG
open(sys.argv[1], 'wb').write(out)
