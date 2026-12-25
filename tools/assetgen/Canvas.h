#pragma once
// Offline painter: anti-aliased signed-distance shapes with volumetric shading, grain and rim light.
#include "core/Json.h"
#include "core/Math.h"
#include <functional>
#include <string>
#include <vector>

using Sdf = std::function<float(Vec2)>;       // negative inside, in pixels

struct Brush {
    Color top{0.5f, 0.5f, 0.5f, 1}, bottom{0.2f, 0.2f, 0.2f, 1};
    Color rim{1, 1, 1, 1};
    float rimAmount = 0.35f;
    float depth = 12;                         // how far from the edge the form keeps curving
    float grain = 0.12f, grainScale = 0.08f;
    float outline = 2.0f;                     // dark contour width
    Color outlineColor{0.03f, 0.03f, 0.05f, 1};
    float feather = 1.0f;
    uint32_t seed = 1;
};

class Canvas {
public:
    int w, h;
    std::vector<Color> px;
    Canvas(int w_, int h_, Color c = {0, 0, 0, 0}) : w(w_), h(h_), px((size_t)w_ * h_, c) {}
    void blend(int x, int y, Color c);
    void add(int x, int y, Color c);
    void shape(const Sdf& f, Rect bounds, const Brush& b);
    void flat(const Sdf& f, Rect bounds, Color c, float feather = 1.0f);
    void glow(Vec2 c, float r, Color col, float power = 2);
    void gradientV(Color a, Color b);
    void blit(const Canvas& src, int x, int y);
    void wrapEdges(int margin);               // makes the picture tile horizontally
    bool save(const std::string& path) const;
};

namespace sdf {
inline float circle(Vec2 p, Vec2 c, float r) { return dist(p, c) - r; }
inline float ellipse(Vec2 p, Vec2 c, float rx, float ry) {
    Vec2 q{(p.x - c.x) / rx, (p.y - c.y) / ry};
    float l = q.len();
    return l < 1e-4f ? -std::min(rx, ry) : (l - 1) * l / Vec2{q.x / rx, q.y / ry}.len();
}
inline float capsule(Vec2 p, Vec2 a, Vec2 b, float ra, float rb) {
    Vec2 ab = b - a; float t = clamp01(dot(p - a, ab) / std::max(1e-4f, ab.len2()));
    return dist(p, a + ab * t) - lerp(ra, rb, t);
}
inline float box(Vec2 p, Vec2 c, float hw, float hh, float r = 0) {
    float dx = std::fabs(p.x - c.x) - hw + r, dy = std::fabs(p.y - c.y) - hh + r;
    return Vec2{std::max(dx, 0.f), std::max(dy, 0.f)}.len() + std::min(std::max(dx, dy), 0.f) - r;
}
float polygon(Vec2 p, const std::vector<Vec2>& v);
float curve(Vec2 p, Vec2 a, Vec2 b, Vec2 c, float ra, float rb);   // quadratic bezier with tapering width
inline float smin(float a, float b, float k) { float h = clamp01(0.5f + 0.5f * (b - a) / k); return lerp(b, a, h) - k * h * (1 - h); }
}

inline Color hexs(const std::string& s, float a = 1) { return hex((uint32_t)std::strtoul(s.c_str(), nullptr, 16), a); }
inline Color mix(Color a, Color b, float t) { Color c = lerp(a, b, t); c.a = a.a; return c; }

struct Job { std::string name; std::function<void()> run; };
void environmentJobs(const std::string& root, std::vector<Job>& jobs);
void creatureJobs(const std::string& root, std::vector<Job>& jobs);
void itemJobs(const std::string& root, std::vector<Job>& jobs);
void audioJobs(const std::string& root, std::vector<Job>& jobs);
