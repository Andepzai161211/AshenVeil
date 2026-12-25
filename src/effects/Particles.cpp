#include "effects/Particles.h"

void Particles::spawn(const Particle& p) {
    // Ring buffer: when the pool is full the oldest particles are recycled.
    pool[cursor] = p; pool[cursor].life = p.max; cursor = (cursor + 1) % CAP;
}
void Particles::step(float dt) {
    count = 0;
    for (auto& p : pool) {
        if (p.life <= 0) continue;
        p.life -= dt; count++;
        p.v.y += p.grav * dt; if (p.drag > 0) p.v *= std::exp(-p.drag * dt);
        p.p += p.v * dt; p.rot += p.spin * dt;
    }
    auto age = [dt](auto& v, float lim) { for (auto& e : v) e.t += dt; std::erase_if(v, [lim](auto& e) { return e.t > lim; }); };
    for (auto& r : rings) r.t += dt;
    std::erase_if(rings, [](Ring& r) { return r.t >= r.max; });
    age(popups, 0.9f); age(arcs, 0.16f);
}
void Particles::draw(Gfx& g, bool front, float ahead) {
    // Two passes keep additive and alpha sprites in separate batches.
    for (int add = 0; add < 2; add++) for (auto& p : pool) {
        if (p.life <= 0 || p.front != front || p.add != (add == 1)) continue;
        float t = 1 - p.life / p.max, s = lerp(p.size0, p.size1, t); Vec2 at = p.p + p.v * ahead;
        if (!g.visible(Rect::around(at, s + 20, s + 20))) continue;
        Vec2 size{s, s}; float rot = p.rot;
        if (p.stretch > 0) { float l = p.v.len(); size.x = s + l * p.stretch; rot = p.v.angle(); }
        g.fx(p.cell, at, size, rot, lerp(p.c0, p.c1, t), p.add ? Blend::Add : Blend::Alpha);
    }
    if (!front) return;
    for (auto& r : rings) { float t = r.t / r.max; g.ring(r.p, lerp(r.r0, r.r1, easeOut(t)), r.w * (1 - t) + 1, r.c.fade(1 - t), Blend::Add); }
    for (auto& a : arcs) { float t = a.t / 0.16f; g.fx(Fx::Streak, a.p, {a.size * (1.1f + t), a.size * 0.34f * (1 - t)}, a.a, a.c.fade(1 - t), Blend::Add); g.fx(Fx::Star, a.p, {a.size * 0.5f, a.size * 0.5f}, a.a + t, a.c.fade((1 - t) * 0.8f), Blend::Add); }
    for (auto& p : popups) { float t = p.t / 0.9f; g.text(p.s, p.p + Vec2{0, -46 * easeOut(t)}, p.size * (1 + 0.5f * (1 - clamp01(p.t * 9))), p.c.fade(1 - easeIn(t)), Align::Center, Font::Bold); }
}
void Particles::burst(Vec2 at, int n, float speed, Color c, int cell, float life, float size, float grav, bool add) {
    for (int i = 0; i < n; i++) {
        Particle p; p.p = at; p.v = fromAngle(rng.range(0, TAU), speed * rng.range(0.25f, 1)); p.max = life * rng.range(0.5f, 1.1f); p.size0 = size * rng.range(0.6f, 1.4f); p.size1 = 0;
        p.c0 = c; p.c1 = c.alpha(0); p.cell = cell; p.add = add; p.grav = grav; p.drag = 2.2f; p.rot = rng.range(0, TAU); p.spin = rng.range(-6, 6); spawn(p);
    }
}
void Particles::sparks(Vec2 at, Vec2 dir, int n, Color c, float speed) {
    float a = dir.angle();
    for (int i = 0; i < n; i++) {
        Particle p; p.p = at; p.v = fromAngle(a + rng.range(-0.8f, 0.8f), speed * rng.range(0.3f, 1.2f)); p.max = rng.range(0.14f, 0.36f); p.size0 = rng.range(5, 10); p.size1 = 1; p.stretch = 0.035f;
        p.c0 = lerp(c, {1, 1, 1, 1}, 0.4f); p.c1 = c.alpha(0); p.cell = Fx::Streak; p.add = true; p.grav = 700; p.drag = 3; spawn(p);
    }
}
void Particles::dust(Vec2 at, float dir, int n, Color c) {
    for (int i = 0; i < n; i++) {
        Particle p; p.p = at + Vec2{rng.range(-8, 8), rng.range(-4, 1)}; p.v = {dir * rng.range(10, 90) + rng.range(-25, 25), rng.range(-60, -8)}; p.max = rng.range(0.25f, 0.6f);
        p.size0 = rng.range(8, 16); p.size1 = p.size0 * 2.1f; p.c0 = c.fade(0.7f); p.c1 = c.alpha(0); p.cell = Fx::Smoke1 + rng.irange(0, 2); p.drag = 3; p.rot = rng.range(0, TAU); p.spin = rng.range(-2, 2); spawn(p);
    }
}
void Particles::debris(Vec2 at, Color c, int n) {
    for (int i = 0; i < n; i++) {
        Particle p; p.p = at + Vec2{rng.range(-12, 12), rng.range(-12, 12)}; p.v = {rng.range(-240, 240), rng.range(-360, -40)}; p.max = rng.range(0.4f, 0.9f); p.size0 = rng.range(7, 17); p.size1 = p.size0 * 0.6f;
        p.c0 = c; p.c1 = c.alpha(0); p.cell = Fx::Rock; p.grav = 1300; p.rot = rng.range(0, TAU); p.spin = rng.range(-12, 12); spawn(p);
    }
}
void Particles::splash(Vec2 at, Color c) {
    for (int i = 0; i < 16; i++) { Particle p; p.p = at + Vec2{rng.range(-14, 14), 0}; p.v = {rng.range(-150, 150), rng.range(-380, -90)}; p.max = rng.range(0.3f, 0.7f); p.size0 = rng.range(4, 9); p.size1 = 2; p.c0 = c.alpha(0.8f); p.c1 = c.alpha(0); p.cell = Fx::Disc; p.grav = 1100; spawn(p); }
}
void Particles::slash(Vec2 at, float a, float size, Color c) { arcs.push_back({at, a, size, 0, c}); }
void Particles::text(Vec2 at, const std::string& s, Color c, float size) { if (popups.size() < 40) popups.push_back({at + Vec2{rng.range(-12, 12), 0}, s, c, size, 0}); }

void Particles::ambient(const BiomeDef& b, Rect v, float dt, const TileGrid& g) {
    const std::string& k = b.particle; float rate = k == "snow" ? 34.f : k == "leaf" || k == "petal" ? 9.f : k == "drip" ? 7.f : 15.f;
    acc += dt * rate;
    while (acc >= 1) {
        acc -= 1;
        Particle p; p.p = {rng.range(v.x - 60, v.right() + 60), rng.range(v.y - 30, v.bottom())}; p.front = rng.chance(0.35f); p.max = rng.range(4, 8); p.rot = rng.range(0, TAU);
        Color a = b.accent; p.size0 = p.size1 = rng.range(3, 7); p.cell = Fx::Disc; float al = 0.5f; p.v = {rng.range(-20, 20), rng.range(-10, 20)};
        if (k == "ash" || k == "dust") { p.v = {rng.range(-34, -8), rng.range(8, 34)}; a = lerp(b.edge, {1, 1, 1, 1}, 0.5f); al = 0.4f; p.cell = Fx::Rock; p.spin = rng.range(-1, 1); p.size0 = p.size1 = rng.range(3, 7); }
        else if (k == "leaf") { p.cell = Fx::Leaf; p.v = {rng.range(-70, -26), rng.range(24, 60)}; p.spin = rng.range(-2, 2); p.size0 = p.size1 = rng.range(9, 16); a = lerp(b.edge, b.accent, rng.f()); al = 0.7f; }
        else if (k == "petal") { p.cell = Fx::Blossom; p.v = {rng.range(-60, -16), rng.range(18, 48)}; p.spin = rng.range(-2, 2); p.size0 = p.size1 = rng.range(7, 13); al = 0.75f; }
        else if (k == "snow") { p.cell = rng.chance(0.3f) ? Fx::Snow : Fx::Disc; p.v = {rng.range(-90, -30), rng.range(50, 120)}; p.p.y = v.y - 20 + rng.f() * v.h * 0.8f; a = {1, 1, 1, 1}; al = 0.8f; p.spin = 1; p.size0 = p.size1 = rng.range(3, 9); }
        else if (k == "drip") { p.v = {0, 40}; p.grav = 700; p.max = 1.3f; p.size0 = p.size1 = 4; p.stretch = 0.02f; p.p.y = v.y + rng.f() * v.h * 0.5f; al = 0.6f; }
        else if (k == "spark" || k == "ember") { p.v = {rng.range(-24, 24), rng.range(-90, -30)}; p.add = true; p.max = rng.range(1.5f, 4); p.size1 = 0; al = 0.9f; p.p.y = v.y + v.h * rng.range(0.3f, 1.05f); }
        else if (k == "bubble") { p.cell = Fx::Bubble; p.v = {rng.range(-8, 8), rng.range(-50, -16)}; p.size0 = p.size1 = rng.range(6, 16); al = 0.5f; }
        else if (k == "star" || k == "gold") { p.cell = Fx::Star; p.add = true; p.v = {rng.range(-10, 10), rng.range(-14, 14)}; p.size0 = 0; p.size1 = 0; p.max = rng.range(1.6f, 3.2f); p.size0 = rng.range(6, 15); al = 0.8f; p.spin = 0.6f; }
        else if (k == "shade") { p.cell = Fx::Smoke2; p.v = {rng.range(-16, 16), rng.range(-30, -8)}; p.size0 = rng.range(20, 50); p.size1 = p.size0 * 1.7f; a = b.fog; al = 0.22f; }
        else { p.add = true; al = 0.7f; p.size1 = 1; }
        if (TileGrid::isSolid(g.atPoint(p.p))) continue;
        p.c0 = a.alpha(al); p.c1 = a.alpha(0); spawn(p);
    }
}
