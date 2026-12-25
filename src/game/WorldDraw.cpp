#include "game/World.h"

void World::draw(float alpha) {
    Gfx& g = gfx; Vec2 tl = cam.topLeft(alpha, cfg.shake); float ahead = hitstop > 0 ? 0 : (alpha - 1) / 120.f; float swap = clamp01(worldSwap);
    view.drawBackground(g, room, tl + Vec2{Gfx::VW / cam.zoom / 2, Gfx::VH / cam.zoom / 2}, time, swap);
    g.setWorldView(tl, cam.zoom);
    view.drawBack(g, room, time); fx.draw(g, false, ahead); drawObjects(alpha, false);
    for (auto& a : actors) if (!a->boss) a->draw(*this, g, alpha);
    for (auto& a : actors) if (a->boss) a->draw(*this, g, alpha);
    for (auto& p : combat.projs) if (p.phantom) if (Actor* o = byUid(p.owner)) {   // charging after-images of the owner
        Vec2 at = lerp(p.prev, p.p, alpha); if (p.age < p.delay) { g.line(at, at + p.v.norm() * 1600, 2 + 3 * p.age / p.delay, o->rig.glow.alpha(0.5f * p.age / p.delay), Blend::Add); }
        RigDraw d; d.feet = at + Vec2{0, o->h * 0.5f}; d.face = p.v.x > 0 ? 1 : -1; d.time = time; d.air = true; d.alpha = p.age < p.delay ? 0.5f * p.age / p.delay : 0.85f; d.tint = lerp(o->rig.glow, {1, 1, 1, 1}, 0.4f); RigPose ps; ps.arm = 0; ps.lean = 0.6f; o->rig.draw(g, ps, d); }
    view.drawTiles(g, room, time); combat.drawZones(*this, g); player.draw(*this, g, alpha); drawPickups(alpha); combat.draw(*this, g, alpha); view.drawFront(g, room, time); fx.draw(g, true, ahead);
    drawLighting(alpha);
    // Weather haze and vignette sit above the lit scene.
    g.setScreenView(); Color f = room.biome->fog; g.quad({0, 0}, {1280, 0}, {1280, 720}, {0, 720}, f.alpha(0.02f), f.alpha(0.02f), f.alpha(0.13f), f.alpha(0.13f));
    if (swap > 0) g.rect({0, 0, 1280, 720}, {1, 0.55f, 0.9f, 0.10f * swap}, Blend::Add);
    float hurtV = pf.hp <= 1 && !player.dead ? 0.24f + 0.1f * std::sin(time * 5) : 0; Color v0{hurtV * 1.2f, 0, 0, 0}, v1{hurtV * 0.9f, 0, 0.02f, 0.3f + hurtV};
    g.quad({0, 0}, {1280, 0}, {1280, 110}, {0, 110}, v1, v1, v0, v0); g.quad({0, 610}, {1280, 610}, {1280, 720}, {0, 720}, v0, v0, v1, v1); g.quad({0, 0}, {150, 0}, {150, 720}, {0, 720}, v1, v0, v0, v1); g.quad({1130, 0}, {1280, 0}, {1280, 720}, {1130, 720}, v0, v1, v1, v0);
    if (dev.on) drawDebug();
}
void World::drawLighting(float alpha) {
    Gfx& g = gfx; bool lamp = pf.abilities & AB_Lantern; Vec2 p = lerp(player.m.prevPos, player.m.pos, alpha) - Vec2{0, 34}; Color amb = lerp(room.biome->ambient, {1, 1, 1, 1}, 0.38f); float dk = std::max(room.dark ? 1.f : 0.f, clamp01(darkness)); if (lamp) dk *= 0.55f;
    amb = lerp(amb, Color{0.05f, 0.05f, 0.09f, 1}, dk * 0.93f); if (worldSwap > 0) amb = lerp(amb, Color{1, 0.8f, 0.95f, 1}, clamp01(worldSwap) * 0.6f);
    float hp = clamp01((float)pf.hp / pf.maxHp()), fl = 1 + 0.03f * std::sin(time * 13) + 0.02f * std::sin(time * 29); float r = (lamp ? 430.f : dk > 0.3f ? 230.f : 340.f) * (0.8f + 0.2f * hp) * fl;
    if (!player.dead) { g.light(p, r, {0.85f, 0.68f, 0.48f, 1}); g.light(p, r * 0.45f, {0.5f, 0.42f, 0.32f, 1}); }
    if (player.ward > 0) g.light(p, 260, {0.6f, 0.5f, 0.3f, 1});
    g.applyLights(amb);
}
void World::drawDebug() {
    Gfx& g = gfx; g.setWorldView(cam.topLeft(1, cfg.shake), cam.zoom);
    if (dev.tiles) { Vec2 o = g.viewOrigin(); for (int y = (int)(o.y / TILE); y < o.y / TILE + 24; y++) for (int x = (int)(o.x / TILE); x < o.x / TILE + 41; x++) { char c = room.grid.at(x, y); if (c == '.') continue; Color k = TileGrid::isSolid(c) ? Color{0.3f, 0.6f, 1, 0.18f} : TileGrid::isHazard(c) ? Color{1, 0.2f, 0.2f, 0.35f} : TileGrid::isPlatform(c) ? Color{0.4f, 1, 0.5f, 0.3f} : Color{1, 1, 0.3f, 0.15f}; g.rect({x * TILE + 1, y * TILE + 1, 30, 30}, k); } for (auto& d : room.doors) g.frame(d.r, 2, {1, 0.6f, 0, 0.9f}); if (room.hasArena) g.frame(room.arena, 2, {1, 0, 1, 0.6f}); }
    if (dev.hitboxes) {
        g.frame(player.m.box(), 1.5f, {0.3f, 0.8f, 1, 0.9f}); g.frame(player.hurtBox(), 1.5f, {0.4f, 1, 0.4f, 0.9f}); for (auto& a : actors) g.frame(a->hurtBox(), 1.5f, a->hittable() ? Color{0.4f, 1, 0.4f, 0.9f} : Color{0.6f, 0.6f, 0.6f, 0.6f});
        for (auto& s : combat.shapes) { Color c = s.player ? Color{1, 0.9f, 0.2f, 0.5f} : Color{1, 0.2f, 0.2f, 0.6f}; g.line(s.a, s.b, s.r * 2, c.fade(0.4f)); g.ring(s.b, s.r, 1.5f, c); } for (auto& p : combat.projs) g.ring(p.p, p.r, 1.5f, p.player ? Color{1, 0.9f, 0.2f, 0.8f} : Color{1, 0.2f, 0.2f, 0.9f});
        for (auto& z : combat.zones) { Color c = z.live() ? Color{1, 0.1f, 0.1f, 0.9f} : Color{1, 0.6f, 0.1f, 0.5f}; if (z.kind == Zone::Beam) g.line(z.a, z.b, 2, c); else if (z.kind == Zone::Circle || z.kind == Zone::Slow) g.ring(z.a, z.r, 2, c); else g.frame(z.box, 2, c); }
    }
    if (dev.info) for (auto& a : actors) { std::string s = a->id + " " + actorStateName(a->state) + (a->act ? ":" + (*a->act)["do"].str() : ""); g.text(s, {a->pos.x, a->pos.y - a->h - 40}, 14, {1, 1, 0.6f, 1}, Align::Center); g.text(std::to_string((int)a->hp) + "/" + std::to_string((int)a->maxHp) + " poise " + std::to_string((int)a->poiseDmg) + "/" + std::to_string((int)a->poise), {a->pos.x, a->pos.y - a->h - 26}, 13, {0.8f, 1, 0.8f, 1}, Align::Center); }
    g.setScreenView();
}
