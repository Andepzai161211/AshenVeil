// Tilesets, props and parallax backdrops for every biome.
#include "Canvas.h"
#include <filesystem>

namespace {
struct Pal { std::string id, motif; Color sky0, sky1, fog, rock, edge, accent; uint32_t seed; };

Pal palette(const std::string& id, const Json& j) {
    Pal p; p.id = id; p.motif = j["motif"].str();
    p.sky0 = hexs(j["sky0"].str()); p.sky1 = hexs(j["sky1"].str()); p.fog = hexs(j["fog"].str());
    p.rock = hexs(j["rock"].str()); p.edge = hexs(j["edge"].str()); p.accent = hexs(j["accent"].str());
    p.seed = 2166136261u; for (char c : id) p.seed = (p.seed ^ (uint8_t)c) * 16777619u;
    p.seed &= 0xFFFFF;
    return p;
}
Rect all(const Canvas& c) { return {0, 0, (float)c.w, (float)c.h}; }

// ---- Tileset: 8 columns x 8 rows of 64px cells (a 32px tile at 2x) -------------------------------------
// row 0: rock fill x8 | row 1: top edge x4, bottom edge x4 | row 2: left edge x4, right edge x4
// row 3: platform L,M,R, crumble, cracked wall, charge wall, slam floor, ice top
// row 4: spike up x3, growth hanging x5 | row 5: growth standing x8 | row 6: vine x2, conveyor x2, slopes, veil, gate
void tileset(const Pal& p, const std::string& path) {
    Canvas c(512, 512);
    Rng rng(p.seed);
    auto cell = [&](int col, int row, auto fn) { Canvas t(64, 64); fn(t); c.blit(t, col * 64, row * 64); };
    Color rockHi = mix(p.rock, p.edge, 0.22f);
    for (int i = 0; i < 8; i++) cell(i, 0, [&](Canvas& t) {
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
            // Tileable low-contrast strata.
            float a = x / 64.f * TAU, n = fbm(std::cos(a) * 1.4f + 9, std::sin(a) * 1.4f + y * 0.0f + 4, 3, p.seed);
            float m = fbm(x * 0.05f + i * 13, y * 0.05f, 4, p.seed + i);
            float edge = std::min({x, y, 63 - x, 63 - y}) / 20.f;
            t.px[(size_t)y * 64 + x] = mix(p.rock, rockHi, clamp01((m - 0.45f) * 1.6f * clamp01(edge) + (n - 0.5f) * 0.1f)).alpha(1);
        }
        if (i > 4) for (int k = 0; k < 2; k++) {                     // occasional embedded stones
            Vec2 q{rng.range(16, 48), rng.range(16, 48)}; float r = rng.range(5, 10);
            Brush b; b.top = mix(p.rock, p.edge, 0.32f); b.bottom = p.rock; b.outline = 1; b.outlineColor = p.rock.scaled(0.7f); b.depth = 6; b.rimAmount = 0.12f; b.rim = p.edge;
            t.shape([=](Vec2 v) { return sdf::ellipse(v, q, r * 1.3f, r); }, {q.x - 16, q.y - 14, 32, 28}, b);
        }
    });
    // Edges: a lit crust whose thickness wobbles; the outer half of the cell overhangs the neighbouring tile.
    auto crust = [&](Canvas& t, int side, uint32_t s) {
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
            float along = side < 2 ? (float)x : (float)y;
            float out = side == 0 ? 32.f - y : side == 1 ? y - 32.f : side == 2 ? 32.f - x : x - 32.f;   // >0: outside the rock
            float a = along / 64 * TAU, wob = (valueNoise(std::cos(a) * 2 + s, std::sin(a) * 2, s) - 0.5f) * 7;
            float d = out - wob - 1;
            if (d > 1) continue;
            float cover = clamp01(0.5f - d);
            float depth = -d, thick = side == 0 ? 15.f : 9.f;
            float g = fbm(x * 0.12f, y * 0.12f, 3, s) - 0.5f;
            float t1 = clamp01(1 - depth / thick + g * 0.5f);
            Color col = mix(p.rock, p.edge.scaled(side == 0 ? 1.0f : 0.62f), t1);
            if (depth < 3.0f) col = mix(col, side == 0 ? mix(p.edge, {1, 1, 1, 1}, 0.28f) : p.edge, side == 0 ? 0.75f : 0.3f);
            col.a = cover * clamp01((30 - depth) / 12);
            t.blend(x, y, col);
        }
    };
    for (int i = 0; i < 4; i++) { cell(i, 1, [&](Canvas& t) { crust(t, 0, p.seed + i); }); cell(4 + i, 1, [&](Canvas& t) { crust(t, 1, p.seed + 10 + i); });
                                  cell(i, 2, [&](Canvas& t) { crust(t, 2, p.seed + 20 + i); }); cell(4 + i, 2, [&](Canvas& t) { crust(t, 3, p.seed + 30 + i); }); }
    Brush plank; plank.top = mix(p.edge, {1, 1, 1, 1}, 0.12f); plank.bottom = mix(p.rock, p.edge, 0.4f); plank.rim = mix(p.edge, p.accent, 0.35f); plank.depth = 8; plank.rimAmount = 0.6f; plank.seed = p.seed;
    for (int i = 0; i < 3; i++) cell(i, 3, [&](Canvas& t) {
        float x0 = i == 0 ? 6.f : -20.f, x1 = i == 2 ? 58.f : 84.f;
        t.shape([=](Vec2 v) { return sdf::box(v, {(x0 + x1) / 2, 10}, (x1 - x0) / 2, 8, 5) + std::sin(v.x * 0.3f) * 0.7f; }, {0, 0, 64, 24}, plank);
        if (i != 1) t.shape([=](Vec2 v) { return sdf::curve(v, {i == 0 ? 14.f : 50.f, 18}, {i == 0 ? 20.f : 44.f, 34}, {i == 0 ? 40.f : 24.f, 22}, 3, 1.5f); }, {0, 14, 64, 30}, plank);
    });
    auto block = [&](Canvas& t, Color tint, int cracks, uint32_t s) {
        Brush b; b.top = mix(p.edge, tint, 0.35f).scaled(0.75f); b.bottom = mix(p.rock, tint, 0.18f); b.depth = 10; b.rim = tint; b.rimAmount = 0.3f; b.outline = 0; b.grain = 0.35f; b.seed = s;
        t.shape([](Vec2 v) { return sdf::box(v, {32, 32}, 31, 31, 5); }, all(t), b);
        Rng r(s);
        for (int k = 0; k < cracks; k++) {
            Vec2 a{r.range(10, 54), r.range(4, 14)};
            for (int q = 0; q < 5; q++) { Vec2 n = a + Vec2{r.range(-12, 12), r.range(6, 14)}; t.flat([=](Vec2 v) { return sdf::capsule(v, a, n, 1.6f, 0.8f); }, all(t), {0, 0, 0, 0.7f}); t.flat([=](Vec2 v) { return sdf::capsule(v, a + Vec2{1.5f, 1}, n + Vec2{1.5f, 1}, 0.8f, 0.5f); }, all(t), tint.alpha(0.5f)); a = n; }
        }
    };
    cell(3, 3, [&](Canvas& t) { Brush b = plank; b.bottom = p.rock; for (int k = 0; k < 3; k++) { float cx = 11.f + k * 21; t.shape([=](Vec2 v) { return sdf::box(v, {cx, 11.f + (k & 1) * 2}, 9, 8, 4); }, {0, 0, 64, 28}, b); } });
    cell(4, 3, [&](Canvas& t) { block(t, p.edge, 3, p.seed + 41); });
    cell(5, 3, [&](Canvas& t) { block(t, hex(0x6fd0ff), 3, p.seed + 42); });
    cell(6, 3, [&](Canvas& t) { block(t, hex(0xff9a50), 4, p.seed + 43); });
    cell(7, 3, [&](Canvas& t) {
        for (int y = 26; y < 58; y++) for (int x = 0; x < 64; x++) { float d = (y - 32) / 26.f, ic = 6 * valueNoise(x * 0.25f, 3, p.seed); if (y < 32 - 2) continue; if (y > 46 + ic) continue; t.blend(x, y, lerp(hex(0xf2fcff), hex(0x86b8d8), clamp01(d * 2)).alpha(0.92f * clamp01((50 + ic - y) / 10))); }
    });
    for (int i = 0; i < 3; i++) cell(i, 4, [&](Canvas& t) {
        Brush b; b.top = mix(p.edge, {1, 1, 1, 1}, 0.4f); b.bottom = p.rock; b.rim = p.accent; b.rimAmount = 0.5f; b.depth = 7; b.outline = 1.5f; b.seed = p.seed + i;
        for (int k = 0; k < 3; k++) { float cx = 11.f + k * 21 + rng.range(-3, 3), top = rng.range(8, 22), lean = rng.range(-6, 6); t.shape([=](Vec2 v) { return sdf::capsule(v, {cx, 66}, {cx + lean, top}, 9, 0.6f); }, all(t), b); }
    });
    // Hanging growth.
    for (int i = 0; i < 5; i++) cell(3 + i, 4, [&](Canvas& t) {
        int n = rng.irange(3, 6);
        for (int k = 0; k < n; k++) {
            float x = rng.range(6, 58), len = rng.range(14, 54), sway = rng.range(-10, 10);
            Color col = mix(mix(p.rock, p.edge, 0.55f), p.accent, rng.range(0, 0.3f));
            t.flat([=](Vec2 v) { return sdf::curve(v, {x, -2}, {x + sway, len * 0.5f}, {x + sway * 0.4f, len}, 2.4f, 0.7f); }, all(t), col.alpha(0.95f));
            if (p.motif == "crystals" || p.motif == "spires") t.flat([=](Vec2 v) { return sdf::capsule(v, {x, -4}, {x, len * 0.7f}, 6, 0.5f); }, all(t), mix(p.edge, p.accent, 0.4f).alpha(0.9f));
            else if (rng.chance(0.6f)) t.glow({x + sway * 0.4f, len}, 5, p.accent.alpha(0.9f), 1.2f);
        }
    });
    // Standing growth: grass, shards, bones or cogs according to the motif.
    for (int i = 0; i < 8; i++) cell(i, 5, [&](Canvas& t) {
        const std::string& m = p.motif;
        Color dark = mix(p.rock, p.edge, 0.6f), lite = mix(p.edge, p.accent, 0.45f);
        if (m == "crystals" || m == "spires" || m == "basalt") {
            int n = rng.irange(2, 4);
            for (int k = 0; k < n; k++) { float x = rng.range(14, 50), hh = rng.range(14, 46), l = rng.range(-14, 14); Brush b; b.top = lite; b.bottom = mix(dark, p.accent, 0.25f); b.rim = {1, 1, 1, 1}; b.rimAmount = 0.5f; b.depth = 5; b.outline = 1.2f; b.outlineColor = p.rock; b.seed = p.seed + k;
                t.shape([=](Vec2 v) { Vec2 tip{x + l, 64 - hh}; Vec2 s = (tip - Vec2{x, 66}).norm(), pr = s.perp(); return sdf::polygon(v, {Vec2{x, 68} + pr * 5, tip - s * 8 + pr * 5, tip, tip - s * 8 - pr * 5, Vec2{x, 68} - pr * 5}); }, all(t), b); }
        } else if (m == "gears" && i < 4) {
            float r = rng.range(12, 22), x = rng.range(20, 44); Brush b; b.top = p.edge; b.bottom = p.rock; b.rim = p.accent; b.depth = 6; b.outline = 1.5f;
            t.shape([=](Vec2 v) { Vec2 q = v - Vec2{x, 62}; float a = std::fabs(std::sin(q.angle() * 5)); return std::max(q.len() - r - (a > 0.5f ? 4.f : 0.f), 5 - q.len()); }, all(t), b);
        } else {
            int n = m == "trees" || m == "blossoms" ? rng.irange(9, 14) : rng.irange(4, 8);
            for (int k = 0; k < n; k++) {
                float x = rng.range(4, 60), hh = rng.range(10, 40), l = rng.range(-12, 12);
                t.flat([=](Vec2 v) { return sdf::curve(v, {x, 66}, {x, 66 - hh * 0.6f}, {x + l, 66 - hh}, 2.2f, 0.4f); }, all(t), mix(dark, lite, rng.f() * 0.8f));
                if ((m == "blossoms" || m == "trees" || m == "moons") && rng.chance(0.25f)) { t.glow({x + l, 66 - hh}, 7, p.accent.alpha(0.6f), 1.4f); t.flat([=](Vec2 v) { return sdf::circle(v, {x + l, 66 - hh}, 2.6f); }, all(t), mix(p.accent, {1, 1, 1, 1}, 0.4f)); }
            }
            if ((m == "candles" || m == "arches" || m == "pillars" || m == "palace") && i < 3) for (int k = 0; k < 3; k++) {
                float x = 16.f + k * 15, hh = rng.range(8, 24); Brush b; b.top = hex(0xd8ccb4); b.bottom = hex(0x6a5f58); b.depth = 5; b.outline = 1.2f;
                t.shape([=](Vec2 v) { return sdf::box(v, {x, 66 - hh / 2}, 4, hh / 2, 2); }, all(t), b);
            }
        }
    });
    for (int i = 0; i < 2; i++) cell(i, 6, [&](Canvas& t) {
        t.flat([=](Vec2 v) { return std::fabs(v.x - 32 - std::sin((v.y / 64 + i * 0.5f) * TAU) * 5) - 3.2f; }, all(t), mix(p.rock, p.edge, 0.75f));
        for (int k = 0; k < 4; k++) { float y = 8.f + k * 16, s = (k + i) & 1 ? 1.f : -1.f; t.flat([=](Vec2 v) { return sdf::ellipse(v, {32 + s * 12, y}, 10, 4.5f); }, all(t), mix(mix(p.edge, p.accent, 0.35f), p.rock, k * 0.1f)); }
    });
    for (int i = 0; i < 2; i++) cell(2 + i, 6, [&](Canvas& t) {
        Brush b = plank; b.top = hex(0x8a7a66); b.bottom = hex(0x2c2826);
        t.shape([](Vec2 v) { return sdf::box(v, {32, 40}, 44, 10, 2); }, {0, 26, 64, 30}, b);
        float s = i ? -1.f : 1.f;
        for (int k = 0; k < 2; k++) { float x = 16.f + k * 32; t.flat([=](Vec2 v) { return std::min(sdf::capsule(v, {x - 5 * s, 35}, {x + 4 * s, 40}, 2, 2), sdf::capsule(v, {x - 5 * s, 45}, {x + 4 * s, 40}, 2, 2)); }, all(t), hex(0xffb050)); }
    });
    cell(4, 6, [&](Canvas& t) { for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) { float d = y - (63.f - x); if (d < 0) continue; Color q = mix(p.rock, p.edge, clamp01(1 - d / 14)); if (d < 4) q = mix(p.edge, {1, 1, 1, 1}, 0.3f); t.blend(x, y, q.alpha(1)); } });
    cell(5, 6, [&](Canvas& t) { for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) { float d = y - (float)x; if (d < 0) continue; Color q = mix(p.rock, p.edge, clamp01(1 - d / 14)); if (d < 4) q = mix(p.edge, {1, 1, 1, 1}, 0.3f); t.blend(x, y, q.alpha(1)); } });
    c.save(path);
}

// ---- Large silhouettes shared by props and backdrops --------------------------------------------------
void silhouette(Canvas& c, const Pal& p, float x, float base, float s, Color col, Color lit, Rng& r) {
    Brush b; b.top = lit; b.bottom = col; b.rim = lit; b.rimAmount = 0.18f; b.depth = 14 * s; b.outline = 0; b.grain = 0.25f; b.grainScale = 0.03f / s; b.seed = r.next() & 0xffff; b.feather = 1.4f;
    auto put = [&](Rect bb, Sdf f) { c.shape(f, bb, b); };
    const std::string& m = p.motif;
    if (m == "trees" || m == "blossoms") {
        float h = r.range(380, 620) * s, w = r.range(16, 30) * s, lean = r.range(-60, 60) * s;
        put({x - 110 * s, base - h - 30, 220 * s, h + 40}, [=](Vec2 v) { float root = 26 * s * std::exp((v.y - base) / (46 * s)); return sdf::curve(v, {x, base}, {x + lean * 0.3f, base - h * 0.5f}, {x + lean, base - h}, w, w * 0.06f) - root; });
        for (int i = 0; i < 7; i++) {
            float t = r.range(0.38f, 0.95f), sg = r.sign(); Vec2 a{x + lean * t * t, base - h * t}, e{a.x + sg * r.range(70, 190) * s, a.y - r.range(20, 120) * s};
            Vec2 md{(a.x + e.x) / 2, a.y + r.range(-10, 40) * s}; float bw = w * 0.4f * (1.2f - t);
            put({std::min(a.x, e.x) - 20, std::min(a.y, e.y) - 20, std::fabs(a.x - e.x) + 40, std::fabs(a.y - e.y) + 90 * s}, [=](Vec2 v) { return sdf::curve(v, a, md, e, bw, 1.2f * s); });
            if (m == "blossoms") for (int k = 0; k < 6; k++) { Vec2 q = lerp(a, e, r.range(0.4f, 1.05f)) + Vec2{r.range(-24, 24), r.range(-24, 20)} * s; c.flat([=](Vec2 v) { return sdf::circle(v, q, 15 * s) + valueNoise(v.x * 0.1f, v.y * 0.1f, 5) * 9 * s; }, {q.x - 20 * s, q.y - 20 * s, 40 * s, 40 * s}, mix(col, p.accent, 0.34f).alpha(0.8f), 3); }
        }
    } else if (m == "crystals" || m == "spires" || m == "basalt") {
        int n = m == "basalt" ? r.irange(4, 7) : r.irange(3, 5);
        for (int i = 0; i < n; i++) {
            float bx = x + r.range(-110, 110) * s, h = r.range(160, 460) * s, w = r.range(20, 46) * s, l = m == "basalt" ? 0 : r.range(-90, 90) * s;
            Vec2 tip{bx + l, base - h}, dir = (tip - Vec2{bx, base}).norm(), pr = dir.perp();
            std::vector<Vec2> poly = m == "basalt" ? std::vector<Vec2>{{bx - w, base + 8}, {bx - w, base - h}, {bx - w * 0.3f, base - h - 12 * s}, {bx + w, base - h + 8 * s}, {bx + w, base + 8}}
                                                   : std::vector<Vec2>{Vec2{bx, base + 8} + pr * w * 0.8f, tip - dir * w * 2 + pr * w, tip, tip - dir * w * 1.4f - pr * w, Vec2{bx, base + 8} - pr * w * 0.8f};
            put({std::min(bx, tip.x) - w * 2, tip.y - 14, std::fabs(l) + w * 4, h + 30}, [=](Vec2 v) { return sdf::polygon(v, poly); });
            if (m != "basalt") c.flat([=](Vec2 v) { return sdf::capsule(v, {bx, base}, tip - dir * w, 2 * s, 1 * s); }, {std::min(bx, tip.x) - 8, tip.y, std::fabs(l) + 16, h}, lit.alpha(0.35f), 2);
        }
    } else if (m == "gears") {
        float rad = r.range(70, 190) * s, cy = base - r.range(100, 420) * s; int teeth = r.irange(9, 16);
        put({x - rad * 1.2f, cy - rad * 1.2f, rad * 2.4f, rad * 2.4f}, [=](Vec2 v) { Vec2 q = v - Vec2{x, cy}; float a = std::sin(q.angle() * teeth); float spokes = std::fabs(std::sin(q.angle() * 2.5f)) * q.len() - 9 * s; float rim = std::max(q.len() - rad - (a > 0.2f ? rad * 0.13f : 0), rad * 0.72f - q.len()); return std::min({rim, q.len() - rad * 0.24f, std::max(spokes, q.len() - rad * 0.8f)}); });
        float px = x + r.range(-60, 60) * s; put({px - 18 * s, 0, 36 * s, base}, [=](Vec2 v) { float ring = std::fabs(std::fmod(v.y, 120 * s) - 60 * s) < 9 * s ? 5 * s : 0; return std::fabs(v.x - px) - 11 * s - ring; });
    } else if (m == "candles") {
        float h = r.range(150, 420) * s, w = r.range(16, 34) * s;
        put({x - w * 1.5f, base - h, w * 3, h + 6}, [=](Vec2 v) { return sdf::box(v, {x, base - h / 2}, w, h / 2, w * 0.5f) + (valueNoise(v.x * 0.08f, v.y * 0.02f, 3) - 0.5f) * 14 * s; });
        c.glow({x, base - h - 14 * s}, 60 * s, p.accent.alpha(0.34f), 2.2f);
        c.flat([=](Vec2 v) { return sdf::curve(v, {x, base - h}, {x + 5 * s, base - h - 16 * s}, {x, base - h - 32 * s}, 6 * s, 0.6f); }, {x - 14 * s, base - h - 40 * s, 28 * s, 46 * s}, mix(p.accent, {1, 1, 1, 1}, 0.3f).alpha(0.75f), 2);
    } else if (m == "tendrils") {
        for (int i = 0; i < 4; i++) { float bx = x + r.range(-90, 90) * s, h = r.range(260, 680) * s, l = r.range(-200, 200) * s, w = r.range(12, 34) * s; bool up = r.chance(0.5f); float y0 = up ? base + 8 : -8, y1 = up ? base - h : h;
            put({std::min(bx, bx + l) - 220 * s, std::min(y0, y1), std::fabs(l) + 440 * s, h + 20}, [=](Vec2 v) { return sdf::curve(v, {bx, y0}, {bx + l, (y0 + y1) / 2}, {bx - l * 0.3f, y1}, w, 1.5f); });
            if (r.chance(0.5f)) c.glow({bx - l * 0.3f, y1}, 26 * s, p.accent.alpha(0.5f), 1.7f); }
    } else if (m == "moons") {
        float rad = r.range(40, 110) * s, cy = base - r.range(200, 560) * s;
        put({x - rad, cy - rad, rad * 2, rad * 2}, [=](Vec2 v) { return std::max(sdf::circle(v, {x, cy}, rad), rad * 0.86f - dist(v, {x + rad * 0.42f, cy - rad * 0.16f})); });
        float ix = x + r.range(-60, 60) * s, iw = r.range(70, 150) * s, iy = base - r.range(20, 220) * s;
        put({ix - iw, iy - 24 * s, iw * 2, 160 * s}, [=](Vec2 v) { float q = (v.x - ix) / iw; return std::max(iy - v.y, v.y - iy - (1 - q * q) * 90 * s - valueNoise(v.x * 0.05f, 1, 9) * 30 * s) * 0.6f; });
    } else {
        // Masonry family: ruins, arches, battlements, palace, pillars.
        float h = r.range(300, 600) * s, w = r.range(60, 120) * s; bool broken = m == "ruins" || r.chance(0.35f); float cut = r.range(-0.6f, 0.6f);
        Sdf body = [=](Vec2 v) {
            float top = base - h + (broken ? (valueNoise(v.x * 0.045f / s, 2, 8) - 0.5f) * 120 * s + cut * (v.x - x) : 0);
            return std::max({std::fabs(v.x - x) - w, top - v.y, v.y - base - 8});
        };
        if (m == "arches" || m == "pillars") {
            float cw = w * (m == "pillars" ? 0.3f : 0.24f);
            put({x - w * 1.4f, base - h, w * 2.8f, h + 8}, [=](Vec2 v) {
                float col1 = std::fabs(v.x - x + w) - cw, col2 = std::fabs(v.x - x - w) - cw, capY = base - h * 0.62f;
                float cap = std::min(sdf::box(v, {x - w, capY}, cw * 1.5f, 10 * s), sdf::box(v, {x + w, capY}, cw * 1.5f, 10 * s));
                float arch = std::fabs(dist({v.x, std::min(v.y, capY)}, {x, capY}) - w) - cw * 0.8f; if (v.y > capY) arch = 99;
                float cols = std::max(std::min(col1, col2), capY - v.y);
                return std::min({cols, cap, arch});
            });
        } else {
            float ww = 11 * s;
            put({x - w - 4, base - h - 70 * s, w * 2 + 8, h + 80 * s}, [=](Vec2 v) {
                float d = body(v);
                float gx = std::fmod(std::fabs(v.x - x), 44 * s) - 22 * s, gy = std::fmod(base - v.y, 96 * s) - 52 * s;
                float win = std::max(std::fabs(gx) - ww, std::fabs(gy) - 20 * s - std::sqrt(std::max(0.f, ww * ww - gx * gx)));
                if (base - v.y > 60 * s && v.y > base - h + 50 * s) d = std::max(d, -win);
                if (m == "battlements") d = std::min(d, std::max({std::fabs(v.x - x) - w - 6 * s, std::fabs(v.y - (base - h)) - 13 * s, 0.f})), d = std::min(d, std::max({std::fabs(v.x - x) - w - 6 * s, std::fabs(v.y - (base - h - 22 * s)) - 14 * s, std::fabs(std::fmod(std::fabs(v.x - x), 34 * s) - 17 * s) - 9 * s}));
                if (m == "palace") d = std::min(d, std::max(sdf::circle(v, {x, base - h + 6 * s}, w * 0.86f), v.y - (base - h + 8 * s))), d = std::min(d, sdf::capsule(v, {x, base - h - w * 0.8f}, {x, base - h - w * 0.8f - 60 * s}, 5 * s, 0.8f));
                return d;
            });
            if (m == "palace" && r.chance(0.7f)) for (int k = 0; k < 3; k++) c.glow({x + (k - 1) * 44 * s, base - (100 + 96 * k) * s}, 34 * s, p.accent.alpha(0.3f), 2);
        }
    }
}

void backdrop(const Pal& p, int layer, const std::string& path) {
    Rng r(p.seed * 7 + layer * 131);
    if (layer == 0) {
        Canvas c(1280, 720);
        for (int y = 0; y < 720; y++) for (int x = 0; x < 1280; x++) {
            float n = fbm(x * 0.0035f, y * 0.006f, 5, p.seed), t = clamp01(y / 720.f * 0.9f + (n - 0.5f) * 0.55f);
            float vig = 1 - 0.35f * std::pow(std::fabs(x / 640.f - 1), 2.2f);
            c.px[(size_t)y * 1280 + x] = lerp(p.sky0, p.sky1, smooth(t)).scaled(vig).alpha(1);
        }
        c.glow({r.range(420, 860), r.range(300, 460)}, 420, mix(p.sky1, p.accent, 0.4f).alpha(0.42f), 1.8f);
        for (int i = 0; i < 9; i++) silhouette(c, p, i * 160.f + r.range(-50, 50), 730, r.range(0.5f, 0.85f), mix(p.fog, p.sky1, 0.34f), mix(p.sky1, p.fog, 0.25f), r);
        c.save(path);
        return;
    }
    int W = 1600, H = 760;
    Canvas c(W, H);
    float s = layer == 1 ? 0.95f : 1.35f; int n = layer == 1 ? 8 : 5;
    Color col = mix(p.rock, p.fog, layer == 1 ? 0.62f : 0.3f), lit = mix(col, p.sky1, layer == 1 ? 0.3f : 0.22f);
    // Shapes crossing the border are painted again on the other side, so the layer tiles seamlessly.
    for (int i = 0; i < n; i++) { float x = (i + 0.5f) * W / n + r.range(-60, 60), k = s * r.range(0.8f, 1.15f); Rng end = r; for (int o : {-1, 1, 0}) { if ((o < 0 && x < W * 0.7f) || (o > 0 && x > W * 0.3f)) continue; Rng q = r; silhouette(c, p, x + o * W, H + 6.f, k, col, lit, q); end = q; } r = end; }
    // Ground haze pools at the foot of each layer.
    for (int y = H - 300; y < H; y++) for (int x = 0; x < W; x++) {
        float t = (y - (H - 300)) / 300.f, k = t * t * 0.6f * (0.6f + 0.8f * fbm(std::cos(x * TAU / W) * 1.6f + 5, std::sin(x * TAU / W) * 1.6f + y * 0.012f, 4, p.seed + layer));
        c.blend(x, y, p.fog.alpha(clamp01(k)));
    }
    c.save(path);
}

// Eight decorative props per biome, 192x256 each, standing on the bottom edge.
void props(const Pal& p, const std::string& path) {
    Canvas c(192 * 8, 256); Rng r(p.seed * 3 + 5);
    Color col = mix(p.rock, p.edge, 0.35f), lit = mix(p.edge, p.accent, 0.15f);
    for (int i = 0; i < 8; i++) {
        Canvas t(192, 256);
        Brush b; b.top = lit; b.bottom = col; b.rim = p.accent; b.rimAmount = 0.3f; b.depth = 10; b.outline = 2; b.outlineColor = p.rock.scaled(0.6f); b.grain = 0.25f; b.seed = p.seed + i;
        if (i < 4) silhouette(t, p, 96, 256, 0.36f + 0.05f * i, col, lit, r);
        else if (i == 4) {   // lamp post
            t.shape([](Vec2 v) { return std::min({sdf::capsule(v, {90, 256}, {92, 70}, 7, 4), sdf::curve(v, {92, 74}, {94, 40}, {128, 52}, 4, 3), sdf::box(v, {90, 252}, 18, 8, 3)}); }, {60, 20, 90, 236}, b);
            t.glow({128, 78}, 46, p.accent.alpha(0.55f), 2); t.shape([](Vec2 v) { return std::fabs(sdf::box(v, {128, 78}, 12, 17, 5)) - 2; }, {104, 50, 48, 56}, b); t.flat([](Vec2 v) { return sdf::ellipse(v, {128, 80}, 6, 10); }, {110, 60, 36, 40}, mix(p.accent, {1, 1, 1, 1}, 0.5f), 3);
        } else if (i == 5) { // cairn / statue
            for (int k = 0; k < 5; k++) { float y = 240.f - k * 26, w = 40.f - k * 6.5f, ox = r.range(-6, 6); t.shape([=](Vec2 v) { return sdf::ellipse(v, {96 + ox, y}, w, 16); }, {40, y - 22, 112, 44}, b); }
        } else if (i == 6) { // robed figure
            t.shape([](Vec2 v) { return sdf::smin(sdf::capsule(v, {96, 262}, {96, 120}, 44, 20), sdf::circle(v, {100, 92}, 22), 16); }, {40, 60, 112, 196}, b);
            t.shape([](Vec2 v) { return sdf::curve(v, {84, 140}, {60, 170}, {104, 176}, 9, 6); }, {40, 120, 100, 70}, b);
            t.flat([](Vec2 v) { return sdf::ellipse(v, {106, 96}, 9, 13); }, {80, 70, 50, 50}, p.rock.scaled(0.4f).alpha(0.9f), 3);
        } else {             // rubble pile
            for (int k = 0; k < 12; k++) { Vec2 q{r.range(30, 162), r.range(216, 252)}; float s = r.range(9, 22), a = r.range(0, 3); t.shape([=](Vec2 v) { Vec2 d = v - q; Vec2 e{d.x * std::cos(a) + d.y * std::sin(a), -d.x * std::sin(a) + d.y * std::cos(a)}; return sdf::box(e, {0, 0}, s, s * 0.65f, 4); }, {q.x - 32, q.y - 32, 64, 64}, b); }
        }
        c.blit(t, i * 192, 0);
    }
    c.save(path);
}
}

void environmentJobs(const std::string& root, std::vector<Job>& jobs) {
    Json b = Json::load(root + "/assets/data/biomes.json");
    for (const char* d : {"tilesets", "backgrounds"}) std::filesystem::create_directories(root + "/assets/" + d);
    for (auto& m : b.members()) {
        Pal p = palette(m.first, m.second);
        jobs.push_back({"tiles " + p.id, [=] { tileset(p, root + "/assets/tilesets/" + p.id + ".png"); }});
        jobs.push_back({"props " + p.id, [=] { props(p, root + "/assets/tilesets/" + p.id + "_props.png"); }});
        for (int l = 0; l < 3; l++) jobs.push_back({"bg " + p.id, [=] { backdrop(p, l, root + "/assets/backgrounds/" + p.id + "_" + std::to_string(l) + ".png"); }});
    }
}
