#include "Canvas.h"
#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>

void Canvas::blend(int x, int y, Color c) {
    if (x < 0 || y < 0 || x >= w || y >= h || c.a <= 0) return;
    Color& d = px[(size_t)y * w + x];
    float a = c.a + d.a * (1 - c.a);
    if (a <= 1e-5f) return;
    auto ch = [&](float s, float t) { return (s * c.a + t * d.a * (1 - c.a)) / a; };
    d = {ch(c.r, d.r), ch(c.g, d.g), ch(c.b, d.b), a};
}
void Canvas::add(int x, int y, Color c) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    Color& d = px[(size_t)y * w + x];
    float na = std::max(d.a, c.a);
    d = {std::min(1.f, d.r + c.r * c.a), std::min(1.f, d.g + c.g * c.a), std::min(1.f, d.b + c.b * c.a), na};
}
void Canvas::shape(const Sdf& f, Rect b, const Brush& br) {
    int x0 = std::max(0, (int)b.x), y0 = std::max(0, (int)b.y), x1 = std::min(w, (int)b.right() + 1), y1 = std::min(h, (int)b.bottom() + 1);
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        Vec2 p{x + 0.5f, y + 0.5f};
        float d = f(p);
        if (d > br.outline + br.feather) continue;
        float cover = clamp01((br.outline - d) / br.feather + 0.5f);
        float inner = clamp01(-d / br.feather + 0.5f);
        Color c = br.outlineColor;
        if (inner > 0) {
            // Treat the distance field as a rounded height map and light it from the upper left.
            float e = 1.5f;
            Vec2 grad{f({p.x + e, p.y}) - d, f({p.x, p.y + e}) - d};
            grad = grad.norm();
            float bend = 1 - clamp01(-d / br.depth);
            bend = bend * bend;
            Vec2 n = grad * bend;
            float nz = std::sqrt(std::max(0.05f, 1 - n.len2()));
            float lit = clamp01(-n.x * 0.42f - n.y * 0.66f + nz * 0.62f);
            float t = clamp01((p.y - b.y) / std::max(1.f, b.h));
            Color base = lerp(br.top, br.bottom, t);
            float g = 1 + (fbm(p.x * br.grainScale, p.y * br.grainScale, 4, br.seed) - 0.5f) * 2 * br.grain;
            base = base.scaled((0.42f + 0.86f * lit) * g);
            float rim = clamp01(-n.x * 0.5f - n.y * 0.8f) * bend * br.rimAmount;
            base = lerp(base, br.rim, rim);
            c = lerp(br.outlineColor, base, inner);
        }
        c.a = cover * br.top.a;
        c.r = clamp01(c.r); c.g = clamp01(c.g); c.b = clamp01(c.b);
        blend(x, y, c);
    }
}
void Canvas::flat(const Sdf& f, Rect b, Color col, float feather) {
    int x0 = std::max(0, (int)b.x), y0 = std::max(0, (int)b.y), x1 = std::min(w, (int)b.right() + 1), y1 = std::min(h, (int)b.bottom() + 1);
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        float d = f({x + 0.5f, y + 0.5f});
        float a = clamp01(-d / feather + 0.5f);
        if (a > 0) blend(x, y, col.fade(a));
    }
}
void Canvas::glow(Vec2 c, float r, Color col, float power) {
    for (int y = (int)(c.y - r); y <= c.y + r; y++) for (int x = (int)(c.x - r); x <= c.x + r; x++) {
        float d = dist({x + 0.5f, y + 0.5f}, c) / r;
        if (d < 1) blend(x, y, col.fade(std::pow(1 - d, power)));
    }
}
void Canvas::gradientV(Color a, Color b) {
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) px[(size_t)y * w + x] = lerp(a, b, smooth((float)y / h));
}
void Canvas::blit(const Canvas& s, int ox, int oy) {
    for (int y = 0; y < s.h; y++) for (int x = 0; x < s.w; x++) {
        int dx = x + ox, dy = y + oy;
        if (dx >= 0 && dy >= 0 && dx < w && dy < h) px[(size_t)dy * w + dx] = s.px[(size_t)y * s.w + x];
    }
}
void Canvas::wrapEdges(int m) {
    std::vector<Color> src = px;
    for (int y = 0; y < h; y++) for (int x = 0; x < m; x++) {
        float t = (float)x / m;
        Color a = src[(size_t)y * w + x], b = src[(size_t)y * w + (w - m + x)];
        Color c = lerp(b, a, smooth(t));
        px[(size_t)y * w + x] = c;
    }
}
bool Canvas::save(const std::string& path) const {
    SDL_Surface* s = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
    if (!s) return false;
    for (int y = 0; y < h; y++) {
        auto* row = (Uint8*)s->pixels + (size_t)y * s->pitch;
        for (int x = 0; x < w; x++) {
            const Color& c = px[(size_t)y * w + x];
            float dither = (hash01(x, y, 91) - 0.5f);
            row[x * 4 + 0] = (Uint8)clampf(c.r * 255 + dither + 0.5f, 0, 255); row[x * 4 + 1] = (Uint8)clampf(c.g * 255 + dither + 0.5f, 0, 255);
            row[x * 4 + 2] = (Uint8)clampf(c.b * 255 + dither + 0.5f, 0, 255); row[x * 4 + 3] = (Uint8)clampf(c.a * 255 + 0.5f, 0, 255);
        }
    }
    bool ok = IMG_SavePNG(s, path.c_str());
    if (!ok) SDL_Log("save %s: %s", path.c_str(), SDL_GetError());
    SDL_DestroySurface(s);
    return ok;
}
float sdf::polygon(Vec2 p, const std::vector<Vec2>& v) {
    float d = 1e9f; bool in = false;
    for (size_t i = 0, j = v.size() - 1; i < v.size(); j = i++) {
        d = std::min(d, pointSegment(p, v[i], v[j]));
        if ((v[i].y > p.y) != (v[j].y > p.y) && p.x < (v[j].x - v[i].x) * (p.y - v[i].y) / (v[j].y - v[i].y) + v[i].x) in = !in;
    }
    return in ? -d : d;
}
float sdf::curve(Vec2 p, Vec2 a, Vec2 b, Vec2 c, float ra, float rb) {
    float best = 1e9f; Vec2 prev = a;
    constexpr int N = 12;
    for (int i = 1; i <= N; i++) {
        float t = (float)i / N; Vec2 q = lerp(lerp(a, b, t), lerp(b, c, t), t);
        best = std::min(best, capsule(p, prev, q, lerp(ra, rb, t - 1.f / N), lerp(ra, rb, t)));
        prev = q;
    }
    return best;
}
