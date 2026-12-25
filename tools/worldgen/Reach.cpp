#include "Reach.h"
#include <deque>
#include <unordered_set>

namespace {
struct Macro {
    int dir = 0;              // held horizontal direction
    bool sprint = false;
    float hold = 0;           // jump hold time (0 = no jump)
    float turnAt = 9;         // reverse direction at this time
    float secondAt = 9;       // time of the second action
    char second = 0;          // 'j' double jump, 'd' dash, 'g' glide, 'r' grapple, 's' slam
    float thirdAt = 9; char third = 0;
    char mode = 0;            // 'w' wall climb, 'c' climb, 's' swim, 'q' charged dash, 'x' drop through
    float dy = 0;
    float jumpAt = 0;
};

std::vector<Macro> macrosFor(uint32_t ab) {
    std::vector<Macro> m;
    for (int d : {-1, 1}) {
        m.push_back({d});
        for (bool sp : {false, true}) {
            m.push_back({d, sp, 0.09f}); m.push_back({d, sp, 0.6f});
            if (sp) { Macro k{d, sp, 0.6f}; k.jumpAt = 0.12f; m.push_back(k); }
            if (ab & AB_DoubleJump) { Macro k{d, sp, 0.6f}; k.secondAt = 0.42f; k.second = 'j'; m.push_back(k); k.secondAt = 0.7f; m.push_back(k); }
            if (ab & AB_AirDash) { Macro k{d, sp, 0.6f}; k.secondAt = 0.4f; k.second = 'd'; m.push_back(k); }
            if ((ab & AB_AirDash) && (ab & AB_DoubleJump)) { Macro k{d, sp, 0.6f}; k.secondAt = 0.42f; k.second = 'j'; k.thirdAt = 0.8f; k.third = 'd'; m.push_back(k); }
        }
        { Macro k{d, false, 0.6f}; k.turnAt = 0.3f; m.push_back(k); k.turnAt = 0.15f; m.push_back(k); }
        if (ab & AB_DoubleJump) { Macro k{d, false, 0.6f}; k.turnAt = 0.4f; k.secondAt = 0.42f; k.second = 'j'; m.push_back(k); }
        if (ab & AB_Dash) { Macro k{d}; k.secondAt = 0.01f; k.second = 'd'; m.push_back(k); }
        if (ab & AB_WallCling) { Macro k{d, false, 0.5f}; k.mode = 'w'; m.push_back(k); }
        if (ab & AB_Glide) { Macro k{d, true, 0.6f}; k.secondAt = 0.42f; k.second = 'g'; m.push_back(k); }
        if (ab & AB_Grapple) { Macro k{d, true, 0.3f}; k.secondAt = 0.25f; k.second = 'r'; m.push_back(k); k.thirdAt = 0.75f; k.third = 'r'; m.push_back(k); }
        if (ab & AB_ChargeDash) { Macro k{d}; k.mode = 'q'; m.push_back(k); }
        m.push_back({d, false, 0}); m.back().turnAt = 0.35f;
    }
    { Macro k{0, false, 0.6f}; m.push_back(k); }
    { Macro k; k.mode = 'x'; m.push_back(k); }
    if (ab & AB_DoubleJump) { Macro k{0, false, 0.6f}; k.secondAt = 0.42f; k.second = 'j'; m.push_back(k); }
    if (ab & AB_Slam) { Macro k{0, false, 0.2f}; k.secondAt = 0.25f; k.second = 's'; m.push_back(k); }
    if (ab & AB_Glide) { Macro k{0, false, 0.6f}; k.secondAt = 0.42f; k.second = 'g'; m.push_back(k); }
    if (ab & AB_Climb) for (float y : {-1.0f, 1.0f}) for (int d : {-1, 0, 1}) { Macro k{d}; k.mode = 'c'; k.dy = y; m.push_back(k); }
    return m;
}
std::vector<Macro> swimMacros(uint32_t ab) {
    std::vector<Macro> m;
    for (int d : {-1, 0, 1}) for (float y : {-1.0f, 0.0f, 1.0f}) {
        if (!d && y == 0) continue;
        if (!(ab & AB_Tide) && y > 0) continue;
        Macro k{d}; k.mode = 's'; k.dy = y; m.push_back(k);
    }
    for (int d : {-1, 0, 1}) { Macro k{d}; k.mode = 'l'; k.dy = -1; m.push_back(k); }   // rise, then leap out at the surface
    return m;
}
}

ReachResult explore(const TileGrid& src, const std::vector<Vec2>& grapples, const std::vector<MovingPlatform>& plats,
                    const std::vector<Vec2>& starts, const std::vector<Rect>& targets, uint32_t ab, const MotorParams& prm,
                    std::vector<char>* visited) {
    constexpr float DT = 1.0f / 120.0f;
    TileGrid grid = src;
    // Weapon-breakable walls never gate anything; crumbling floors always respawn.
    for (int y = 0; y < grid.h; y++) for (int x = 0; x < grid.w; x++) if (grid.at(x, y) == Tile::Break) grid.set(x, y, Tile::Empty);
    MotorWorld world; world.grid = &grid; world.grapples = grapples;
    for (auto& p : plats) for (float t : {0.0f, 0.5f, 1.0f}) {      // lifts are periodic: wait at any point of the path
        MovingPlatform q = p; q.vel = {}; Vec2 at = lerp(p.a, p.b, t); q.r.x = at.x; q.r.y = at.y; world.platforms.push_back(q);
    }
    ReachResult res; res.targets.assign(targets.size(), 0);
    if (visited) visited->assign((size_t)grid.w * grid.h, 0);
    size_t remaining = targets.size();
    struct Node { Vec2 p; bool swim; };
    std::deque<Node> open;
    std::unordered_set<int64_t> seen;
    bool repeat = true;
    auto macros = macrosFor(ab); auto swims = swimMacros(ab);

    auto touch = [&](const Motor& m) {
        for (size_t i = 0; i < targets.size(); i++) if (!res.targets[i] && targets[i].overlaps(m.box())) { res.targets[i] = 1; remaining--; }
    };
    auto add = [&](const Motor& m, bool swim) {
        int tx = (int)std::floor(m.pos.x / TILE), ty = (int)std::floor((m.pos.y - 1) / TILE);
        if (!grid.inside(tx, ty)) return;
        if (swim) { tx &= ~1; ty &= ~1; }
        int64_t key = (int64_t)ty * grid.w + tx + (swim ? 1000000000ll : 0);
        if (!seen.insert(key).second) return;
        if (visited) (*visited)[(size_t)std::min(ty, grid.h - 1) * grid.w + tx] = 1;
        open.push_back({m.pos, swim});
    };

    // Breaking terrain can open earlier dead ends, so the search repeats until nothing changes.
    while (repeat && remaining) {
        repeat = false; seen.clear(); open.clear();
        for (auto& s : starts) { Motor m; m.teleport(s); add(m, false); touch(m); }
        while (!open.empty() && remaining) {
            Node nd = open.front(); open.pop_front(); res.nodes++;
            const auto& list = nd.swim ? swims : macros;
            size_t extra = nd.swim ? macros.size() : 0;
            for (size_t mi = 0; mi < list.size() + extra && remaining; mi++) {
                const Macro& k = mi < list.size() ? list[mi] : macros[mi - list.size()];
                Motor m; m.teleport(nd.p);
                if (!nd.swim) { m.grounded = true; MotorInput z; m.step(z, world, prm, ab, DT); }
                float t = 0; bool did2 = false, did3 = false, jumped = false; int dir = k.dir, air = 0;
                float lastWall = -1; bool gliding = false; float glideFrom = 0;
                float limit = k.mode == 'w' ? 5.0f : (k.second == 'g' ? 5.0f : (k.mode == 'c' ? 4.0f : 2.6f));
                if (k.mode == 's') limit = 0.45f;
                for (; t < limit; t += DT) {
                    MotorInput in; in.x = (float)(t >= k.turnAt ? -dir : dir); in.y = k.dy; in.sprint = k.sprint;
                    if (k.hold > 0 && t >= k.jumpAt) { if (!jumped) { in.jumpPressed = true; jumped = true; } in.jumpHeld = t < k.jumpAt + k.hold; }
                    auto act = [&](char a) {
                        if (a == 'j') { in.jumpPressed = in.jumpHeld = true; }
                        if (a == 'd') in.dashPressed = true;
                        if (a == 'g') { in.jumpPressed = true; gliding = true; glideFrom = t; }
                        if (a == 'r') in.grapplePressed = true;
                        if (a == 's') in.slamPressed = true;
                    };
                    if (!did2 && t >= k.secondAt) { did2 = true; act(k.second); }
                    if (did2 && k.second == 'j' && t < k.secondAt + 0.4f) in.jumpHeld = true;
                    if (!did3 && t >= k.thirdAt) { did3 = true; act(k.third); }
                    if (gliding) in.jumpHeld = true;
                    if (k.mode == 'w') {                       // repeated wall jumps up a surface
                        if (m.state == MState::WallSlide && t - lastWall > 0.12f) { in.jumpPressed = true; lastWall = t; dir = m.wallDir; }
                        in.jumpHeld = t - lastWall < 0.4f || t < 0.5f;
                        if (lastWall >= 0) in.x = (float)dir;
                    }
                    if (k.mode == 'q') { in.x = t < 0.02f ? (float)dir : 0; in.dashPressed = t < DT * 0.5f; in.dashHeld = t < 0.95f; }
                    if (k.mode == 'l') { if (!jumped && t > 0.08f && m.state == MState::Swim && grid.atPoint({m.pos.x, m.pos.y - Motor::H}) != Tile::Water) { jumped = true; in.jumpPressed = true; glideFrom = t; } in.jumpHeld = jumped; if (jumped) in.y = 0; }
                    if (k.mode == 'x') { in.y = 1; in.jumpPressed = in.jumpHeld = t < DT * 0.5f; }
                    m.step(in, world, prm, ab, DT);
                    if (m.events & ME_Broke) repeat = true;
                    touch(m);
                    if (grid.rectHazard(m.box().inflated(-3))) break;
                    if (m.pos.x < 2 || m.pos.x > grid.width() - 2 || m.pos.y < 2 || m.pos.y - 20 > grid.height()) break;
                    if (m.state == MState::Swim) { if (k.mode == 'l' && (!jumped || t - glideFrom < 0.15f)) continue; if (k.mode != 's' || t > 0.4f) { add(m, true); if (k.mode != 's' && t > 0.15f) break; } continue; }
                    if (m.grounded) {
                        if (air > 2) { add(m, false); if (k.mode != 'w') break; if (t > 0.6f) break; }
                        // Plain runs drop a node on every tile walked.
                        if (k.hold == 0 && k.mode == 0) { add(m, false); if (t > 0.6f) break; }
                        if (k.mode == 'q' && t > 1.1f) { add(m, false); break; }
                        if (k.mode == 'c' && t > 0.3f) { add(m, false); break; }
                        air = 0;
                    } else air++;
                }
            }
        }
    }
    return res;
}
