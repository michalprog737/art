#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <QString>
#include <QStringList>
// ——— minimalna warstwa GLSL dla C++ ———
namespace glsl {
struct vec3 { float x = 0, y = 0, z = 0; vec3() = default; vec3(float a, float b, float c) : x(a), y(b), z(c) {} };
struct vec4 { float x = 0, y = 0, z = 0, w = 0; };
inline vec3 operator+(vec3 a, vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline vec3 operator-(vec3 a, vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline vec3 operator*(vec3 a, vec3 b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
inline vec3 operator*(vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(vec3 a, vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float max(float a, float b) { return a > b ? a : b; }
inline float min(float a, float b) { return a < b ? a : b; }
inline float clamp(float v, float a, float b) { return min(max(v, a), b); }
inline vec3 clamp(vec3 v, vec3 a, vec3 b) { return {clamp(v.x, a.x, b.x), clamp(v.y, a.y, b.y), clamp(v.z, a.z, b.z)}; }
inline vec3 mix(vec3 a, vec3 b, float t) { return a + (b - a) * t; }
inline float smoothstep(float a, float b, float x) { float t = clamp((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
using std::abs; using std::exp; using std::pow;
#define FN inline
#include "../shaders/develop_math.glsl"
#include "../shaders/layers_math.glsl"
#undef FN
}
// ——— ustawienia użytkownika ———
struct CameraColor { // stałe zdjęcia, wyliczane przy odczycie
    std::array<double, 9> xyzToCam{}; // macierz D65 aparatu
    std::array<double, 3> asShotMul{1, 1, 1};
    double temp = 5200, tint = 0;
};
struct Develop {
    double temp = 5200, tint = 0, exposure = 0, contrast = 0, highlights = 0, shadows = 0, whites = 0, blacks = 0, vibrance = 0, saturation = 0;
    bool operator==(const Develop &) const = default;
    double *field(const QString &n);
    static Develop defaults(const CameraColor &c) { Develop d; d.temp = std::round(c.temp / 10) * 10; d.tint = std::round(c.tint); return d; }
};
namespace Color {
void estimateWhite(CameraColor &c);                                         // temperatura/tinta z mnożników aparatu
std::array<double, 3> multipliers(const CameraColor &c, double T, double tint); // G = 1
std::array<double, 9> camToWork(const CameraColor &c);                      // wiersze sumują się do 1
glsl::DevParams params(const CameraColor &c, const Develop &d);
}
