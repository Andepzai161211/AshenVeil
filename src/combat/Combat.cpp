#include "combat/Combat.h"
#include "game/World.h"

const Style& styleOf(const std::string& n) {
    // cell, size, stretch, spin, light, additive, oriented along its flight, colour
    static const std::unordered_map<std::string, Style> S = {
        {"mud", {Fx::Rock, 2.4f, 1, 6, 0, false, false, hex(0x8a7a52)}}, {"thorn", {Fx::Shard, 3.2f, 1.6f, 0, 40, false, true, hex(0xb8e070)}},
        {"soul", {Fx::Flame, 3.2f, 1, 0, 120, true, false, hex(0x80e8ff)}}, {"shard", {Fx::Shard, 3.2f, 1.5f, 0, 90, true, true, hex(0xd8a0ff)}},
        {"bolt", {Fx::Bolt, 3.4f, 2.2f, 0, 110, true, true, hex(0xffc060)}}, {"spark", {Fx::Star, 3.2f, 1, 9, 100, true, false, hex(0x80f0ff)}},
        {"petal", {Fx::Blossom, 3.0f, 1, 5, 50, false, false, hex(0xff9ac0)}}, {"frost", {Fx::Snow, 3.0f, 1, 4, 80, true, false, hex(0xa8f0ff)}},
        {"icicle", {Fx::Shard, 3.4f, 2, 0, 70, false, true, hex(0xc8f4ff)}}, {"fire", {Fx::Flame, 3.6f, 1.2f, 0, 150, true, false, hex(0xff8a30)}},
        {"flame", {Fx::SlashWide, 3.4f, 1, 0, 150, true, true, hex(0xffa040)}}, {"magma", {Fx::Disc, 2.6f, 1, 0, 150, true, false, hex(0xff6a20)}},
        {"shade", {Fx::Smoke1, 3.6f, 1, 3, 40, true, false, hex(0xb080ff)}}, {"gold", {Fx::Star, 3.0f, 1, 5, 100, true, false, hex(0xffe080)}},
        {"void", {Fx::Ring, 3.0f, 1, 2, 80, true, false, hex(0x60ffe0)}}, {"paper", {Fx::White, 2.4f, 1, 6, 0, false, false, hex(0xf0e8d0)}},
        {"water", {Fx::Bubble, 3.2f, 1, 0, 50, true, false, hex(0x90d8f0)}}, {"lamp", {Fx::Flame, 3.4f, 1, 0, 170, true, false, hex(0xffc060)}},
        {"stone", {Fx::Rock, 2.8f, 1, 5, 0, false, false, hex(0x9a92a0)}}, {"leaf", {Fx::Leaf, 3.2f, 1, 7, 0, false, false, hex(0xb0c870)}},
        {"bone", {Fx::Bone, 3.6f, 1, 14, 0, false, false, hex(0xe8e0c8)}}, {"gear", {Fx::Gear, 3.2f, 1, 12, 40, false, false, hex(0xd8a050)}},
        {"moon", {Fx::Moon, 3.2f, 1, 13, 110, true, false, hex(0xd8f0ff)}}, {"star", {Fx::Star, 3.4f, 1, 4, 120, true, false, hex(0xfff0b0)}},
        {"dream", {Fx::Star, 3.2f, 1, 3, 120, true, false, hex(0xffa8f0)}}, {"feather", {Fx::Feather, 3.8f, 1.4f, 0, 0, false, true, hex(0xf0e0b0)}},
        {"sound", {Fx::Ring, 3.0f, 1, 0, 60, true, false, hex(0xffe0a0)}}, {"snow", {Fx::Snow, 3.2f, 1, 3, 40, false, false, hex(0xf0faff)}},
        {"anvil", {Fx::Anvil, 3.0f, 1, 0, 60, false, false, hex(0xc88868)}}, {"prism", {Fx::Shard, 3.2f, 1.6f, 0, 110, true, true, hex(0xa0f0ff)}},
        {"root", {Fx::Shard, 3.0f, 2, 0, 0, false, true, hex(0x90a868)}}, {"ice", {Fx::Shard, 3.0f, 2, 0, 80, false, true, hex(0xb0ecff)}},
        {"crystal", {Fx::Shard, 3.0f, 2, 0, 90, false, true, hex(0xc090ff)}}, {"hand", {Fx::Hand, 3.6f, 1, 0, 50, false, true, hex(0xb098e0)}},
        {"ash", {Fx::Smoke2, 3.6f, 1, 2, 50, true, false, hex(0xffd8b8)}}, {"wave", {Fx::Flame, 3.2f, 1, 0, 80, true, false, hex(0xffd0a0)}}};
    auto it = S.find(n); return it == S.end() ? S.at("spark") : it->second;
}

Proj& Combat::shoot(Vec2 p, Vec2 v, const std::string& st, float r, float life) {
    Proj q; q.p = q.prev = p; q.v = v; q.st = &styleOf(st); q.r = r; q.life = life; q.rot = v.angle(); newP.push_back(q); return newP.back();
}
Zone& Combat::zone(Zone::Kind k, const std::string& st, float delay, float active) {
    Zone z; z.kind = k; z.st = &styleOf(st); z.delay = delay; z.active = active; newZ.push_back(z); return newZ.back();
}
static Actor* nearest(World& w, Vec2 p, float range) {
    Actor* best = nullptr; float d = range;
    for (auto& a : w.actors) if (a->hittable()) { float l = dist(a->center(), p); if (l < d) { d = l; best = a.get(); } }
    return best;
}
void Combat::impact(World& w, Proj& p) {
    if (p.dead) return;
    p.dead = true; w.fx.burst(p.p, 6, 130, p.st->c, Fx::Disc, 0.35f, 6);
    if (p.blast > 0) {
        Zone& z = zone(Zone::Circle, "fire", 0, 0.12f); z.a = p.p; z.r = p.blast; z.player = p.player; z.dmg = p.dmg; z.st = p.st; z.sounded = true;
        w.fx.ring(p.p, 10, p.blast, 0.3f, p.st->c, 10); w.fx.burst(p.p, 14, 300, p.st->c, Fx::Flame, 0.45f, 16); w.sound("explosion", p.p, 0.6f); w.shake(0.12f);
    }
    if (p.pool) { float fl = w.floorAt(p.p.x, p.p.y - 20); if (fl - p.p.y < 60) { Zone& z = zone(Zone::Box, "fire", 0.05f, 2.2f); z.st = p.pool; z.box = {p.p.x - 34, fl - 22, 68, 22}; z.sounded = true; } }
}

void Combat::step(World& w, float dt) {
    // New entries join between iterations, so references held by callers stay valid while they configure them.
    auto merge = [&] { for (auto& p : newP) projs.push_back(std::move(p)); for (auto& z : newZ) zones.push_back(std::move(z)); newP.clear(); newZ.clear(); };
    merge();
    for (auto& s : shapes) s.t -= dt;
    std::erase_if(shapes, [](auto& s) { return s.t <= 0; });
    const TileGrid& g = w.room.grid; Rect bounds{-300, -400, g.width() + 600, g.height() + 700}; Player& pl = w.player;
    for (auto& p : projs) {
        p.prev = p.p; p.age += dt; if (p.dead) continue;
        if (p.age > p.life || !bounds.contains(p.p)) { if (p.blast > 0 && p.age > p.life) impact(w, p); p.dead = true; continue; }
        Actor* own = p.owner ? w.byUid(p.owner) : nullptr; Vec2 home = p.player ? pl.center() : own ? own->center() : p.p;
        if (p.orbitR > 0) {
            if (!p.player && !(own && own->alive())) { p.dead = true; continue; }
            p.orbitA += p.orbitW * dt; float r = p.orbitR * easeOut(std::min(1.f, p.age * 2)); p.p = home + fromAngle(p.orbitA, r); p.rot += 3 * dt;
            if (p.v.x > 0) p.orbitR += p.v.x * dt;
        } else if (p.age >= p.delay) {
            if (p.home > 0 && p.age < p.life * 0.75f) {
                Vec2 target = p.p + p.v; if (p.player) { if (Actor* a = nearest(w, p.p, 560)) target = a->center(); } else target = pl.center();
                float want = (target - p.p).angle(), cur = p.v.angle(), s = p.v.len(); p.v = fromAngle(cur + clampf(wrapAngle(want - cur), -p.home * dt, p.home * dt), s);
            }
            if (p.turnAt > 0) {                             // boomerang: slow, turn, and come back
                if (p.age > p.turnAt) { Vec2 d = home - p.p; p.v = p.v + d.norm() * 2600 * dt; float s = p.v.len(); if (s > 760) p.v *= 760 / s; if (p.age > p.turnAt + 0.25f && d.len() < 46) { p.dead = true; continue; } }
                else p.v *= std::exp(-1.3f * dt);
            }
            p.v.y += p.grav * dt; if (p.accel != 0) p.v = p.v + p.v.norm() * p.accel * dt;
            p.p += p.v * dt;
        } else if (own && p.delay < 90) { p.p += own->vel * dt; }
        p.rot = p.st->orient ? p.v.angle() : p.rot + p.st->spin * dt;
        if (p.wave) {                                       // ground shockwave: hugs the floor, dies at walls and ledges
            float fl = g.floorBelow({p.p.x, p.p.y - 30}, 90); if (fl > p.p.y + 40 || g.solid((int)std::floor((p.p.x + signf(p.v.x) * 14) / TILE), (int)std::floor((fl - 12) / TILE))) { impact(w, p); continue; }
            p.p.y = fl - p.r; if (w.rng.chance(dt * 26)) w.fx.dust({p.p.x, fl}, -signf(p.v.x), 1);
        } else if (!p.ghost && p.orbitR <= 0 && TileGrid::isSolid(g.atPoint(p.p))) {
            if (p.player && g.atPoint(p.p) == Tile::Break) w.breakTiles((int)(p.p.x / TILE), (int)(p.p.y / TILE), Tile::Break, p.v.norm());
            if (p.bounces > 0) {
                p.bounces--; bool hx = TileGrid::isSolid(g.atPoint({p.p.x, p.prev.y})), hy = TileGrid::isSolid(g.atPoint({p.prev.x, p.p.y}));
                if (hx || !hy) p.v.x = -p.v.x; if (hy) p.v.y = -p.v.y; p.p = p.prev; w.sound("hit2", p.p, 0.25f, 1.6f);
            } else { p.p = p.prev; impact(w, p); }
            if (p.dead) continue;
        }
        if (p.player) {
            for (auto& a : w.actors) {
                if (!a->hittable() || !circleRect(p.p, p.r, a->hurtBox()) || std::find(p.hits.begin(), p.hits.end(), a->uid) != p.hits.end()) continue;
                HitInfo h; h.dmg = p.dmg; h.dir = p.orbitR > 0 ? (a->center() - pl.center()).norm() : p.v.norm(); h.kb = 130; h.stagger = p.stagger; h.at = p.p; h.color = p.st->c; h.hitstop = 0.02f; h.ember = 2;
                a->hit(w, h); p.hits.push_back(a->uid); if (!p.pierce) { impact(w, p); break; }
            }
        } else if (p.age > 0.05f && circleRect(p.p, p.r * 0.85f, pl.hurtBox())) {
            bool landed = pl.hurt(w, p.p - p.v * 0.02f, p.dmg); if (landed && p.pull && own) pl.m.stun(0.3f, (own->center() - pl.center()).norm() * 820); if (landed && !p.pierce && p.orbitR <= 0 && !p.wave) impact(w, p);
        }
        if (p.st->add && w.rng.chance(dt * 16)) { Particle q; q.p = p.p; q.v = p.v * -0.05f; q.max = 0.3f; q.size0 = p.r * 1.3f; q.c0 = p.st->c.alpha(0.6f); q.c1 = p.st->c.alpha(0); q.add = true; q.front = false; w.fx.spawn(q); }
    }
    for (auto& z : zones) {
        if (z.dead) continue;
        z.age += dt; if (z.wait > 0) { z.wait -= dt; z.age = 0; continue; }
        if (z.follow) if (Actor* o = w.byUid(z.owner)) { if (!o->alive()) { z.dead = true; continue; } Vec2 d = o->center() + z.offset - z.a; z.a += d; z.b += d; }
        if (z.spin != 0 && z.live()) { Vec2 d = z.b - z.a; z.b = z.a + fromAngle(d.angle() + z.spin * dt, d.len()); }
        if (z.age >= z.delay + z.active) { z.dead = true; continue; }
        if (!z.live()) continue;
        if (!z.sounded) {
            z.sounded = true; Vec2 c = z.kind == Zone::Box || z.kind == Zone::Rise || z.kind == Zone::Crush || z.kind == Zone::Flood ? z.box.center() : z.a;
            if (z.kind == Zone::Beam) w.sound("laser", c, 0.55f); else if (z.kind == Zone::Rise) w.sound("break", c, 0.35f, 1.2f); else if (z.kind == Zone::Crush) { w.sound("slamland", c, 0.8f); w.shake(0.25f); w.fx.dust({c.x, z.box.bottom()}, 0, 10); }
            else if (z.kind == Zone::Circle) { w.sound("explosion", c, 0.6f); w.fx.ring(c, z.r * 0.3f, z.r, 0.3f, z.st->c, 9); w.fx.burst(c, 12, z.r * 3, z.st->c, z.st->cell, 0.4f, 14); }
        }
        w.hurtInZone(z);
    }
    std::erase_if(projs, [](auto& p) { return p.dead; }); std::erase_if(zones, [](auto& z) { return z.dead; });
    merge();
}

bool Combat::strikeProjectiles(World& w, Vec2 a, Vec2 b, float r, bool reflect) {
    bool any = false;
    for (auto& p : projs) {
        if (p.player || p.dead || p.unbreakable || p.wave || pointSegment(p.p, a, b) > r + p.r) continue;
        any = true;
        if (reflect && p.orbitR <= 0) { p.player = true; p.v = -p.v * 1.4f; p.dmg = 14; p.age = 0; p.owner = 0; p.turnAt = 0; p.grav = 0; p.home = 5; w.sound("parry", p.p, 0.6f); w.fx.ring(p.p, 4, 40, 0.2f, p.st->c); }
        else { p.dead = true; w.fx.burst(p.p, 6, 160, p.st->c, Fx::Disc, 0.3f, 6); w.sound("hit2", p.p, 0.35f, 1.4f); }
    }
    return any;
}

void Combat::drawZones(World& w, Gfx& g) const {
    const Color warn{1, 0.35f, 0.25f, 1};
    for (auto& z : zones) {
        if (z.wait > 0) continue;
        Color c = z.st->c; float k = z.delay > 0 ? clamp01(z.age / z.delay) : 1, since = z.age - z.delay, left = z.delay + z.active - z.age, out = clamp01(left / 0.12f), pulse = 0.5f + 0.5f * std::sin(z.age * 22);
        bool live = z.live();
        switch (z.kind) {
        case Zone::Beam: {
            if (!live) { g.line(z.a, z.b, 1.5f + 2 * k, c.alpha(0.25f + 0.4f * k * pulse), Blend::Add); break; }
            float r = z.r * (0.75f + 0.25f * std::sin(z.age * 60)) * out * std::min(1.f, since * 22 + 0.3f);
            g.line(z.a, z.b, r * 3.4f, c.alpha(0.22f), Blend::Add); g.line(z.a, z.b, r * 1.7f, c.alpha(0.8f), Blend::Add); g.line(z.a, z.b, r * 0.7f, {1, 1, 1, 0.95f}, Blend::Add); g.glow(z.a, r * 3, c.alpha(0.6f));
            for (int i = 0; i < 6; i++) g.light(lerp(z.a, z.b, i / 5.f), 170, c.scaled(0.6f)); break; }
        case Zone::Circle:
            if (!live) { g.ring(z.a, z.r, 2, warn.alpha(0.3f + 0.4f * k), Blend::Add); g.fx(Fx::Glow, z.a, {z.r * 2.2f * k, z.r * 2.2f * k}, 0, c.alpha(0.25f), Blend::Add); if (z.st->cell == Fx::Ring || z.delay > 0.8f) g.fx(z.st->cell, z.a, {30 + 8 * pulse, 30 + 8 * pulse}, z.age, c, Blend::Add); }
            else { g.glow(z.a, z.r * 1.5f, c.alpha(0.7f * out)); g.fx(Fx::Burst, z.a, {z.r * 2.2f, z.r * 2.2f}, z.age * 3, c.alpha(out), Blend::Add); g.light(z.a, z.r * 2.4f, c); } break;
        case Zone::Rise: {                                   // spikes bursting out of the ground
            Rect b = z.box; float base = b.bottom();
            if (!live) { g.quad({b.x, base - 5}, {b.right(), base - 5}, {b.right(), base + 2}, {b.x, base + 2}, warn.alpha(0.2f + 0.5f * k), warn.alpha(0.2f + 0.5f * k), warn.alpha(0), warn.alpha(0), Blend::Add); g.quad({b.x + 4, b.y}, {b.right() - 4, b.y}, {b.right() - 4, base}, {b.x + 4, base}, c.alpha(0), c.alpha(0), c.alpha(0.14f * k), c.alpha(0.14f * k), Blend::Add); break; }
            float up = easeOutBack(std::min(1.f, since * 9)) * out; int n = std::max(1, (int)(b.w / 22));
            for (int i = 0; i < n; i++) { float x = b.x + (i + 0.5f) * b.w / n, h = b.h * up * (0.75f + 0.35f * hash01((int)x, i)); float a = (i - (n - 1) / 2.f) * 0.12f; g.fx(Fx::Shard, {x + std::sin(a) * h * 0.4f, base - h * 0.46f}, {h * 1.15f, 34}, -PI / 2 + a, c, z.st->add ? Blend::Add : Blend::Alpha); }
            if (z.st->light > 0) g.light({b.center().x, base - b.h * 0.5f}, z.st->light * 1.3f, c.scaled(0.7f)); break; }
        case Zone::Crush: {
            Rect b = z.box; if (!live) { g.rect({b.x, b.y, b.w, b.h}, c.alpha(0.06f + 0.1f * k * pulse), Blend::Add); g.rect({b.x, b.bottom() - 6, b.w, 6}, warn.alpha(0.3f + 0.5f * k), Blend::Add); g.fx(Fx::Hand, {b.center().x, b.y + 46 - 20 * k}, {b.w * 1.3f, b.w * 1.3f}, PI / 2, c.alpha(k)); }
            else g.fx(Fx::Hand, {b.center().x, lerp(b.y + 40, b.bottom() - b.w * 0.45f, easeIn(std::min(1.f, since * 11)))}, {b.w * 1.4f, b.w * 1.4f}, PI / 2, c.fade(out)); break; }
        case Zone::Flood: {
            Rect b = z.box; float lvl = live ? std::min(1.f, since * 1.6f) * clamp01(left / 0.6f) : 0; float y = b.bottom() - b.h * lvl;
            if (!live) { g.quad({b.x, b.bottom() - b.h}, {b.right(), b.bottom() - b.h}, {b.right(), b.bottom()}, {b.x, b.bottom()}, warn.alpha(0), warn.alpha(0), warn.alpha(0.15f + 0.3f * k * pulse), warn.alpha(0.15f + 0.3f * k * pulse), Blend::Add); g.line({b.x, b.y}, {b.right(), b.y}, 2, warn.alpha(0.3f * k), Blend::Add); break; }
            for (float x = b.x; x < b.right() - 1; x += 32) { float x2 = std::min(x + 32, b.right()), h0 = std::sin(x * 0.04f + z.age * 4) * 5, h1 = std::sin(x2 * 0.04f + z.age * 4) * 5; Color d = c.scaled(0.5f).alpha(0.75f); g.quad({x, y + h0}, {x2, y + h1}, {x2, b.bottom()}, {x, b.bottom()}, c.alpha(0.85f), c.alpha(0.85f), d, d); }
            for (float x = b.x + 80; x < b.right(); x += 200) g.light({x, y}, 220, c.scaled(0.6f)); break; }
        case Zone::Slow: g.fx(Fx::Ring, z.a, {z.r * 2, z.r * 2}, z.age, c.alpha((live ? 0.8f : 0.3f * k) * out), Blend::Add); g.glow(z.a, z.r * 1.2f, c.alpha((live ? 0.4f : 0.12f) * out)); for (int i = 0; i < 5; i++) g.fx(Fx::Moon, z.a + fromAngle(i * TAU / 5 + z.age * 0.7f, z.r * 0.7f), {22, 22}, z.age, c.alpha(0.6f * out), Blend::Add); break;
        default: {                                           // Box: burning ground, generic areas
            Rect b = z.box; if (!live) { g.rect(b, warn.alpha(0.08f + 0.16f * k * pulse), Blend::Add); break; }
            int n = std::max(1, (int)(b.w / 18)); for (int i = 0; i < n; i++) { float x = b.x + (i + 0.5f) * b.w / n, h = (26 + 12 * std::sin(z.age * 11 + i * 2.3f)) * std::min(1.f, left * 3); g.fx(z.st->cell == Fx::Flame || z.st->cell == Fx::Disc ? Fx::Flame : z.st->cell, {x, b.bottom() - h * 0.42f}, {h, h * 1.2f}, std::sin(z.age * 7 + i) * 0.2f, c.alpha(0.85f), Blend::Add); }
            g.light(b.center(), 120, c.scaled(0.6f)); }
        }
    }
    (void)w;
}
void Combat::draw(World& w, Gfx& g, float alpha) const {
    for (int add = 0; add < 2; add++) for (auto& p : projs) {
        if (p.st->add != (add == 1)) continue;
        Vec2 at = lerp(p.prev, p.p, alpha); if (!g.visible(Rect::around(at, 90, 90))) continue;
        float s = p.r * p.st->size * (p.age < 0.1f ? 0.4f + p.age * 6 : 1), fadeOut = clamp01((p.life - p.age) * 6); Color c = p.player ? p.st->c : p.st->c;
        if (!p.player) g.glow(at, p.r * 2.6f, Color{1, 0.35f, 0.3f, 0.3f * fadeOut});          // hostile shots carry a warm halo
        else g.glow(at, p.r * 2.6f, c.alpha(0.4f * fadeOut));
        if (p.wave) { for (int i = 0; i < 3; i++) g.fx(Fx::Flame, at + Vec2{-signf(p.v.x) * i * 12.f, 2.f * i}, {p.r * (2.4f - i * 0.4f), p.r * (3.2f - i * 0.6f)}, signf(p.v.x) * 0.35f, c.fade(fadeOut * (1 - i * 0.28f)), Blend::Add); }
        else g.fx(p.st->cell, at, {s * p.st->stretch, s}, p.rot, c.fade(fadeOut), p.st->add ? Blend::Add : Blend::Alpha);
        if (p.st->add && !p.wave) g.fx(Fx::Glow, at, {p.r * 1.6f, p.r * 1.6f}, 0, {1, 1, 1, 0.7f * fadeOut}, Blend::Add);
        if (p.st->light > 0) g.light(at, p.st->light, c.scaled(0.8f));
    }
    (void)w;
}
