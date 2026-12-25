#include "world/Room.h"

void Room::load(const Data& d, const RoomMeta& m) {
    meta = &m; const Json& j = m.json; auto b = d.biomes.find(m.biome); biome = b == d.biomes.end() ? &d.biomes.begin()->second : &b->second;
    std::vector<std::string> rows; for (auto& r : j["tiles"].items()) rows.push_back(r.str());
    grid.fromRows(rows); phys = {}; phys.grid = &grid; doors.clear(); objects.clear(); crumbling.clear(); crumbleT.clear();
    dark = j.boolean("dark", false); heat = j.boolean("heat", false);
    auto rect = [](const Json& a) { return Rect{a[0].num() * TILE, a[1].num() * TILE, a[2].num() * TILE, a[3].num() * TILE}; };
    hasArena = j.has("arena"); arena = hasArena ? rect(j["arena"]) : Rect{0, 0, grid.width(), grid.height()};
    for (auto& e : j["doors"].items()) doors.push_back({e.str("dir", "L")[0], rect(e["rect"]), e.str("to", ""), e.str("gate", ""), e.integer("toDoor", 0)});
    for (auto& g : j["grapples"].items()) phys.grapples.push_back({g[0].num() * TILE, g[1].num() * TILE});
    for (auto& p : j["platforms"].items()) {
        MovingPlatform mp; float w = p.num("w", 3) * TILE;
        mp.a = {p.num("ax", 0) * TILE, p.num("ay", 0) * TILE}; mp.b = {p.num("bx", 0) * TILE, p.num("by", 0) * TILE};
        mp.r = {mp.a.x, mp.a.y, w, 14}; mp.speed = p.num("speed", 70); mp.phase = p.num("phase", 0) * 2; phys.platforms.push_back(mp);
    }
    for (auto& e : j["objects"].items()) {
        RoomObject o; o.type = e.str("type", ""); o.arg = e.str("arg", ""); o.uid = e.str("uid", ""); o.flag = e.str("flag", ""); o.need = e.str("need", "");
        o.pos = {e.num("x", 0) * TILE, e.num("y", 0) * TILE}; o.r = {o.pos.x, o.pos.y, e.num("w", 1) * TILE, e.num("h", 1) * TILE};
        o.floor = e.num("floor", 0) * TILE; o.phase = e.num("phase", 0); o.prevY = o.r.y; objects.push_back(o);
    }
}
void Room::setGate(RoomObject& g, bool closed) {
    g.on = closed;
    for (int y = (int)(g.r.y / TILE); y < (int)(g.r.bottom() / TILE + 0.5f); y++) for (int x = (int)(g.r.x / TILE); x < (int)(g.r.right() / TILE + 0.5f); x++) grid.set(x, y, closed ? Tile::Solid : Tile::Empty);
}
Vec2 Room::arrival(int i, int& facing) const {
    if (i < 0 || i >= (int)doors.size()) i = 0;
    const Door& d = doors[i]; float cx = d.r.x + d.r.w / 2;
    if (d.dir == 'L') { facing = 1; return {2.4f * TILE, d.r.bottom()}; }
    if (d.dir == 'R') { facing = -1; return {width() - 2.4f * TILE, d.r.bottom()}; }
    return d.dir == 'D' ? Vec2{cx, d.r.y} : Vec2{cx, 70};
}
void Room::step(float dt) {
    for (auto& p : phys.platforms) {
        float len = std::max(1.f, dist(p.a, p.b)); p.phase += dt * p.speed / len; if (p.phase > 2) p.phase -= 2;
        float k = smooth(p.phase < 1 ? p.phase : 2 - p.phase); Vec2 at = lerp(p.a, p.b, k);
        p.vel = (at - Vec2{p.r.x, p.r.y}) * (1 / dt); p.r.x = at.x; p.r.y = at.y;
        if (p.vel.len() > 900) p.vel = {};
    }
    // Crumbling tiles fall shortly after being touched and return a few seconds later.
    for (size_t i = 0; i < crumbling.size();) {
        crumbleT[i] -= dt; auto [x, y] = crumbling[i];
        if (crumbleT[i] <= 0 && grid.at(x, y) == Tile::Crumble) { grid.set(x, y, Tile::Empty); crumbleT[i] = 3.2f; }
        else if (crumbleT[i] <= 0) { grid.set(x, y, Tile::Crumble); crumbling.erase(crumbling.begin() + i); crumbleT.erase(crumbleT.begin() + i); continue; }
        i++;
    }
}
