#include "game/World.h"

PlayerPose PlayerPose::mix(const PlayerPose& a, const PlayerPose& b, float k) {
    PlayerPose o; const float *x = &a.torso, *y = &b.torso; float* z = &o.torso;
    for (size_t i = 0; i < sizeof(PlayerPose) / sizeof(float); i++) z[i] = x[i] + (y[i] - x[i]) * k;
    return o;
}
PlayerPose AnimClip::sample(float t) const {
    if (keys.empty()) return {};
    if (keys.size() == 1) return keys[0];
    float k = length > 0 ? t / length : 0; k = loop ? k - std::floor(k) : std::min(k, 1.f);
    for (size_t i = 0; i < keys.size(); i++) {
        size_t n = i + 1; float t1 = n < keys.size() ? times[n] : 1; if (k > t1 && n < keys.size()) continue;
        if (n >= keys.size()) { if (!loop) return keys.back(); n = 0; }
        return PlayerPose::mix(keys[i], keys[n], smooth((k - times[i]) / std::max(0.001f, t1 - times[i])));
    }
    return keys.back();
}
void PlayerAnim::load(const Json& j) {
    clips.clear();
    for (auto& [name, c] : j.members()) {
        AnimClip a; a.name = name; a.length = c.num("length", 1); a.blend = c.num("blend", 16); a.loop = c.boolean("loop", true);
        for (auto& k : c["keys"].items()) { a.times.push_back(k[0].num()); PlayerPose p; float* f = &p.torso; for (int i = 0; i < 13; i++) f[i] = k[i + 1].num(0); a.keys.push_back(p); }
        for (auto& e : c["events"].items()) a.events.push_back({e[0].num(), e[1].str()});
        clips[name] = a;
    }
}

void PlayerAnim::step(World& w, Player& p, float dt) {
    clock += dt; Motor& m = p.m; float sp = std::fabs(m.vel.x), rate = 1; std::string want = "idle";
    switch (m.state) {
        case MState::Ground:
            if (cur == "land" && time < 0.14f && sp < 60) want = "land";
            else if (sp > 40) { bool fast = sp > w.data.motor.moveSpeed * 1.12f; want = fast ? "sprint" : "run"; rate = clampf(sp / (fast ? 610.f : 400.f), 0.45f, 1.25f); if (std::fabs(w.input.axisX()) > 0.3f && w.input.axisX() * m.vel.x < 0) want = "turn"; }
            else if (m.events & ME_Land) want = "land";
            break;
        case MState::Air: want = m.vel.y < 40 ? "jump" : "fall"; break;
        case MState::WallSlide: want = "wall"; break;
        case MState::LedgeHang: want = "ledge"; break;
        case MState::LedgeClimb: want = "mantle"; break;
        case MState::Climb: want = "climb"; rate = m.vel.len() / 200; break;
        case MState::Dash: want = "dash"; break;
        case MState::Charge: want = "charge"; break;
        case MState::ChargeDash: want = "fly"; break;
        case MState::Grapple: want = "grapple"; break;
        case MState::Slam: want = "slam"; break;
        case MState::Glide: want = "glide"; break;
        case MState::Swim: want = m.vel.len() > 90 ? "swim" : "float"; break;
        case MState::Stunned: want = "hurt"; break;
    }
    if (p.healing) want = "heal";
    if (p.riteT > 0) want = "rite";
    if (p.talking && w.bossState == World::Boss::None && cur == "sit") want = "sit";
    if (p.dead) want = "dead";
    if (want != cur) { bool gait = (want == "run" || want == "sprint") && (cur == "run" || cur == "sprint"); if (!gait) time = 0; cur = want; }
    const AnimClip& c = clips[cur]; float t0 = time / c.length; time += dt * rate; float t1 = time / c.length;
    for (auto& e : c.events) { float a = t0 - std::floor(t0), b = a + (t1 - t0); if ((a <= e.at && b > e.at) || (b > 1 && b - 1 > e.at)) if (e.id == "step") { w.sound(w.rng.chance(0.5f) ? "step1" : "step2", m.pos, 0.22f, w.rng.range(0.9f, 1.1f)); if (cur == "sprint") w.fx.dust(m.pos, -(float)m.facing, 1); } }
    PlayerPose target = c.sample(time); float blend = c.blend;

    // Weapon arm: layered over whatever the legs are doing.
    float bladeLen = p.weapon ? clampf(p.weapon->move("l1")->reach * 0.72f, 52, 124) : 60; float ang = m.grounded ? (sp > 60 ? 180 - std::asin(12 / bladeLen) / DEG : std::asin(14 / bladeLen) / DEG) : 150; bool bow = p.weapon && p.weapon->id == "emberbow"; if (bow) ang = 70;
    if (cur == "sprint") ang = 176; if (cur == "sit") ang = 172; if (cur == "wall" || cur == "ledge" || cur == "climb") ang = 95; if (cur == "slam") ang = 90;
    float follow = 16, ext = 0;
    if (p.mv) {
        const MoveDef& d = *p.mv; float now = p.at * p.atkSpeed; bool wind = now < d.t; float k = clamp01((now - d.t) / d.a), rec = clamp01((now - d.t - d.a) / d.r);
        const AnimClip& stance = clips[m.grounded ? "strike" : "strikeair"]; PlayerPose s = stance.sample(0);
        if (!m.grounded || sp < 90 || d.heavy) { target.legF0 = s.legF0; target.legF1 = s.legF1; target.legB0 = s.legB0; target.legB1 = s.legB1; target.y = s.y * (1 - rec); }
        target.armB0 = s.armB0; target.armB1 = s.armB1; float lean = d.heavy ? 1.4f : 1;
        switch (d.shape) {
            case Shape::Arc: case Shape::Slam: ang = wind ? d.a0 - signf(d.a1 - d.a0) * 18 : lerp(d.a0, d.a1, easeOut(k)); target.torso = (wind ? -14 : lerp(-6.f, 22.f, easeOut(k))) * lean * (d.a1 > d.a0 ? 1 : 0.35f); break;
            case Shape::Thrust: case Shape::Whip: ang = d.ang; ext = wind ? -0.7f : easeOut(k * 2) * (1 - rec); target.torso = (wind ? -10 : 24) * lean * (std::fabs(d.ang) < 60 ? 1 : 0.2f); break;
            case Shape::Spin: { float turns = d.multi > 1 ? std::max(1.f, d.multi / 2.f) : 1; ang = wind ? -30 : -30 + 360 * turns * k; target.torso = 8; if (!wind && k < 1) target.rot = 0; break; }
            default: ang = d.ang; ext = 0.6f; target.torso = wind ? 2 : -8; break;
        }
        follow = wind ? 34 : 90; blend = 36; if (rec > 0.5f) follow = 16;
    } else if (p.chargeT > 0.12f) { ang = bow ? 0 : -150; target.torso = -8; follow = 16; if (bow) ext = 0.7f; }
    if (p.mv && p.mv->shape == Shape::Spin && p.at * p.atkSpeed >= p.mv->t) weaponAng = ang; else weaponAng += wrapAngle((ang - weaponAng) * DEG) / DEG * damp(follow, dt);
    if (p.mv || p.chargeT > 0.12f) {
        // Hand follows the weapon: forearm in line with the swing, upper arm trailing it.
        float a = 90 - weaponAng; target.armF1 = a; target.armF0 = a * 0.75f + 12 + ext * 12; target.x += ext * 4;
    }
    pose = PlayerPose::mix(pose, target, damp(blend, dt)); if (p.mv) { pose.armF0 = target.armF0; pose.armF1 = target.armF1; }

    // Springs: squash on impacts, coat tail lagging behind motion.
    squashV += (-squash * 420 - squashV * 24) * dt; squash += squashV * dt; squash = clampf(squash, -0.3f, 0.3f);
    float tw = clampf(-m.vel.x * m.facing * 0.10f, -70, 30) + clampf(-m.vel.y * 0.07f, -20, 60) * -1; tailV += ((tw - tail) * 160 - tailV * 13) * dt; tail += tailV * dt;

    // After-images while dashing.
    bool dash = m.dashing() || (p.mv && p.mv->step > 600 && p.at < 0.2f); ghostT -= dt;
    if (dash && ghostT <= 0) { ghostT = 0.026f; ghosts.push_back({m.pos, m.facing, pose, 0, m.state == MState::ChargeDash ? hex(0x90e0ff) : m.veiled ? hex(0xb088ff) : hex(0xff9a48)}); }
    for (auto& g : ghosts) g.t += dt; std::erase_if(ghosts, [](auto& g) { return g.t > 0.26f; });

    // Swing trail samples.
    bool cutting = p.mv && p.at * p.atkSpeed >= p.mv->t * 0.9f && p.at * p.atkSpeed <= p.mv->t + p.mv->a + 0.02f && (p.mv->shape == Shape::Arc || p.mv->shape == Shape::Slam || p.mv->shape == Shape::Spin);
    if (cutting) {
        float r = p.mv->reach * (w.pf.wears("gravehands") ? 1.2f : 1), from = blade0.empty() ? weaponAng : bladeAng; int n = std::clamp((int)(std::fabs(weaponAng - from) / 6) + 1, 1, 40); Vec2 o{m.facing * 4.f, -32};
        for (int i = 1; i <= n; i++) { float a = lerp(from, weaponAng, (float)i / n) * DEG; Vec2 d{std::cos(a) * m.facing, std::sin(a)}; blade0.push_back(o + d * (r * 0.4f)); blade1.push_back(o + d * r); } bladeAng = weaponAng;
        if (blade0.size() > 30) { size_t cut = blade0.size() - 30; blade0.erase(blade0.begin(), blade0.begin() + cut); blade1.erase(blade1.begin(), blade1.begin() + cut); }
    } else if (!blade0.empty()) { size_t cut = std::min<size_t>(3, blade0.size()); blade0.erase(blade0.begin(), blade0.begin() + cut); blade1.erase(blade1.begin(), blade1.begin() + cut); }
}

static Vec2 hangDeg(float a, float l) { return {std::sin(a * DEG) * l, std::cos(a * DEG) * l}; }

void PlayerAnim::drawBody(World& w, Gfx& g, const Player& p, const PlayerPose& q, Vec2 feet, int face, Color tint, bool solid, float flashK) const {
    static constexpr float LEG = 11.5f, ARM = 9.5f; Tex sheet = g.texture("sprites/player.png"); Blend bl = solid ? Blend::Alpha : Blend::Add;
    float sx = 1 - squash * 0.8f, sy = 1 + squash, rot = q.rot * DEG;
    auto place = [&](Vec2 v) { Vec2 r{v.x * std::cos(rot) - v.y * std::sin(rot), v.x * std::sin(rot) + v.y * std::cos(rot)}; return Vec2{feet.x + r.x * face * sx, feet.y + r.y * sy}; };
    auto part = [&](int cell, Vec2 at, Vec2 size, float a, Vec2 pv, float shade = 1) {
        Rect src{(cell % 4) * 160.f + 0.5f, (cell / 4) * 160.f + 0.5f, 159, 159}; Color c{tint.r * shade, tint.g * shade, tint.b * shade, tint.a};
        g.sprite(sheet, src, place(at), {size.x * sx, size.y * sy}, (a + rot) * face, pv, c, face < 0, bl);
        if (flashK > 0.02f) g.sprite(sheet, src, place(at), {size.x * sx, size.y * sy}, (a + rot) * face, pv, {1, 0.8f, 0.7f, flashK}, face < 0, Blend::Add);
    };
    auto limb = [&](int up, int lo, Vec2 root, float a0, float a1, float len, float shade) { Vec2 k = root + hangDeg(a0, len), e = k + hangDeg(a1, len); float s = len / 0.7f; part(up, lerp(root, k, 0.5f), {s * 1.25f, s}, -a0 * DEG, {0.5f, 0.5f}, shade); part(lo, lerp(k, e, 0.5f), {s * 1.25f, s * 1.05f}, -a1 * DEG, {0.5f, 0.5f}, shade); return e; };
    Vec2 hip{q.x, -LEG * 2 - 1 + q.y}, spine = hangDeg(180 - q.torso, 1), neck = hip + spine * 18, sh = hip + spine * 15.5f; float t = q.torso * DEG;
    // Back layer: coat tail, far arm with lantern, far leg.
    part(7, hip + Vec2{-2, -3}, {24, 32}, (-tail * 0.9f + 8) * -DEG * -1, {0.5f, 0.08f}, 0.8f);
    Vec2 handB = limb(2, 3, sh + Vec2{-2, 0}, q.armB0, q.armB1, ARM, 0.72f);
    if (solid) {
        float swing = std::sin(clock * 3) * 0.1f - tail * 0.008f; part(6, handB, {22, 22}, swing, {0.5f, 0.12f});
        Vec2 lp = place(handB + Vec2{0, 9}); g.glow(lp, 30, {1, 0.6f, 0.25f, 0.35f});
    }
    limb(4, 5, hip + Vec2{-2, 0}, q.legB0, q.legB1, LEG, 0.74f);
    limb(4, 5, hip + Vec2{2, 0}, q.legF0, q.legF1, LEG, 1);
    part(0, hip + spine * 8, {31, 29}, t, {0.5f, 0.5f});
    // Weapon in the leading hand.
    Vec2 up = sh + Vec2{3, 0}, elbow = up + hangDeg(q.armF0, ARM), hand = elbow + hangDeg(q.armF1, ARM);
    if (p.weapon && solid && !p.dead) {
        Tex wt = g.texture("weapons/" + p.weapon->id + ".png"); const MoveDef* l1 = p.weapon->move("l1"); float len = p.weapon->id == "emberbow" ? 62 : clampf(l1->reach * 0.72f, 52, 124); float k = len / 280; float a = weaponAng * DEG;
        bool whip = p.weapon->id == "lashvine" || p.weapon->id == "anchorchain";
        if (whip && p.mv && p.mv->shape == Shape::Whip && p.at * p.atkSpeed >= p.mv->t) {
            float e = clamp01((p.at * p.atkSpeed - p.mv->t) / p.mv->a), out = p.mv->reach * easeOut(std::min(1.f, e * 1.6f + 0.15f)) * (1 - clamp01((p.at * p.atkSpeed - p.mv->t - p.mv->a) / p.mv->r) * 0.8f); Vec2 h = place(hand), d{std::cos(p.mv->ang * DEG) * face, std::sin(p.mv->ang * DEG)}, n = d.perp(); Vec2 pts[13];
            for (int i = 0; i <= 12; i++) { float u = i / 12.f; pts[i] = h + d * (out * u) + n * (std::sin(u * PI * 2.2f + clock * 30) * 14 * u * (1 - e) - std::sin(u * PI) * 10); }
            Color c = p.weapon->trail; g.ribbon(pts, 13, 7, 3, lerp(c, {0.2f, 0.2f, 0.2f, 1}, 0.5f), c); g.fx(Fx::Star, pts[12], {34, 34}, clock * 9, c.alpha(1 - e * 0.5f), Blend::Add); g.ribbon(pts, 13, 14, 8, c.alpha(0.1f), c.alpha(0.45f), Blend::Add);
        } else g.sprite(wt, {0.5f, 0.5f, 319, 127}, place(hand), {320 * k, 128 * k}, (a + rot) * face, {40 / 320.f, 0.5f}, tint, face < 0);
        if (p.chargeT > 0.3f) { Vec2 tip = place(hand + Vec2{std::cos(a), std::sin(a)} * len * 0.6f); float c = clamp01(p.chargeT / 0.55f); g.glow(tip, 16 + 26 * c, p.weapon->trail.alpha(0.6f)); if (c >= 1) g.fx(Fx::Star, tip, {50, 50}, clock * 5, p.weapon->trail, Blend::Add); g.light(tip, 170 * c, p.weapon->trail); }
    }
    limb(2, 3, up, q.armF0, q.armF1, ARM, 1);
    // Hood last, with the ember at its tip.
    float ha = t * 0.5f + q.head * DEG + std::sin(clock * 2) * 0.03f; part(1, neck + Vec2{1, 1}, {41, 41}, ha, {0.5f, 0.82f});
    if (solid && !p.dead) {
        Vec2 tip = Vec2{-0.37f, -0.66f} * 41.f; tip = {tip.x * std::cos(ha) - tip.y * std::sin(ha), tip.x * std::sin(ha) + tip.y * std::cos(ha)}; Vec2 at = place(neck + tip + Vec2{1, 1});
        float hp = clamp01((float)w.pf.hp / w.pf.maxHp()), fl = 0.85f + 0.15f * std::sin(clock * 17) + 0.1f * std::sin(clock * 31); Color fc = p.empower > 0 ? Color{1, 0.95f, 0.5f, 1} : Color{1, 0.62f, 0.25f, 1};
        g.fx(Fx::Flame, at + Vec2{0, -5}, {(9 + 8 * hp) * fl, (13 + 12 * hp) * fl}, -face * 0.1f - m_lean(p) * 0.5f, fc, Blend::Add); g.glow(at, (14 + 16 * hp) * fl, fc.alpha(0.55f));
    }
}
float PlayerAnim::m_lean(const Player& p) { return clampf(p.m.vel.x / 900, -0.8f, 0.8f); }

void PlayerAnim::draw(World& w, Gfx& g, const Player& p, Vec2 feet) const {
    for (auto& s : ghosts) { float k = 1 - s.t / 0.26f; drawBody(w, g, p, s.pose, s.feet, s.face, {s.c.r * k * 0.6f, s.c.g * k * 0.6f, s.c.b * k * 0.6f, k}, false, 0); }
    if (p.m.state == MState::Grapple) { Vec2 a = feet + Vec2{p.m.facing * 10.f, -46}; g.line(a, p.m.grapplePoint, 3, {0.85f, 0.65f, 0.35f, 1}); g.glow(p.m.grapplePoint, 24, {1, 0.8f, 0.4f, 0.7f}); }
    if (p.m.state == MState::Glide) for (int s : {-1, 1}) g.fx(Fx::Blossom, feet + Vec2{s * 20.f - p.m.facing * 4, -66 + std::sin(clock * 9 + s) * 3}, {58, 40}, s * 0.35f + p.m.vel.x * 0.0004f, {1, 0.72f, 0.86f, 0.92f});
    bool blink = p.inv > 0 && p.flash < 0.05f && !p.m.dashing() && std::fmod(clock, 0.14f) < 0.06f && !p.dead && !p.talking;
    drawBody(w, g, p, pose, feet, p.m.facing, blink ? Color{0.55f, 0.5f, 0.6f, 0.65f} : Color{1, 1, 1, p.dead ? clamp01(1.9f - p.deadT) : 1}, true, p.flash);
    // Blade trail: a fan of quads following recent weapon positions.
    if (p.weapon && blade0.size() > 1) for (size_t i = 1; i < blade0.size(); i++) {
        float k0 = (float)(i - 1) / blade0.size(), k1 = (float)i / blade0.size(); Color c = p.weapon->trail; auto col = [&](float k, float in) { in *= std::sin(clamp01((float)i / blade0.size()) * PI * 0.5f); return Color{lerp(c.r, 1, k * 0.4f), lerp(c.g, 1, k * 0.4f), lerp(c.b, 1, k * 0.4f), k * k * in}; };
        Vec2 m0 = lerp(blade0[i - 1], blade1[i - 1], 0.55f), m1 = lerp(blade0[i], blade1[i], 0.55f);
        g.quad(feet + blade0[i - 1], feet + m0, feet + m1, feet + blade0[i], col(k0, 0), col(k0, 0.35f), col(k1, 0.35f), col(k1, 0), Blend::Add);
        g.quad(feet + m0, feet + blade1[i - 1], feet + blade1[i], feet + m1, col(k0, 0.3f), col(k0, 0.8f), col(k1, 0.8f), col(k1, 0.3f), Blend::Add);
        Vec2 e0 = lerp(blade0[i - 1], blade1[i - 1], 1.09f), e1 = lerp(blade0[i], blade1[i], 1.09f); g.quad(feet + blade1[i - 1], feet + e0, feet + e1, feet + blade1[i], col(k0, 0.8f), col(k0, 0), col(k1, 0), col(k1, 0.8f), Blend::Add);
    }
    if (p.mv && p.mv->shape == Shape::Thrust) { float now = p.at * p.atkSpeed, k = clamp01((now - p.mv->t) / (p.mv->a + 0.05f)); if (now >= p.mv->t && k < 1) { float a = p.mv->ang * DEG; Vec2 d{std::cos(a) * p.m.facing, std::sin(a)}; float r = p.mv->reach; Vec2 o = feet + Vec2{p.m.facing * 4.f, -32}; g.fx(Fx::Streak, o + d * r * (0.45f + 0.2f * k), {r * 1.2f, p.mv->w * 2.1f * (1 - k)}, d.angle(), p.weapon->trail.alpha(1 - k), Blend::Add); } }
    if (p.ward > 0) { float a = p.ward < 1.2f ? 0.4f + 0.4f * std::sin(clock * 20) : 0.8f; g.fx(Fx::Ring, feet + Vec2{0, -30}, {96, 96}, clock, {1, 0.85f, 0.5f, a}, Blend::Add); g.glow(feet + Vec2{0, -30}, 60, {1, 0.8f, 0.4f, a * 0.3f}); }
    if (p.healing) { float k = p.healT / 0.78f; g.glow(feet + Vec2{0, -30}, 40 + 40 * k, {1, 0.7f, 0.3f, 0.4f + 0.4f * k}); g.light(feet + Vec2{0, -30}, 260, {1, 0.7f, 0.35f, 1}); }
    if (p.m.state == MState::Charge) g.glow(feet + Vec2{0, -26}, 30 + 60 * p.m.chargeAmount, {0.5f, 0.85f, 1, 0.3f + 0.5f * p.m.chargeAmount});
}
