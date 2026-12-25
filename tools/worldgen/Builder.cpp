#include "Builder.h"
#include <functional>

using std::max; using std::min;

uint32_t gateNeeds(const std::string& g) {
    if (g == "wallcling") return AB_WallCling;
    if (g == "doublejump") return AB_DoubleJump;
    if (g == "climb") return AB_Climb;
    if (g == "glide") return AB_Glide;
    if (g == "tide") return AB_Tide;
    if (g == "chargedash") return AB_ChargeDash | AB_Dash;
    if (g == "veil") return AB_VeilStep | AB_Dash;
    if (g == "slam") return AB_Slam;
    return 0;
}
Vec2 Door::spawn(int roomH) const {
    switch (dir) {
        case 'L': return {2.4f * TILE, (float)(y + h) * TILE};
        case 'R': return {(x + w - 2.4f) * TILE, (float)(y + h) * TILE};
        case 'D': return {(x + w * 0.5f) * TILE, y * TILE};
        default: return {(x + w * 0.5f) * TILE, 70.0f};
    }
}
Rect Door::target(int rw, int rh) const {
    switch (dir) {
        case 'L': return {-64, y * TILE, 57, h * TILE};
        case 'R': return {rw * TILE + 7, y * TILE, 60, h * TILE};
        case 'U': return {x * TILE, -128, w * TILE, 100};
        default: return {x * TILE, rh * TILE - 4, w * TILE, 60};
    }
}

namespace {
struct B {
    const RoomSpec& s; BuiltRoom& o; TileGrid& g; Rng rng; const MotorParams& prm; const std::vector<EnemyInfo>& foes;
    int W, H;
    std::vector<std::vector<int>> floorY, ceilY;          // per cell row, per column
    std::vector<Rect> keep;                               // tiles later passes must not disturb
    std::vector<char> stand;
    std::string why;
    bool bad = false;

    static int F(int r) { return r * CELL_H + CELL_H - 4; }
    static int C(int r) { return r * CELL_H + 3; }
    void fill(int x, int y, int w, int h, char c) { for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) if (g.inside(i, j)) g.set(i, j, c); }
    void carve(int x, int y, int w, int h) { for (int j = max(y, 1); j < min(y + h, H - 1); j++) for (int i = max(x, 1); i < min(x + w, W - 1); i++) g.set(i, j, '.'); }
    bool all(int x, int y, int w, int h, const char* set) const {
        for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) if (!g.inside(i, j) || !strchr(set, g.at(i, j))) return false;
        return true;
    }
    bool kept(int x, int y, int w, int h) const { Rect r{(float)x, (float)y, (float)w, (float)h}; for (auto& k : keep) if (k.overlaps(r)) return true; return false; }
    void hold(int x, int y, int w, int h) { keep.push_back({(float)x, (float)y, (float)w, (float)h}); }
    void obj(std::string t, std::string a, float x, float y) { Obj ob; ob.type = std::move(t); ob.arg = std::move(a); ob.x = x; ob.y = y; o.objects.push_back(ob); }

    // ---- Profiles -----------------------------------------------------------------------------
    void profiles(int fv, int cv, float stepChance) {
        floorY.assign(s.ch, std::vector<int>(W)); ceilY = floorY;
        for (int r = 0; r < s.ch; r++) {
            int f = 0, c = rng.irange(0, cv), nf = rng.irange(8, 12), nc = rng.irange(3, 8);
            for (int x = 0; x < W; x++) {
                if (--nf <= 0) {
                    nf = rng.irange(4, 11);
                    if (rng.chance(stepChance)) f = std::clamp(f + (rng.chance(0.55f) ? rng.irange(-1, 1) : rng.irange(-3, 3)), 0, fv);
                }
                if (--nc <= 0) { nc = rng.irange(2, 7); c = std::clamp(c + rng.irange(-2, 2), 0, cv); }
                bool edge = x < 9 || x > W - 10;
                floorY[r][x] = F(r) - (edge ? 0 : f);
                ceilY[r][x] = C(r) + c;
            }
        }
    }
    void carveRow(int r) { for (int x = 2; x < W - 2; x++) for (int y = ceilY[r][x]; y < floorY[r][x]; y++) g.set(x, y, '.'); }
    void platform(int x, int y, int w, char c = '=') { for (int i = x; i < x + w; i++) if (g.inside(i, y) && g.at(i, y) == '.' ) g.set(i, y, c); }

    // Staggered platforms from `bottom` up to `top` around column x (the ladder rule used everywhere:
    // no step is taller than four tiles, so the basic jump always suffices).
    void ladder(int x, int w, int top, int bottom) {
        bool left = rng.chance(0.5f);
        for (int y = top; y < bottom - 2; y += rng.irange(3, 4)) {
            int pw = rng.irange(3, 5), px = left ? x : x + w - pw;
            for (int i = px; i < px + pw; i++) if (g.inside(i, y) && !TileGrid::isSolid(g.at(i, y))) g.set(i, y, '=');
            left = !left;
        }
    }
    void connector(int r) {                               // opening between cell row r and r+1
        for (int tries = 0; tries < 40; tries++) {
            int w = rng.irange(8, 11), x = rng.irange(10, W - 11 - w);
            if (kept(x - 2, F(r) - 3, w + 4, CELL_H + 4)) continue;
            int fy = 0;
            for (int i = x - 2; i < x + w + 2; i++) fy = max(fy, floorY[r][i]);
            for (int i = x; i < x + w; i++) for (int y = floorY[r][i]; y <= ceilY[r + 1][i]; y++) g.set(i, y, '.');
            int low = floorY[r + 1][x + w / 2];
            bool cover = rng.chance(0.45f);
            if (cover) for (int i = x; i < x + w; i++) g.set(i, floorY[r][x], '=');
            ladder(x, w, floorY[r][x] + (cover ? 3 : 1), low);
            hold(x - 1, F(r) - 4, w + 2, low - F(r) + 4);
            return;
        }
    }

    // ---- Templates ----------------------------------------------------------------------------
    void floaters(int r, float rate) {
        for (int x = 11; x < W - 16; x += rng.irange(7, 13)) {
            if (!rng.chance(rate)) continue;
            int w = rng.irange(4, 8), y = floorY[r][x] - rng.irange(4, 5);
            if (y - 4 < ceilY[r][x] || kept(x, y, w, 2)) continue;
            bool rock = rng.chance(0.3f);
            if (rock && all(x - 1, y - 3, w + 2, 7, ".")) fill(x, y, w, 2, '#'); else platform(x, y, w);
            if (rng.chance(0.5f) && y - 8 > ceilY[r][x]) platform(x + rng.irange(-3, 5), y - rng.irange(3, 4), rng.irange(3, 6));
        }
    }
    void tiers(bool calm) {
        profiles(calm ? 0 : 5, calm ? 2 : 5, calm ? 0 : 0.8f);
        for (int r = 0; r < s.ch; r++) carveRow(r);
        for (int r = 0; r + 1 < s.ch; r++) { connector(r); if (s.cw >= 3) connector(r); }
        if (!calm) for (int r = 0; r < s.ch; r++) {
            floaters(r, 0.75f);
            // Pillars break up long sight lines.
            for (int x = 14; x < W - 16; x += rng.irange(16, 26)) if (rng.chance(0.4f) && !kept(x - 1, C(r), 6, CELL_H)) {
                int pw = rng.irange(2, 4), low = rng.irange(4, 7);
                fill(x, C(r), pw, floorY[r][x] - C(r) - low, '#');
            }
        }
    }
    void cavern() {
        profiles(4, 4, 0.8f);
        int bottom = s.ch - 1;
        for (int x = 2; x < W - 2; x++) {
            int l = 2 + (int)(fbm(x * 0.13f, 3, 3, rng.s & 1023) * 5);
            for (int y = 3 + l / 2; y < floorY[bottom][x]; y++) {
                int side = 2 + (int)(fbm(y * 0.17f, 9, 3, (uint32_t)(rng.s >> 8) & 1023) * 5);
                if (x >= side && x < W - side) g.set(x, y, '.');
            }
        }
        // Rock shelves for the upper cell rows, then a lattice of footholds linking everything.
        for (int r = 0; r < bottom; r++) {
            for (int x = 1; x < W - 8;) {
                int w = rng.irange(9, 18);
                if (rng.chance(0.55f) && x > 8) {
                    int y = F(r) - rng.irange(0, 3), t = rng.irange(2, 4);
                    for (int i = x; i < min(x + w, W - 9); i++) for (int j = y; j < y + t + (int)(hash01(i / 2, r, (uint32_t)rng.s & 7) * 2); j++) g.set(i, j, '#');
                }
                x += w + rng.irange(5, 10);
            }
        }
        for (int y = floorY[bottom][W / 2] - 4, row = 0; y > 5; y -= rng.irange(3, 4), row++) {
            for (int x = 4 + (row & 1) * 6; x < W - 8; x += rng.irange(10, 15)) {
                int w = rng.irange(4, 7);
                if (rng.chance(0.2f) || !all(x, y - 3, w, 5, ".")) continue;
                if (rng.chance(0.25f)) fill(x, y, w, 2, '#'); else platform(x, y, w);
            }
        }
    }
    void shaft() {
        floorY.assign(s.ch, std::vector<int>(W)); ceilY = floorY;
        for (int r = 0; r < s.ch; r++) for (int x = 0; x < W; x++) { floorY[r][x] = F(r); ceilY[r][x] = C(r); }
        for (int y = 3; y < F(s.ch - 1); y++) {
            int l = 4 + (int)(fbm(y * 0.11f, 1, 3, rng.s & 511) * 9), rr = 4 + (int)(fbm(y * 0.11f, 5, 3, rng.s & 511) * 9);
            for (int x = l; x < W - rr; x++) g.set(x, y, '.');
        }
        ladderWide(4, F(s.ch - 1));
    }
    void ladderWide(int top, int bottom) {
        bool left = rng.chance(0.5f);
        for (int y = top + 2; y < bottom - 2; y += rng.irange(3, 4)) {
            int w = rng.irange(5, 9), x = left ? rng.irange(8, 13) : rng.irange(W - 22, W - 17);
            if (rng.chance(0.35f)) fill(x, y, w, 1, '#'); else platform(x, y, w);
            platform(rng.irange(16, 19), y + (rng.chance(0.5f) ? 1 : 0), rng.irange(3, 5));
            left = !left;
        }
    }
    void gauntlet() {
        profiles(2, 4, 0.5f);
        for (int r = 0; r < s.ch; r++) carveRow(r);
        for (auto& d : o.doors) if (d.dir == 'L' || d.dir == 'R') hold(d.dir == 'R' ? W - 19 : 0, F(d.cell) - 17, 19, 21);
        if (!hidden()) { bad = true; return; }
        bool lava = s.has("lava");
        for (int r = 0; r + 1 < s.ch; r++) { connector(r); if (s.cw >= 3) connector(r); }
        for (int r = 0; r < s.ch; r++) {
            for (int x = 12; x < W - 22;) {
                int len = rng.irange(12, 24);
                if (x + len > W - 11) len = W - 11 - x;
                if (len < 7 || kept(x - 2, F(r) - 6, len + 4, 10)) { x += 5; continue; }
                for (int i = x; i < x + len; i++) {
                    for (int y = floorY[r][i]; y < F(r) + 3; y++) g.set(i, y, '.');
                    g.set(i, F(r) + 2, lava ? 'L' : '^');
                    if (lava) g.set(i, F(r) + 1, 'L');
                }
                hold(x, F(r) - 1, len, 5);
                int px = x + rng.irange(2, 4), py = F(r) - rng.irange(0, 2);
                while (px < x + len - 2) {
                    int w = rng.irange(3, 5);
                    if (s.has("moving") && len > 13 && px + 9 < x + len && rng.chance(0.45f)) {
                        MovingPlatform p; int trav = rng.irange(4, 6);
                        p.a = {px * TILE, py * TILE}; p.b = rng.chance(0.65f) ? Vec2{(px + trav) * TILE, py * TILE} : Vec2{px * TILE, (py - 4) * TILE};
                        p.r = {p.a.x, p.a.y, 3 * TILE, 14}; p.speed = rng.range(70, 110); p.phase = rng.f();
                        o.plats.push_back(p);
                        px += trav + 3 + rng.irange(3, 4);
                    } else {
                        for (int i = px; i < min(px + w, x + len); i++) g.set(i, py, s.has("crumble") && rng.chance(0.55f) ? 'x' : '=');
                        px += w + rng.irange(3, 5);
                    }
                    py = std::clamp(py + rng.irange(-3, 3), F(r) - 6, F(r));
                }
                x += len + rng.irange(6, 11);
            }
        }
    }
    void arenaRoom() {
        floorY.assign(s.ch, std::vector<int>(W)); ceilY = floorY;
        int bottom = s.ch - 1, fl = F(bottom);
        for (int r = 0; r < s.ch; r++) for (int x = 0; x < W; x++) { floorY[r][x] = F(r); ceilY[r][x] = C(r); }
        int aw = 48, ax = (W - aw) / 2, top = max(3, fl - 24);
        for (int x = ax; x < ax + aw; x++) {
            int edge = min(x - ax, ax + aw - 1 - x);
            int arch = (int)(6.0f * std::pow(1 - clamp01(edge / 14.0f), 2.0f));       // vaulted ceiling
            for (int y = top + arch; y < fl; y++) g.set(x, y, '.');
        }
        o.arena = {(float)ax, (float)top, (float)aw, (float)(fl - top)};
        for (int side = 0; side < 2; side++) {
            int x0 = side ? W - 13 : 2;                                               // antechamber
            carve(x0, 3, 11, fl - 3);
            if (s.ch > 1 || true) for (auto& d : o.doors) if ((d.dir == 'L' && !side) || (d.dir == 'R' && side) || d.dir == 'U' || d.dir == 'D') { ladder(x0 + 1, 9, 5, fl); break; }
            int tx0 = side ? ax + aw : x0 + 11, tx1 = side ? x0 : ax;
            carve(tx0, fl - 5, tx1 - tx0, 5);
            Obj ob; ob.type = "bossgate"; ob.x = (float)(side ? ax + aw : ax - 1); ob.y = (float)(fl - 5); ob.w = 1; ob.h = 5;
            o.objects.push_back(ob);
        }
        hold(ax - 2, top, aw + 4, fl - top + 4);
    }

    // ---- Doors --------------------------------------------------------------------------------
    void openDoor(Door& d) {
        if (d.dir == 'L' || d.dir == 'R') {
            int r = d.cell, fl = F(r);
            bool R = d.dir == 'R';
            auto X = [&](int u) { return R ? W - 1 - u : u; };
            auto col = [&](int u, int y0, int y1, char c) { for (int y = y0; y < y1; y++) if (g.inside(X(u), y)) g.set(X(u), y, c); };
            int raise = 0;
            bool here = d.gateHere;
            if (here && d.gate == "wallcling") raise = 10;
            if (here && d.gate == "doublejump") raise = 9;
            if (here && (d.gate == "climb" || d.gate == "glide")) raise = 11;
            int zone = here && !d.gate.empty() ? 16 : 6;
            // Approach: guaranteed walkable strip joining the template's interior.
            for (int u = 0; u < zone + 3; u++) { col(u, fl - (raise ? 16 : 5), fl, '.'); if (u < zone) for (int y = fl; y < min(fl + 4, H); y++) col(u, y, y + 1, '#'); }
            if (raise) {
                for (int u = 0; u < 6; u++) { col(u, fl - 16, fl - raise - 5, '#'); col(u, fl - raise, fl, '#'); }
                for (int u = 6; u < zone; u++) { col(u, fl - 17, fl - 16, '#'); }
                // A curtain wall forces the approach to happen at floor level, below the ledge.
                for (int u = zone; u < zone + 2; u++) col(u, fl - 17, fl - 5, '#');
                char thorn = R ? '<' : '>';
                if (d.gate != "wallcling") col(6, fl - raise + 2, fl, thorn);
                if (d.gate == "climb") { col(8, fl - raise - 2, fl - 1, 'c'); col(9, fl - raise - 2, fl - 1, 'c'); }
                if (d.gate == "glide") for (int u = 8; u < 12; u++) col(u, fl - raise - 3, fl, 'u');
            }
            for (int u = 0; u < (raise ? 6 : 3); u++) for (int y = fl - 16; y < fl - raise - 5; y++) if (u < 2) col(u, y, y + 1, '#');
            if (here && d.gate == "tide") {
                for (int u = 3; u < 14; u++) { col(u, fl, fl + 3, '~'); }
                for (int u = 6; u < 10; u++) { col(u, C(r) - 1, fl + 1, '#'); }
                for (int u = 3; u < 6; u++) col(u, C(r), fl - 5, '#');
            }
            if (here && (d.gate == "chargedash" || d.gate == "veil")) for (int u = 3; u < 5; u++) { col(u, C(r) - 1, fl, '#'); col(u, fl - 5, fl, d.gate == "veil" ? 'V' : 'B'); }
            d.x = R ? W - 2 : 0; d.w = 2; d.y = fl - raise - 5; d.h = 5;
            hold(R ? W - zone - 2 : 0, fl - 17, zone + 2, 21);
            if (!d.flag.empty()) {
                Obj ob; ob.type = "gate"; ob.flag = d.flag; ob.x = (float)X(4); ob.y = (float)(fl - 5); ob.w = 1; ob.h = 5; ob.need = d.gate;
                col(4, C(r) - 1, fl - 5, '#');
                o.objects.push_back(ob);
                if (here && d.gate == "lever") { Obj lv; lv.type = "lever"; lv.flag = d.flag; lv.x = X(8) + 0.5f; lv.y = (float)fl; o.objects.push_back(lv); }
            }
            return;
        }
        // Vertical doors. Arena rooms route them through an antechamber.
        int cx = d.cell * CELL_W + rng.irange(12, 22);
        if (s.tmpl == "arena") cx = d.cell * CELL_W < W / 2 ? 5 : W - 11;
        else for (int t = 0; t < 60 && kept(cx - 2, d.dir == 'D' ? F(s.ch - 1) - 4 : 0, 10, d.dir == 'D' ? 8 : 12); t++) cx = d.cell * CELL_W + rng.irange(8, 27);
        cx = std::clamp(cx, 4, W - 10);
        d.x = cx; d.w = 6;
        if (d.dir == 'D') {
            int fl = F(s.ch - 1);
            for (int x = cx - 3; x < cx + 9; x++) for (int y = fl - 5; y < fl; y++) if (x > 1 && x < W - 2) g.set(x, y, '.');
            for (int x = cx - 3; x < cx + 9; x++) if (x > 0 && x < W - 1) for (int y = fl; y < H; y++) g.set(x, y, '#');
            for (int x = cx; x < cx + 6; x++) { for (int y = fl; y < H; y++) g.set(x, y, '.'); g.set(x, fl, '='); }
            if (d.gateHere && d.gate == "slam") for (int x = cx; x < cx + 6; x++) { g.set(x, fl + 1, 'S'); g.set(x, fl + 2, 'S'); }
            d.y = fl; d.h = H - fl;
            hold(cx - 3, fl - 5, 12, 9);
            if (!d.flag.empty()) {
                Obj ob; ob.type = "gate"; ob.flag = d.flag; ob.x = (float)cx; ob.y = (float)(fl + 1); ob.w = 6; ob.h = 1; ob.need = d.gate; o.objects.push_back(ob);
                if (d.gateHere && d.gate == "lever") { Obj lv; lv.type = "lever"; lv.flag = d.flag; lv.x = cx - 1.5f; lv.y = (float)fl; o.objects.push_back(lv); }
            }
        } else {
            for (int x = cx; x < cx + 6; x++) for (int y = 0; y < 8; y++) g.set(x, y, '.');
            int low = 8;
            while (low < H - 5 && !g.solid(cx + 3, low)) low++;
            ladder(cx - 1, 8, 4, low);
            for (int x = cx + 1; x < cx + 5; x++) g.set(x, 4, '=');
            d.y = 0; d.h = 3;
            hold(cx - 2, 0, 10, min(low, 20));
            if (!d.flag.empty()) {
                Obj ob; ob.type = "gate"; ob.flag = d.flag; ob.x = (float)cx; ob.y = 1; ob.w = 6; ob.h = 1; ob.need = d.gate; o.objects.push_back(ob);
                if (d.gateHere && d.gate == "lever") { Obj lv; lv.type = "lever"; lv.flag = d.flag; lv.x = cx + 1.5f; lv.y = 4; o.objects.push_back(lv); }
            }
        }
    }

    // ---- Features -----------------------------------------------------------------------------
    // Finds a flat, solid-floored strip with headroom; returns its left column or -1.
    int flat(int& fy, int len, int head, int depth = 1) {
        for (int t = 0; t < 400; t++) {
            int x = rng.irange(10, W - 11 - len), y = rng.irange(6, H - 3);
            if (g.at(x, y) != '#' || g.at(x, y - 1) != '.') continue;
            if (kept(x - 1, y - head, len + 2, head + depth)) continue;
            if (!all(x, y - head, len, head, ".") || !all(x, y, len, depth, "#")) continue;
            fy = y; return x;
        }
        return -1;
    }
    // Like flat(), but levels uneven ground and clears loose platforms when nothing suitable exists.
    int terrace(int& fy, int len, int head) {
        int x = flat(fy, len, head);
        if (x >= 0) return x;
        for (int t = 0; t < 4000; t++) {
            x = rng.irange(5, W - 6 - len); int y = rng.irange(head + 4, H - 4);
            if (g.at(x + len / 2, y) != '#' || g.at(x + len / 2, y - 1) != '.' || kept(x - 1, y - head, len + 2, head + 2)) continue;
            int blocked = 0;
            for (int j = y - head; j < y; j++) for (int i = x; i < x + len; i++) if (g.solid(i, j)) blocked++;
            if (blocked * 5 > len * head) continue;
            fill(x, y - head, len, head, '.'); fill(x, y, len, 2, '#');
            fy = y; return x;
        }
        return -1;
    }
    void pool(char liquid, int depth, int len) {
        int fy, x = flat(fy, len + 2, 5, depth + 1);
        if (x < 0) return;
        fill(x + 1, fy, len, depth, liquid);
        hold(x, fy - 4, len + 2, depth + 4);
        if (liquid == 'L' && len > 5) platform(x + 1 + len / 2 - 1, fy - 3, 3);
    }
    void features() {
        int area = s.cw * s.ch;
        if (s.has("slopes")) for (int y = 5; y < H - 3; y++) for (int x = 10; x < W - 10; x++) {
            if (g.at(x, y) != '.' || g.at(x, y + 1) != '#' || g.at(x, y - 1) != '.' || kept(x, y, 1, 1)) continue;
            if (g.at(x + 1, y) == '#' && g.at(x + 1, y - 1) == '.' && g.at(x - 1, y) == '.' && g.at(x - 1, y + 1) == '#') g.set(x, y, '/');
            else if (g.at(x - 1, y) == '#' && g.at(x - 1, y - 1) == '.' && g.at(x + 1, y) == '.' && g.at(x + 1, y + 1) == '#') g.set(x, y, '\\');
        }
        if (s.has("water")) for (int i = 0; i < area; i++) pool('~', 3, rng.irange(7, 14));
        if (s.has("lava") && s.tmpl != "gauntlet") for (int i = 0; i < area * 2; i++) pool('L', 2, rng.irange(3, 6));
        if (s.has("spikes") && s.tmpl != "gauntlet") for (int i = 0; i < area * 2; i++) {
            int len = rng.irange(2, 5), fy, x = flat(fy, len + 2, 5, 3);
            if (x < 0) continue;
            fill(x + 1, fy, len, 2, '.'); fill(x + 1, fy + 1, len, 1, '^'); hold(x, fy - 4, len + 2, 6);
        }
        if (s.has("ice")) for (int y = 4; y < H - 1; y++) for (int x = 3; x < W - 3; x++)
            if (g.at(x, y) == '#' && g.at(x, y - 1) == '.' && valueNoise(x * 0.12f, y * 0.3f, 77) > 0.42f) g.set(x, y, 'i');
        if (s.has("conveyors")) for (int i = 0; i < area * 2; i++) {
            int len = rng.irange(6, 12), fy, x = flat(fy, len, 4);
            if (x >= 0) fill(x, fy, len, 1, rng.chance(0.5f) ? 'R' : 'Q');
        }
        if (s.has("vines")) for (int i = 0, n = 0; i < 200 && n < area * 2; i++) {
            int x = rng.irange(6, W - 7), y = rng.irange(4, H - 14), len = rng.irange(6, 11);
            if (!g.solid(x, y - 1) || !all(x, y, 1, len, ".") || !all(x - 1, y + 1, 3, 4, ".") || kept(x, y, 1, len)) continue;
            fill(x, y, 1, len, 'c'); n++;
        }
        if (s.has("updraft")) for (int i = 0, n = 0; i < 200 && n < area; i++) {
            int fy, x = flat(fy, 4, 12);
            if (x < 0) break;
            int top = fy - 12;
            while (top > 5 && all(x, top - 1, 4, 1, ".")) top--;
            for (int yy = top + 2; yy < fy; yy++) for (int xx = x; xx < x + 4; xx++) if (g.at(xx, yy) == '.') g.set(xx, yy, 'u');
            hold(x, top, 4, fy - top); n++;
        }
        if (s.has("grapples")) for (int i = 0, n = 0; i < 300 && n < area * 2; i++) {
            int x = rng.irange(10, W - 11), y = rng.irange(6, H - 12);
            if (!all(x - 3, y - 3, 7, 10, ".=")) continue;
            bool close = false;
            for (auto& p : o.grapples) if (dist(p, {(x + 0.5f) * TILE, (y + 0.5f) * TILE}) < 300) close = true;
            if (!close) { o.grapples.push_back({(x + 0.5f) * TILE, (y + 0.5f) * TILE}); n++; }
        }
        if (s.has("crushers")) for (int i = 0, n = 0; i < 200 && n < area + 1; i++) {
            int fy, x = flat(fy, 4, 7);
            if (x < 0) break;
            int top = fy - 7;
            while (top > 2 && all(x, top, 4, 1, ".")) top--;
            if (fy - top > 15 || !all(x, top, 4, 1, "#")) continue;
            Obj ob; ob.type = "crusher"; ob.x = (float)x; ob.y = (float)(top + 1); ob.w = 4; ob.h = 3; ob.p = (float)fy; ob.q = rng.f(); o.objects.push_back(ob);
            hold(x, top, 4, fy - top); n++;
        }
        if (s.has("crystals")) for (int i = 0; i < area * 2; i++) { int fy, x = flat(fy, 3, 4); if (x >= 0) { obj("crystal", "", x + 1.5f, (float)fy); hold(x, fy - 2, 3, 2); } }
        if (s.has("moving") && s.tmpl != "gauntlet") for (int i = 0, n = 0; i < 200 && n < area; i++) {
            int x = rng.irange(10, W - 20), y = rng.irange(8, H - 8), len = rng.irange(6, 9);
            bool vert = rng.chance(0.4f);
            if (vert ? !all(x, y - 7, 3, 10, ".") : !all(x, y - 3, len + 3, 5, ".")) continue;
            MovingPlatform p; p.a = {x * TILE, y * TILE}; p.b = vert ? Vec2{x * TILE, (y - 6) * TILE} : Vec2{(x + len) * TILE, y * TILE};
            p.r = {p.a.x, p.a.y, 3 * TILE, 14}; p.speed = rng.range(70, 120); p.phase = rng.f(); o.plats.push_back(p); n++;
        }
    }

    // ---- Contents -----------------------------------------------------------------------------
    std::string objType(const Content& c) const {
        static const char* world[] = {"hearth", "npc", "lore", "boss", "mini", "portal"};
        for (auto w : world) if (c.kind == w) return c.kind;
        return "item";
    }
    void put(const Content& c, float x, float y, uint32_t need, const std::string& vault = "") {
        Obj ob; ob.type = objType(c); ob.x = x; ob.y = y; ob.need = "";
        ob.arg = ob.type == "item" ? c.kind + (c.arg.empty() ? "" : ":" + c.arg) : c.arg;
        ob.flag = vault; ob.p = (float)need;
        o.objects.push_back(ob);
    }
    bool standFlat(int& x, int& y, int half, bool solidOnly, int away) {
        for (int t = 0; t < 1500; t++) {
            x = rng.irange(4, W - 5); y = rng.irange(4, H - 2);
            if (!stand[(size_t)(y - 1) * W + x]) continue;
            bool ok = true;
            for (int i = -half; i <= half && ok; i++) {
                char f = g.at(x + i, y);
                if (!(f == '#' || f == 'i' || (!solidOnly && f == '='))) ok = false;
                for (int k = 1; k <= 3; k++) { char q = g.at(x + i, y - k); if (q != '.') ok = false; }
            }
            if (!ok) continue;
            for (auto& ob : o.objects) if (ob.type != "gate" && std::fabs(ob.x - x) < away && std::fabs(ob.y - y) < 5) ok = false;
            for (auto& d : o.doors) if (std::fabs(d.x + d.w * 0.5f - x) < 6 && std::fabs(d.y + d.h * 0.5f - y) < 7) ok = false;
            if (ok) return true;
        }
        return false;
    }
    // A mound of rock hiding a chamber: the reusable secret container.
    bool mound(const Content& c) {
        int fy, x = terrace(fy, 12, 9);
        if (x < 0) return false;
        bool right = rng.chance(0.5f);
        fill(x + 1, fy - 5, 9, 5, '#');
        fill(x + 2, fy - 6, 7, 1, '#');
        fill(x + 3, fy - 3, 5, 3, '.');
        char plug = c.place == "charge" ? 'B' : c.place == "veil" ? 'V' : c.place == "slam" ? 'S' : 'b';
        std::string flag;
        if (c.place == "slam") { fill(x + 4, fy - 6, 3, 3, 'S'); }
        else if (c.place == "vault") {
            fill(right ? x + 8 : x + 1, fy - 3, 2, 3, '.');
            flag = "vault_" + s.id;
            Obj ob; ob.type = "gate"; ob.flag = flag; ob.need = "vault"; ob.x = (float)(right ? x + 9 : x + 1); ob.y = (float)(fy - 3); ob.w = 1; ob.h = 3;
            o.objects.push_back(ob);
        } else fill(right ? x + 8 : x + 1, fy - 3, 2, 3, plug);
        hold(x - 1, fy - 7, 14, 8);
        put(c, x + 5.5f, (float)fy, gateNeeds(c.place == "charge" ? "chargedash" : c.place), flag);
        return true;
    }
    bool sunken(const Content& c) {
        int fy, x = terrace(fy, 18, 6);
        if (x < 0) return false;
        fill(x, fy, 18, 4, '#');
        fill(x + 1, fy, 8, 3, '~'); fill(x + 9, fy + 1, 7, 2, '~');
        hold(x, fy - 5, 18, 9);
        put(c, x + 14.0f, (float)(fy + 3), AB_Tide);
        return true;
    }
    bool ledge(const Content& c) {
        for (int t = 0; t < 60; t++) {
            int fy, x = terrace(fy, 5, 12);
            if (x < 0) return false;
            int y = fy - 9;
            // Loose footholds beside the shelf would make it trivial.
            for (int j = y - 1; j < fy - 5; j++) for (int i = x - 5; i < x + 10; i++) if (g.at(i, j) == '=') g.set(i, j, '.');
            fill(x, y, 4, 1, '#'); hold(x - 4, y - 4, 12, 13);
            put(c, x + 2.0f, (float)y, AB_DoubleJump);
            return true;
        }
        return false;
    }
    bool hidden() {
        for (auto& c : s.contents) {
            bool ok = true;
            if (c.place.empty()) continue;
            if (c.place == "tide") ok = sunken(c);
            else if (c.place == "high") ok = ledge(c);
            else ok = mound(c);
            if (!ok) { why = "no room for " + c.kind + "!" + c.place; return false; }
        }
        return true;
    }
    bool open() {
        for (auto& c : s.contents) {
            if (!c.place.empty()) continue;
            if (c.kind == "start") continue;
            if (c.kind == "boss") {
                Obj ob; ob.type = "boss"; ob.arg = c.arg; ob.x = o.arena.x + o.arena.w * 0.5f; ob.y = o.arena.y + o.arena.h; o.objects.push_back(ob);
                continue;
            }
            int x, y;
            bool big = c.kind == "hearth" || c.kind == "npc" || c.kind == "mini" || c.kind == "portal";
            if (!standFlat(x, y, big ? 1 : 0, big, 6) && !standFlat(x, y, big ? 1 : 0, big, 3)) { why = "no spot for " + c.kind; return false; }
            put(c, x + 0.5f, (float)y, 0);
        }
        for (auto& ob : o.objects) if (ob.type == "gate" && ob.need == "vault") {
            std::string f = ob.flag;
            for (int i = 0; i < 3; i++) { int x, y; if (!standFlat(x, y, 0, false, 7)) { why = "no spot for brazier"; return false; } obj("brazier", f, x + 0.5f, (float)y); }
            break;
        }
        return true;
    }
    void populate() {
        std::vector<const EnemyInfo*> pool;
        for (auto& e : foes) if (e.biome == s.biome && !e.mini) pool.push_back(&e);
        if (pool.empty()) return;
        std::vector<Vec2> placed;
        for (int i = 0, n = 0, t = 0; n < s.density && t < 600; t++) {
            const EnemyInfo& e = *pool[(i++ + rng.irange(0, 1)) % pool.size()];
            int x, y;
            if (e.place == "air") {
                x = rng.irange(9, W - 10); y = rng.irange(6, H - 8);
                if (!all(x - 1, y - 1, 3, 3, ".") || !(y + 9 < H)) continue;
                bool near = false;
                for (int k = 1; k < 10 && !near; k++) near = y + k < H && stand[(size_t)(y + k) * W + x];
                if (!near) continue;
            } else if (e.place == "ceiling") {
                x = rng.irange(9, W - 10); y = rng.irange(3, H - 8);
                if (!g.solid(x, y - 1) || !all(x, y, 1, 5, ".") || !g.solid(x - 1, y - 1) || !g.solid(x + 1, y - 1)) continue;
            } else if (!standFlat(x, y, 2, true, 3)) continue;
            Vec2 p{x + 0.5f, (float)y};
            bool crowded = false;
            for (auto& q : placed) if (dist(p, q) < 7) crowded = true;
            for (auto& d : o.doors) if (dist(p, {d.x + d.w * 0.5f, d.y + d.h * 0.5f}) < 11) crowded = true;
            for (auto& ob : o.objects) if ((ob.type == "hearth" || ob.type == "npc") && dist(p, {ob.x, ob.y}) < 10) crowded = true;
            if (crowded) continue;
            placed.push_back(p); n++;
            obj("enemy", e.id, p.x, p.y);
        }
    }

    bool run() {
        for (auto& c : s.contents) if (c.kind == "boss" && s.tmpl != "arena") { why = "boss outside arena"; return false; }
        if (s.tmpl == "arena") arenaRoom();
        else if (s.tmpl == "cavern") cavern();
        else if (s.tmpl == "shaft") shaft();
        else if (s.tmpl == "gauntlet") gauntlet();
        else tiers(s.tmpl == "shrine");
        for (int y = 0; y < H; y++) { for (int x : {0, 1, W - 2, W - 1}) g.set(x, y, '#'); }
        // Side doors claim their gate zones before ceiling and floor openings are positioned.
        for (auto& d : o.doors) if (d.dir == 'L' || d.dir == 'R') openDoor(d);
        for (auto& d : o.doors) if (d.dir == 'U' || d.dir == 'D') openDoor(d);
        if (bad) return false;
        if (s.tmpl != "arena" && s.tmpl != "gauntlet") { if (!hidden()) return false; }
        features();
        // Standing map with the biome's guaranteed abilities drives fair placement.
        std::vector<Vec2> starts;
        for (auto& d : o.doors) if (d.gate.empty() || !d.gateHere) starts.push_back(d.spawn(H));
        if (starts.empty()) for (auto& d : o.doors) starts.push_back(d.spawn(H));
        starts.resize(1);
        explore(g, o.grapples, o.plats, starts, {Rect{-9999, -9999, 1, 1}}, s.base, prm, &stand);
        if (!open()) return false;
        populate();
        return true;
    }
};
}

bool buildRoom(const RoomSpec& spec, std::vector<Door> doors, uint32_t seed, const MotorParams& prm,
               const std::vector<EnemyInfo>& enemies, BuiltRoom& out, std::string& why) {
    out = BuiltRoom{}; out.spec = &spec; out.doors = std::move(doors); out.seed = seed;
    out.grid.resize(spec.w(), spec.h(), '#');
    B b{spec, out, out.grid, Rng(seed), prm, enemies, spec.w(), spec.h(), {}, {}, {}, {}, {}, false};
    bool ok = b.run();
    why = b.why;
    if (ok) out.computeGoals();
    return ok;
}

void BuiltRoom::computeGoals() {
    goals.clear();
    for (int i = 0; i < (int)doors.size(); i++) {
        Goal gl; gl.r = doors[i].target(grid.w, grid.h); gl.label = "door->" + doors[i].to; gl.door = i;
        if (doors[i].gateHere) gl.need = gateNeeds(doors[i].gate);
        goals.push_back(gl);
    }
    for (int i = 0; i < (int)objects.size(); i++) {
        auto& ob = objects[i];
        static const char* must[] = {"hearth", "npc", "lore", "boss", "mini", "portal", "item", "lever", "brazier"};
        bool m = false;
        for (auto k : must) if (ob.type == k) m = true;
        if (!m) continue;
        Goal gl; gl.r = {ob.x * TILE - 14, ob.y * TILE - 44, 28, 40}; gl.label = ob.type + ":" + ob.arg; gl.obj = i;
        gl.need = ob.type == "item" ? (uint32_t)ob.p : 0;
        goals.push_back(gl);
    }
}

Json BuiltRoom::toJson() const {
    Json j = Json::object();
    j.set("id", spec->id); j.set("biome", spec->biome); j.set("name", spec->name); j.set("template", spec->tmpl);
    j.set("width", grid.w); j.set("height", grid.h);
    Json cell = Json::array(); for (int v : {spec->cx, spec->cy, spec->cw, spec->ch}) cell.push(v);
    j.set("cell", cell);
    if (spec->has("dark")) j.set("dark", true);
    if (spec->has("heat")) j.set("heat", true);
    if (arena.w > 0) { Json a = Json::array(); for (float v : {arena.x, arena.y, arena.w, arena.h}) a.push(v); j.set("arena", a); }
    Json ds = Json::array();
    for (auto& d : doors) {
        Json e = Json::object(); e.set("dir", std::string(1, d.dir));
        Json r = Json::array(); for (int v : {d.x, d.y, d.w, d.h}) r.push(v);
        e.set("rect", r); e.set("to", d.to); e.set("toDoor", d.toDoor);
        if (!d.gate.empty()) e.set("gate", d.gate);
        ds.push(e);
    }
    j.set("doors", ds);
    Json os = Json::array();
    int itemN = 0;
    for (auto& ob : objects) {
        Json e = Json::object(); e.set("type", ob.type);
        if (!ob.arg.empty()) e.set("arg", ob.arg);
        e.set("x", ob.x); e.set("y", ob.y);
        if (ob.w != 1 || ob.h != 1) { e.set("w", ob.w); e.set("h", ob.h); }
        if (!ob.flag.empty()) e.set("flag", ob.flag);
        if (!ob.need.empty()) e.set("need", ob.need);
        if (ob.type == "crusher") { e.set("floor", ob.p); e.set("phase", ob.q); }
        if (ob.type == "item") e.set("uid", spec->id + "#" + std::to_string(itemN++));
        os.push(e);
    }
    j.set("objects", os);
    Json ps = Json::array();
    for (auto& p : plats) { Json e = Json::object(); e.set("ax", p.a.x / TILE); e.set("ay", p.a.y / TILE); e.set("bx", p.b.x / TILE); e.set("by", p.b.y / TILE); e.set("w", p.r.w / TILE); e.set("speed", p.speed); e.set("phase", p.phase); ps.push(e); }
    j.set("platforms", ps);
    Json gs = Json::array();
    for (auto& p : grapples) { Json e = Json::array(); e.push(p.x / TILE); e.push(p.y / TILE); gs.push(e); }
    j.set("grapples", gs);
    Json rows = Json::array(); for (auto& r : grid.toRows()) rows.push(r);
    j.set("tiles", rows);
    return j;
}
