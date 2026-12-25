#include "world/RoomView.h"

static Rect cellRect(int col, int row) { return {col * 64.f + 0.5f, row * 64.f + 0.5f, 63, 63}; }

void RoomView::load(Gfx& g, const Room& r) {
    const std::string& b = r.biome->id;
    tiles = g.texture("tilesets/" + b + ".png"); props = g.texture("tilesets/" + b + "_props.png");
    for (int i = 0; i < 3; i++) bg[i] = g.texture("backgrounds/" + b + "_" + std::to_string(i) + ".png");
    rebuild(r);
}
void RoomView::rebuild(const Room& r) {
    // Distance from open space, used to sink the inside of walls into shadow.
    const TileGrid& gr = r.grid; depthW = gr.w; depth.assign((size_t)gr.w * gr.h, 5); auto D = [&](int x, int y) -> int { return x < 0 || y < 0 || x >= gr.w || y >= gr.h ? 5 : depth[(size_t)y * gr.w + x]; };
    for (int y = 0; y < gr.h; y++) for (int x = 0; x < gr.w; x++) { char c = gr.at(x, y); if (c != '#' && c != 'i' && c != 'R' && c != 'Q') depth[(size_t)y * gr.w + x] = 0; }
    for (int pass = 0; pass < 5; pass++) for (int y = 0; y < gr.h; y++) for (int x = 0; x < gr.w; x++) { int m = std::min({D(x - 1, y), D(x + 1, y), D(x, y - 1), D(x, y + 1), std::min({D(x - 1, y - 1), D(x + 1, y - 1), D(x - 1, y + 1), D(x + 1, y + 1)})}); uint8_t& d = depth[(size_t)y * gr.w + x]; d = (uint8_t)std::min((int)d, m + 1); }
    deco.clear(); glows.clear(); const TileGrid& g = r.grid; uint32_t seed = 17; for (char c : r.id()) seed = seed * 31 + c;
    auto reserved = [&](int x, int y) {      // keep growth away from doors, people and gates
        Vec2 p{(x + 0.5f) * TILE, y * TILE}; for (auto& o : r.objects) if (o.type != "enemy" && std::fabs(o.pos.x - p.x) < 60 && std::fabs(o.pos.y - p.y) < 40) return true; return false; };
    for (int y = 1; y < g.h; y++) for (int x = 0; x < g.w; x++) {
        char c = g.at(x, y), up = g.at(x, y - 1); float n = hash01(x, y, seed);
        if ((c == '#' || c == 'i') && up == '.') {
            bool wide = true; for (int k = -2; k <= 2; k++) wide &= g.solid(x + k, y) && g.at(x + k, y - 1) == '.' && g.at(x + k, y - 4) == '.';
            if (n < 0.62f && !reserved(x, y)) { float s = 30 + hash01(x, y, seed + 1) * 26; deco.push_back({{(x + 0.5f) * TILE, y * TILE + 3}, {s * 1.3f, s}, cellRect((int)(hash01(x, y, seed + 2) * 8), 5), 0.07f, x * 0.7f, n > 0.3f, hash01(x, y, seed + 3) < 0.25f, false, {1, 1, 1, 1}}); }
            if (wide && hash01(x, y, seed + 4) < 0.15f && !reserved(x, y)) {
                int k = (int)(hash01(x, y, seed + 5) * 8); float s = 0.8f + hash01(x, y, seed + 6) * 0.45f; float shade = 0.72f + 0.2f * hash01(x, y, seed + 7);
                deco.push_back({{(x + 0.5f) * TILE, y * TILE + 4}, {192 * s * 0.75f, 256 * s * 0.75f}, {k * 192.f + 0.5f, 0.5f, 191, 255}, 0, 0, hash01(x, y, seed + 8) < 0.5f, false, true, {shade, shade, shade, 1}});
                if (k == 4) glows.push_back({(x + 0.5f) * TILE + (deco.back().flip ? -1 : 1) * 30 * s, y * TILE - 128 * s});
            }
        }
        if (c == '.' && up == '#' && n > 0.6f) { float s = 34 + hash01(x, y, seed + 1) * 30; deco.push_back({{(x + 0.5f) * TILE, y * TILE - 4}, {s * 1.1f, -s}, cellRect(3 + (int)(hash01(x, y, seed + 2) * 5), 4), 0.05f, x * 0.9f, n > 0.8f, false, false, {1, 1, 1, 1}}); }
    }
}
void RoomView::drawBackground(Gfx& g, const Room& r, Vec2 cam, float time, float swap) const {
    g.setScreenView(); Color t = swap > 0 ? lerp(Color{1, 1, 1, 1}, Color{1, 0.6f, 0.9f, 1}, swap) : Color{1, 1, 1, 1};
    if (bg[0]) g.sprite(bg[0], {0, 0, bg[0].w, bg[0].h}, {640, 360}, {1280, 720}, 0, {0.5f, 0.5f}, t);
    static const float PX[] = {0, 0.14f, 0.34f}, PY[] = {0, 0.05f, 0.12f};
    float vy = r.height() > 720 ? clamp01((cam.y - 360) / (r.height() - 720)) : 0.5f;
    for (int i = 1; i < 3; i++) if (bg[i]) {
        float off = std::fmod(cam.x * PX[i], bg[i].w); if (off < 0) off += bg[i].w;
        float y = lerp(40.f * i, -40, vy) - PY[i] * 60;
        for (float x = -off; x < 1280; x += bg[i].w) g.sprite(bg[i], {0, 0, bg[i].w, bg[i].h}, {x, y}, {bg[i].w, bg[i].h}, 0, {0, 0}, t);
    }
    (void)time;
}
void RoomView::drawBack(Gfx& g, const Room& r, float time) const {
    for (auto& d : deco) if (d.prop && g.visible(Rect::around(d.p, 120, 220))) g.sprite(props, d.src, d.p, d.size, 0, {0.5f, 1}, d.c, d.flip);
    for (auto& p : glows) if (g.visible(Rect::around(p, 150, 150))) { g.glow(p, 46, r.biome->accent.alpha(0.35f)); g.light(p, 230, r.biome->accent.scaled(0.75f)); }
    const TileGrid& t = r.grid; Vec2 o = g.viewOrigin();
    int x0 = std::max(0, (int)(o.x / TILE) - 1), x1 = std::min(t.w - 1, x0 + 48), y0 = std::max(0, (int)(o.y / TILE) - 1), y1 = std::min(t.h - 1, y0 + 29);
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        char c = t.at(x, y); Vec2 p{(x + 0.5f) * TILE, (y + 0.5f) * TILE};
        if (c == 'c') g.sprite(tiles, cellRect((x + y) & 1, 6), p + Vec2{std::sin(time * 1.2f + y * 0.6f) * 1.5f, 0}, {32, 33});
        else if (c == 'u') { float k = std::fmod(time * 1.4f + hash01(x, 0), 1.f); g.fx(Fx::Trail, {p.x, (y + 1 - k) * TILE}, {60, 7}, PI / 2, r.biome->accent.alpha(0.16f), Blend::Add); }
        else if (c == 'h') g.fx(Fx::Smoke1 + (x + y) % 3, p + Vec2{0, std::sin(time * 2 + x) * 6}, {70, 70}, time * 0.3f + x, {1, 0.35f, 0.1f, 0.05f}, Blend::Add);
    }
}
void RoomView::drawTiles(Gfx& g, const Room& r, float time) const {
    const TileGrid& t = r.grid; Vec2 o = g.viewOrigin();
    int x0 = (int)std::floor(o.x / TILE) - 1, x1 = x0 + 49, y0 = (int)std::floor(o.y / TILE) - 1, y1 = y0 + 30;
    auto filled = [&](int x, int y) { char c = t.at(x, y); return c == '#' || c == 'i' || c == 'R' || c == 'Q'; };
    // Depth shading: terrain darkens away from open space.
    auto open = [&](int x, int y) { return !filled(x, y); };
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (filled(x, y)) {
        Vec2 p{(x + 0.5f) * TILE, (y + 0.5f) * TILE}; int v = (int)(hash01(x, y, 5) * 40); v = v > 7 ? v % 5 : v;
        g.sprite(tiles, cellRect(v, 0), p, {32.5f, 32.5f}, 0, {0.5f, 0.5f});
    }
    auto D = [&](int x, int y) { return x < 0 || y < 0 || x >= t.w || y >= t.h ? 5.f : (float)depth[(size_t)y * depthW + x]; };
    auto shade = [&](int x, int y) { return Color{0.02f, 0.02f, 0.035f, 0.15f * std::max(0.f, (D(x - 1, y - 1) + D(x, y - 1) + D(x - 1, y) + D(x, y)) * 0.25f - 0.6f)}; };
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (filled(x, y) && D(x, y) > 0) { float X = x * TILE, Y = y * TILE; g.quad({X, Y}, {X + TILE, Y}, {X + TILE, Y + TILE}, {X, Y + TILE}, shade(x, y), shade(x + 1, y), shade(x + 1, y + 1), shade(x, y + 1)); }
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        char c = t.at(x, y); Vec2 p{(x + 0.5f) * TILE, (y + 0.5f) * TILE}; int v = (int)(hash01(x, y, 6) * 4);
        if (filled(x, y)) {
            if (open(x - 1, y) && t.at(x - 1, y) != '/' ) g.sprite(tiles, cellRect(v, 2), {p.x - 16, p.y}, {32, 33});
            if (open(x + 1, y) && t.at(x + 1, y) != '\\') g.sprite(tiles, cellRect(4 + v, 2), {p.x + 16, p.y}, {32, 33});
            if (open(x, y + 1)) g.sprite(tiles, cellRect(4 + v, 1), {p.x, p.y + 16}, {33, 32});
            if (open(x, y - 1) && !TileGrid::isSlope(t.at(x, y - 1))) g.sprite(tiles, cellRect(v, 1), {p.x, p.y - 16}, {33, 32});
            if (c == 'i') g.sprite(tiles, cellRect(7, 3), {p.x, p.y - 6}, {33, 32});
            if (c == 'R' || c == 'Q') { float k = std::fmod(time * 150, 32.f); (void)k; g.sprite(tiles, cellRect(c == 'R' ? 2 : 3, 6), {p.x, p.y - 12}, {32.5f, 32}); }
            continue;
        }
        switch (c) {
            case '=': { bool l = t.at(x - 1, y) != '=', q = t.at(x + 1, y) != '='; g.sprite(tiles, cellRect(l && !q ? 0 : q && !l ? 2 : 1, 3), {p.x, p.y}, {32.5f, 32}); break; }
            case 'x': { bool sh = false; for (size_t i = 0; i < r.crumbling.size(); i++) sh |= r.crumbling[i] == std::pair{x, y}; g.sprite(tiles, cellRect(3, 3), p + (sh ? Vec2{std::sin(time * 70 + x) * 2, 0} : Vec2{}), {32, 32}); break; }
            case 'b': g.sprite(tiles, cellRect(4, 3), p, {33, 33}); break;
            case 'B': g.sprite(tiles, cellRect(5, 3), p, {33, 33}); break;
            case 'S': g.sprite(tiles, cellRect(6, 3), p, {33, 33}); break;
            case '^': g.sprite(tiles, cellRect(v % 3, 4), p, {32, 32}); break;
            case 'v': g.sprite(tiles, cellRect(v % 3, 4), p, {32, 32}, PI); break;
            case '<': g.sprite(tiles, cellRect(v % 3, 4), p, {32, 32}, -PI / 2); break;
            case '>': g.sprite(tiles, cellRect(v % 3, 4), p, {32, 32}, PI / 2); break;
            case '/': g.sprite(tiles, cellRect(4, 6), p, {33, 33}); break;
            case '\\': g.sprite(tiles, cellRect(5, 6), p, {33, 33}); break;
            case 'V': { float a = 0.45f + 0.15f * std::sin(time * 3 + y * 0.8f); g.rect({x * TILE, y * TILE, TILE, TILE}, {0.3f, 0.16f, 0.5f, a}); g.fx(Fx::Smoke1 + (x + y) % 3, p + Vec2{std::sin(time * 1.5f + y) * 6, 0}, {62, 62}, time * 0.4f + y, {0.75f, 0.5f, 1, 0.3f}, Blend::Add); break; }
            default: break;
        }
    }
    for (auto& mp : r.phys.platforms) {
        int n = std::max(2, (int)(mp.r.w / TILE + 0.5f));
        for (int i = 0; i < n; i++) g.sprite(tiles, cellRect(i == 0 ? 0 : i == n - 1 ? 2 : 1, 3), {mp.r.x + (i + 0.5f) * TILE, mp.r.y + 16}, {32.5f, 32});
        g.glow({mp.r.center().x, mp.r.y + 18}, 26, r.biome->accent.alpha(0.3f));
    }
    for (auto& d : deco) if (!d.prop && !d.front && g.visible(Rect::around(d.p, 60, 60))) g.sprite(tiles, d.src, d.p, {d.size.x, std::fabs(d.size.y)}, std::sin(time * 1.5f + d.phase) * d.sway, {0.5f, d.size.y < 0 ? 0.f : 1.f}, d.c, d.flip);
}
void RoomView::drawLiquid(Gfx& g, const Room& r, float time) const {
    const TileGrid& t = r.grid; Vec2 o = g.viewOrigin(); int x0 = std::max(0, (int)(o.x / TILE) - 1), x1 = std::min(t.w - 1, x0 + 48), y0 = std::max(0, (int)(o.y / TILE) - 1), y1 = std::min(t.h - 1, y0 + 29);
    for (int x = x0; x <= x1; x++) for (int y = y0; y <= y1; y++) {
        char c = t.at(x, y); if (c != '~' && c != 'L') continue;
        bool lava = c == 'L', top = t.at(x, y - 1) != c && !t.solid(x, y - 1); float X = x * TILE, Y = y * TILE;
        Color deep = lava ? Color{0.75f, 0.18f, 0.04f, 0.95f} : lerp(r.biome->fog, r.biome->accent, 0.18f).alpha(0.62f), lit = lava ? Color{1, 0.55f, 0.12f, 1} : lerp(r.biome->accent, {1, 1, 1, 1}, 0.4f).alpha(0.8f);
        float w0 = 0, w1 = 0; if (top) { w0 = std::sin(X * 0.03f + time * 2) * 3 + std::sin(X * 0.07f - time * 1.4f) * 2 + 5; w1 = std::sin((X + TILE) * 0.03f + time * 2) * 3 + std::sin((X + TILE) * 0.07f - time * 1.4f) * 2 + 5; }
        g.quad({X, Y + w0}, {X + TILE, Y + w1}, {X + TILE, Y + TILE}, {X, Y + TILE}, deep, deep, deep, deep);
        if (top) { Vec2 a{X, Y + w0}, b{X + TILE, Y + w1}; g.quad(a, b, b + Vec2{0, 4}, a + Vec2{0, 4}, lit, lit, lit.fade(0.3f), lit.fade(0.3f)); if (lava && x % 3 == 0) g.light({X + 16, Y}, 190, {1, 0.42f, 0.12f, 1}); }
        if (lava && hash01(x, y, (uint32_t)(time * 1.5f)) > 0.93f) g.fx(Fx::Disc, {X + 16, Y + 16}, {14, 14}, 0, {1, 0.75f, 0.3f, 0.5f}, Blend::Add);
    }
}
void RoomView::drawFront(Gfx& g, const Room& r, float time) const {
    drawLiquid(g, r, time);
    for (auto& d : deco) if (d.front && g.visible(Rect::around(d.p, 60, 60))) g.sprite(tiles, d.src, d.p, d.size, std::sin(time * 1.5f + d.phase) * d.sway, {0.5f, 1}, d.c, d.flip);
}
