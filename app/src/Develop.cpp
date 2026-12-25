#include "Develop.h"
using M3 = std::array<double, 9>; using V3 = std::array<double, 3>;
static V3 mul(const M3 &m, const V3 &v) { V3 r; for (int i = 0; i < 3; i++) r[i] = m[i * 3] * v[0] + m[i * 3 + 1] * v[1] + m[i * 3 + 2] * v[2]; return r; }
static M3 mul(const M3 &a, const M3 &b) { M3 r{}; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) for (int k = 0; k < 3; k++) r[i * 3 + j] += a[i * 3 + k] * b[k * 3 + j]; return r; }
static M3 inv(const M3 &m) {
    auto c = [&](int a, int b, int d, int e) { return m[a] * m[e] - m[b] * m[d]; };
    double det = m[0] * c(4, 5, 7, 8) - m[1] * c(3, 5, 6, 8) + m[2] * c(3, 4, 6, 7);
    M3 r{c(4, 5, 7, 8), -c(1, 2, 7, 8), c(1, 2, 4, 5), -c(3, 5, 6, 8), c(0, 2, 6, 8), -c(0, 2, 3, 5), c(3, 4, 6, 7), -c(0, 1, 6, 7), c(0, 1, 3, 4)};
    for (auto &x : r) x /= det;
    return r;
}
// Rec.2020 (D65) liniowe -> XYZ
static const M3 WORK_XYZ{0.6369580, 0.1446169, 0.1688810, 0.2627002, 0.6779981, 0.0593017, 0.0, 0.0280727, 1.0609851};
// krzywa Plancka w CIE 1960 (Krystek 1985)
static void planck(double T, double &u, double &v) {
    u = (0.860117757 + 1.54118254e-4 * T + 1.28641212e-7 * T * T) / (1 + 8.42420235e-4 * T + 7.08145163e-7 * T * T);
    v = (0.317398726 + 4.22806245e-5 * T + 4.20481691e-8 * T * T) / (1 - 2.89741816e-5 * T + 1.61456053e-7 * T * T);
}
static void normal(double T, double &nu, double &nv) { // prostopadła, zwrócona ku zieleni (większe v)
    double a, b, c, d; planck(T * 0.999, a, b); planck(T * 1.001, c, d);
    double du = c - a, dv = d - b, l = std::hypot(du, dv); nu = dv / l; nv = -du / l; if (nv < 0) { nu = -nu; nv = -nv; }
}
constexpr double TINT = 3000;
double *Develop::field(const QString &n) {
    static const std::array<std::pair<const char *, double Develop::*>, 10> F{{{"temp", &Develop::temp}, {"tint", &Develop::tint}, {"exposure", &Develop::exposure}, {"contrast", &Develop::contrast}, {"highlights", &Develop::highlights}, {"shadows", &Develop::shadows}, {"whites", &Develop::whites}, {"blacks", &Develop::blacks}, {"vibrance", &Develop::vibrance}, {"saturation", &Develop::saturation}}};
    for (auto &f : F) if (n == QLatin1String(f.first)) return &(this->*f.second);
    return nullptr;
}
namespace Color {
V3 multipliers(const CameraColor &c, double T, double tint) {
    double u, v, nu, nv; planck(T, u, v); normal(T, nu, nv); u += nu * tint / TINT; v += nv * tint / TINT;
    double d = 2 * u - 8 * v + 4, x = 3 * u / d, y = 2 * v / d;
    V3 n = mul(c.xyzToCam, V3{x / y, 1, (1 - x - y) / y});
    for (auto &k : n) k = std::max(k, 1e-4);
    return {n[1] / n[0], 1, n[1] / n[2]};
}
void estimateWhite(CameraColor &c) {
    V3 X = mul(inv(c.xyzToCam), V3{1 / c.asShotMul[0], 1 / c.asShotMul[1], 1 / c.asShotMul[2]});
    double s = X[0] + 15 * X[1] + 3 * X[2], u = 4 * X[0] / s, v = 6 * X[1] / s, best = 1e9;
    for (double m = 60; m < 520; m += 0.1) { double a, b, T = 1e6 / m; planck(T, a, b); double e = std::hypot(u - a, v - b); if (e < best) { best = e; c.temp = T; } }
    double a, b, nu, nv; planck(c.temp, a, b); normal(c.temp, nu, nv);
    c.temp = std::clamp(c.temp, 2000.0, 15000.0); c.tint = std::clamp(((u - a) * nu + (v - b) * nv) * TINT, -150.0, 150.0);
}
M3 camToWork(const CameraColor &c) {
    M3 m = mul(c.xyzToCam, WORK_XYZ);
    for (int i = 0; i < 3; i++) { double s = m[i * 3] + m[i * 3 + 1] + m[i * 3 + 2]; for (int j = 0; j < 3; j++) m[i * 3 + j] /= s; }
    return inv(m);
}
glsl::DevParams params(const CameraColor &c, const Develop &d) {
    glsl::DevParams p; M3 m = camToWork(c);
    auto row = [&](int i) { return glsl::vec4{float(m[i * 3]), float(m[i * 3 + 1]), float(m[i * 3 + 2]), 0}; };
    p.m0 = row(0); p.m1 = row(1); p.m2 = row(2);
    // zapisany "as shot" ma zaokrąglone K; przy niezmienionych suwakach mnożnik ma być dokładnie 1
    Develop def = Develop::defaults(c); V3 a = multipliers(c, def.temp, def.tint), b = multipliers(c, d.temp, d.tint);
    constexpr double BASE_EV = 0.7; // RAW jest naświetlany z zapasem na światła
    p.wb = {float(b[0] / a[0]), 1, float(b[2] / a[2]), float(std::exp2(d.exposure + BASE_EV))};
    p.tone = {float(d.contrast / 100), float(d.highlights / 100), float(d.shadows / 100), float(d.whites / 100)};
    p.col = {float(d.blacks / 100), float(d.vibrance / 100), float(d.saturation / 100), 0};
    return p;
}
}
