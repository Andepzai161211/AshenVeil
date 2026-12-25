#include "game/World.h"

static Vec2 facingDir(float deg, int face) { float a = deg * DEG; return {std::cos(a) * face, std::sin(a)}; }

void Player::reset(World& w, Vec2 feet, int facing) {
    m.teleport(feet); m.facing = facing; safe = feet; endMove(); dead = healing = false; healT = riteT = slow = hazardT = deadT = heatT = echoT = 0; inv = 0.4f; flash = 0;
    lightBuf = heavyBuf = chargeT = 0; m.moveScale = 1; m.lockFacing = m.holdGravity = false; equipCurrent(w);
    w.pf.hp = std::clamp(w.pf.hp, 1, w.pf.maxHp());
}
void Player::equipCurrent(World& w) { weapon = w.data.weapon(w.pf.weapon()); if (!weapon) weapon = &w.data.weapons[0]; endMove(); }
void Player::gainEmber(World& w, float v) { w.pf.ember = clampf(w.pf.ember + v * (w.pf.wears("emberheart") ? 1.34f : 1), 0, w.pf.maxEmber()); }
bool Player::dodging(World& w) const {
    if (!m.dashing()) return false;
    return (w.pf.abilities & AB_VeilStep) || m.state == MState::ChargeDash || m.stateTime < 0.14f;
}
float Player::damageScale(World& w) const {
    float s = w.pf.weaponPower(weapon->id);
    if (w.pf.wears("voidheart")) s *= 1.4f;
    if (w.pf.wears("last_light") && w.pf.hp <= 1) s *= 1.7f;
    if (w.pf.wears("resonance")) s *= 1 + std::min(combo, 10) * 0.03f;
    if (empower > 0) s *= 1.6f;
    return s;
}

// ---- Attacks ------------------------------------------------------------------------------------
void Player::startMove(World& w, const std::string& slot) {
    const MoveDef* d = weapon->move(slot); if (!d) return;
    if (m.state == MState::WallSlide) m.facing = -m.wallDir;
    else if (!m.dashing() && std::fabs(w.input.axisX()) > 0.3f) m.facing = w.input.axisX() > 0 ? 1 : -1;
    mv = d; at = 0; hits.clear(); lastAngle = d->a0; airAttack = !m.grounded; shotDone = quaked = plunging = false; multiLeft = d->multi; multiT = 0;
    atkSpeed = (w.pf.wears("swiftwick") ? 1.15f : 1) * (weapon->id == "twinembers" ? 1 + std::min(combo, 12) * 0.02f : 1);
    m.lockFacing = true; healing = false; chargeT = 0; anim.blade0.clear(); anim.blade1.clear();
    if (d->step != 0 && (m.grounded || slot == "s" || d->pierce)) m.vel.x = m.facing * std::max(std::fabs(m.vel.x) * 0.4f, d->step);
    w.sound(d->heavy ? "swingheavy" : (combo + (int)hits.size()) % 3 == 0 ? "swing1" : combo % 3 == 1 ? "swing2" : "swing3", m.pos, 0.55f, w.rng.range(0.94f, 1.08f));
}
void Player::endMove() { mv = nullptr; m.lockFacing = m.holdGravity = false; m.moveScale = 1; plunging = false; at = 0; }

void Player::shootMove(World& w, const MoveDef& d) {
    float dmg = weapon->dmg * d.dmg * damageScale(w); Vec2 o = center() + Vec2{m.facing * 18.f, -4};
    if (d.shape == Shape::Orbit) {
        for (int i = 0; i < d.n; i++) { Proj& p = w.combat.shoot(o, {}, d.kind, 13, d.life); p.player = true; p.dmg = dmg; p.orbitR = 74; p.orbitA = i * TAU / d.n; p.orbitW = 5.5f; p.pierce = true; p.ghost = true; }
        w.sound("rite", o, 0.5f, 1.3f); return;
    }
    for (int i = 0; i < d.n; i++) {
        float a = d.ang + (d.n > 1 ? (i - (d.n - 1) / 2.f) * d.spread / (d.n - 1) : 0);
        Proj& p = w.combat.shoot(o, facingDir(a, m.facing) * d.speed, d.kind, d.radius, d.life); p.player = true; p.dmg = dmg; p.pierce = d.pierce; p.stagger = d.stagger;
        if (d.homing) p.home = 6; if (d.back) { p.turnAt = d.life * 0.42f; p.life = 3; p.pierce = true; p.ghost = true; } if (d.heavy && d.kind == "bolt" && d.n == 1) p.unbreakable = true;
    }
    if (d.push != 0) m.vel.x += m.facing * d.push;
    w.sound(d.heavy ? "launch" : "shoot", o, 0.6f, d.heavy ? 0.9f : 1.15f); w.cam.kick(facingDir(d.ang, m.facing) * -4);
}
void Player::quake(World& w, Vec2 at0, float radius, float dmg) {
    w.fx.ring(at0, 20, radius, 0.32f, weapon->trail, 12); for (int i = -3; i <= 3; i++) w.fx.dust(at0 + Vec2{i * radius / 4, 0}, signf((float)i), 3);
    w.shake(0.18f + radius / 1400); w.sound("slamland", at0, 0.6f);
    for (auto& a : w.actors) if (a->hittable() && std::fabs(a->pos.x - at0.x) < radius + a->hw && a->pos.y > at0.y - 70 && a->pos.y - a->h < at0.y + 24) {
        HitInfo h; h.dmg = dmg; h.dir = {signf(a->pos.x - at0.x), -0.5f}; h.kb = 220; h.launch = 300; h.stagger = 1.5f; h.at = {a->pos.x, at0.y - 8}; h.color = weapon->trail; h.heavy = true; a->hit(w, h);
    }
}
void Player::strike(World& w, const MoveDef& d, float k, float ang, float mult, std::vector<int>& list) {
    float reachK = w.pf.wears("gravehands") ? 1.2f : 1, reach = d.reach * reachK; Vec2 o{m.pos.x + m.facing * 4.f, m.pos.y - 32};
    struct Seg { Vec2 a, b; float r; }; std::vector<Seg> segs;
    switch (d.shape) {
        case Shape::Arc: case Shape::Slam: { int n = 1 + (int)(std::fabs(ang - lastAngle) / 14); for (int i = 0; i <= n; i++) segs.push_back({o, o + facingDir(lerp(lastAngle, ang, (float)i / n), m.facing) * reach, 13}); break; }
        case Shape::Thrust: segs.push_back({o, o + facingDir(d.ang, m.facing) * reach * easeOut(std::min(1.f, k * 2 + 0.25f)), d.w * 0.6f}); break;
        case Shape::Whip: segs.push_back({o, o + facingDir(d.ang, m.facing) * reach * easeOut(std::min(1.f, k * 1.6f + 0.15f)), d.w * 0.7f}); break;
        case Shape::Spin: for (int i = 0; i < 8; i++) segs.push_back({o, o + fromAngle(i * TAU / 8) * (reach - 10), 16}); break;
        default: return;
    }
    if (d.pierce) segs.push_back({o + Vec2{-m.facing * 30.f, 0}, o, 26});
    bool landed = false, bounced = false, heavyHit = false; float base = weapon->dmg * d.dmg * damageScale(w) * mult;
    for (auto& s : segs) {
        w.combat.debugShape(s.a, s.b, s.r, true);
        for (auto& a : w.actors) {
            if (!a->hittable() || std::find(list.begin(), list.end(), a->uid) != list.end() || !segmentRect(s.a, s.b, s.r, a->hurtBox())) continue;
            // Solid terrain blocks blows, except when the target is right next to the player.
            if (dist(a->center(), o) > a->hw + 60 && !w.room.grid.lineOfSight(o, {clampf(o.x, a->box().x, a->box().right()), clampf(o.y, a->box().y + 4, a->box().bottom() - 4)}) && !w.room.grid.lineOfSight(o, a->center())) continue;
            list.push_back(a->uid); HitInfo h; h.dmg = base; h.kb = d.kb; h.launch = d.launch; h.stagger = d.stagger; h.heavy = d.heavy; h.melee = true; h.ember = 5 + d.ember; h.color = weapon->trail;
            h.dir = d.bounce > 0 ? Vec2{0, 1} : d.shape == Shape::Spin ? Vec2{signf(a->pos.x - m.pos.x), 0} : Vec2{(float)m.facing, 0};
            if (d.launch > 0 && !d.heavy) h.dir.y = -0.6f;
            h.at = {clampf(o.x + m.facing * 40, a->box().x, a->box().right()), clampf(s.b.y, a->box().y + 6, a->box().bottom() - 6)}; h.hitstop = d.heavy ? 0.075f : 0.04f;
            if (d.tip && std::fabs(a->center().x - o.x) > reach * 0.62f) { h.dmg *= 1.5f; h.tip = true; }
            if (d.back && a->face == m.facing) { h.dmg *= 2; h.back = true; }
            if (d.multi > 1) h.hitstop = 0.02f;
            float dealt = a->hit(w, h); landed = true; heavyHit |= d.heavy;
            if (dealt > 0) { gainEmber(w, h.ember / (float)std::max(1, d.multi)); combo++; comboDecay = 2.2f; empower = 0; }
            if (d.hook) { bool big = a->boss || a->mini || a->poise > 50; if (big) { m.vel = (a->center() - center()).norm() * 900; m.grounded = false; m.refreshAir(); } else a->vel = (center() - a->center()).norm() * 760 + Vec2{0, -160}; w.sound("grapple", h.at, 0.5f); }
        }
        if (w.combat.strikeProjectiles(w, s.a, s.b, s.r + 4, w.pf.wears("reflection"))) { bounced = true; gainEmber(w, 2); }
        if (w.strikeObjects(s.a, s.b, s.r)) bounced = true;
        for (int i = 1; i <= 6; i++) {
            Vec2 p = lerp(s.a, s.b, i / 6.f); int tx = (int)std::floor(p.x / TILE), ty = (int)std::floor(p.y / TILE); char c = w.room.grid.at(tx, ty);
            if (c == Tile::Break) { w.breakTiles(tx, ty, c, facingDir(d.ang, m.facing)); landed = true; }
            else if (TileGrid::isHazard(c) && c != 'L' && d.bounce > 0) { if (!bounced && !landed) { w.fx.sparks(p, {0, -1}, 5, {1, 0.9f, 0.7f, 1}); w.sound("armor", p, 0.4f, 1.3f); } bounced = true; }
            else if (TileGrid::isSolid(c) && list.empty() && !quaked && d.shape == Shape::Thrust && i > 2) { quaked = true; w.fx.sparks(p, {-(float)m.facing, -0.4f}, 4, {1, 0.85f, 0.6f, 1}, 260); w.sound("armor", p, 0.22f, 1.5f); }
        }
    }
    if ((landed || bounced) && d.bounce > 0 && m.vel.y > -200) { m.bounce(d.bounce); w.fx.ring({m.pos.x, m.pos.y}, 6, 46, 0.2f, weapon->trail); }
    else if (landed && d.shape != Shape::Shot && !d.pierce && d.step < 500 && !w.pf.wears("quarrystone") && m.grounded) m.vel.x = -m.facing * (heavyHit ? 60.f : 110.f);
    if (landed && airAttack && d.bounce <= 0 && m.vel.y > -60 && d.plunge <= 0) m.vel.y = std::min(m.vel.y, -70.f);   // landing hits keep the player aloft
}
void Player::stepAttack(World& w, float dt) {
    // Buffered presses.
    Input& in = w.input; float ax = in.axisX(), ay = in.axisY(); aimY = ay < -0.5f ? -1 : ay > 0.5f ? 1 : 0;
    lightBuf = in.pressed(Act::Light) ? 0.17f : std::max(0.f, lightBuf - dt); heavyBuf = in.pressed(Act::Heavy) ? 0.17f : std::max(0.f, heavyBuf - dt);
    comboT = std::max(0.f, comboT - dt); if (comboT <= 0 && !mv) nextSlot = nextHeavy = "";
    comboDecay -= dt; if (comboDecay <= 0) combo = 0;
    MState s = m.state; bool can = s == MState::Ground || s == MState::Air || s == MState::WallSlide || s == MState::Glide || s == MState::Swim || s == MState::Dash;
    if (healing || riteT > 0) can = false;
    bool free = !mv || at * atkSpeed >= mv->cancel;
    if (can && free) {
        bool ground = m.grounded, dashAtk = m.state == MState::Dash; std::string slot;
        if (lightBuf > 0) {
            if (dashAtk) slot = "s";
            else if (aimY < 0) slot = "u"; else if (aimY > 0 && !ground) slot = "d";
            else if (!nextSlot.empty() && weapon->move(nextSlot) && ((nextSlot[0] == 'a') != ground)) slot = nextSlot;
            else slot = ground ? "l1" : "a";
            lightBuf = 0;
        } else if (heavyBuf > 0 && !(aimY > 0 && !ground && (w.pf.abilities & AB_Slam))) {
            if (!nextHeavy.empty() && weapon->move(nextHeavy) && ((nextHeavy[0] == 'a') != ground)) slot = nextHeavy; else slot = ground ? "h1" : "ah";
            heavyBuf = 0;
        }
        if (!slot.empty()) { if (dashAtk) m.cancelDash(); startMove(w, slot); }
    }
    // Holding light charges once the first swing is out.
    if (in.held(Act::Light) && can && (!mv || at * atkSpeed > mv->cancel)) {
        float before = chargeT; chargeT += dt; if (before < 0.55f && chargeT >= 0.55f) { w.sound("chargeready", m.pos, 0.6f); w.fx.ring(center(), 40, 8, 0.25f, weapon->trail); }
    } else if (chargeT > 0) {
        if (chargeT >= 0.55f && can && !in.held(Act::Light)) startMove(w, "c"); chargeT = 0;
    }
    if (echoT > 0) { echoT -= dt; if (echoT <= 0 && echoMove) { std::vector<int> list; float keep = lastAngle; lastAngle = echoMove->a0; strike(w, *echoMove, 1, echoMove->a1, 0.5f, list); lastAngle = keep; w.fx.ring(center(), 20, echoMove->reach, 0.25f, {0.8f, 0.7f, 1, 1}); echoMove = nullptr; } }
    if (!mv) return;

    const MoveDef& d = *mv; float before = at * atkSpeed; at += dt; float now = at * atkSpeed; bool active = now >= d.t && before < d.t + d.a;
    m.moveScale = d.heavy ? 0.22f : 0.5f; if (weapon->id == "emberbow") m.moveScale = 0.75f;
    if (now > d.t + d.a) { m.moveScale = lerp(m.moveScale, 1, clamp01((now - d.t - d.a) / d.r)); m.lockFacing = false; }
    m.holdGravity = d.stall && now < d.t + d.a + 0.05f;
    if (before < d.t && now >= d.t) {
        if (d.hop > 0) { m.vel.y = -d.hop; m.grounded = false; }
        if (d.plunge > 0 && !m.grounded) { plunging = true; }
        if (!d.wave.empty() && (!d.full || w.pf.hp >= w.pf.maxHp())) { Proj& p = w.combat.shoot(center() + Vec2{m.facing * 40.f, 0}, {m.facing * 780.f, 0}, d.wave, 20, 0.36f); p.player = true; p.dmg = weapon->dmg * 0.6f * damageScale(w); p.pierce = true; w.sound("shoot", m.pos, 0.35f, 0.8f); }
        if (d.ring) for (int i = 0; i < 10; i++) { Proj& p = w.combat.shoot(center(), fromAngle(i * TAU / 10, 460), weapon->id == "toll" ? "sound" : "fire", 12, 0.5f); p.player = true; p.dmg = weapon->dmg * 0.5f * damageScale(w); p.pierce = true; }
        if (d.ghost) inv = std::max(inv, d.a + 0.08f);
        if (d.shape == Shape::Shot || d.shape == Shape::Orbit) shootMove(w, d);
        if (d.heavy && w.pf.wears("echoing")) { echoMove = &d; echoT = 0.3f; }
        if (d.dive > 0 && !m.grounded) m.vel.x = m.facing * d.dive;
    }
    if (plunging) {
        // Falling attacks stay active until the ground is reached.
        if (!m.grounded && m.stateTime < 3) { m.vel.y = d.plunge; if (now > d.t + d.a * 0.6f) at = (d.t + d.a * 0.6f) / atkSpeed; }
        else { plunging = false; at = (d.t + d.a) / atkSpeed; now = d.t + d.a; if (d.quake > 0) quake(w, m.pos, d.quake, weapon->dmg * d.dmg * 0.6f * damageScale(w)); quaked = true; m.vel.x *= 0.2f; }
    }
    if (active) {
        float k = clamp01((now - d.t) / d.a), ang = lerp(d.a0, d.a1, easeOut(k));
        if (d.multi > 1) { multiT -= dt * atkSpeed; if (multiT <= 0 && multiLeft > 0) { hits.clear(); multiLeft--; multiT = d.a / d.multi; } }
        strike(w, d, k, ang, 1, hits); lastAngle = ang;
        if (!mv) return;                                 // interrupted by its own hit
        if (d.quake > 0 && !quaked && d.plunge <= 0 && k > 0.75f && m.grounded) { quaked = true; quake(w, m.pos + Vec2{m.facing * d.reach * 0.65f, 0}, d.quake, weapon->dmg * d.dmg * 0.5f * damageScale(w)); }
    }
    if (d.turn && before < d.t + d.a && now >= d.t + d.a) { m.facing = -m.facing; }
    nextSlot = d.next; nextHeavy = d.nextH; comboT = 0.34f;
    if (airAttack && m.grounded && !plunging && d.shape != Shape::Shot && now > d.t + d.a * 0.5f) { endMove(); return; }
    if (now >= d.total()) endMove();
    (void)ax;
}

// ---- Damage -------------------------------------------------------------------------------------
bool Player::hurt(World& w, Vec2 from, float dmg, bool hazard) {
    if (w.dev.god && !dead && inv <= 0 && !talking && !(!hazard && dodging(w))) { w.dev.touched++; inv = 1.15f; return false; }
    if (dead || w.dev.god || w.transition() > 0.4f || hazardT > 0 || talking) return false;
    if (!hazard && dodging(w)) { if (w.pf.wears("last_waltz") && empower <= 0) { empower = 2.5f; w.fx.ring(center(), 10, 70, 0.3f, {1, 0.9f, 0.5f, 1}); w.sound("parry", m.pos, 0.4f, 1.3f); } return false; }
    if (inv > 0 && !hazard) return false;
    if (!hazard && ward > 0) {
        ward = 0; inv = 0.7f; w.sound("parry", m.pos, 0.9f); w.fx.ring(center(), 20, 190, 0.35f, {1, 0.85f, 0.5f, 1}, 14); w.stop(0.08f);
        for (auto& a : w.actors) if (a->hittable() && dist(a->center(), center()) < 190 + a->hw) { HitInfo h; h.dmg = 42 * (w.pf.wears("nullsong") ? 1.5f : 1) * w.pf.weaponPower(weapon->id); h.dir = (a->center() - center()).norm(); h.kb = 420; h.stagger = 4; h.at = a->center(); h.rite = true; h.color = {1, 0.85f, 0.5f, 1}; a->hit(w, h); }
        return false;
    }
    if (!hazard && w.pf.wears("beggars_luck") && w.rng.chance(0.125f)) { inv = 0.6f; w.fx.text(center() + Vec2{0, -40}, "missed!", {0.9f, 1, 0.7f, 1}, 20); return false; }
    int d = std::max(1, (int)(dmg + 0.5f)); w.pf.hp -= d; flash = 1; bool steady = w.pf.wears("quarrystone");
    inv = w.pf.wears("oathkeeper") ? 1.7f : 1.15f; healing = false; chargeT = 0; combo = 0; riteT = 0; endMove(); stillT = regenT = 0;
    w.sound("hurt", m.pos, 0.9f); w.shake(0.42f); w.stop(0.1f); w.flash({0.6f, 0.05f, 0.05f, 1}, 0.32f); w.audio.duck(0.5f, 0.35f);
    w.fx.burst(center(), 14, 320, {1, 0.7f, 0.35f, 1}, Fx::Flame, 0.5f, 12); w.fx.slash(center(), (center() - from).angle(), 130, {1, 0.5f, 0.35f, 1});
    float dir = center().x >= from.x ? 1.f : -1.f;
    if (w.pf.hp <= 0 && w.pf.wears("spareheart") && !spareUsed) { spareUsed = true; w.pf.hp = 2; inv = 2.4f; w.fx.ring(center(), 10, 260, 0.6f, {1, 0.6f, 0.4f, 1}, 16); w.sound("heal", m.pos, 1); w.toast("Your spare heart catches fire.", 20 + 23); }
    if (w.pf.hp <= 0) { die(w); return true; }
    if (hazard) { hazardT = 0.42f; m.vel = {}; }
    else m.stun(steady ? 0.1f : 0.19f, {dir * (steady ? 170.f : 330.f), steady ? -120.f : -290.f});
    if (w.pf.wears("thornskin")) { w.fx.ring(center(), 14, 130, 0.3f, {0.6f, 1, 0.5f, 1}); for (auto& a : w.actors) if (a->hittable() && dist(a->center(), center()) < 130 + a->hw) { HitInfo h; h.dmg = weapon->dmg * 1.5f * w.pf.weaponPower(weapon->id); h.dir = (a->center() - center()).norm(); h.kb = 300; h.at = a->center(); a->hit(w, h); } }
    return true;
}
void Player::die(World& w) {
    w.pf.hp = 0; dead = true; deadT = 0; w.pf.deaths++; m.vel = {0, -220}; w.stop(0.35f); w.slowmo = 0.9f; w.sound("death", m.pos, 1); w.audio.duck(0.85f, 2.5f); w.shake(0.7f);
    w.fx.ring(center(), 10, 300, 0.8f, {1, 0.6f, 0.3f, 1}, 14); w.fx.burst(center(), 40, 460, {1, 0.7f, 0.35f, 1}, Fx::Flame, 1.1f, 16, -120);
    // The dropped purse waits at the last safe footing, so it can always be reached again.
    int lost = w.pf.wears("waxen_bond") ? w.pf.cash / 2 : w.pf.cash;
    if (lost > 0) { w.pf.shadeRoom = w.room.id(); w.pf.shadePos = safe; w.pf.shadeCash = lost; w.pf.cash -= lost; }
}
void Player::hazards(World& w, float dt) {
    const TileGrid& g = w.room.grid; bool inside = m.dashing() && m.veiled; char which = 0;
    if (!inside && hazardT <= 0 && g.rectHazard({m.pos.x - 9, m.pos.y - 50, 18, 49}, &which)) {
        if (!(which == 'L' && m.state == MState::Grapple) && inv < 1.0f) hurt(w, m.pos + Vec2{0, 20}, 1, true);
    }
    if (m.pos.y > g.height() + 260 && hazardT <= 0 && !dead) hurt(w, m.pos, 1, true);
    // Deep heat burns anyone without Cinderskin.
    bool hot = !(w.pf.abilities & AB_Cinderskin) && (w.room.heat || g.atPoint(center()) == Tile::Heat);
    heatT = hot ? heatT + dt : std::max(0.f, heatT - dt * 2);
    if (hot && heatT > 2.4f) { heatT = 1; if (inv <= 0) { hurt(w, m.pos, 1); w.toast("The heat is unbearable without a different skin.", 11); } }
    if (m.grounded && hazardT <= 0) {
        safeT += dt; bool solid = true;
        for (float dx : {-26.f, 0.f, 26.f}) { solid &= g.solid((int)std::floor((m.pos.x + dx) / TILE), (int)std::floor((m.pos.y + 4) / TILE)) || TileGrid::isSlope(g.atPoint({m.pos.x + dx, m.pos.y + 4})); solid &= !TileGrid::isHazard(g.atPoint({m.pos.x + dx * 1.6f, m.pos.y - 8})); }
        if (solid && safeT > 0.12f) { safe = m.pos; safeT = 0; }
    }
}

// ---- Per-step update ----------------------------------------------------------------------------
void Player::movementFeedback(World& w) {
    uint32_t e = m.events; Vec2 f = m.pos; auto s = [&](const char* id, float v = 0.6f, float p = 1) { w.sound(id, f, v, p * w.rng.range(0.96f, 1.05f)); }; Color ember{1, 0.72f, 0.38f, 1};
    if (e & ME_Jump) { s("jump", 0.5f); w.fx.dust(f, -signf(m.vel.x), 4); anim.squashV = 9; }
    if (e & ME_DoubleJump) { s("doublejump"); w.fx.ring(f, 6, 48, 0.25f, hex(0xc8a8ff), 7); w.fx.burst(f, 8, 160, hex(0xc8a8ff), Fx::Shard, 0.4f, 10); anim.squashV = 9; }
    if (e & ME_WallJump) { s("walljump"); w.fx.dust(f + Vec2{-m.facing * 12.f, -20}, (float)m.facing, 6); }
    if (e & ME_Land) { float v = clamp01(m.landSpeed / 980); if (m.landSpeed > 260) { s(v > 0.93f ? "landhard" : "land", 0.25f + 0.4f * v); w.fx.dust(f, -1, 2 + (int)(v * 5)); w.fx.dust(f, 1, 2 + (int)(v * 5)); anim.squashV = -14 * v; if (v > 0.93f) w.shake(0.1f); } }
    if (e & (ME_Dash | ME_AirDash)) { s(e & ME_Dash ? "dash" : "airdash", 0.6f); w.fx.dust(f, -(float)m.facing, 6); w.fx.ring(center(), 6, 40, 0.18f, ember, 5); w.cam.kick({m.facing * 5.f, 0}); endMove(); healing = false; hits.clear(); }
    if (e & ME_ChargeReady) { s("chargeready", 0.8f); w.fx.ring(center(), 60, 10, 0.3f, hex(0xa0e8ff), 8); }
    if (e & ME_ChargeLaunch) { s("launch", 0.9f); w.shake(0.25f); w.fx.ring(center(), 10, 130, 0.35f, hex(0xa0e8ff), 12); hits.clear(); }
    if (e & ME_ChargeHit) { s("slamland", 0.7f); w.shake(0.35f); w.stop(0.05f); }
    if (e & ME_SlamStart) { s("slam", 0.6f); endMove(); hits.clear(); heavyBuf = 0; }
    if (e & ME_SlamLand) { w.stop(0.05f); quake(w, f, 170, weapon->dmg * 1.7f * damageScale(w)); w.cam.kick({0, 12}); anim.squashV = -18; }
    if (e & ME_GrappleStart) { s("grapple"); endMove(); }
    if (e & ME_GrappleMiss) s("error", 0.25f);
    if (e & ME_LedgeGrab) { s("ledge", 0.45f); endMove(); }
    if (e & ME_WallGrab) s("wallgrab", 0.35f);
    if (e & ME_Splash) { s("splash", 0.6f); w.fx.splash({f.x, f.y - 30}, lerp(w.room.biome->accent, {1, 1, 1, 1}, 0.5f)); }
    if (e & ME_GlideStart) s("glide", 0.4f);
    if (e & ME_Broke) { w.breakEffects(m.broken, 'S'); w.shake(0.4f); }
}
void Player::step(World& w, float dt) {
    Input& in = w.input; auto down = [dt](float& v) { v = std::max(0.f, v - dt); };
    if (inv > 0) down(inv); down(ward); down(empower); down(swapT); flash = std::max(0.f, flash - dt * 5);
    if (dead) { m.prevPos = m.pos; deadT += dt; m.vel.y = std::min(m.vel.y + 900 * dt, 500.f); Vec2 v = m.vel; if (!w.room.grid.rectSolid({m.pos.x - 10, m.pos.y - 20 + v.y * dt, 20, 20})) m.pos += v * dt; anim.step(w, *this, dt); if (deadT > 1.9f) w.respawn(); return; }
    if (hazardT > 0) { m.prevPos = m.pos; hazardT -= dt; if (hazardT <= 0) { m.teleport(safe); inv = std::max(inv, 1.0f); w.fx.ring(center(), 50, 6, 0.3f, {1, 0.75f, 0.4f, 1}); } anim.step(w, *this, dt); return; }

    const Profile& pf = w.pf; bool frozen = talking;
    if (!frozen) {
        for (int i = 0; i < 4; i++) if (in.pressed((Act)((int)Act::Weapon1 + i)) && !pf.quick[i].empty() && w.pf.current != i) { w.pf.current = i; equipCurrent(w); swapT = 0.9f; w.sound("ledge", m.pos, 0.5f, 1.4f); w.fx.ring(center(), 8, 46, 0.2f, weapon->trail); }
        if (in.pressed(Act::NextRite) && w.pf.rites.size() > 1) { w.pf.rite = (w.pf.rite + 1) % (int)w.pf.rites.size(); w.sound("uimove", m.pos, 0.6f); }
        stepAttack(w, dt);
        // Kindling: stand still and burn ember to relight a candle.
        bool canHeal = m.grounded && !mv && riteT <= 0 && pf.hp < pf.maxHp() && pf.ember >= 33 && m.state == MState::Ground;
        if (!healing && in.held(Act::Heal) && canHeal) { healing = true; healT = 0; w.sound("focus", m.pos, 0.6f); }
        if (healing) {
            healT += dt; if (w.rng.chance(dt * 40)) { Particle p; p.p = center() + fromAngle(w.rng.range(0, TAU), 60); p.v = (center() - p.p) * 2.6f; p.max = 0.36f; p.size0 = 8; p.size1 = 2; p.c0 = {1, 0.75f, 0.35f, 0.9f}; p.c1 = p.c0; p.add = true; w.fx.spawn(p); }
            if (!in.held(Act::Heal) || !m.grounded || !canHeal) healing = false;
            else if (healT >= (pf.wears("deepbreath") ? 0.52f : 0.78f)) { w.pf.ember -= 33; w.pf.hp++; healT = 0; w.sound("heal", m.pos, 0.8f); w.fx.ring(center(), 12, 110, 0.4f, {1, 0.8f, 0.45f, 1}, 9); w.fx.burst(center(), 18, 200, {1, 0.8f, 0.4f, 1}, Fx::Flame, 0.7f, 12, -200); }
        }
        if (in.pressed(Act::Rite) && !healing && riteT <= 0 && !m.dashing()) castRite(w);
        stepRite(w, dt);
    }
    // Condition of worn sigils.
    if (pf.wears("lullaby")) { stillT = std::fabs(m.vel.x) < 5 && m.grounded && !busy() ? stillT + dt : 0; if (stillT > 1) gainEmber(w, 9 * dt); }
    if (pf.wears("bloomtide") && pf.hp < pf.maxHp()) { regenT += w.combatHeat > 0 ? dt * 0.4f : dt; if (regenT > 14) { regenT = 0; w.pf.hp++; w.sound("heal", m.pos, 0.4f, 1.3f); w.fx.burst(center(), 10, 120, {0.6f, 1, 0.6f, 1}, Fx::Leaf, 0.7f, 10); } }

    MotorInput mi;
    if (!frozen) {
        mi.x = in.axisX(); mi.y = in.axisY(); mi.jumpHeld = in.held(Act::Jump); mi.dashHeld = in.held(Act::Dash); mi.sprint = in.held(Act::Sprint) || (in.usingPad && std::fabs(mi.x) > 0.97f && false);
        bool early = mv && mv->heavy && at * atkSpeed < mv->cancel && at * atkSpeed > mv->t * 0.6f;
        mi.jumpPressed = in.pressed(Act::Jump) && !early; mi.grapplePressed = in.pressed(Act::Grapple);
        // Dashes cancel attacks at any time except during the committed part of a heavy blow; early presses are remembered.
        static constexpr float KEEP = 0.16f; if (in.pressed(Act::Dash)) dashWish = KEEP; else dashWish = std::max(0.f, dashWish - dt);
        if (dashWish > 0 && !early) { mi.dashPressed = true; dashWish = 0; }
        mi.slamPressed = in.pressed(Act::Heavy) && mi.y > 0.5f;
        if (healing) { mi.x = 0; mi.jumpPressed = false; }
        if (riteT > 0) mi.x *= 0.3f;
    }
    if (w.dev.fly) { m.prevPos = m.pos; m.pos += Vec2{mi.x, mi.y} * (in.held(Act::Sprint) ? 1500.f : 700.f) * dt; m.vel = {}; anim.step(w, *this, dt); return; }
    m.speedBonus = (pf.wears("featherfall") ? 1.08f : 1) * (slow > 0 ? 0.45f : 1); m.dashCooldownScale = pf.wears("featherfall") ? 0.75f : 1; down(slow);
    MotorParams prm = w.data.motor; if (w.worldSwap > 0) { prm.gravity *= 0.55f; prm.maxFall *= 0.6f; prm.jumpForce *= 0.9f; }   // dreams are lighter
    m.step(mi, w.room.phys, prm, pf.abilities, dt);
    if (w.windT > 0 && !m.dashing()) { Vec2 push = w.wind * dt; if (!w.room.grid.rectSolid({m.pos.x - 13 + push.x, m.pos.y - 54, 26, 50})) m.pos.x += push.x; if (!m.grounded) m.vel.y += w.wind.y * dt * 2; }
    movementFeedback(w);
    // Body checks during committed movement.
    auto ram = [&](float r, float mult, float kb) { for (auto& a : w.actors) if (a->hittable() && std::find(hits.begin(), hits.end(), a->uid) == hits.end() && circleRect(center(), r, a->hurtBox())) { hits.push_back(a->uid); HitInfo h; h.dmg = weapon->dmg * mult * damageScale(w); h.dir = {(float)m.facing, -0.3f}; h.kb = kb; h.stagger = 2; h.heavy = true; h.at = a->center(); h.color = weapon->trail; a->hit(w, h); } };
    if (m.state == MState::Slam && m.stateTime > w.data.motor.slamWindup) ram(36, 1.4f, 160);
    if (m.state == MState::ChargeDash) { ram(40, 2.6f, 480); inv = std::max(inv, 0.05f); if (w.rng.chance(dt * 90)) w.fx.dust(m.pos, -(float)m.facing, 1); }
    if (m.state == MState::Dash && pf.wears("nightveil")) ram(34, 0.9f, 0);
    // Crumbling platforms notice footsteps.
    if (m.grounded) for (float dx : {-10.f, 10.f}) { int tx = (int)std::floor((m.pos.x + dx) / TILE), ty = (int)std::floor((m.pos.y + 3) / TILE); if (w.room.grid.at(tx, ty) == Tile::Crumble) { std::pair<int, int> c{tx, ty}; auto& v = w.room.crumbling; if (std::find(v.begin(), v.end(), c) == v.end()) { v.push_back(c); w.room.crumbleT.push_back(0.5f); w.fx.dust({m.pos.x, m.pos.y + 14}, 0, 3); w.sound("ledge", m.pos, 0.3f, 0.7f); } } }
    hazards(w, dt); anim.step(w, *this, dt);
}
void Player::draw(World& w, Gfx& g, float alpha) { anim.draw(w, g, *this, lerp(m.prevPos, m.pos, alpha)); }
