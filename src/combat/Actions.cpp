// Action library, part 1: body attacks and defensive moves. Entries are looked up by the "do" name in the data files,
// so a new enemy or boss is a new combination, not new code. ActionsRanged.cpp holds projectiles and arena hazards.
#include "combat/ActionKit.h"

namespace act {
float gravityArc(World& w, Actor& a, Vec2 target, float T, float maxX) {
    float dx = clampf(target.x - a.pos.x, -maxX * T, maxX * T); a.vel = {dx / T, -1900 * T / 2 + std::min(0.f, (target.y - a.pos.y)) / T}; a.pos.y -= 3; a.grounded = false; a.face = dx >= 0 ? 1 : -1; w.sound("jump", a.pos, 0.4f, 0.6f); return T;
}
bool touch(World& w, Actor& a, Vec2 p, Vec2 q, float r, float dmg) {
    w.combat.debugShape(p, q, r, false);
    if (!segmentRect(p, q, r, w.player.hurtBox())) return false;
    return w.player.hurt(w, a.center(), dmg);
}
float heavyDamage(const Actor& a) { static const char* late[] = {"volcanic", "shadow", "capital", "abyss", "dream", "final"}; if (!a.boss) return 1; const std::string b = a.def->str("biome", ""); for (auto* s : late) if (b == s) return 2; return 1; }
void shockwaves(World& w, Actor& a, float x, float y, const std::string& kind) {
    for (int s : {-1, 1}) { Proj& p = w.combat.shoot({x + s * 30.f, y - 22}, {s * 430.f, 0}, kind, 20, 1.5f); p.wave = true; p.owner = a.uid; p.unbreakable = true; }
    w.shake(0.35f); w.sound("slamland", {x, y}, 0.8f); w.fx.ring({x, y}, 16, 150, 0.35f, a.rig.glow, 12); for (int i = -3; i <= 3; i++) w.fx.dust({x + i * 26.f, y}, signf((float)i), 2);
}
Rect arena(World& w, const Actor& a) { return (a.boss || a.mini) && w.room.hasArena ? w.room.arena : Rect{std::max(0.f, a.pos.x - 640), std::max(0.f, a.pos.y - 460), 1280, 920}; }
float ground(World& w, const Actor& a, float x) { return (a.boss || a.mini) && w.room.hasArena ? w.room.arena.bottom() : w.floorAt(x, std::min(a.pos.y, w.player.m.pos.y) - 40); }

static bool swipe(Ctx& c) {
    auto& [w, a, j, dt] = c; int hits = j.integer("n", 1); float reach = j.num("reach", 110), wind = a.n == 0 ? 0.02f : 0.24f, on = 0.15f, rest = 0.1f; bool thrust = j.boolean("thrust", false); float up = a.n % 2 ? 1.f : -1.f;
    float local = a.t - a.nt; Vec2 o = a.center() + Vec2{a.face * a.hw * 0.3f, a.rig.plan == "plant" ? -a.h * 0.1f : 0};
    a.poseRate = 40;
    if (local < wind) { a.want.arm = thrust ? 0.1f : up * 2.3f; a.want.lean = -0.2f; a.want.arm2 = 1.2f; if (local < wind * 0.5f) a.toward(w.player.m.pos); a.struck = false; if (!a.fly) a.vel.x *= 0.9f; return false; }
    if (local < wind + on) {
        float k = (local - wind) / on; if (local - dt < wind) { w.sound(a.boss ? "swingheavy" : "swing1", a.pos, 0.55f, a.boss ? 0.8f : 1.05f); if (a.speed > 0 && !a.fly) a.vel.x = a.face * std::min(520.f, reach * 2.2f); }
        float ang = thrust ? 0.f : lerp(up * 2.2f, -up * 1.1f, easeOut(k)); a.want.arm = a.pose.arm = ang; a.want.lean = 0.35f; a.want.open = 1; a.want.arm2 = 1.6f;
        float r = thrust ? reach * easeOut(std::min(1.f, k * 2.4f)) : reach; int n = thrust ? 0 : 3;
        for (int i = 0; i <= n && !a.struck; i++) { float q = thrust ? 0 : lerp(up * 2.2f, -up * 1.1f, easeOut(std::max(0.f, k - i * 0.08f))); if (touch(w, a, o, o + Vec2{std::cos(q) * a.face, std::sin(q)} * r, thrust ? 16.f : 20.f, a.boss && j.boolean("big", false) ? 2.f : 1.f)) a.struck = true; }
        Vec2 tip = o + Vec2{std::cos(ang) * a.face, std::sin(ang)} * r; w.fx.slash(tip, thrust ? (a.face > 0 ? 0 : PI) : (tip - o).angle() + PI / 2, thrust ? 60.f : 80.f + a.h * 0.3f, a.rig.glow.alpha(0.35f)); return false;
    }
    if (!a.fly) a.vel.x = approach(a.vel.x, 0, 3000 * dt);
    if (local < wind + on + rest) return false;
    a.n++; a.nt = a.t; return a.n >= hits;
}
static bool lunge(Ctx& c) {
    auto& [w, a, j, dt] = c; float dur = j.num("dur", 0.28f), sp = j.num("speed", 480); a.poseRate = 40; a.want.lean = 0.6f; a.want.arm = 0;
    if (a.t <= dt * 1.5f) { w.sound("dash", a.pos, 0.45f, 0.8f); if (a.fly) a.mark = (w.player.center() - a.center()).norm() * sp; else { a.mark = {a.face * sp, a.rig.plan == "hopper" || a.rig.plan == "crawler" ? -240.f : -40.f}; if (a.grounded) { a.vel.y = a.mark.y; a.pos.y -= 2; } } }
    if (a.t < dur) { if (a.fly) a.vel = a.mark; else a.vel.x = a.mark.x; if (w.rng.chance(dt * 40)) w.fx.dust(a.pos, -(float)a.face, 1); if (!a.struck && touch(w, a, a.center(), a.center() + Vec2{a.face * (a.hw + a.rig.weaponLength() * 0.55f), 0}, a.h * 0.28f, heavyDamage(a))) a.struck = true; return a.contact.wallL || a.contact.wallR; }
    if (!a.fly) a.vel.x = approach(a.vel.x, 0, 2600 * dt); else a.vel *= std::exp(-6 * dt); return a.t > dur + 0.16f;
}
static bool charge(Ctx& c) {
    auto& [w, a, j, dt] = c; float sp = j.num("speed", 480); int runs = j.integer("n", 1); a.want.lean = 0.5f; a.want.arm = 0.1f; a.want.head = 0.3f;
    if (a.rig.plan == "construct" || a.rig.plan == "hopper") a.want.spin = a.pose.spin + a.face * 14 * dt;
    a.vel.x = approach(a.vel.x, a.face * sp, 2600 * dt); if (w.rng.chance(dt * 60)) w.fx.dust(a.pos, -(float)a.face, 1); w.shake(dt * (a.boss ? 0.5f : 0.1f)); if (!a.struck && touch(w, a, a.center(), a.center() + Vec2{a.face * (a.hw + 8), 0}, a.h * 0.36f, heavyDamage(a))) a.struck = true;
    bool wall = a.face > 0 ? a.contact.wallR : a.contact.wallL; bool past = (w.player.m.pos.x - a.pos.x) * a.face < -(a.boss ? 260 : 150);
    bool ledge = !a.boss && a.grounded && w.floorAt(a.pos.x + a.face * (a.hw + 10), a.pos.y - 14) - a.pos.y > 40;
    if (wall || past || ledge || a.t - a.nt > 1.7f) {
        if (wall) { w.shake(a.boss ? 0.5f : 0.15f); w.sound("slamland", a.pos, 0.6f); w.fx.debris({a.pos.x + a.face * a.hw, a.pos.y - a.h * 0.6f}, w.room.biome->edge, 10); a.vel = {-a.face * 160.f, -180};
            if (j.boolean("debris", false) || a.boss) for (int i = 0; i < 4; i++) { Proj& p = w.combat.shoot({a.pos.x - a.face * w.rng.range(40, 420), arena(w, a).y + 20}, {0, 60}, "stone", 13, 4); p.grav = 900; p.delay = 0.25f + i * 0.14f; } }
        a.n++; a.nt = a.t; a.struck = false; if (a.n >= runs) { if (wall && !a.boss) { a.stunT = 0.8f; a.act = nullptr; a.setState(AState::Stagger); } return true; } a.toward(w.player.m.pos); a.vel.x *= 0.2f;
    }
    return false;
}
static bool leap(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; if (a.n % 2 == 0) { a.mark = w.player.m.pos; a.nt = a.t; gravityArc(w, a, a.mark, a.boss ? 0.82f : 0.6f, j.num("speed", 480)); a.n++; a.struck = false; return false; }
    a.want.lean = a.vel.y < 0 ? -0.2f : 0.4f; a.want.squash = -0.2f; a.want.arm = a.vel.y < 0 ? -2.2f : 0.4f; if (!a.struck && touch(w, a, a.center(), a.center() + Vec2{0, a.h * 0.3f}, std::min(a.hw, a.h * 0.5f), heavyDamage(a))) a.struck = true;
    if (a.t - a.nt > 0.1f && (a.grounded || a.t - a.nt > 2)) { a.want.crouch = 1.4f; a.want.squash = 0.35f; a.vel.x = 0; if (j.boolean("wave", false)) shockwaves(w, a, a.pos.x, a.pos.y); else { w.fx.dust(a.pos, 1, 5); w.fx.dust(a.pos, -1, 5); w.sound("land", a.pos, 0.5f, 0.7f); } a.n++; if (a.n / 2 >= j.integer("n", 1)) return true; }
    return false;
}
static bool flurry(Ctx& c) {
    auto& [w, a, j, dt] = c; float dur = j.num("dur", 0.18f), gap = j.num("gap", 0.22f), local = a.t - a.nt; a.poseRate = 40;
    if (local <= dt * 1.5f) { a.toward(w.player.m.pos); a.mark = a.fly ? (w.player.center() - a.center()).norm() * j.num("speed", 600) : Vec2{a.face * j.num("speed", 600), 0}; a.struck = false; w.sound("dash", a.pos, 0.4f, 1.15f); w.fx.ring(a.center(), 8, 50, 0.2f, a.rig.glow, 6); }
    if (local < dur) { a.vel = a.fly ? a.mark : Vec2{a.mark.x, a.grounded ? 0 : a.vel.y}; a.want.lean = 0.7f; a.want.arm = a.n % 2 ? -0.5f : 0.4f; a.want.arm2 = 0; Vec2 f = a.center() + Vec2{a.face * (a.hw + a.rig.weaponLength() * 0.5f), 0}; if (!a.struck && touch(w, a, a.center(), f, 24, 1)) a.struck = true; w.fx.slash(a.center() + Vec2{a.face * 30.f, 0}, a.face > 0 ? 0 : PI, 110, a.rig.glow.alpha(0.3f)); return false; }
    a.want.arm = -2.0f; a.want.lean = -0.15f; if (a.fly) a.vel *= std::exp(-9 * dt); else a.vel.x = approach(a.vel.x, 0, 5000 * dt);
    if (local > dur + gap) { a.n++; a.nt = a.t; if (a.n >= j.integer("n", 3)) return true; } return false;
}
static bool spin(Ctx& c) {
    auto& [w, a, j, dt] = c; float r = std::max(a.hw, a.h * 0.5f) + a.rig.weaponLength() * 0.5f + 12; a.want.spin = a.pose.spin + 22 * dt; a.poseRate = 60; a.want.arm = std::fmod(a.t * 20, TAU); a.want.arm2 = a.want.arm + PI; float dir = signf(w.player.m.pos.x - a.pos.x);
    a.vel.x = approach(a.vel.x, dir * j.num("speed", 320), 900 * dt); a.nt -= dt; if (a.nt <= 0) { a.nt = 0.13f; w.sound("swing2", a.pos, 0.4f, 0.8f); w.fx.ring(a.center(), r * 0.6f, r, 0.2f, a.rig.glow.alpha(0.7f), 7); a.struck = false; }
    if (!a.struck && circleRect(a.center(), r, w.player.hurtBox())) { a.struck = true; w.player.hurt(w, a.center(), 1); } w.combat.debugShape(a.center(), a.center(), r, false);
    if (a.t > j.num("dur", 1.2f)) { a.pose.spin = a.want.spin = 0; return true; } return false;
}
static bool ricochet(Ctx& c) {
    auto& [w, a, j, dt] = c; float sp = j.num("speed", 480); a.poseRate = 60; a.want.spin = a.pose.spin + 18 * dt * a.face; a.want.crouch = 1;
    if (a.t <= dt * 1.5f) { Vec2 d = (w.player.center() - a.center()).norm(); if (std::fabs(d.y) < 0.35f) d.y = -0.5f; a.mark = d.norm() * sp; a.pos.y -= 6; w.sound("launch", a.pos, 0.5f, 0.8f); }
    a.vel = a.mark; bool h = a.contact.wallL || a.contact.wallR, v = a.contact.ceiling || (a.contact.ground && a.t > 0.08f);
    if (h || v) { if (a.contact.wallL) a.mark.x = std::fabs(a.mark.x); if (a.contact.wallR) a.mark.x = -std::fabs(a.mark.x); if (a.contact.ceiling) a.mark.y = std::fabs(a.mark.y); if (a.contact.ground && a.t > 0.08f) { a.mark.y = -std::fabs(a.mark.y); a.pos.y -= 4; } a.vel = a.mark; w.shake(a.boss ? 0.28f : 0.08f); w.sound("hitheavy", a.pos, 0.35f, 0.7f); w.fx.dust(a.center(), 0, 6); a.face = a.mark.x > 0 ? 1 : -1; if (a.boss && a.contact.ceiling) for (int i = 0; i < 2; i++) { Proj& p = w.combat.shoot({a.pos.x + w.rng.range(-160, 160), arena(w, a).y + 16}, {0, 40}, "icicle", 12, 4); p.grav = 900; p.delay = 0.3f; } }
    if (!a.struck && touch(w, a, a.center(), a.center(), std::max(a.hw, a.h * 0.45f) * 0.9f, 1)) a.struck = true; if (a.t > j.num("dur", 2)) { a.pose.spin = a.want.spin = 0; a.vel *= 0.2f; return true; } return false;
}
static bool dive(Ctx& c) {
    auto& [w, a, j, dt] = c; float sp = j.num("speed", 700), local = a.t - a.nt; a.poseRate = 30;
    if (local <= dt * 1.5f) { a.toward(w.player.m.pos); a.mark = (w.player.center() + Vec2{0, 10} - a.center()).norm() * sp; a.struck = false; w.sound("dash", a.pos, 0.5f, 0.7f); w.fx.ring(a.center(), 10, 80, 0.25f, a.rig.glow, 8); }
    float range = 0.75f; if (local < range) {
        a.vel = a.mark; a.want.lean = clampf(a.mark.y / sp, -0.9f, 1.1f); a.want.open = -0.6f; a.want.arm = 0; if (!a.struck && touch(w, a, a.center(), a.center() + a.mark.norm() * a.hw, a.h * 0.32f, heavyDamage(a))) a.struck = true; if (w.rng.chance(dt * 70)) w.fx.slash(a.center() - a.mark.norm() * a.hw, a.mark.angle(), 90, a.rig.glow.alpha(0.4f));
        Rect s = arena(w, a); bool floor = a.contact.ground || a.pos.y >= s.bottom() - 6, hit = a.contact.wallL || a.contact.wallR; if (floor || hit) { if (floor && j.boolean("wave", false)) shockwaves(w, a, a.pos.x, ground(w, a, a.pos.x)); else { w.fx.dust(a.pos, 0, 6); w.sound("land", a.pos, 0.4f, 0.7f); } a.nt = a.t - range; a.vel = {-a.mark.x * 0.12f, -140}; }
        return false; }
    if (a.fly) { a.vel += (Vec2{0, -230} - a.vel) * damp(3, dt); } if (local > range + 0.5f) { a.n++; a.nt = a.t; return a.n >= j.integer("n", 1); } return false;
}
static bool swoop(Ctx& c) {
    auto& [w, a, j, dt] = c; if (a.t <= dt * 1.5f) { a.mark = (w.player.center() - a.center()).norm() * j.num("speed", 420); w.sound("swing2", a.pos, 0.3f, 1.4f); } float k = a.t / 0.75f; a.vel = {a.mark.x, a.mark.y * std::cos(k * PI)}; a.want.lean = 0.4f; if (!a.struck && touch(w, a, a.center(), a.center(), a.hw * 0.8f, 1)) a.struck = true; return a.t > 0.75f || a.contact.wallL || a.contact.wallR;
}
static bool guard(Ctx& c) {
    auto& [w, a, j, dt] = c; bool rip = j["do"].str() == "riposte"; a.guarding = true; a.want.arm = -1.1f; a.want.open = 1; a.want.crouch = 0.4f; a.vel.x = approach(a.vel.x, 0, 2000 * dt); a.toward(w.player.m.pos);
    if (a.t <= dt * 1.5f) { a.mark.x = 0; w.sound("armor", a.pos, 0.3f, 0.8f); }
    if (rip && a.mark.x > 1e8f) { a.mark.x = 0; a.guarding = false; w.sound("parry", a.center(), 0.9f); w.flash({1, 1, 0.8f, 1}, 0.15f); Json n = Json::object(); n.set("do", "flurry"); n.set("n", 2); n.set("speed", 980); n.set("dur", 0.2); n.set("gap", 0.16); n.set("tel", 0.2); a.chain = n; return true; }
    if (a.t > j.num("dur", 1)) { a.guarding = false; return true; } return false;
}
static bool blink(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)dt; Rect s = arena(w, a); a.vel = {}; a.ghosting = true;
    if (a.n == 0) { a.alpha = 1 - clamp01(a.t / 0.16f); a.invuln = true; if (a.t > 0.2f) { a.n = 1; w.sound("blink", a.center(), 0.5f); w.fx.burst(a.center(), 18, 260, a.rig.glow, Fx::Disc, 0.4f, 9); std::string then = j.str("then", ""); float off = then == "dive" || then == "slamdrop" ? 0.f : then == "ring" ? 210.f : 135.f; float side = w.rng.chance(0.65f) ? -(float)w.player.m.facing : (float)w.player.m.facing; float x = clampf(w.player.m.pos.x + side * off, s.x + a.hw + 16, s.right() - a.hw - 16), y = a.fly || then == "dive" ? w.player.m.pos.y - (then == "dive" ? 230.f : then == "ring" ? 70.f : 0.f) : w.floorAt(x, w.player.m.pos.y - 70); a.pos = a.prev = {x, clampf(y, s.y + a.h + 10, s.bottom())}; a.toward(w.player.m.pos); w.fx.burst(a.center(), 18, 260, a.rig.glow, Fx::Disc, 0.4f, 9); } return false; }
    a.alpha = clamp01((a.t - 0.2f) / 0.14f); if (a.t < 0.36f) return false;
    a.alpha = 1; a.invuln = a.ghosting = false; Json n = Json::object(); for (auto& [k, v] : j.members()) n.set(k, v); n.set("do", j.str("then", "swipe")); n.set("tel", a.boss ? std::max(0.24, j.num("tel", 0.3f) * 0.9) : 0.34); if (j.str("then", "") == "lunge" || j.str("then", "") == "dive") n.set("n", j.integer("n", 1)); if (j.str("then", "") == "lunge" && j.integer("n", 1) > 1) { n.set("do", "flurry"); n.set("gap", 0.26); } a.chain = n; return true;
}
static bool slamdrop(Ctx& c) {
    auto& [w, a, j, dt] = c; Rect s = arena(w, a); float local = a.t - a.nt; a.poseRate = 30;
    if (local < 0.42f) { a.ghosting = true; float tx = clampf(w.player.m.pos.x, s.x + a.hw, s.right() - a.hw), ty = std::max(s.y + a.h + 24, w.player.m.pos.y - 330); a.vel = {(tx - a.pos.x) * 9, (ty - a.pos.y) * 9}; a.want.arm = -2.4f; a.want.squash = -0.15f; a.struck = false; if (local <= dt * 1.5f) w.sound("jump", a.pos, 0.5f, 0.6f); return false; }
    if (local < 0.62f) { a.ghosting = true; a.vel = {}; a.flash = std::max(a.flash, 0.3f); a.mark.x = a.pos.x; Zone* z = nullptr; (void)z; w.fx.slash({a.pos.x, w.floorAt(a.pos.x, a.pos.y) - 4}, 0, 120, {1, 0.4f, 0.3f, 0.35f}); return false; }
    a.ghosting = false; a.vel = {0, 1450}; a.want.arm = 0.9f; a.want.lean = 0.3f; if (!a.struck && touch(w, a, a.center(), a.pos, a.hw * 0.9f, heavyDamage(a))) a.struck = true;
    bool down = a.contact.ground || a.pos.y >= s.bottom() - 4; if (down || local > 1.6f) { a.vel = {}; a.want.crouch = 1.5f; if (j.boolean("wave", false)) shockwaves(w, a, a.pos.x, a.pos.y); else { w.shake(0.4f); w.sound("slamland", a.pos, 0.8f); } a.n++; a.nt = a.t; if (a.n >= j.integer("n", 1)) return true; } return false;
}
static bool wallpounce(Ctx& c) {
    auto& [w, a, j, dt] = c; Rect s = arena(w, a); float local = a.t - a.nt; a.poseRate = 36;
    if (local < 0.26f) { if (local <= dt * 1.5f) { a.mark.x = w.player.m.pos.x > s.center().x ? s.x + a.hw + 8 : s.right() - a.hw - 8; if (a.n % 2) a.mark.x = s.x + s.right() - a.mark.x; a.mark.y = std::max(s.y + a.h + 20, s.bottom() - 260); w.sound("jump", a.pos, 0.5f, 0.9f); } a.ghosting = true; a.vel = (a.mark - a.pos) * 11; a.want.crouch = 0.8f; a.struck = false; a.toward(w.player.m.pos); return false; }
    if (local < 0.44f) { a.vel = {}; a.toward(w.player.m.pos); a.goal = (w.player.center() - a.center()).norm() * j.num("speed", 900); a.want.crouch = 1; a.flash = std::max(a.flash, 0.25f); return false; }
    a.ghosting = false; a.vel = a.goal; a.want.lean = 0.8f; a.want.arm = 0; if (!a.struck && touch(w, a, a.center(), a.center() + a.goal.norm() * (a.hw + a.rig.weaponLength() * 0.5f), 20, heavyDamage(a))) a.struck = true; w.fx.slash(a.center(), a.goal.angle(), 100, a.rig.glow.alpha(0.3f));
    if (a.contact.ground || a.contact.wallL || a.contact.wallR || local > 1.1f) { a.vel = {}; a.n++; a.nt = a.t + 0.12f; if (a.n >= j.integer("n", 2)) return true; } return false;
}
static bool burrow(Ctx& c) {
    auto& [w, a, j, dt] = c; float dur = j.num("dur", 1), local = a.t - a.nt; float fl = ground(w, a, a.pos.x); Rect s = arena(w, a);
    if (local < dur) { if (!a.hidden) { a.hidden = true; w.sound("break", a.pos, 0.5f, 0.6f); w.fx.debris(a.pos, w.room.biome->edge, 12); } a.vel.x = clampf((w.player.m.pos.x - a.pos.x) * 5, -540, 540); a.vel.y = 0; a.pos.y = fl; a.pos.x = clampf(a.pos.x, s.x + a.hw, s.right() - a.hw); if (w.rng.chance(dt * 50)) { w.fx.dust({a.pos.x, fl}, 0, 2); w.fx.debris({a.pos.x, fl - 6}, w.room.biome->edge, 1); } a.struck = false; if (local > dur - dt * 1.5f) { Zone& z = w.combat.zone(Zone::Rise, "stone", 0.36f, 0.25f); z.box = {a.pos.x - a.hw - 10, fl - a.h, a.hw * 2 + 20, a.h}; z.sounded = true; w.sound("telegraph", a.pos, 0.5f, 0.7f); } return false; }
    if (local < dur + 0.36f) { a.vel = {}; a.pos.y = fl; return false; }
    if (a.hidden) { a.hidden = false; a.pos.y = fl - 4; a.vel = {0, a.boss ? -720.f : -520.f}; if (!trailReset(a)) a.toward(w.player.m.pos); w.sound("explosion", a.pos, 0.6f, 0.8f); w.fx.debris(a.pos, w.room.biome->edge, 20); if (j.boolean("wave", false)) shockwaves(w, a, a.pos.x, fl); }
    if (!a.struck && touch(w, a, a.center(), a.center(), a.hw, heavyDamage(a))) a.struck = true; if (a.fly) a.vel.y += 1500 * dt;
    if (local > dur + 0.6f && (a.contact.ground || a.vel.y > 200 || local > dur + 1.6f)) { a.n++; a.nt = a.t; return a.n >= j.integer("n", 1); } return false;
}
static bool uproot(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)j; (void)dt; Rect s = arena(w, a); float fl = ground(w, a, a.pos.x);
    if (a.n == 0) { a.hidden = true; a.n = 1; w.sound("break", a.pos, 0.7f, 0.5f); w.fx.debris(a.pos, w.room.biome->edge, 24); w.shake(0.4f); }
    if (a.n == 1 && a.t > 0.75f) { a.n = 2; a.mark.x = clampf(w.player.m.pos.x, s.x + a.hw + 20, s.right() - a.hw - 20); Zone& z = w.combat.zone(Zone::Rise, "root", 0.6f, 0.3f); z.box = {a.mark.x - a.hw - 24, fl - a.h * 0.9f, a.hw * 2 + 48, a.h * 0.9f}; z.dmg = heavyDamage(a); }
    if (a.n == 2 && a.t > 1.35f) { a.n = 3; a.pos = a.prev = a.home = {a.mark.x, fl}; a.hidden = false; w.shake(0.5f); w.sound("explosion", a.pos, 0.7f, 0.7f); w.fx.debris(a.pos, w.room.biome->edge, 30); a.toward(w.player.m.pos); }
    return a.t > 1.7f;
}
static bool roar(Ctx& c) {
    auto& [w, a, j, dt] = c; (void)j; a.want.lean = -0.35f; a.want.head = -0.5f; a.want.arm = -1.2f; a.want.arm2 = -1.2f; a.invuln = true; a.vel *= std::exp(-6 * dt); if (a.n == 0) { a.n = 1; w.sound("roar", a.center(), 1); w.shake(0.6f); } a.nt -= dt; if (a.nt <= 0) { a.nt = 0.16f; w.fx.ring(a.center(), 30, 460, 0.6f, a.rig.glow, 12); w.shake(0.2f); } if (a.t < 0.2f && dist(w.player.center(), a.center()) < 260) w.player.m.push(signf(w.player.m.pos.x - a.pos.x) * 520); return a.t > 0.95f;
}

void registerMelee(std::unordered_map<std::string, Fn>& t) {
    t["swipe"] = swipe; t["lunge"] = lunge; t["charge"] = charge; t["leap"] = leap; t["flurry"] = flurry; t["spin"] = spin; t["ricochet"] = ricochet; t["dive"] = dive; t["swoop"] = swoop;
    t["guard"] = t["riposte"] = guard; t["blink"] = blink; t["slamdrop"] = slamdrop; t["wallpounce"] = wallpounce; t["burrow"] = burrow; t["uproot"] = uproot; t["roar"] = roar;
}
}

bool runAction(World& w, Actor& a, const Json& j, float dt) {
    static const std::unordered_map<std::string, act::Fn> table = [] { std::unordered_map<std::string, act::Fn> t; act::registerMelee(t); act::registerRanged(t); return t; }();
    auto it = table.find(j["do"].str());
    if (it == table.end()) { SDL_Log("unknown action '%s' on %s", j["do"].str().c_str(), a.id.c_str()); return true; }
    act::Ctx c{w, a, j, dt}; return it->second(c);
}
void telegraphPose(Actor& a, const Json& j, float k) {
    const std::string& d = j["do"].str(); RigPose& p = a.want; a.poseRate = 16; p = RigPose{};
    if (d == "swipe" || d == "flurry" || d == "boomerang" || d == "hook") { p.arm = -2.2f; p.lean = -0.28f * k; p.arm2 = 1.3f; }
    else if (d == "lunge" || d == "charge" || d == "ricochet" || d == "dive" || d == "swoop") { p.lean = -0.4f * k; p.crouch = 1.2f * k; p.arm = 0.5f; p.head = 0.2f; p.squash = 0.18f * k; }
    else if (d == "leap" || d == "slamdrop" || d == "burrow" || d == "wallpounce" || d == "uproot") { p.crouch = 1.8f * k; p.squash = 0.3f * k; p.lean = 0.25f; p.arm = 1.2f; }
    else if (d == "quake" || d == "crush" || d == "spikes" || d == "grid" || d == "pillars") { p.arm = -2.6f; p.arm2 = -2.4f; p.lean = -0.4f * k; p.open = 0.5f; }
    else if (d == "guard" || d == "riposte") { p.arm = -1.1f; p.open = 1; }
    else { p.arm = -1.2f - 0.4f * k; p.arm2 = -1.0f; p.lean = -0.18f; p.open = 0.8f * k; p.head = -0.2f; p.squash = -0.12f * k; }
}
