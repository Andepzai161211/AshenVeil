#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

constexpr float PI = 3.14159265358979f;
constexpr float TAU = PI * 2.0f;
constexpr float DEG = PI / 180.0f;

struct Vec2 {
    float x = 0, y = 0;
    Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    Vec2 operator-() const { return {-x, -y}; }
    Vec2& operator+=(Vec2 o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(Vec2 o) { x -= o.x; y -= o.y; return *this; }
    Vec2& operator*=(float s) { x *= s; y *= s; return *this; }
    float len() const { return std::sqrt(x * x + y * y); }
    float len2() const { return x * x + y * y; }
    float angle() const { return std::atan2(y, x); }
    Vec2 norm() const { float l = len(); return l > 1e-5f ? Vec2{x / l, y / l} : Vec2{}; }
    Vec2 perp() const { return {-y, x}; }
};
inline Vec2 fromAngle(float a, float l = 1) { return {std::cos(a) * l, std::sin(a) * l}; }
inline float dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
inline float dist(Vec2 a, Vec2 b) { return (a - b).len(); }

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    float right() const { return x + w; }
    float bottom() const { return y + h; }
    Vec2 center() const { return {x + w * 0.5f, y + h * 0.5f}; }
    bool overlaps(const Rect& o) const { return x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h; }
    bool contains(Vec2 p) const { return p.x >= x && p.x < x + w && p.y >= y && p.y < y + h; }
    Rect inflated(float d) const { return {x - d, y - d, w + 2 * d, h + 2 * d}; }
    static Rect around(Vec2 c, float hw, float hh) { return {c.x - hw, c.y - hh, hw * 2, hh * 2}; }
};

struct Color {
    float r = 1, g = 1, b = 1, a = 1;
    Color alpha(float na) const { return {r, g, b, na}; }
    Color fade(float m) const { return {r, g, b, a * m}; }
    Color scaled(float m) const { return {r * m, g * m, b * m, a}; }
};
inline Color hex(uint32_t rgb, float a = 1) {
    return {((rgb >> 16) & 255) / 255.f, ((rgb >> 8) & 255) / 255.f, (rgb & 255) / 255.f, a};
}

inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline Vec2 lerp(Vec2 a, Vec2 b, float t) { return {lerp(a.x, b.x, t), lerp(a.y, b.y, t)}; }
inline Color lerp(Color a, Color b, float t) { return {lerp(a.r, b.r, t), lerp(a.g, b.g, t), lerp(a.b, b.b, t), lerp(a.a, b.a, t)}; }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float clamp01(float v) { return clampf(v, 0, 1); }
inline float approach(float v, float target, float step) { return v < target ? std::min(v + step, target) : std::max(v - step, target); }
inline float signf(float v) { return v > 0 ? 1.0f : (v < 0 ? -1.0f : 0.0f); }
// Frame-rate independent exponential smoothing factor.
inline float damp(float rate, float dt) { return 1.0f - std::exp(-rate * dt); }
inline float smooth(float t) { t = clamp01(t); return t * t * (3 - 2 * t); }
inline float easeOut(float t) { t = 1 - clamp01(t); return 1 - t * t * t; }
inline float easeIn(float t) { t = clamp01(t); return t * t * t; }
inline float easeOutBack(float t) { t = clamp01(t) - 1; return 1 + 2.7f * t * t * t + 1.7f * t * t; }
inline float wrapAngle(float a) { while (a > PI) a -= TAU; while (a < -PI) a += TAU; return a; }

inline float pointSegment(Vec2 p, Vec2 a, Vec2 b) {
    Vec2 ab = b - a;
    float t = clamp01(dot(p - a, ab) / std::max(1e-5f, ab.len2()));
    return dist(p, a + ab * t);
}
inline bool circleRect(Vec2 c, float r, const Rect& b) {
    float dx = c.x - clampf(c.x, b.x, b.right()), dy = c.y - clampf(c.y, b.y, b.bottom());
    return dx * dx + dy * dy <= r * r;
}
// Thick segment against a box, sampled finely enough for gameplay hit tests.
inline bool segmentRect(Vec2 a, Vec2 b, float r, const Rect& box) {
    int n = std::max(1, (int)(dist(a, b) / std::max(4.0f, r)));
    for (int i = 0; i <= n; i++) if (circleRect(lerp(a, b, (float)i / n), r, box)) return true;
    return false;
}

// Small deterministic generator (xorshift*): identical results in the tools and in the game.
struct Rng {
    uint64_t s = 0x9E3779B97F4A7C15ull;
    explicit Rng(uint64_t seed = 1) { reseed(seed); }
    void reseed(uint64_t seed) { s = seed * 0x9E3779B97F4A7C15ull + 0xD1B54A32D192ED03ull; if (!s) s = 1; next(); next(); }
    uint32_t next() { s ^= s >> 12; s ^= s << 25; s ^= s >> 27; return (uint32_t)((s * 0x2545F4914F6CDD1Dull) >> 32); }
    float f() { return (next() >> 8) / 16777216.0f; }
    float range(float a, float b) { return a + (b - a) * f(); }
    int irange(int a, int b) { return b <= a ? a : a + (int)(next() % (uint32_t)(b - a + 1)); }  // inclusive
    bool chance(float p) { return f() < p; }
    float sign() { return (next() & 1) ? 1.0f : -1.0f; }
};
inline uint32_t hash2(int x, int y, uint32_t seed = 0) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
inline float hash01(int x, int y, uint32_t seed = 0) { return (hash2(x, y, seed) >> 8) / 16777216.0f; }
inline float valueNoise(float x, float y, uint32_t seed = 0) {
    int ix = (int)std::floor(x), iy = (int)std::floor(y);
    float fx = smooth(x - ix), fy = smooth(y - iy);
    return lerp(lerp(hash01(ix, iy, seed), hash01(ix + 1, iy, seed), fx),
                lerp(hash01(ix, iy + 1, seed), hash01(ix + 1, iy + 1, seed), fx), fy);
}
inline float fbm(float x, float y, int oct, uint32_t seed = 0) {
    float v = 0, a = 0.5f, n = 0;
    for (int i = 0; i < oct; i++) { v += a * valueNoise(x, y, seed + i * 17); n += a; a *= 0.5f; x *= 2.03f; y *= 2.03f; }
    return v / n;
}
