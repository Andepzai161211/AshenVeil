// Movement brains. Each moves an idle creature between attacks; all of them are plain functions keyed by name.
#include "game/World.h"
#include <unordered_map>

namespace {
bool wallAhead(const World& w, const Actor& a, int d) { return w.room.grid.rectSolid({a.pos.x + d * (a.hw + 6) - 2, a.pos.y - a.h * 0.8f, 4, a.h * 0.6f}); }
bool edgeAhead(const World& w, const Actor& a, int d) { return w.room.grid.floorBelow({a.pos.x + d * (a.hw + 8), a.pos.y - 14}, 60) - a.pos.y > 38 || TileGrid::isHazard(w.room.grid.atPoint({a.pos.x + d * (a.hw + 14), a.pos.y - 8})); }
void walk(World& w, Actor& a, float dir, float speed, float dt, bool careful = true) {
    if (dir != 0 && (wallAhead(w, a, (int)dir) || (careful && a.grounded && edgeAhead(w, a, (int)dir)))) dir = 0;
    if (a.grounded || a.fly) a.vel.x = approach(a.vel.x, dir * speed * (a.rally > 0 ? 1.35f : 1), 1100 * dt);
}
void steer(Actor& a, Vec2 goal, float speed, float dt, float ease = 3.2f) { Vec2 d = goal - a.pos; float l = d.len(); Vec2 want = l > 6 ? d * (std::min(1.f, l / 90) * speed / l) : Vec2{}; a.vel += (want - a.vel) * damp(ease, dt); }
Rect space(World& w, const Actor& a) { return (a.boss || a.mini) && w.room.hasArena ? w.room.arena : Rect{0, 0, w.room.width(), w.room.height()}; }

void patrol(World& w, Actor& a, float dt) {
    if (a.awake && std::fabs(w.player.m.pos.y - a.pos.y) < 90 && a.boss) { a.toward(w.player.m.pos); a.dir = a.face; }
    if (a.grounded && (wallAhead(w, a, a.dir) || edgeAhead(w, a, a.dir)) && a.dirT <= 0) { a.dir = -a.dir; a.dirT = 0.35f; }
    a.dirT -= dt; a.face = a.dir; walk(w, a, (float)a.dir, a.speed, dt, false);
}
void stalk(World& w, Actor& a, float dt) {
    if (!a.awake) { a.dirT -= dt; if (a.dirT <= 0) { a.dirT = w.rng.range(1.f, 3.f); a.dir = w.rng.irange(-1, 1); if (std::fabs(a.pos.x - a.home.x) > 160) a.dir = a.home.x > a.pos.x ? 1 : -1; } if (a.dir) a.face = a.dir; walk(w, a, (float)a.dir, a.speed * 0.45f, dt); return; }
    Vec2 d = w.player.m.pos - a.pos; a.toward(w.player.m.pos); float keep = a.boss || a.mini ? a.hw + 70 : a.hw + 34;
    walk(w, a, std::fabs(d.x) > keep ? signf(d.x) : 0, a.speed, dt, !(a.boss || a.mini));
    // Agile creatures hop up to ledges and over low walls.
    if (a.grounded && a.speed > 120 && std::fabs(d.x) > keep && (wallAhead(w, a, a.face) || (d.y < -90 && std::fabs(d.x) < 200)) && a.moveT <= 0) { a.vel.y = -720; a.vel.x = a.face * a.speed; a.moveT = 1.1f; }
}
void hop(World& w, Actor& a, float dt) {
    if (a.grounded) { a.want.squash = 0.12f; a.vel.x = approach(a.vel.x, 0, 2200 * dt); a.dirT -= dt * (a.awake ? 1.7f : 1); if (a.dirT <= 0) { a.dirT = w.rng.range(0.7f, 1.3f); if (a.awake) a.toward(w.player.m.pos); else if (wallAhead(w, a, a.face) || std::fabs(a.pos.x - a.home.x) > 180) a.face = a.home.x > a.pos.x ? 1 : -1; a.vel = {a.face * a.speed, a.boss || a.mini ? -640.f : -480.f}; w.sound("jump", a.pos, 0.2f, 0.7f); } }
    else { a.want.squash = -0.18f; if (a.contact.wallL || a.contact.wallR) a.face = -a.face; }
}
void swarm(World& w, Actor& a, float dt) {
    Vec2 g = a.awake ? w.player.center() + Vec2{std::sin(a.animT * 1.3f) * 90, -50 + std::cos(a.animT * 1.9f) * 46} : a.home + Vec2{std::sin(a.animT * 0.8f) * 70, std::sin(a.animT * 1.3f) * 30};
    steer(a, g, a.speed, dt, 2.2f); if (a.awake) a.toward(w.player.m.pos); else if (std::fabs(a.vel.x) > 15) a.face = a.vel.x > 0 ? 1 : -1;
}
void hover(World& w, Actor& a, float dt) {
    if (!a.awake) { swarm(w, a, dt); return; }
    a.dirT -= dt; if (a.dirT <= 0) { a.dirT = w.rng.range(1.2f, 2.4f); a.dir = w.rng.chance(0.5f) ? 1 : -1; }
    Rect s = space(w, a); float side = a.boss || a.mini ? 250.f : 190.f; Vec2 p = w.player.m.pos, g{p.x + a.dir * side, p.y - (a.boss ? 190.f : 130.f) + std::sin(a.animT * 1.4f) * 26};
    g.x = clampf(g.x, s.x + a.hw + 30, s.right() - a.hw - 30); g.y = clampf(g.y, s.y + a.h + 40, s.bottom() - 70); steer(a, g, a.speed * 1.35f, dt); a.toward(p);
}
void keep(World& w, Actor& a, float dt) {
    if (!a.awake) { stalk(w, a, dt); return; }
    float dx = w.player.m.pos.x - a.pos.x, l = std::fabs(dx); a.toward(w.player.m.pos); float dir = l < 200 ? -signf(dx) : l > 360 ? signf(dx) : 0; walk(w, a, dir, a.speed, dt);
}
void ghost(World& w, Actor& a, float dt) {
    if (!a.awake) { swarm(w, a, dt); return; }
    Vec2 p = w.player.m.pos + Vec2{std::sin(a.animT * 0.9f + a.phaseSeed) * 130, -30 + std::sin(a.animT * 1.6f) * 24}; steer(a, p, a.speed, dt, 1.8f); a.toward(w.player.m.pos);
    a.alpha = 0.72f + 0.28f * std::sin(a.animT * 2);
}
void ambush(World& w, Actor& a, float dt) {
    (void)dt; float l = dist(w.player.center(), a.center()); if (l < a.sight * 0.9f && !a.guarding) a.dirT = 2.5f; a.dirT -= dt; a.want.crouch = a.dirT > 0 ? 0 : 1; a.want.squash = a.dirT > 0 ? 0 : 0.5f; a.toward(w.player.m.pos);
}
void root(World& w, Actor& a, float) { if (a.awake) a.toward(w.player.m.pos); }
void drop(World& w, Actor& a, float dt) {
    if (!a.ceiling) { stalk(w, a, dt); return; }
    // Clings overhead until the player walks beneath, then falls and hunts on foot.
    if (std::fabs(w.player.m.pos.x - a.pos.x) < 90 && w.player.m.pos.y > a.pos.y && w.room.grid.lineOfSight(a.center(), w.player.center())) { a.dirT += dt; a.want.squash = 0.2f; if (a.dirT > 0.32f) { a.ceiling = false; a.vel.y = 260; a.awake = true; a.seenT = 6; w.sound("telegraph", a.pos, 0.3f, 1.3f); } }
}
void pendulum(World& w, Actor& a, float dt) {
    Rect s = space(w, a); a.swing += dt * a.speed / 100; float ang = std::sin(a.swing) * 0.95f, len = s.h * 0.62f; Vec2 pivot{s.center().x, s.y + 6}, g = pivot + Vec2{std::sin(ang) * std::min(len * 1.5f, s.w * 0.42f), std::cos(ang) * len + a.h * 0.3f};
    if (!a.boss && !a.mini) { float up = std::min(230.f, w.room.grid.raycast(a.home - Vec2{0, a.h}, {0, -1}, 400) + a.h); pivot = a.home - Vec2{0, up}; ang = std::sin(a.swing * 1.6f) * 0.8f; g = pivot + Vec2{std::sin(ang), std::cos(ang)} * up; }
    a.vel = (g - a.pos) * 4.5f; float l = a.vel.len(); if (l > 760) a.vel *= 760 / l; a.want.lean = -ang * 0.5f; a.toward(w.player.m.pos);
}
void serpent(World& w, Actor& a, float dt) {
    Rect s = space(w, a); a.swing += dt; Vec2 c = a.awake ? lerp(w.player.m.pos, {s.center().x, s.center().y}, 0.35f) : a.home, g = c + Vec2{std::cos(a.swing * 1.25f) * 330, -120 + std::sin(a.swing * 2.5f) * 120};
    g.x = clampf(g.x, s.x + 60, s.right() - 60); g.y = clampf(g.y, s.y + a.h + 20, s.bottom() - 40); steer(a, g, a.speed * 1.2f, dt, 3); if (std::fabs(a.vel.x) > 30) a.face = a.vel.x > 0 ? 1 : -1; a.want.lean = clampf(a.vel.y / 500, -0.8f, 0.8f);
}
void mirror(World& w, Actor& a, float dt) {
    // Fights the way the player does: closes in, jumps, spaces itself out.
    Vec2 d = w.player.m.pos - a.pos; a.toward(w.player.m.pos); float l = std::fabs(d.x), dir = l > 150 ? signf(d.x) : l < 80 ? -signf(d.x) : 0; if (a.grounded) a.vel.x = approach(a.vel.x, dir * a.speed, 3000 * dt); a.moveT -= dt;
    if (a.grounded && a.moveT <= 0 && (d.y < -80 || w.player.mv || w.rng.chance(dt * 0.6f))) { a.vel.y = -820; a.vel.x = (w.rng.chance(0.7f) ? signf(d.x) : -signf(d.x)) * a.speed; a.moveT = 0.9f; w.sound("jump", a.pos, 0.4f); }
}
void teleport(World& w, Actor& a, float dt) {
    a.toward(w.player.m.pos); a.dirT -= dt; Rect s = space(w, a);
    if (a.dirT <= 0) { a.dirT = w.rng.range(2.2f, 3.4f); if (dist(a.center(), w.player.center()) < 170 || w.rng.chance(0.4f)) { w.fx.burst(a.center(), 16, 240, a.rig.glow, Fx::Disc, 0.4f, 9); float side = w.rng.sign(); float x = clampf(w.player.m.pos.x + side * w.rng.range(230, 340), s.x + a.hw + 20, s.right() - a.hw - 20); a.pos = a.prev = {x, a.fly ? clampf(w.player.m.pos.y - w.rng.range(40, 200), s.y + a.h + 20, s.bottom() - 30) : w.floorAt(x, w.player.m.pos.y - 80)}; a.vel = {}; w.fx.burst(a.center(), 16, 240, a.rig.glow, Fx::Disc, 0.4f, 9); w.sound("blink", a.center(), 0.4f); } a.goal = a.pos; }
    if (a.fly) { float fl = s.bottom(); Vec2 g{w.player.m.pos.x - a.face * 260.f, std::min(w.player.m.pos.y - 60, fl - 60)}; steer(a, {clampf(g.x, s.x + a.hw + 20, s.right() - a.hw - 20), g.y + std::sin(a.animT * 1.5f) * 24}, a.speed * 0.7f, dt, 1.6f); }
    else walk(w, a, std::fabs(w.player.m.pos.x - a.pos.x) > 210 ? (float)a.face : 0, a.speed * 0.8f, dt, false);
}
}

void Actor::locomote(World& w, float dt) {
    static const std::unordered_map<std::string, void (*)(World&, Actor&, float)> brains = {
        {"patrol", patrol}, {"stalk", stalk}, {"hop", hop}, {"swarm", swarm}, {"hover", hover}, {"keep", keep}, {"ghost", ghost}, {"ambush", ambush}, {"root", root}, {"rootceil", root},
        {"drop", drop}, {"pendulum", pendulum}, {"serpent", serpent}, {"mirror", mirror}, {"teleport", teleport}, {"burrower", stalk}};
    if (w.dev.noAI) { vel.x = 0; if (fly) vel.y = 0; return; }
    auto it = brains.find(move); (it == brains.end() ? patrol : it->second)(w, *this, dt);
}
