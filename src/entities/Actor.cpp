#include "game/World.h"

const char* actorStateName(AState s) { static const char* n[] = {"Dormant", "Intro", "Idle", "Telegraph", "Act", "Recover", "Stagger", "Dying", "Down", "Dead"}; return n[(int)s]; }

void Actor::init(World& w, const std::string& i, Vec2 at) {
    id = i; def = w.data.creature(id, &boss); mini = def->boolean("mini", false);
    rig.init(w.gfx, (boss ? "bosses/" : "enemies/") + id + ".png", *def);
    hw = (*def)["size"][0].num(36) / 2; h = (*def)["size"][1].num(40); hp = maxHp = def->num("hp", 20); ash = def->integer("ash", 2);
    speed = def->num("speed", 80); sight = boss ? 1e6f : mini ? 640.f : def->num("sight", 300); move = def->str("move", "patrol"); armor = def->str("armor", "");
    poise = def->num("poise", boss ? 60 + maxHp * 0.13f : 10); if (boss) poise = std::max(poise, 60 + maxHp * 0.13f);
    std::string place = def->str("place", "ground"); ceiling = place == "ceiling";
    fly = place == "air" || move == "swarm" || move == "hover" || move == "ghost" || move == "serpent" || move == "pendulum" || (move == "teleport" && rig.plan == "floater");
    pos = prev = home = at; if (ceiling) { float up = w.room.grid.raycast({at.x, at.y - 4}, {0, -1}, 900); pos.y = at.y - 4 - up + h; home = prev = pos; }
    else if (fly && !boss) { float fl = w.floorAt(at.x, at.y); if (fl - at.y < 60) pos.y = home.y = prev.y = std::min(at.y, fl - 60); }
    phaseSeed = w.rng.range(0, TAU); dir = w.rng.chance(0.5f) ? 1 : -1; face = w.player.m.pos.x > pos.x ? 1 : -1; cds.assign(actions().size(), 0); for (auto& c : cds) c = w.rng.range(0.2f, 1.2f); globalCd = w.rng.range(0.4f, 1.0f);
    if (rig.plan == "serpent") trail.assign(boss ? 14 : 9, center());
    hidden = false; animT = phaseSeed; state = AState::Idle;
}
const Json& Actor::actions() const { const Json& p = (*def)["phases"]; return p.isArray() ? p[(size_t)std::min(phase, (int)p.size() - 1)]["actions"] : (*def)["actions"]; }

void Actor::beginAction(World& w, const Json& a, int index) {
    act = &a; actIndex = index; n = 0; nt = 0; struck = false; mark = w.player.center(); toward(w.player.m.pos); aim = (w.player.center() - center()).angle();
    float pace = boss ? (*def)["phases"][(size_t)phase].num("pace", 1) : 1; pace = clampf(pace, 0.7f, 1.1f) * (rally > 0 ? 0.75f : 1) * (chill > 0 ? 1.3f : 1);
    telTime = std::max(boss ? 0.2f : 0.25f, a.num("tel", 0.5f) * pace); setState(AState::Telegraph); w.sound("telegraph", center(), boss ? 0.35f : 0.28f, boss ? 0.8f : 1.1f);
}
void Actor::endAction(World& w, float recover) {
    (void)w; guarding = ghosting = invuln = hidden = false; alpha = 1; act = nullptr; recoverTime = recover; setState(AState::Recover); want = RigPose{};
    if (!fly) vel.x *= 0.3f;
}
void Actor::enterPhase(World& w, int p) {
    phase = p; const Json& ph = (*def)["phases"][(size_t)p]; cds.assign(ph["actions"].size(), 0); for (auto& c : cds) c = w.rng.range(0.f, 0.8f);
    guarding = ghosting = hidden = false; alpha = 1; w.combat.clearEnemy(); w.shake(0.5f); w.stop(0.09f); w.sound("roar", center(), 0.8f); w.fx.ring(center(), 30, 420, 0.7f, rig.glow, 18); w.fx.burst(center(), 26, 420, rig.glow, Fx::Star, 0.8f, 14);
    openerPending = ph.has("opener"); act = nullptr; recoverTime = 0.7f; setState(AState::Recover); globalCd = 0.5f;
}

void Actor::think(World& w, float dt) {
    Vec2 p = w.player.center(), d = p - center(); float dist2 = d.len(); bool can = dist2 < sight && !w.player.dead;
    if (can && !(boss || mini)) can = dist2 < 90 || w.room.grid.lineOfSight(center(), p);
    if (can) { seenT = boss || mini ? 9.f : 2.8f; awake = true; }
    seenT = std::max(0.f, seenT - dt); if (seenT <= 0) awake = false;
    if (awake && !w.dev.noAI) w.combatHeat = std::max(w.combatHeat, boss || mini ? 4.f : 2.2f);
    globalCd -= dt * (chill > 0 ? 0.6f : 1); for (auto& c : cds) c -= dt;
    if (!awake || w.dev.noAI || w.player.dead) return;
    if (openerPending) { openerPending = false; beginAction(w, (*def)["phases"][(size_t)phase]["opener"], -1); return; }
    if (globalCd > 0) return;
    // Pick among ready actions; ones that suit the distance are favoured and repeats are discouraged.
    const Json& list = actions(); float best = 0; int bi = -1;
    for (size_t i = 0; i < list.size(); i++) {
        if (i >= cds.size() || cds[i] > 0) continue;
        const Json& a = list[i]; const std::string& k = a["do"].str(); float reach = a.num("reach", 0), range = a.num("range", reach > 0 && (k == "swipe" || k == "guard") ? reach + hw + 60 : 1e6f);
        if ((k == "guard" || k == "riposte") && range > 1e5f) range = 320;
        if (dist2 > range) continue;
        if (k == "summon" && w.countOf(a.str("id", "")) >= a.integer("max", 3)) continue;
        if (k == "swipe" && std::fabs(d.y) > h * 0.9f + 50) continue;
        if ((k == "rally" || k == "mend")) { bool need = false; for (auto& o : w.actors) if (o.get() != this && o->alive() && dist(o->pos, pos) < 420 && (k == "rally" ? o->rally <= 0 : o->hp < o->maxHp)) need = true; if (!need) continue; }
        float s = w.rng.range(0.3f, 1.f); if ((int)i == actIndex) s *= 0.35f; if (reach > 0 && dist2 < reach + hw) s += 0.35f; if (k == "charge" && dist2 < 140) s *= 0.4f;
        if (s > best) { best = s; bi = (int)i; }
    }
    if (bi >= 0) { cds[(size_t)bi] = list[(size_t)bi].num("cd", 2) * (rally > 0 ? 0.6f : 1); beginAction(w, list[(size_t)bi], bi); }
}

void Actor::physics(World& w, float dt) {
    const TileGrid& g = w.room.grid; contact = {}; float slowK = chill > 0 ? 0.6f : 1;
    if (hidden || ghosting || move == "ghost") { pos += vel * (dt * slowK); if (fly || ghosting) { Rect a = boss ? w.room.arena : Rect{0, 0, g.width(), g.height()}; pos.x = clampf(pos.x, a.x + hw, a.right() - hw); pos.y = clampf(pos.y, a.y + h, a.bottom() - 2); } grounded = false; return; }
    if (move == "root" || move == "rootceil" || (ceiling && moveT <= 0)) { if (state != AState::Act) { vel = {}; return; } }
    if (!fly && !ceiling) vel.y = std::min(vel.y + 1900 * dt, 1500.f);
    if (npc) vel.x = 0;
    contact = moveBody(g, pos, vel, hw, h, dt * (state == AState::Idle ? slowK : 1), !fly); grounded = contact.ground;
    if (boss || mini) { Rect a = w.room.arena; if (w.bossState != World::Boss::None && w.room.hasArena) { float x = clampf(pos.x, a.x + hw, a.right() - hw); if (x != pos.x) { (pos.x < x ? contact.wallL : contact.wallR) = true; pos.x = x; vel.x = 0; } if (pos.y - h < a.y) { pos.y = a.y + h; vel.y = std::max(0.f, vel.y); } } }
    if (pos.y > g.height() + 300) { hp = 0; setState(AState::Dead); }
    // Hazards hurt ordinary enemies that are knocked into them.
    if (!boss && !mini && !fly && alive() && g.rectHazard(box())) { HitInfo k; k.dmg = maxHp; k.at = center(); k.dir = {0, -1}; hit(w, k); }
}

void Actor::step(World& w, float dt) {
    prev = pos; t += dt; animT += dt; moveT = std::max(0.f, moveT - dt); auto down = [dt](float& v) { v = std::max(0.f, v - dt); };
    down(chill); down(rally); down(showHp); flash = std::max(0.f, flash - dt * 7); telGlow = std::max(0.f, telGlow - dt * 4); poiseDmg = std::max(0.f, poiseDmg - dt * poise * 0.12f);
    if (burn > 0 && alive()) { burn -= dt; burnTick -= dt; if (burnTick <= 0) { burnTick = 0.5f; HitInfo b; b.dmg = 2 + 1.5f * w.pf.weaponPower(w.player.weapon->id); b.at = center(); b.color = {1, 0.6f, 0.2f, 1}; b.hitstop = 0; b.stagger = 0; b.rite = true; hit(w, b); if (w.player.weapon->id == "firstflame") w.player.gainEmber(w, 1.5f); } if (w.rng.chance(dt * 14)) w.fx.burst(center(), 1, 60, {1, 0.6f, 0.2f, 1}, Fx::Flame, 0.5f, 12, -160); }
    switch (state) {
        case AState::Dormant: vel.x = 0; break;
        case AState::Intro: if (t > 1.5f) { setState(AState::Idle); globalCd = 0.5f; } break;
        case AState::Idle: think(w, dt); if (state == AState::Idle) locomote(w, dt); break;
        case AState::Telegraph:
            if (t < telTime * 0.75f) { toward(w.player.m.pos); aim = (w.player.center() - center()).angle(); }
            if (!fly) vel.x = approach(vel.x, 0, 1800 * dt); else vel *= std::exp(-5 * dt);
            telGlow = 1; if (act) telegraphPose(*this, *act, clamp01(t / telTime));
            if (t >= telTime) { setState(AState::Act); n = 0; nt = 0; struck = false; mark = w.player.center(); }
            break;
        case AState::Act:
            if (!act || runAction(w, *this, *act, dt)) {
                if (state != AState::Act) break;
                if (!chain.isNull() && act != &chain) { act = &chain; setState(AState::Telegraph); telTime = chain.num("tel", 0.25f); n = 0; nt = 0; struck = false; guarding = invuln = ghosting = hidden = false; alpha = 1; break; }
                float pace = boss ? (*def)["phases"][(size_t)phase].num("pace", 1) : 1; chain = Json(); endAction(w, boss ? 0.42f * pace : 0.35f); globalCd = boss ? w.rng.range(0.25f, 0.65f) * pace : w.rng.range(0.2f, 0.7f) * (rally > 0 ? 0.5f : 1);
            } break;
        case AState::Recover: if (!fly) vel.x = approach(vel.x, 0, 1200 * dt); else vel *= std::exp(-3 * dt); if (t >= recoverTime) setState(AState::Idle); break;
        case AState::Stagger: if (!fly) vel.x = approach(vel.x, 0, 700 * dt); else vel *= std::exp(-4 * dt); want.lean = -0.45f; want.head = 0.4f; want.crouch = 0.6f; want.arm = 1.3f; if (t >= stunT) { setState(AState::Idle); want = RigPose{}; globalCd = 0.2f; } break;
        case AState::Dying: {
            if (!boss) { vel.x *= std::exp(-3 * dt); alpha = clamp01(1 - t / 0.35f); if (t > 0.35f) setState(AState::Dead); break; }
            vel = fly ? vel * std::exp(-3 * dt) : Vec2{0, vel.y}; want.lean = -0.5f + 0.1f * std::sin(t * 30); want.crouch = 0.9f; want.head = 0.6f; nt -= dt; flash = std::max(flash, 0.5f + 0.5f * std::sin(t * 24));
            if (nt <= 0) { nt = 0.16f; Vec2 at = center() + Vec2{w.rng.range(-hw, hw), w.rng.range(-h * 0.5f, h * 0.5f)}; w.fx.ring(at, 6, 90, 0.35f, rig.glow, 9); w.fx.burst(at, 10, 260, rig.glow, Fx::Flame, 0.6f, 15, -100); w.sound("explosion", at, 0.35f, w.rng.range(0.9f, 1.4f)); w.shake(0.14f); }
            if (t > 2.3f) { setState(AState::Dead); w.fx.burst(center(), 60, 620, rig.glow, Fx::Star, 1.3f, 20); w.fx.burst(center(), 30, 380, {1, 1, 1, 1}, Fx::Smoke1, 1.2f, 40, 0, false); w.fx.ring(center(), 20, 620, 0.9f, rig.glow, 26); w.flash({1, 0.95f, 0.85f, 1}, 0.8f); w.sound("bossdie", center(), 1); w.shake(0.9f); } break; }
        case AState::Down: vel.x = 0; want.crouch = 2.5f; want.lean = 0.9f; if (t > 2.6f) { hp = maxHp * 0.5f; setState(AState::Idle); want = RigPose{}; globalCd = 0.6f; w.sound("summon", center(), 0.4f, 1.3f); w.fx.burst(center(), 12, 180, rig.glow, Fx::Bone, 0.5f, 12); } break;
        case AState::Dead: return;
    }
    if (state != AState::Dormant) physics(w, dt); else if (!fly) { vel.y += 1900 * dt; contact = moveBody(w.room.grid, pos, vel, hw, h, dt); }
    if (boss && alive() && state != AState::Dormant && state != AState::Intro) { const Json& ph = (*def)["phases"]; float k = w.bossHealth() / std::max(1.f, maxHp); if (!((*def).has("bodies"))) k = hp / maxHp; else { float mx; float c = w.bossHealth(&mx); k = c / std::max(1.f, mx); } if (phase + 1 < (int)ph.size() && k <= ph[(size_t)phase + 1].num("at", 0)) enterPhase(w, phase + 1); }
    // Touching a hostile body hurts, except while it is reeling.
    if (aggressive() && !npc && state != AState::Recover && !invuln && !w.dev.noAI && def->boolean("touch", true)) { Rect b = box(); float in = std::min(hw, h * 0.5f) * 0.32f; b = b.inflated(-in); if (b.overlaps(w.player.hurtBox())) w.player.hurt(w, center(), 1); }
    animate(w, dt);
}

void Actor::animate(World& w, float dt) {
    (void)w; if (state == AState::Idle) { want = RigPose{}; if (armor == "front") want.open = 0.5f; if (guarding) want.open = 1; }
    float sp = std::fabs(vel.x), stride = std::max(18.f, h * 0.36f); walk += (fly ? vel.len() * 0.3f : sp) * dt / stride * 1.5f;
    pose = RigPose::blend(pose, want, damp(poseRate, dt)); poseRate = 14;
    if (!trail.empty() && !hidden) { float gap = h * (boss ? 0.52f : 0.5f); trail[0] = center(); for (size_t i = 1; i < trail.size(); i++) { Vec2 d = trail[i] - trail[i - 1]; float l = d.len(); if (l > gap) trail[i] = trail[i - 1] + d * (gap / l); if (fly) trail[i].y += std::sin(animT * 4 + i * 0.7f) * 14 * dt; } }
}

float Actor::hit(World& w, const HitInfo& i) {
    if (!hittable()) return 0;
    if (invuln) { w.fx.sparks(i.at, -i.dir, 5, {1, 1, 1, 1}); if (i.melee) w.sound("armor", i.at, 0.3f); return 0; }
    float dmg = i.dmg * w.rng.range(0.94f, 1.06f); bool blocked = false, busyNow = state == AState::Act || state == AState::Stagger || state == AState::Recover;
    bool front = i.dir.x * face < -0.2f; showHp = 3;
    if (!i.rite && ((guarding && front) || (armor == "front" && front && !busyNow) || (armor == "top" && i.dir.y > 0.5f))) { blocked = true; dmg *= i.heavy ? (guarding ? 0.45f : 0.8f) : (boss ? 0.5f : 0.22f); }
    if (guarding && blocked && act && act->str("do", "") == "riposte" && state == AState::Act) { mark.x = 1e9f; }   // the action notices and counters
    if (i.melee) { if (w.pf.wears("coldfront")) chill = 2.5f; if (w.pf.wears("cindermark") || w.player.weapon->id == "firstflame") { if (burn <= 0) burnTick = 0.5f; burn = 2.4f; } }
    hp -= dmg; flash = blocked ? 0.4f : 1; hurtT = 0.15f; awake = true; seenT = 4;
    if (w.cfg.damageNumbers) { int v = std::max(1, (int)(dmg + 0.5f)); Color c = blocked ? Color{0.7f, 0.75f, 0.85f, 1} : i.back || i.tip ? Color{1, 0.85f, 0.35f, 1} : i.rite ? i.color : Color{1, 1, 1, 1}; w.fx.text({i.at.x, box().y + 4}, std::to_string(v), c, i.heavy || i.tip || i.back ? 28.f : 21.f); }
    Vec2 d = i.dir.len() > 0.01f ? i.dir.norm() : Vec2{0, -1};
    w.fx.sparks(i.at, d, i.heavy ? 14 : 8, blocked ? Color{1, 0.95f, 0.8f, 1} : lerp(rig.glow, i.color, 0.5f), i.heavy ? 620.f : 440.f);
    if (i.melee || i.heavy) { w.fx.slash(i.at, d.angle() + w.rng.range(-0.5f, 0.5f), i.heavy ? 190.f : 130.f, i.color); w.cam.kick(d * (i.heavy ? 7.f : 3.f)); }
    if (i.hitstop > 0) { w.stop(i.hitstop); w.sound(blocked ? "armor" : i.heavy ? "hitheavy" : w.rng.chance(0.5f) ? "hit1" : "hit2", i.at, i.heavy ? 0.8f : 0.6f, w.rng.range(0.93f, 1.07f)); } if (i.heavy) w.shake(0.14f);
    if (hp <= 0) { die(w, d); return dmg; }
    poiseDmg += dmg * i.stagger * (blocked && !i.heavy ? 0.3f : 1);
    float weight = boss || mini ? 0 : poise > 40 ? 0.35f : 1; if (!blocked || i.heavy) { if (i.kb != 0) vel.x = d.x * std::fabs(i.kb) * signf(i.kb) * weight + (boss || mini ? d.x * 20 : 0); if (i.launch > 0 && weight > 0) { vel.y = -i.launch * weight; pos.y -= 2; } if (fly && weight > 0) vel += d * 120; }
    if (poiseDmg >= poise && i.stagger > 0) {
        poiseDmg = 0; bool big = boss || mini;
        if (big) { if (state == AState::Stagger) return dmg; stunT = 1.5f; poise *= 1.25f; w.sound("break", center(), 0.8f); w.fx.ring(center(), 20, 200, 0.4f, {1, 0.95f, 0.7f, 1}, 12); w.fx.text({pos.x, box().y - 26}, "STAGGERED", {1, 0.85f, 0.45f, 1}, 24); w.shake(0.3f); }
        else stunT = i.launch > 300 ? 0.75f : i.heavy ? 0.42f : 0.24f;
        // Committed attacks of ordinary enemies are interrupted too: aggression is rewarded.
        act = nullptr; chain = Json(); guarding = ghosting = hidden = false; alpha = 1; setState(AState::Stagger);
    }
    return dmg;
}
void Actor::die(World& w, Vec2 d) {
    hp = 0; act = nullptr; chain = Json(); guarding = hidden = ghosting = false; alpha = 1; burn = 0;
    if (def->has("revive") && revives == 0) { revives++; setState(AState::Down); vel = {d.x * 160, -120}; w.fx.burst(center(), 8, 200, rig.trim, Fx::Bone, 0.6f, 12, 700, false); w.sound("enemydie", center(), 0.4f, 1.3f); return; }
    setState(AState::Dying); nt = 0; vel = boss ? Vec2{0, fly ? 40.f : 0.f} : d * 260 + Vec2{0, -160};
    if (boss) { w.stop(0.3f); w.slowmo = 0.7f; w.flash({1, 1, 1, 1}, 0.5f); w.combat.clearEnemy(); w.audio.duck(0.6f, 2.4f); w.shake(0.7f); }
    else {
        w.stop(mini ? 0.18f : 0.05f); w.sound("enemydie", center(), mini ? 1.f : 0.6f, w.rng.range(0.92f, 1.1f)); w.fx.burst(center(), mini ? 40 : 14, mini ? 480.f : 300.f, rig.glow, Fx::Flame, 0.7f, mini ? 18.f : 13.f, -140); w.fx.burst(center(), 8, 170, rig.main, Fx::Smoke1, 0.6f, 26, 0, false); w.fx.ring(center(), 8, mini ? 240.f : 90.f, 0.35f, rig.glow, 9); if (mini) { w.shake(0.6f); w.slowmo = 0.5f; }
        if (w.pf.wears("bonechime") && !summon) { Proj& p = w.combat.shoot(center(), {0, -240}, "soul", 10, 5); p.player = true; p.home = 6; p.ghost = true; p.dmg = 9 * w.pf.weaponPower(w.player.weapon->id); }
    }
    if (!summon) w.coins(center(), (int)(ash * (w.pf.wears("goldenhour") ? 1.5f : 1)));
    w.onActorDead(*this);
}

void Actor::draw(World& w, Gfx& g, float alphaT) const {
    if (state == AState::Dead || (hidden && alpha < 0.05f)) return;
    Vec2 at = lerp(prev, pos, alphaT); if (!g.visible(Rect::around(at - Vec2{0, h * 0.5f}, hw + 260, h + 200))) return;
    RigDraw d; d.feet = at; d.face = face; d.time = animT; d.walk = walk; d.speed = clamp01((fly ? vel.len() : std::fabs(vel.x)) / std::max(60.f, speed)); d.air = fly || !grounded; d.flash = flash * 0.85f; d.alpha = alpha * (hidden ? 0.3f : 1); d.trail = trail.empty() ? nullptr : &trail;
    if (state == AState::Dormant) { d.speed = 0; d.time = animT * 0.4f; d.air = fly; }
    float pop = boss ? 1.45f : 1.35f; d.tint = {pop, pop, pop, 1}; if (chill > 0) d.tint = {0.75f, 1.1f, 1.4f, 1}; if (rally > 0) d.tint = {1.45f, 1.1f, 0.75f, 1};
    if (ceiling && move == "rootceil") { d.scaleY = -1; d.feet.y -= h; }
    if (state == AState::Telegraph) { float s = std::sin(t * 70) * 1.6f * clamp01(t / telTime); d.feet.x += s; }
    if (!hidden) g.light(at - Vec2{0, h * 0.5f}, boss ? 330.f : mini ? 260.f : 120.f, rig.glow.scaled(boss ? 0.65f : 0.42f));
    // Backlight: lifts the silhouette off the scenery behind it.
    if (!hidden) { Vec2 m = at - Vec2{0, h * 0.5f}; float r = std::max(hw, h * 0.5f) * 1.7f + 14; Color b = lerp(w.room.biome->fog, w.room.biome->sky1, 0.5f); g.fx(Fx::Glow, m, {r * 2.2f, r * 2}, 0, b.alpha((boss ? 0.34f : 0.26f) * alpha), Blend::Add); g.light(m, r * 1.9f, Color{0.6f, 0.58f, 0.56f, 1}.scaled(alpha)); }
    rig.draw(g, pose, d);
    Vec2 c = at - Vec2{0, h * 0.72f};
    if (state == AState::Telegraph) {                          // warning glint: every attack announces itself
        float k = clamp01(t / telTime); float s = (boss ? 74.f : 44.f) * (1 + 0.6f * (1 - k)); Color wc = lerp(rig.glow, {1, 0.4f, 0.25f, 1}, 0.55f);
        g.fx(Fx::Star, c + Vec2{face * hw * 0.5f, 0}, {s, s}, t * 5, wc.alpha(0.4f + 0.6f * k), Blend::Add); g.glow(c, s * 1.2f, wc.alpha(0.35f * k));
    }
    if (guarding) { Vec2 q = at + Vec2{face * (hw + 10), -h * 0.5f}; g.fx(Fx::SlashWide, q, {h * 0.55f, h * 1.1f}, face > 0 ? 0 : PI, {1, 0.9f, 0.6f, 0.45f}, Blend::Add); }
    if (!boss && !mini && showHp > 0 && hp < maxHp && alive()) { float W = std::max(34.f, hw * 1.7f), k = clamp01(showHp); Rect r{at.x - W / 2, at.y - h - 16, W, 5}; g.rect(r.inflated(1.5f), {0, 0, 0, 0.6f * k}); g.rect({r.x, r.y, W * clamp01(hp / maxHp), 5}, {1, 0.55f, 0.3f, k}); }
    (void)w;
}
