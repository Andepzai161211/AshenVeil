#include "physics/TileGrid.h"

void TileGrid::fromRows(const std::vector<std::string>& rows) {
    h = (int)rows.size();
    w = 0;
    for (auto& r : rows) w = std::max(w, (int)r.size());
    cells.assign((size_t)w * h, Tile::Empty);
    for (int y = 0; y < h; y++) for (int x = 0; x < (int)rows[y].size(); x++) cells[(size_t)y * w + x] = rows[y][x];
}
std::vector<std::string> TileGrid::toRows() const {
    std::vector<std::string> out;
    for (int y = 0; y < h; y++) out.emplace_back(cells.begin() + (size_t)y * w, cells.begin() + (size_t)(y + 1) * w);
    return out;
}

static void tileSpan(const Rect& r, int& x0, int& y0, int& x1, int& y1) {
    x0 = (int)std::floor(r.x / TILE); y0 = (int)std::floor(r.y / TILE);
    x1 = (int)std::floor((r.right() - 0.001f) / TILE); y1 = (int)std::floor((r.bottom() - 0.001f) / TILE);
}
bool TileGrid::rectSolid(const Rect& r) const {
    int x0, y0, x1, y1; tileSpan(r, x0, y0, x1, y1);
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (solid(x, y)) return true;
    return false;
}
bool TileGrid::rectHazard(const Rect& r, char* which) const {
    int x0, y0, x1, y1; tileSpan(r, x0, y0, x1, y1);
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
        char c = at(x, y);
        if (!isHazard(c)) continue;
        Rect t{x * TILE, y * TILE, TILE, TILE};
        switch (c) {
            case '^': t = {t.x + 6, t.y + 14, TILE - 12, TILE - 14}; break;
            case 'v': t = {t.x + 6, t.y, TILE - 12, TILE - 14}; break;
            case '<': t = {t.x + 14, t.y + 6, TILE - 14, TILE - 12}; break;
            case '>': t = {t.x, t.y + 6, TILE - 14, TILE - 12}; break;
            default: t.y += 10; t.h -= 10;
        }
        if (t.overlaps(r)) { if (which) *which = c; return true; }
    }
    return false;
}
bool TileGrid::lineOfSight(Vec2 a, Vec2 b) const {
    float d = dist(a, b);
    return raycast(a, (b - a).norm(), d) >= d - 1;
}
float TileGrid::raycast(Vec2 from, Vec2 dir, float maxDist) const {
    for (float t = 0; t < maxDist; t += 8) {
        Vec2 p = from + dir * t;
        if (solid((int)std::floor(p.x / TILE), (int)std::floor(p.y / TILE))) return t;
    }
    return maxDist;
}
float TileGrid::floorBelow(Vec2 p, float maxDist) const {
    int x = (int)std::floor(p.x / TILE);
    int y0 = (int)std::floor(p.y / TILE), y1 = (int)std::floor((p.y + maxDist) / TILE);
    for (int y = y0; y <= y1; y++) if (solid(x, y) || isPlatform(at(x, y))) return y * TILE;
    return p.y + maxDist;
}

BodyContact moveBody(const TileGrid& g, Vec2& p, Vec2& v, float hw, float h, float dt, bool platforms) {
    BodyContact c;
    float dx = v.x * dt, dy = v.y * dt;
    int steps = 1 + (int)(std::max(std::fabs(dx), std::fabs(dy)) / 14.0f);
    for (int s = 0; s < steps; s++) {
        p.x += dx / steps;
        Rect r{p.x - hw, p.y - h, hw * 2, h - 1};
        int x0, y0, x1, y1; tileSpan(r, x0, y0, x1, y1);
        for (int y = y0; y <= y1; y++) {
            if (dx > 0 && g.solid(x1, y)) { p.x = x1 * TILE - hw - 0.01f; c.wallR = true; }
            if (dx < 0 && g.solid(x0, y)) { p.x = (x0 + 1) * TILE + hw + 0.01f; c.wallL = true; }
        }
        float prevY = p.y;
        p.y += dy / steps;
        r = {p.x - hw, p.y - h, hw * 2, h};
        tileSpan(r, x0, y0, x1, y1);
        for (int x = x0; x <= x1; x++) {
            if (dy >= 0) {
                char t = g.at(x, y1);
                bool plat = platforms && TileGrid::isPlatform(t) && prevY <= y1 * TILE + 0.5f;
                if (g.solid(x, y1) || plat) { p.y = y1 * TILE; c.ground = true; }
            } else if (g.solid(x, y0)) { p.y = (y0 + 1) * TILE + h + 0.01f; c.ceiling = true; }
        }
        // Slopes: the centre of the feet rides the diagonal.
        int cx = (int)std::floor(p.x / TILE), cy = (int)std::floor((p.y - 0.01f) / TILE);
        char t = g.at(cx, cy);
        if (dy >= 0 && TileGrid::isSlope(t)) {
            float fx = p.x / TILE - cx;
            float sy = (cy + (t == '/' ? 1 - fx : fx)) * TILE;
            if (p.y >= sy) { p.y = sy; c.ground = true; }
        }
        if (c.ground) dy = 0;
        if (c.wallL || c.wallR) dx = 0;
    }
    if ((c.ground && v.y > 0) || (c.ceiling && v.y < 0)) v.y = 0;
    return c;
}
