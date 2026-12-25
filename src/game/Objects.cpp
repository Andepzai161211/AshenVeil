// Things in rooms: hearths, people, gates, levers, braziers, crystals, crushers, items and the player's lost purse.
#include "game/World.h"

static bool near(Vec2 a, Vec2 b, float dx, float dy) { return std::fabs(a.x - b.x) < dx && std::fabs(a.y - b.y) < dy; }

std::string World::interactLabel() const {
    if (focusNpc >= 0) return "Talk";
    if (focusObj < 0) return "";
    const RoomObject& o = room.objects[(size_t)focusObj]; if (o.type == "hearth") return o.on ? "Rest" : "Kindle"; if (o.type == "lore") return "Read"; if (o.type == "lever") return "Pull"; if (o.type == "portal") return pf.abilities & AB_LucidEye ? "Enter the dream" : "Examine"; if (o.type == "gate") return "Examine";
    return "";
}
void World::interact() {
    if (focusNpc >= 0) { Npc& n = npcs[(size_t)focusNpc]; n.face = player.m.pos.x > n.pos.x ? 1 : -1; events.push_back({WorldEvent::Talk, n.id}); return; }
    if (focusObj < 0) return; RoomObject& o = room.objects[(size_t)focusObj];
    if (o.type == "hearth") { rest(); player.anim.play("sit"); events.push_back({WorldEvent::Hearth, room.id()}); }
    else if (o.type == "lore") { o.on = true; setFlag("lore_" + room.id()); sound("page", o.pos, 0.7f); events.push_back({WorldEvent::Lore, data.loreText(room.id())}); }
    else if (o.type == "lever" && !o.on) { o.on = true; sound("lever", o.pos, 0.9f); shake(0.15f); setFlag(o.flag); saveRequested = true; }
    else if (o.type == "portal") { if (pf.abilities & AB_LucidEye) { beginTransition(o.arg, -3); sound("portal", o.pos, 0.9f); } else { toast("A door for eyes that can see dreams.", 12); sound("error", o.pos, 0.4f); } }
    else if (o.type == "gate") { std::string m = o.need == "seal3" ? "Three flames are missing: the Garden, the Winter and the Deep." : o.need == "throne" ? "It asks for the Duke's Key and the King's Brand." : o.need == "vault" ? "Three cold braziers feed this door." : "It opens from the other side."; toast(m, 53); sound("error", o.pos, 0.35f); }
}
bool World::strikeObjects(Vec2 a, Vec2 b, float r) {
    bool any = false;
    for (auto& o : room.objects) {
        if (o.type == "lever" && !o.on && pointSegment(o.pos - Vec2{0, 24}, a, b) < r + 24) { o.on = true; sound("lever", o.pos, 0.9f); shake(0.2f); fx.sparks(o.pos - Vec2{0, 26}, {0, -1}, 8, {1, 0.85f, 0.5f, 1}); setFlag(o.flag); saveRequested = true; any = true; }
        if (o.type == "brazier" && !o.on && pointSegment(o.pos - Vec2{0, 40}, a, b) < r + 28) {
            o.on = true; any = true; sound("hearth", o.pos, 0.7f, 1.3f); fx.burst(o.pos - Vec2{0, 46}, 18, 220, {1, 0.7f, 0.3f, 1}, Fx::Flame, 0.7f, 14, -160);
            bool all = true; int lit = 0; for (auto& q : room.objects) if (q.type == "brazier" && q.arg == o.arg) { all &= q.on; lit += q.on; } if (all) { setFlag(o.arg); toast("A sealed door grinds open.", 53); saveRequested = true; } else toast(std::to_string(lit) + " of 3 braziers lit", 59);
        }
        if (o.type == "crystal" && o.t <= 0 && pointSegment(o.pos - Vec2{0, 70}, a, b) < r + 22) { o.t = 2.4f; player.m.refreshAir(); any = true; sound("crystal", o.pos, 0.6f); fx.burst(o.pos - Vec2{0, 70}, 14, 240, room.biome->accent, Fx::Shard, 0.5f, 12); }
    }
    return any;
}

void World::stepObjects(float dt) {
    Vec2 p = player.m.pos; focusObj = focusNpc = -1; bool calm = !player.dead && !player.talking && player.m.grounded && bossState != Boss::Fight && bossState != Boss::Intro && transDir <= 0; float best = 70;
    for (size_t i = 0; i < npcs.size(); i++) { Npc& n = npcs[i]; n.t += dt; if (near(p, n.pos, 220, 120)) n.face = p.x > n.pos.x ? 1 : -1; float d = std::fabs(p.x - n.pos.x); if (calm && near(p, n.pos, 66, 60) && d < best) { best = d; focusNpc = (int)i; } }
    for (size_t i = 0; i < room.objects.size(); i++) {
        RoomObject& o = room.objects[i]; o.t = std::max(0.f, o.t - dt);
        if (calm && focusNpc < 0 && (o.type == "hearth" || o.type == "lore" || o.type == "portal" || (o.type == "lever" && !o.on)) && near(p, o.pos, 52, 60)) { float d = std::fabs(p.x - o.pos.x); if (d < best) { best = d; focusObj = (int)i; } }
        if (o.type == "gate" && o.on) {
            Vec2 c = o.r.center(); bool close = std::fabs(p.x - c.x) < o.r.w / 2 + 64 && std::fabs(p.y - 28 - c.y) < o.r.h / 2 + 64;
            if (close) { bool ok = o.need == "seal3" ? pf.has("seal_bloom") && pf.has("seal_frost") && pf.has("seal_ember") : o.need == "throne" ? pf.has("key_throne") && pf.has("kings_brand") : false; if (ok) { setFlag(o.flag); saveRequested = true; } else if (calm && focusNpc < 0 && focusObj < 0) focusObj = (int)i; }
        } else if (o.type == "item" && !o.gone && !player.dead && near(p - Vec2{0, 28}, o.pos - Vec2{0, 26}, 32, 46)) {
            o.gone = true; setFlag("item_" + o.uid); fx.ring(o.pos - Vec2{0, 26}, 8, 110, 0.4f, {1, 0.85f, 0.5f, 1}, 9); fx.burst(o.pos - Vec2{0, 26}, 20, 220, {1, 0.85f, 0.5f, 1}, Fx::Star, 0.7f, 12); grant(o.arg); saveRequested = true;
        } else if (o.type == "crystal" && o.t <= 0 && !player.m.grounded && dist(player.center(), o.pos - Vec2{0, 70}) < 38) { o.t = 2.4f; player.m.refreshAir(); player.gainEmber(*this, 6); sound("crystal", o.pos, 0.5f, 1.15f); fx.burst(o.pos - Vec2{0, 70}, 14, 220, room.biome->accent, Fx::Shard, 0.5f, 12); fx.ring(o.pos - Vec2{0, 70}, 8, 70, 0.3f, room.biome->accent); }
        else if (o.type == "crusher") {
            // Hangs, shudders, drops, rests, then climbs back up.
            o.prevY = o.r.y; float top = o.pos.y, bottom = o.floor - o.r.h; o.phase += dt / 3.6f; if (o.phase > 1) o.phase -= 1; float k = o.phase, y = top; if (k < 0.42f) y = top + (k > 0.32f ? std::sin(time * 60) * 2 : 0); else if (k < 0.5f) y = lerp(top, bottom, easeIn((k - 0.42f) / 0.08f)); else if (k < 0.68f) y = bottom; else y = lerp(bottom, top, smooth((k - 0.68f) / 0.32f));
            if (o.prevY < bottom - 1 && y >= bottom - 1) { Vec2 at{o.r.center().x, o.floor}; sound("slamland", at, 0.6f, 0.9f); if (std::fabs(at.x - p.x) < 700) shake(0.16f); fx.dust(at, 1, 6); fx.dust(at, -1, 6); }
            o.r.y = y; Rect b = o.r.inflated(-5); if (b.overlaps(player.hurtBox())) { if (k >= 0.42f && k < 0.52f) player.hurt(*this, o.r.center(), 1, true); else { float side = p.x < o.r.center().x ? -1.f : 1.f; player.m.pos.x += side * 260 * dt; } }
            for (auto& a : actors) if (a->hittable() && !a->mini && k >= 0.42f && k < 0.52f && b.overlaps(a->box())) { HitInfo h; h.dmg = 60; h.at = a->center(); h.dir = {0, 1}; h.rite = true; if (std::fabs(o.vy - time) > 0.4f) { a->hit(*this, h); o.vy = time; } }
        }
    }
    if (pf.shadeRoom == room.id() && pf.shadeCash > 0 && dist(player.center(), pf.shadePos - Vec2{0, 30}) < 46 && !player.dead) { pf.cash += pf.shadeCash; toast("Recovered " + std::to_string(pf.shadeCash) + " Ashmarks", 57); pf.shadeCash = 0; pf.shadeRoom.clear(); sound("ability", player.m.pos, 0.6f, 1.2f); fx.burst(player.center(), 26, 300, {1, 0.7f, 0.35f, 1}, Fx::Flame, 0.8f, 14, -100); player.gainEmber(*this, 33); }
    if (pf.wears("lampkeeper") && rng.chance(dt * 3)) for (auto& o : room.objects) if (o.type == "item" && !o.gone && dist(o.pos, p) < 700) { Vec2 d = (o.pos - player.center()).norm(); Particle q; q.p = player.center() + d * 60; q.v = d * 90; q.max = 0.9f; q.size0 = 16; q.cell = Fx::Star; q.add = true; q.c0 = {1, 0.9f, 0.6f, 0.9f}; q.c1 = q.c0.alpha(0); fx.spawn(q); }
    if (input.pressed(Act::Interact) && calm) interact();
}

void World::drawObjects(float alpha, bool front) {
    Gfx& g = gfx; Tex icons = g.texture("ui/icons.png"), ts = g.texture("tilesets/" + room.biome->id + ".png"); auto icon = [&](int i, Vec2 at, float s, Color c = {}) { g.sprite(icons, {(i % 10) * 96.f + 0.5f, (i / 10) * 96.f + 0.5f, 95, 95}, at, {s, s}, 0, {0.5f, 0.5f}, c); };
    Color ac = room.biome->accent, stone = lerp(room.biome->edge, room.biome->rock, 0.35f), metal = hex(0xc89a58); auto lit = [&](Vec2 p, float r, Color c) { g.light(p, r, c); };
    if (front) return;
    for (auto& o : room.objects) {
        if (!g.visible({o.r.x - 160, std::min(o.r.y, o.pos.y) - 200, o.r.w + 320, o.r.h + 420}) && o.type != "crusher") continue; Vec2 p = o.pos;
        if (o.type == "hearth") {
            g.fx(Fx::Rock, p + Vec2{0, -3}, {92, 26}, 0, stone); for (int i = -2; i <= 2; i++) g.fx(Fx::Rock, p + Vec2{i * 17.f, -6.f - 3 * (2 - std::abs(i))}, {20, 17}, i * 0.8f, stone.scaled(1.15f)); for (int i : {-1, 1}) g.fx(Fx::Bar, p + Vec2{i * 5.f, -16}, {40, 9}, i * 0.55f, hex(0x4a3428));
            if (o.on) { for (int i = 0; i < 5; i++) { float f = 0.8f + 0.25f * std::sin(time * (9 + i * 2.3f) + i); g.fx(Fx::Flame, p + Vec2{(i - 2) * 9.f, -30.f - 9 * f + std::abs(i - 2) * 5.f}, {30 * f, 48 * f}, std::sin(time * 5 + i) * 0.14f, i % 2 ? hex(0xffc060) : hex(0xff7a28), Blend::Add); } g.glow(p - Vec2{0, 34}, 100 + 6 * std::sin(time * 8), {1, 0.55f, 0.2f, 0.55f}); lit(p - Vec2{0, 40}, 480, {1, 0.72f, 0.42f, 1}); if (rng.chance(0.1f)) { Particle q; q.p = p - Vec2{rng.range(-16, 16), 40}; q.v = {rng.range(-20, 20), rng.range(-130, -60)}; q.max = 1.1f; q.size0 = 5; q.add = true; q.c0 = {1, 0.7f, 0.3f, 1}; q.c1 = {1, 0.3f, 0.1f, 0}; fx.spawn(q); } }
            else { g.glow(p - Vec2{0, 18}, 34 + 5 * std::sin(time * 2), {1, 0.5f, 0.2f, 0.4f}); lit(p - Vec2{0, 20}, 150, {0.6f, 0.4f, 0.25f, 1}); }
        } else if (o.type == "lore") {
            g.quad(p + Vec2{-20, -58}, p + Vec2{20, -58}, p + Vec2{26, 2}, p + Vec2{-26, 2}, stone.scaled(1.2f), stone, stone.scaled(0.6f), stone.scaled(0.7f)); g.fx(Fx::Disc, p + Vec2{0, -58}, {48, 30}, 0, stone.scaled(1.2f)); float gl = o.on ? 0.35f : 0.75f + 0.25f * std::sin(time * 2.5f); for (int i = 0; i < 4; i++) g.rect({p.x - 13, p.y - 50 + i * 11, 26 - (i % 2) * 7.f, 2.5f}, ac.alpha(gl)); g.glow(p - Vec2{0, 32}, 48, ac.alpha(gl * 0.35f)); lit(p - Vec2{0, 34}, 170, ac.scaled(0.6f));
        } else if (o.type == "lever") {
            g.fx(Fx::Disc, p + Vec2{0, -4}, {36, 18}, 0, stone); float a = o.on ? 0.75f : -0.75f; Vec2 tip = p + Vec2{std::sin(a) * 34, -6 - std::cos(a) * 34}; g.line(p + Vec2{0, -6}, tip, 6, metal); g.fx(Fx::Disc, tip, {15, 15}, 0, o.on ? hex(0x9adf90) : hex(0xff9050)); g.glow(tip, 26, (o.on ? hex(0x9adf90) : hex(0xff9050)).alpha(0.5f)); lit(tip, 130, {0.8f, 0.6f, 0.4f, 1});
        } else if (o.type == "brazier") {
            g.line(p, p + Vec2{0, -30}, 7, metal.scaled(0.7f)); g.quad(p + Vec2{-20, -44}, p + Vec2{20, -44}, p + Vec2{10, -28}, p + Vec2{-10, -28}, metal, metal, metal.scaled(0.6f), metal.scaled(0.6f)); if (o.on) { for (int i = 0; i < 3; i++) g.fx(Fx::Flame, p + Vec2{(i - 1) * 9.f, -56}, {26, 36 + 6 * std::sin(time * 9 + i)}, 0, hex(0xffa040), Blend::Add); g.glow(p - Vec2{0, 54}, 64, {1, 0.6f, 0.25f, 0.5f}); lit(p - Vec2{0, 54}, 320, {1, 0.7f, 0.4f, 1}); } else g.fx(Fx::Smoke1, p + Vec2{std::sin(time) * 2, -56}, {24, 24}, time, {0.6f, 0.6f, 0.7f, 0.3f});
        } else if (o.type == "crystal") {
            Vec2 c = p - Vec2{0, 70 + std::sin(time * 2 + p.x) * 4}; if (o.t <= 0) { g.glow(c, 46, ac.alpha(0.5f)); g.fx(Fx::Shard, c, {48, 26}, -PI / 2, lerp(ac, {1, 1, 1, 1}, 0.3f)); g.fx(Fx::Star, c, {34, 34}, time, ac.alpha(0.7f), Blend::Add); lit(c, 200, ac); } else g.ring(c, 12, 2, ac.alpha(0.3f), Blend::Add);
        } else if (o.type == "item" && !o.gone) {
            Vec2 c = p - Vec2{0, 28 + std::sin(time * 2.4f + p.x) * 4}; ItemInfo in = data.item(o.arg); bool big = o.arg.rfind("weapon", 0) == 0 || o.arg.rfind("ability", 0) == 0 || o.arg.rfind("rite", 0) == 0 || o.arg.rfind("key", 0) == 0;
            if (big) { g.quad(p + Vec2{-26, -10}, p + Vec2{26, -10}, p + Vec2{34, 2}, p + Vec2{-34, 2}, stone.scaled(1.3f), stone.scaled(1.3f), stone.scaled(0.7f), stone.scaled(0.7f)); c.y -= 12; for (int i = 0; i < 6; i++) g.fx(Fx::Trail, c, {120, 10}, i * PI / 3 + time * 0.3f, hex(0xffd890, 0.16f), Blend::Add); }
            g.glow(c, big ? 60.f : 40.f, {1, 0.8f, 0.45f, 0.5f}); lit(c, big ? 300.f : 200.f, {1, 0.85f, 0.55f, 1}); if (o.arg.rfind("weapon:", 0) == 0) { Tex w = g.texture("weapons/" + Data::weaponId(o.arg.substr(7)) + ".png"); g.sprite(w, {0, 0, 320, 128}, c, {80, 32}, -0.7f + std::sin(time) * 0.05f); } else icon(in.icon, c, big ? 44.f : 32.f);
        } else if (o.type == "portal") {
            Vec2 c = p - Vec2{0, 66}; bool open = pf.abilities & AB_LucidEye; Color pc = open ? hex(0xffb8f0) : hex(0x8a80b0); for (int i = 0; i < 4; i++) g.fx(Fx::Ring, c, {96.f + i * 16, 130.f + i * 14}, time * (i % 2 ? 0.7f : -0.5f) + i, pc.alpha(open ? 0.7f - i * 0.14f : 0.18f), Blend::Add); g.fx(Fx::Glow, c, {130, 180}, 0, pc.alpha(open ? 0.7f : 0.2f), Blend::Add); if (open) for (int i = 0; i < 6; i++) g.fx(Fx::Star, c + fromAngle(time + i, 30 + 16 * std::sin(time * 1.3f + i)), {18, 18}, time, {1, 1, 0.9f, 0.8f}, Blend::Add); lit(c, 320, pc);
        } else if (o.type == "gate" || o.type == "bossgate") {
            if (!o.on) continue; Color gc = o.need == "vault" ? hex(0x80a8c0) : o.type == "bossgate" ? hex(0xd06848) : metal; bool wide = o.r.w > o.r.h; int n = std::max(1, (int)((wide ? o.r.w : o.r.h) / 16));
            for (int i = 0; i < n; i++) { float q = (i + 0.5f) / n; if (wide) g.line({o.r.x, o.r.y + 6 + (i % 2) * 14.f}, {o.r.right(), o.r.y + 6 + (i % 2) * 14.f}, 6, gc.scaled(0.8f)); else g.fx(Fx::Rock, {o.r.center().x, o.r.y + q * o.r.h}, {34, 20}, i * 0.7f, gc.scaled(0.75f + 0.2f * (i % 2))); } if (!wide) { g.line({o.r.center().x - 9, o.r.y}, {o.r.center().x - 9, o.r.bottom()}, 5, gc); g.line({o.r.center().x + 9, o.r.y}, {o.r.center().x + 9, o.r.bottom()}, 5, gc); }
            g.glow(o.r.center(), 44, gc.alpha(0.35f)); lit(o.r.center(), 170, gc.scaled(0.6f)); if (o.need == "seal3" || o.need == "throne") for (int i = 0; i < (o.need == "seal3" ? 3 : 2); i++) { static const char* s3[] = {"seal_bloom", "seal_frost", "seal_ember"}; static const char* s2[] = {"key_throne", "kings_brand"}; bool has = pf.has(o.need == "seal3" ? s3[i] : s2[i]); g.fx(Fx::Flame, {o.r.center().x, o.r.y + 30 + i * 40.f}, {24, 34}, 0, has ? hex(0xffb050) : hex(0x505060), Blend::Add); }
        } else if (o.type == "crusher") {
            float y = lerp(o.prevY, o.r.y, alpha); Rect r{o.r.x, y, o.r.w, o.r.h}; if (!g.visible({r.x, o.pos.y - 40, r.w, o.floor - o.pos.y + 80})) continue; g.line({r.x + 28, o.pos.y - 6}, {r.x + 28, y + 6}, 8, metal.scaled(0.6f)); g.line({r.right() - 28, o.pos.y - 6}, {r.right() - 28, y + 6}, 8, metal.scaled(0.6f));
            for (int ty = 0; ty < 3; ty++) for (int tx = 0; tx < 4; tx++) g.sprite(ts, {(tx + ty) % 4 * 64.f + 0.5f, 0.5f, 63, 63}, {r.x + (tx + 0.5f) * 32, y + (ty + 0.5f) * 32}, {32.5f, 32.5f}, 0, {0.5f, 0.5f}, {1.7f, 1.6f, 1.5f, 1}); g.frame(r, 4, metal.scaled(0.8f)); for (int i = 0; i < 4; i++) g.sprite(ts, {(i % 3) * 64.f + 0.5f, 4 * 64.f + 0.5f, 63, 63}, {r.x + 16 + i * 32.f, r.bottom() + 9}, {32, 22}, PI);
        }
    }
    for (auto& gp : room.phys.grapples) { if (!g.visible(Rect::around(gp, 60, 60))) continue; bool can = (pf.abilities & AB_Grapple) && dist(gp, player.center()) < data.motor.grappleRange && room.grid.lineOfSight(player.center(), gp); g.ring(gp, 13, 5, metal); g.fx(Fx::Disc, gp + Vec2{0, -16}, {10, 10}, 0, metal.scaled(0.8f)); g.glow(gp, can ? 40.f + 6 * std::sin(time * 6) : 22.f, hex(0xffd080, can ? 0.7f : 0.25f)); lit(gp, 130, {0.7f, 0.55f, 0.35f, 1}); }
    if (pf.shadeRoom == room.id() && pf.shadeCash > 0) { Vec2 c = pf.shadePos - Vec2{0, 34 + 5 * std::sin(time * 2)}; for (int i = 0; i < 3; i++) g.fx(Fx::Flame, c + Vec2{(i - 1) * 7.f, 0}, {30, 46 + 6 * std::sin(time * 7 + i)}, 0, i == 1 ? hex(0x90c8ff) : hex(0x5080d0), Blend::Add); icon(57, c + Vec2{0, 6}, 20); g.glow(c, 60, {0.4f, 0.65f, 1, 0.5f}); lit(c, 260, {0.5f, 0.7f, 1, 1}); }
    for (auto& n : npcs) if (g.visible(Rect::around(n.pos, 120, 160))) { RigDraw d; d.feet = n.pos; d.face = n.face; d.time = n.t; d.air = n.rig.plan == "flyer" || n.rig.plan == "floater" || n.rig.plan == "construct"; if (d.air && n.rig.plan != "floater") d.feet.y -= 26; RigPose ps; ps.arm = n.rig.weapon == "banner" || n.rig.weapon == "spear" ? -1.45f : 1.1f; ps.arm2 = 1.2f; ps.head = std::sin(n.t * 0.7f) * 0.06f; d.tint = {1.4f, 1.4f, 1.4f, 1}; g.fx(Fx::Glow, d.feet - Vec2{0, 36}, {130, 130}, 0, lerp(room.biome->fog, room.biome->sky1, 0.5f).alpha(0.3f), Blend::Add); n.rig.draw(g, ps, d); lit(n.pos - Vec2{0, 36}, 230, lerp(n.rig.glow, {1, 1, 1, 1}, 0.3f).scaled(0.8f)); }
}
void World::drawPickups(float alpha) { for (auto& c : pickups) { Vec2 p = lerp(c.prev, c.p, alpha) - Vec2{0, 6}; float s = 0.35f + 0.65f * std::fabs(std::cos(c.t * 7)); gfx.fx(Fx::Disc, p, {13 * s, 13}, 0, hex(0xe8b050)); gfx.fx(Fx::Disc, p, {7 * s, 7}, 0, hex(0xfff0b0)); gfx.glow(p, 13, {1, 0.75f, 0.3f, 0.35f}); } }
