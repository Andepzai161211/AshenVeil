// Action library, part 2: projectiles, telegraphed zones, summons and arena-wide effects.
#include "combat/ActionKit.h"

namespace act {
static Proj& fire(Ctx& c, Vec2 from, Vec2 v, float r = 10, float life = 5) { Proj& p = c.w.combat.shoot(from, v, c.j.str("kind", "spark"), r, life); p.owner = c.a.uid; return p; }
static Vec2 muzzle(const Actor& a) { return a.center() + Vec2{a.face * a.hw * 0.5f, -a.h * 0.12f}; }
static void still(Ctx& c) { if (c.a.fly) c.a.vel *= std::exp(-5 * c.dt); else c.a.vel.x = approach(c.a.vel.x, 0, 2400 * c.dt); }
static void cast(Actor& a) { a.want.arm = -0.3f; a.want.arm2 = -0.2f; a.want.lean = 0.2f; a.want.open = 0.4f; }
static float ceilingAt(World& w, const Actor& a, float x, float y) { return (a.boss || a.mini) && w.room.hasArena ? w.room.arena.y + 14 : y - w.room.grid.raycast({x, y}, {0, -1}, 420) + 10; }

static bool shoot(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); int burst = j.integer("burst", 1), n = j.integer("n", 1); if (a.t < a.nt) return false;
    float aim = (w.player.center() - muzzle(a)).angle(), spread = j.num("spread", 0) * DEG;
    for (int i = 0; i < n; i++) { float t = n > 1 ? (float)i / (n - 1) - 0.5f : 0; fire(c, muzzle(a), fromAngle(aim + t * spread, j.num("speed", 340)), a.boss ? 11.f : 9.f, 5); }
    w.sound("shoot", a.center(), 0.45f, w.rng.range(0.85f, 1.05f)); w.fx.ring(muzzle(a), 4, 34, 0.18f, a.rig.glow, 5); a.n++; a.nt = a.t + j.num("gap", 0.22f); return a.n >= burst;
}
static bool ring(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); if (a.t < a.nt) return false; int n = j.integer("n", 10); bool up = j.boolean("up", false);
    for (int i = 0; i < n; i++) { float ang = up ? -PI + PI * (i + 0.5f) / n : (i + a.n * 0.5f) * TAU / n + a.aim; fire(c, a.center(), fromAngle(ang, j.num("speed", 240)), 10, 5); }
    w.sound("shoot", a.center(), 0.5f, 0.75f); w.fx.ring(a.center(), 10, 120, 0.35f, a.rig.glow, 10); a.n++; a.nt = a.t + 0.5f; return a.n >= j.integer("n2", 1);
}
static bool spiral(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); a.want.spin = a.rig.plan == "construct" ? a.t * 5 : 0; int arms = j.integer("arms", 2); if (a.t >= a.nt) { a.nt = a.t + 1 / j.num("rate", 12); for (int i = 0; i < arms; i++) fire(c, a.center(), fromAngle(a.aim + a.n * 0.21f + i * TAU / arms, j.num("speed", 230)), 9, 5); if (a.n % 3 == 0) w.sound("shoot", a.center(), 0.22f, 1.2f); a.n++; } return a.t > j.num("dur", 1.5f);
}
static bool rain(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); a.want.arm = -1.7f; a.want.arm2 = -1.7f; if (a.t < a.nt) return false; Rect s = arena(w, a); bool local = j.boolean("local", false); int n = j.integer("n", 6);
    float x = local ? a.pos.x + w.rng.range(-70, 70) : a.n % 3 == 0 ? w.player.m.pos.x + w.player.m.vel.x * 0.35f : w.player.m.pos.x + w.rng.range(-420, 420); x = clampf(x, s.x + 20, s.right() - 20); float y = local ? a.pos.y - a.h * 0.4f : ceilingAt(w, a, x, w.player.m.pos.y - 40);
    Proj& p = fire(c, {x, y}, {0, 80}, a.boss ? 14.f : 11.f, 5); p.delay = local ? 0.12f : 0.42f; p.grav = 950; if (j.str("kind", "") == "magma" || j.str("kind", "") == "fire") p.pool = &styleOf("fire"); if (j.str("kind", "") == "anvil") { p.r = 20; p.dmg = heavyDamage(a); }
    if (!local) { float fl = w.floorAt(x, y + 30); Zone& z = w.combat.zone(Zone::Box, j.str("kind", "stone"), 0.7f, 0.001f); z.box = {x - 20, fl - 8, 40, 8}; z.sounded = true; z.dmg = 0; }
    a.n++; a.nt = a.t + (a.boss ? 0.11f : 0.17f); return a.n >= n;
}
static bool lob(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); int n = j.integer("n", 1); if (a.t < a.nt) return false; float T = 0.95f, dx = w.player.m.pos.x - a.pos.x + (n > 1 ? (a.n - (n - 1) / 2.f) * 130.f : 0) + w.rng.range(-20, 20), dy = w.player.m.pos.y - a.center().y;
    Proj& p = fire(c, muzzle(a), {clampf(dx / T, -620, 620), (dy - 0.5f * 1150 * T * T) / T}, 13, 4); p.grav = 1150; std::string k = j.str("kind", "mud"); if (k == "magma") p.pool = &styleOf("fire"); if (k == "spark" || k == "stone") p.blast = 62; w.sound("shoot", a.center(), 0.4f, 0.7f); a.n++; a.nt = a.t + 0.07f; return a.n >= n;
}
static bool homing(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); if (a.t < a.nt) return false; int n = j.integer("n", 1); float ang = -PI / 2 + (n > 1 ? ((float)a.n / (n - 1) - 0.5f) * 2.2f : -a.face * 0.5f); Proj& p = fire(c, a.center(), fromAngle(ang, j.num("speed", 190)), 11, 4.6f); p.home = a.boss ? 2.1f : 1.7f; p.accel = 26; w.sound("summon", a.center(), 0.25f, 1.5f); a.n++; a.nt = a.t + 0.13f; return a.n >= n;
}
static bool beam(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); float dur = j.num("dur", 0.4f), sweep = j.num("sweep", 0) * DEG, warn = a.boss ? 0.5f : 0.42f; a.want.arm = -0.1f; a.want.lean = -0.15f;
    if (a.n == 0) { a.n = 1; a.toward(w.player.m.pos); float aim = (w.player.center() - a.center()).angle(), dir = w.rng.sign(); Zone& z = w.combat.zone(Zone::Beam, j.str("kind", a.def->str("biome", "") == "machine" ? "spark" : "prism"), warn, dur); z.a = a.center(); float len = a.boss ? 1500.f : std::max(80.f, w.room.grid.raycast(z.a, fromAngle(aim), 900)); z.b = z.a + fromAngle(aim - dir * sweep / 2, len); z.spin = dir * sweep / dur; z.r = a.boss ? 20.f : 11.f; z.owner = a.uid; z.follow = true; z.dmg = heavyDamage(a); w.sound("charge", a.center(), 0.4f, 1.2f); }
    return a.t > warn + dur + 0.1f;
}
static bool lines(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); int n = j.integer("n", 4); if (a.t < a.nt) return a.t > 0.09f * n + 0.7f && a.n >= n; if (a.n >= n) return a.t > 0.09f * n + 0.7f; Vec2 p = w.player.center() + (a.n ? Vec2{w.rng.range(-260, 260), w.rng.range(-110, 60)} : Vec2{}); float ang = w.rng.range(0, PI); Zone& z = w.combat.zone(Zone::Beam, j.str("kind", "gold"), 0.72f, 0.2f); z.a = p - fromAngle(ang, 1100); z.b = p + fromAngle(ang, 1100); z.r = 15; a.n++; a.nt = a.t + 0.09f; return false;
}
static bool spikes(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); a.want.arm = 0.9f; a.want.arm2 = 1; a.want.crouch = 1; a.want.lean = 0.4f; if (a.n == 0) { a.n = 1; w.shake(0.25f); w.sound("slamland", a.pos, 0.6f); int n = j.integer("n", 8); bool both = j.boolean("both", false); if (both) n = n * 2 / 3; Rect s = arena(w, a); for (int side : {a.face, -a.face}) { if (side != a.face && !both) break; for (int i = 0; i < n; i++) { float x = a.pos.x + side * (a.hw + 34.f + i * 50); if (x < s.x + 10 || x > s.right() - 10) break; float fl = ground(w, a, x); if (std::fabs(fl - a.pos.y) > 90 && !a.fly) break; Zone& z = w.combat.zone(Zone::Rise, j.str("kind", "stone"), 0.34f, 0.3f); z.wait = i * 0.06f; z.box = {x - 24, fl - 84, 48, 84}; if (i % 3) z.sounded = true; } } } return a.t > 0.5f;
}
static bool pillars(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); int n = j.integer("n", 4); if (a.n < n && a.t >= a.nt) { float x = w.player.m.pos.x + w.player.m.vel.x * 0.12f; Rect s = arena(w, a); x = clampf(x, s.x + 30, s.right() - 30); float fl = ground(w, a, x); Zone& z = w.combat.zone(Zone::Rise, j.str("kind", "root"), 0.46f, 0.3f); z.box = {x - 36, fl - 190, 72, 190}; a.n++; a.nt = a.t + j.num("gap", 0.4f); } return a.n >= n && a.t > a.nt;
}
static bool grid(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); if (a.n == 0) { a.n = 1; Rect s = arena(w, a); int n = j.integer("n", 8) * 2; float cw = s.w / n; for (int i = 0; i < n; i++) { float x = s.x + (i + 0.5f) * cw, fl = ground(w, a, x); Zone& z = w.combat.zone(Zone::Rise, j.str("kind", "root"), 0.62f, 0.32f); z.wait = i % 2 ? 0.95f : 0; z.box = {x - cw / 2 + 3, fl - 200, cw - 6, 200}; if (i > 1) z.sounded = true; } } return a.t > 1.7f;
}
static bool quake(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); a.want.arm = 1.2f; a.want.arm2 = 1.2f; a.want.crouch = 1.1f; a.want.lean = 0.35f; int n = j.integer("n", 1); float gap = j.num("gap", 0.6f);
    if (a.n == 0) { a.n = 1; Rect s = arena(w, a); float R = j.num("radius", 240), x0 = std::max(s.x, a.pos.x - R), x1 = std::min(s.right(), a.pos.x + R), fl = ground(w, a, a.pos.x); for (int i = 0; i < n; i++) { Zone& z = w.combat.zone(Zone::Box, "sound", 0.42f, 0.1f); z.wait = i * gap; z.box = {x0, fl - 16, x1 - x0, 16}; z.dmg = heavyDamage(a); } }
    if (a.nt == 0 && a.t > 0.42f) a.nt = 0.42f; if (a.nt > 0 && a.t >= a.nt && a.n <= n) { a.n++; a.nt += gap; w.shake(0.45f); w.sound("quake", a.pos, 0.8f); w.fx.ring({a.pos.x, a.pos.y}, 20, std::min(700.f, j.num("radius", 240)), 0.45f, a.rig.glow, 14); } return a.t > 0.55f + (n - 1) * gap;
}
static bool crush(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); a.want.arm = -2.2f; int n = j.integer("n", 3); if (a.n < n && a.t >= a.nt) { Rect s = arena(w, a); float x = clampf(w.player.m.pos.x + (a.n % 2 ? w.player.m.vel.x * 0.3f : 0), s.x + 60, s.right() - 60), fl = ground(w, a, x), top = std::max(s.y, fl - 460); Zone& z = w.combat.zone(Zone::Crush, a.def->str("biome", "") == "machine" ? "gear" : a.def->str("biome", "") == "crystal" ? "crystal" : "hand", 0.62f, 0.2f); z.box = {x - 56, top, 112, fl - top}; z.dmg = heavyDamage(a); a.n++; a.nt = a.t + 0.42f; } return a.n >= n && a.t > a.nt + 0.2f;
}
static bool summon(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); if (a.t < a.nt) return false; std::string id = j.str("id", "wisp"); if (w.countOf(id) + a.n < j.integer("max", 3) + a.n) { Rect s = arena(w, a); float x = clampf(a.pos.x + (a.n % 2 ? 1 : -1) * w.rng.range(90, 230), s.x + 30, s.right() - 30); Vec2 at{x, a.pos.y - 4}; if (a.fly) at.y = std::min(a.pos.y + 40, w.floorAt(x, a.pos.y - 20) - 30); w.spawn(id, at, true); w.fx.ring(at - Vec2{0, 20}, 50, 6, 0.3f, a.rig.glow, 8); w.sound("summon", at, 0.6f); } a.n++; a.nt = a.t + 0.25f; return a.n >= j.integer("n", 1);
}
static bool boomerang(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); a.want.arm = 0.3f; a.want.lean = 0.3f; if (a.t < a.nt) return false; int n = j.integer("n", 1); float aim = (w.player.center() - a.center()).angle() + (n > 1 ? ((float)a.n / (n - 1) - 0.5f) * 0.9f : 0); Proj& p = fire(c, a.center(), fromAngle(aim, j.num("speed", 520) * 1.25f), 17, 4); p.turnAt = 0.62f; p.pierce = true; p.ghost = true; w.sound("swing3", a.center(), 0.5f, 0.7f); a.n++; a.nt = a.t + 0.2f; return a.n >= n && a.t > 0.2f;
}
static bool orbit(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); if (a.n == 0) { a.n = 1; int n = j.integer("n", 6); for (int i = 0; i < n; i++) { Proj& p = fire(c, a.center(), {24, 0}, 12, 6.5f); p.orbitR = std::max(a.hw, a.h * 0.5f) + 48; p.orbitA = i * TAU / n; p.orbitW = 2.3f; p.pierce = true; p.ghost = true; } w.sound("rite", a.center(), 0.4f, 0.8f); } return a.t > 0.3f;
}
static bool bombs(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; int n = j.integer("n", 4); if (a.fly) { a.vel.x = approach(a.vel.x, a.face * 330.f, 1400 * dt); a.vel.y *= 0.95f; } else still(c); if (a.t >= a.nt && a.n < n) { Proj& p = fire(c, a.center() + Vec2{0, a.h * 0.3f}, {w.rng.range(-60, 60) + (a.fly ? 0 : a.face * w.rng.range(120, 420)), a.fly ? 40.f : -380.f}, 13, 1.35f); p.grav = 1000; p.bounces = 3; p.blast = 74; a.n++; a.nt = a.t + 0.17f; w.sound("shoot", a.center(), 0.3f, 0.6f); } return a.n >= n && a.t > a.nt;
}
static bool mines(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); int n = j.integer("n", 5); if (a.t >= a.nt && a.n < n) { Rect s = arena(w, a); Vec2 p{clampf(w.player.m.pos.x + w.rng.range(-330, 330), s.x + 60, s.right() - 60), clampf(w.player.center().y + w.rng.range(-150, 20), s.y + 60, s.bottom() - 40)}; Zone& z = w.combat.zone(Zone::Circle, j.str("kind", "spark"), 1.5f + a.n * 0.12f, 0.16f); z.a = p; z.r = 82; a.n++; a.nt = a.t + 0.09f; w.sound("coin", p, 0.25f, 0.5f); } return a.n >= n && a.t > a.nt;
}
static bool sweep(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); a.want.arm = -0.1f; a.want.arm2 = -0.1f; int n = j.integer("n", 1); if (a.t < a.nt) return false; Rect s = arena(w, a); float dir = w.player.m.pos.x > a.pos.x ? 1.f : -1.f; if (a.n % 2) dir = -dir; float x = dir > 0 ? s.x + 16 : s.right() - 16, fl = s.bottom(), sp = j.num("speed", 440);
    // A wall of shots with one opening: low gaps are dashed under, high gaps are jumped through.
    float gap = w.rng.chance(0.5f) ? w.rng.range(60, 90) : w.rng.range(130, 190); for (float y = fl - 20; y > std::max(s.y + 10, fl - 520); y -= 44) if (std::fabs(fl - y - gap) > 72) { Proj& p = fire(c, {x, y}, {dir * sp, 0}, 13, 5); p.ghost = true; p.delay = 0.5f; p.unbreakable = true; }
    w.sound("wind", a.center(), 0.5f); a.n++; a.nt = a.t + 0.75f; return a.n >= n;
}
static bool cage(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); int n = j.integer("n", 3), rings = n > 4 ? 2 : 1; if (a.t < a.nt) return false; Vec2 p = w.player.center(); int k = 9 + n; float open = w.rng.range(-PI, 0); for (int i = 0; i < k; i++) { float ang = i * TAU / k; if (std::fabs(wrapAngle(ang - open)) < 0.55f) continue; Proj& q = fire(c, p + fromAngle(ang, 205), fromAngle(ang + PI, 250), 11, 1.7f); q.delay = 0.62f; q.ghost = true; q.unbreakable = true; } w.sound("summon", p, 0.5f, 0.8f); a.n++; a.nt = a.t + 0.9f; return a.n >= rings;
}
static bool hook(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); a.want.arm = 0; a.want.lean = 0.3f; if (a.t < a.nt) return false; if (a.n >= j.integer("n", 1)) return true; a.toward(w.player.m.pos); Vec2 d = (w.player.center() - a.center()).norm(); Proj& p = w.combat.shoot(a.center() + d * a.hw, d * j.num("speed", 760), "hand", 18, 1.1f); p.owner = a.uid; p.pull = true; p.ghost = true; p.unbreakable = true; p.turnAt = 0.55f; p.pierce = true; w.sound("grapple", a.center(), 0.7f, 0.7f); a.n++; a.nt = a.t + 0.5f; return false;
}
static bool slowzone(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); if (a.n == 0) { a.n = 1; for (int i = 0; i < j.integer("n", 2); i++) { Zone& z = w.combat.zone(Zone::Slow, "moon", 0.55f, j.num("dur", 3)); z.a = i ? w.player.center() + Vec2{w.rng.range(-320, 320), 0} : w.player.center(); z.r = 125; z.dmg = 0; } w.sound("rite", a.center(), 0.5f, 0.6f); } return a.t > 0.45f;
}
static bool flood(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); if (a.n == 0) { a.n = 1; Rect s = arena(w, a); float dur = j.num("dur", 6); bool perch = false; for (int y = (int)(s.bottom() / TILE) - 6; y < (int)(s.bottom() / TILE) - 2; y++) for (int x = (int)(s.x / TILE); x < (int)(s.right() / TILE); x++) perch |= w.room.grid.at(x, y) == '=';
        // With raised footing the whole floor floods; in an open arena one half at a time does.
        if (perch) { Zone& z = w.combat.zone(Zone::Flood, j.str("kind", "water"), 1.1f, dur); z.box = {s.x, s.bottom() - 74, s.w, 74}; }
        else for (int i = 0; i < 4; i++) { Zone& z = w.combat.zone(Zone::Flood, j.str("kind", "water"), 1.1f, 1.1f); z.wait = i * 1.7f; bool left = (i % 2 == 0) == (w.player.m.pos.x < s.center().x); z.box = {left ? s.x : s.center().x, s.bottom() - 74, s.w / 2, 74}; }
        w.sound("quake", a.center(), 0.6f, 1.3f); w.shake(0.35f); } return a.t > 0.7f;
}
static bool trail(Ctx& c) {
    auto& [w, a, j, dt] = c; float dir = (float)a.face; if ((a.contact.wallL && dir < 0) || (a.contact.wallR && dir > 0)) a.face = -a.face; if (!a.boss && !a.mini && a.grounded && w.floorAt(a.pos.x + a.face * (a.hw + 10), a.pos.y - 14) - a.pos.y > 40) return true; a.vel.x = approach(a.vel.x, a.face * j.num("speed", 380), 3000 * dt); a.want.lean = 0.4f; if (a.t >= a.nt && a.grounded) { a.nt = a.t + 0.09f; Zone& z = w.combat.zone(Zone::Box, j.str("kind", "fire"), 0.25f, 1.9f); z.box = {a.pos.x - a.face * a.hw - 20, a.pos.y - 24, 40, 24}; z.sounded = true; } return a.t > j.num("dur", 1);
}
static bool flame(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; still(c); a.want.head = -0.3f; a.want.lean = 0.3f; if (a.t >= a.nt) { a.nt = a.t + 0.035f; float k = a.t / j.num("dur", 1.2f), base = a.face > 0 ? 0.f : PI, ang = base + a.face * (0.35f - 0.75f * std::sin(k * PI)) + w.rng.range(-0.1f, 0.1f); Proj& p = w.combat.shoot(muzzle(a) + Vec2{0, -a.h * 0.12f}, fromAngle(ang, 620), "fire", 13, 0.72f); p.owner = a.uid; p.pierce = true; if (a.n++ % 5 == 0) w.sound("shoot", a.center(), 0.25f, 0.5f); } return a.t > j.num("dur", 1.2f);
}
static bool clones(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; Rect s = arena(w, a); int n = j.integer("n", 2); a.alpha = 0.45f; still(c); if (a.n < n && a.t >= a.nt) { float side = a.n % 2 ? 1.f : -1.f; float y = std::min(w.player.center().y, s.bottom() - a.h * 0.5f); Proj& p = w.combat.shoot({side < 0 ? s.x + 20 : s.right() - 20, y}, {-side * j.num("speed", 760), 0}, "dream", std::min(36.f, a.h * 0.36f), 2.6f); p.owner = a.uid; p.phantom = true; p.delay = 0.55f; p.ghost = true; p.pierce = true; p.unbreakable = true; w.sound("blink", p.p, 0.4f, 1.2f); a.n++; a.nt = a.t + 0.38f; }
    if (a.n >= n && a.t > a.nt + 0.25f) { a.alpha = 1; Json m = Json::object(); m.set("do", "lunge"); m.set("tel", 0.28); m.set("speed", j.num("speed", 760)); m.set("dur", 0.32); a.chain = m; return true; } return false;
}
static bool wind(Ctx& c) {
    auto& [w, a, j, dt] = c; still(c); cast(a); float dur = j.num("dur", 2); bool pull = j.boolean("pull", false); float dir = signf(w.player.m.pos.x - a.pos.x) * (pull ? -1 : 1); if (dir == 0) dir = 1; w.windT = 0.15f; w.wind = {dir * (w.player.m.grounded ? 235.f : 300.f), 0}; if (a.n++ == 0) w.sound("wind", a.center(), 0.8f);
    if (a.t >= a.nt) { a.nt = a.t + 0.13f; Rect s = arena(w, a); Proj& p = w.combat.shoot({dir > 0 ? s.x + 20 : s.right() - 20, s.bottom() - w.rng.range(20, std::min(360.f, s.h - 40))}, {dir * w.rng.range(360, 520), 0}, j.str("kind", "void"), 9, 5); p.ghost = true; } if (w.rng.chance(dt * 60)) { Particle q; Rect v = w.cam.view(); q.p = {v.x + w.rng.f() * v.w, v.y + w.rng.f() * v.h}; q.v = {dir * 900, 0}; q.max = 0.35f; q.size0 = 5; q.stretch = 0.09f; q.cell = Fx::Streak; q.add = true; q.c0 = {1, 1, 1, 0.35f}; q.c1 = {1, 1, 1, 0}; w.fx.spawn(q); } return a.t > dur;
}
static bool dark(Ctx& c) { auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); if (a.n == 0) { a.n = 1; w.darkness = j.num("dur", 6); w.sound("rite", a.center(), 0.8f, 0.5f); w.fx.ring(a.center(), 500, 20, 0.6f, {0.4f, 0.3f, 0.7f, 1}, 24); } return a.t > 0.5f; }
static bool swapworld(Ctx& c) { auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); if (a.n == 0) { a.n = 1; w.worldSwap = j.num("dur", 8); w.sound("portal", a.center(), 0.9f, 0.8f); w.flash({1, 0.7f, 0.95f, 1}, 0.6f); w.fx.ring(a.center(), 20, 900, 0.9f, {1, 0.7f, 1, 1}, 30); } return a.t > 0.6f; }
static bool freeze(Ctx& c) { auto& [w, a, j, dt] = c; (void)dt; still(c); cast(a); if (a.n == 0) { a.n = 1; w.freezeFloor(arena(w, a), j.num("dur", 9)); w.sound("crystal", a.center(), 0.9f, 0.6f); w.fx.ring(a.center(), 20, 700, 0.6f, {0.7f, 0.95f, 1, 1}, 24); } return a.t > 0.5f; }
static bool heal(Ctx& c) {
    auto& [w, a, j, dt] = c; still(c); a.want.crouch = 1.2f; a.want.head = 0.3f; if (a.n == 0) { a.n = 1; a.poiseDmg = std::max(a.poiseDmg, a.poise * 0.45f); w.sound("focus", a.center(), 0.7f); } a.hp = std::min(a.maxHp, a.hp + a.maxHp * j.num("amount", 0.06f) * dt / j.num("dur", 2)); if (w.rng.chance(dt * 30)) w.fx.burst(a.center() + Vec2{w.rng.range(-a.hw, a.hw), 0}, 1, 40, {0.6f, 1, 0.6f, 1}, Fx::Star, 0.7f, 12, -200); return a.t > j.num("dur", 2);
}
static bool rally(Ctx& c) { auto& [w, a, j, dt] = c; (void)dt; still(c); a.want.arm = -1.5f; if (a.n == 0) { a.n = 1; bool mend = j["do"].str() == "mend"; w.sound(mend ? "heal" : "bellhit", a.center(), 0.6f); w.fx.ring(a.center(), 20, 420, 0.5f, a.rig.glow, 12); for (auto& o : w.actors) if (o->alive() && dist(o->pos, a.pos) < 430) { if (mend) { o->hp = std::min(o->maxHp, o->hp + o->maxHp * 0.3f); w.fx.burst(o->center(), 8, 90, {0.6f, 1, 0.6f, 1}, Fx::Star, 0.6f, 11, -160); } else if (o.get() != &a || a.mini) { o->rally = 5; w.fx.burst(o->center(), 8, 120, {1, 0.75f, 0.35f, 1}, Fx::Flame, 0.5f, 11, -160); } } } return a.t > 0.35f; }
static bool explode(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; Zone& z = w.combat.zone(Zone::Circle, "thorn", 0, 0.12f); z.a = a.center(); z.r = j.num("radius", 95); w.shake(0.25f); w.sound("explosion", a.center(), 0.8f); w.fx.burst(a.center(), 20, 300, a.rig.glow, Fx::Smoke1, 0.8f, 30, 0, false); a.hp = 0; a.die(w, {0, -1}); return true;
}

void registerRanged(std::unordered_map<std::string, Fn>& t) {
    t["shoot"] = shoot; t["ring"] = ring; t["spiral"] = spiral; t["rain"] = rain; t["lob"] = lob; t["homing"] = homing; t["beam"] = beam; t["lines"] = lines; t["spikes"] = spikes; t["pillars"] = pillars; t["grid"] = grid; t["quake"] = quake; t["crush"] = crush;
    t["summon"] = summon; t["boomerang"] = boomerang; t["orbit"] = orbit; t["bombs"] = bombs; t["mines"] = mines; t["sweep"] = sweep; t["cage"] = cage; t["hook"] = hook; t["slowzone"] = slowzone; t["flood"] = flood; t["trail"] = trail; t["flame"] = flame; t["clones"] = clones;
    t["wind"] = wind; t["dark"] = dark; t["swapworld"] = swapworld; t["freeze"] = freeze; t["heal"] = heal; t["rally"] = t["mend"] = rally; t["explode"] = explode;
}
}
