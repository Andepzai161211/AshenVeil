// Rites: the player's ember-fuelled special abilities.
#include "game/World.h"

void Player::castRite(World& w) {
    if (w.pf.rites.empty()) { return; }
    const std::string id = w.pf.rites[(size_t)w.pf.rite % w.pf.rites.size()]; float cost = w.data.progress["rites"][id].num("cost", 33) * (w.pf.wears("overclock") ? 0.75f : 1);
    if (w.pf.ember < cost) { w.sound("error", m.pos, 0.4f); return; }
    w.pf.ember -= cost; riteCast = id; riteT = 0.34f; endMove(); shotDone = false; w.sound("rite", m.pos, 0.7f);
    if (!m.grounded) m.vel.y = std::min(m.vel.y, -60.f);
}
void Player::stepRite(World& w, float dt) {
    if (riteT <= 0) return;
    riteT -= dt; if (!m.grounded) m.vel.y = std::min(m.vel.y, 40.f);
    if (shotDone || riteT > 0.22f) return;
    shotDone = true; float power = w.pf.weaponPower(weapon->id) * (w.pf.wears("nullsong") ? 1.5f : 1) * (w.pf.wears("voidheart") ? 1.4f : 1); Vec2 c = center();
    if (riteCast == "lance") {
        Proj& p = w.combat.shoot(c + Vec2{m.facing * 20.f, 0}, {m.facing * 1250.f, 0}, "flame", 22, 0.9f); p.player = true; p.dmg = 34 * power; p.pierce = true; p.stagger = 2.5f; p.unbreakable = true;
        m.vel.x -= m.facing * 260; w.sound("launch", c, 0.7f); w.shake(0.18f);
    } else if (riteCast == "nova") {
        Zone& z = w.combat.zone(Zone::Circle, "fire", 0, 0.16f); z.a = c; z.r = 165; z.dmg = 40 * power; z.player = true; w.shake(0.35f); w.flash({1, 0.7f, 0.3f, 1}, 0.2f);
        for (auto& p : w.combat.projs) if (!p.player && dist(p.p, c) < 210) p.dead = true;
        inv = std::max(inv, 0.3f);
    } else if (riteCast == "wisps") {
        for (int i = 0; i < 5; i++) { Proj& p = w.combat.shoot(c, fromAngle(-PI / 2 + (i - 2) * 0.55f, 380), "soul", 10, 3.2f); p.player = true; p.dmg = 11 * power; p.home = 7.5f; p.ghost = true; }
        w.sound("summon", c, 0.5f, 1.4f);
    } else if (riteCast == "pillar") {
        for (int i = 0; i < 3; i++) { float x = m.pos.x + m.facing * (80.f + i * 92), fl = w.floorAt(x, m.pos.y - 60); if (fl - m.pos.y > 240) fl = m.pos.y; Zone& z = w.combat.zone(Zone::Rise, "ice", 0.05f + i * 0.09f, 0.4f); z.box = {x - 32, fl - 150, 64, 150}; z.dmg = 26 * power; z.player = true; }
        w.shake(0.2f);
    } else { ward = 6; w.fx.ring(c, 90, 30, 0.4f, {1, 0.85f, 0.5f, 1}, 8); w.sound("quest", c, 0.4f, 1.3f); }
}
