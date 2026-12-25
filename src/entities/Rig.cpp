#include "entities/Rig.h"
#include "game/Data.h"

RigPose RigPose::blend(const RigPose& a, const RigPose& b, float k) {
    auto m = [k](float x, float y) { return x + (y - x) * k; };
    return {m(a.arm, b.arm), m(a.arm2, b.arm2), m(a.lean, b.lean), m(a.squash, b.squash), m(a.head, b.head), m(a.crouch, b.crouch), m(a.open, b.open), m(a.spin, b.spin)};
}
void Rig::init(Gfx& g, const std::string& sheet, const Json& def) {
    tex = g.texture(sheet); cell = tex.w / 4; const Json& a = def["art"];
    plan = a.str("plan", "biped"); weapon = a.str("weapon", "none"); if (weapon == "none") weapon.clear();
    main = parseColor(a.str("main", "505060")); trim = parseColor(a.str("trim", "a0a0b0")); glow = parseColor(a.str("glow", "ffb060"));
    cape = a.boolean("cape", false); shield = a.boolean("shield", false); hands = a.boolean("hands", false); legs = a.integer("legs", 4); wing = a.integer("wing", 0);
    w = def["size"][0].num(38); h = def["size"][1].num(62);
    float L = weapon == "spear" || weapon == "glaive" || weapon == "banner" ? 1.35f : weapon == "greatsword" || weapon == "scythe" || weapon == "gatehammer" ? 1.15f : weapon == "hammer" || weapon == "whip" ? 1.f : weapon == "fists" || weapon == "claw" ? 0.55f : 0.85f;
    wlen = weapon.empty() ? 0 : h * L;
}
void Rig::part(Ctx& c, Part p, Vec2 at, float size, float rot, Vec2 pv, float shade, float sy, bool mirror) const {
    int f = c.d.face; bool flip = (f < 0) != mirror;
    Vec2 pos{c.d.feet.x + at.x * f, c.d.feet.y + at.y * c.d.scaleY};
    Color k{c.c.r * shade, c.c.g * shade, c.c.b * shade, c.c.a};
    Rect src{(p % 4) * cell + 0.5f, (p / 4) * cell + 0.5f, cell - 1, cell - 1}; Vec2 sz{size, (sy > 0 ? sy : size) * c.d.scaleY};
    c.g.sprite(tex, src, pos, sz, rot * f, pv, k, flip);
    if (c.d.flash > 0.01f) c.g.sprite(tex, src, pos, sz, rot * f, pv, {1, 1, 1, c.d.flash * c.c.a}, flip, Blend::Add);
}
static Vec2 hang(float a, float l) { return {std::sin(a) * l, std::cos(a) * l}; }   // a = 0 points down

Vec2 Rig::limb(Ctx& c, Vec2 root, float a0, float a1, float len, bool claw, float shade) const {
    // The painted limb spans 80% of its cell; drawn slightly long so joints overlap.
    float s = len / 0.74f; Vec2 knee = root + hang(a0, len), end = knee + hang(a1, len);
    part(c, Lower, lerp(knee, end, 0.5f), s, -a1, {0.5f, 0.5f}, shade);
    part(c, Upper, lerp(root, knee, 0.5f), s, -a0, {0.5f, 0.5f}, shade);
    if (claw) part(c, Claw, end, len * 0.95f, -a1, {0.5f, 0.35f}, shade);
    return end;
}
void Rig::drawWeapon(Ctx& c, Vec2 hand, float a, float shade) const {
    if (weapon.empty()) return;
    if (weapon == "fists" || weapon == "claw") { part(c, Weapon, hand, wlen * 1.15f, a, {0.25f, 0.5f}, shade); return; }
    if (weapon == "bow") { part(c, Weapon, hand, h * 0.75f, a, {0.4f, 0.5f}, shade); return; }
    part(c, Weapon, hand, wlen * 1.12f, a, {weapon == "spear" || weapon == "glaive" || weapon == "banner" ? 0.3f : 0.12f, 0.5f}, shade);
}

void Rig::humanoid(Ctx& c, const RigPose& p, bool heavy) const {
    float leg = h * (heavy ? 0.15f : 0.185f), hipY = -leg * 2 + p.crouch * h * 0.1f, run = clamp01(c.d.speed);
    float bob = std::fabs(std::sin(c.d.walk)) * run * h * 0.03f + std::sin(c.d.time * 2.2f) * h * 0.008f;
    hipY -= bob;
    float bodyS = h * (heavy ? 0.8f : 0.62f), lean = p.lean + run * 0.1f;
    Vec2 hip{0, hipY}, up = hang(PI - lean, 1.f);                         // unit vector along the spine
    Vec2 bodyC = hip + up * (bodyS * (heavy ? 0.27f : 0.3f)), neck = hip + up * (bodyS * (heavy ? 0.62f : 0.62f));
    Vec2 shoulder = hip + up * (bodyS * (heavy ? 0.52f : 0.54f)); float sw = bodyS * (heavy ? 0.32f : 0.15f), armL = h * (heavy ? 0.21f : 0.17f);
    if (cape) { float s = std::sin(c.d.time * 3 + c.d.walk) * 0.06f; part(c, Extra, neck + Vec2{-h * 0.03f, h * 0.02f}, h * 0.72f, 0.16f + run * 0.3f + lean * 0.4f + s, {0.5f, 0.06f}, 0.8f); }
    auto leg2 = [&](float ph, float x, float shade) {
        float s = std::sin(c.d.walk + ph) * 0.62f * run, k = std::max(0.f, std::cos(c.d.walk + ph)) * 0.8f * run;
        if (c.d.air) { s = ph > 0 ? -0.35f : 0.5f; k = 0.6f; }
        s += p.crouch * 0.45f * (ph > 0 ? -1 : 1);
        limb(c, hip + Vec2{x, -leg * 0.1f}, s, s - k - p.crouch * 0.5f, leg, false, shade);
    };
    float swing = std::sin(c.d.walk) * 0.4f * run;
    Vec2 back = limb(c, shoulder + Vec2{-sw * 0.6f, 0}, p.arm2 - swing, p.arm2 - swing + 0.6f, armL, weapon.empty(), 0.7f);
    if (weapon == "twin") drawWeapon(c, back, PI / 2 - p.arm2 - 0.4f, 0.75f);
    leg2(PI, -sw * 0.45f, 0.7f);
    part(c, Body, bodyC, bodyS, lean, {0.5f, 0.5f});
    leg2(0, sw * 0.45f, 0.95f);
    float hs = h * (heavy ? 0.42f : 0.46f);
    part(c, Head, neck + Vec2{h * 0.02f, 0}, hs, lean * 0.4f + p.head + std::sin(c.d.time * 1.7f) * 0.03f, {0.5f, 0.84f});
    // The weapon arm is described by where the weapon points: 0 ahead, negative raised, positive lowered.
    float reachA = PI / 2 - p.arm;            // convert to "from straight down"
    float a0 = reachA * 0.8f + 0.1f + (weapon.empty() ? swing : 0), a1 = reachA;
    Vec2 hand = shoulder + Vec2{sw * 0.7f, 0} + hang(a0, armL) + hang(a1, armL);
    if (shield) { part(c, Extra, shoulder + Vec2{h * 0.2f + p.open * h * 0.1f, h * 0.13f}, h * (heavy ? 0.5f : 0.48f), 0.06f - p.open * 0.1f, {0.5f, 0.5f}, 0.92f); }
    if (weapon != "fists" && weapon != "claw") drawWeapon(c, hand, p.arm, 1);
    limb(c, shoulder + Vec2{sw * 0.7f, 0}, a0, a1, armL, weapon.empty(), 1);
    if (weapon == "fists" || weapon == "claw") drawWeapon(c, hand, p.arm, 1);
}
void Rig::quadruped(Ctx& c, const RigPose& p) const {
    float leg = h * 0.27f, run = clamp01(c.d.speed), bob = std::sin(c.d.walk * 2) * run * h * 0.03f, bs = w * 1.08f; Vec2 body{0, -h * 0.62f + p.crouch * h * 0.16f + bob};
    float lean = p.lean * 0.6f + std::sin(c.d.walk) * run * 0.06f;
    auto lg = [&](float x, float ph, float shade) { float s = std::sin(c.d.walk + ph) * 0.8f * run + (c.d.air ? (x > 0 ? 0.8f : -0.8f) : 0), k = std::max(0.f, std::cos(c.d.walk + ph)) * run; Vec2 r = body + Vec2{x, h * 0.05f + x * std::sin(lean)}; limb(c, r, s + p.crouch * 0.6f, s - k * 0.9f - p.crouch * 0.7f, leg, false, shade); };
    part(c, Segment, body + Vec2{-w * 0.42f, -h * 0.02f}, w * 0.6f, PI + 0.35f + std::sin(c.d.time * 5) * 0.2f, {0.1f, 0.55f}, 0.85f);
    lg(w * 0.3f, PI * 0.8f, 0.68f); lg(-w * 0.32f, PI * 0.1f, 0.68f);
    part(c, Body, body, bs, lean, {0.5f, 0.5f}, 1, std::max(bs * 0.8f, h * 0.92f));
    lg(w * 0.26f, 0, 1); lg(-w * 0.27f, PI, 1);
    part(c, Head, body + Vec2{w * 0.32f, -h * 0.03f + std::sin(lean) * w * 0.4f}, std::max(h * 0.66f, w * 0.46f), p.head + lean + 0.55f + std::sin(c.d.time * 2) * 0.03f, {0.4f, 0.75f});
}
void Rig::crawler(Ctx& c, const RigPose& p) const {
    int pairs = std::max(2, legs / 2); float leg = h * 0.36f, run = clamp01(c.d.speed); Vec2 body{0, -h * 0.52f + p.crouch * h * 0.18f + std::sin(c.d.walk * 2) * run * h * 0.03f};
    auto lg = [&](int i, float side, float shade) { float x = lerp(-w * 0.34f, w * 0.34f, pairs > 1 ? (float)i / (pairs - 1) : 0.5f), ph = i * 2.1f + side * PI, s = std::sin(c.d.walk + ph) * 0.5f * run, sp = (x / w) * 1.2f; Vec2 r = body + Vec2{x, h * 0.12f}; limb(c, r, sp + s + 0.2f, sp + s - 0.35f, leg * 0.62f, false, shade); };
    for (int i = 0; i < pairs; i++) lg(i, 1, 0.65f);
    part(c, Body, body, w * 1.14f, p.lean * 0.5f, {0.5f, 0.5f}, 1, h * 1.35f);
    part(c, Head, body + Vec2{w * 0.36f, h * 0.06f}, h * 0.72f, p.head + p.lean + 0.5f, {0.35f, 0.6f});
    for (int i = 0; i < pairs; i++) lg(i, 0, 1);
}
void Rig::blob(Ctx& c, const RigPose& p) const {
    float breathe = std::sin(c.d.time * 3) * 0.03f, sq = p.squash + breathe, sx = w * 1.26f * (1 + sq), sy = h * 1.3f * (1 - sq);
    for (float x : {-0.26f, 0.26f}) part(c, Lower, {x * w, -h * 0.16f}, h * 0.42f, c.d.air ? (x > 0 ? -0.5f : 0.5f) : std::sin(c.d.walk + x * 9) * 0.3f * c.d.speed, {0.5f, 0.3f}, 0.75f);
    part(c, Body, {0, -sy * 0.42f}, sx, p.lean * 0.5f + p.spin, {0.5f, 0.5f}, 1, sy);
}
void Rig::flyer(Ctx& c, const RigPose& p) const {
    float hov = std::sin(c.d.time * 3.1f) * h * 0.05f, flap = std::sin(c.d.time * (wing == 1 ? 38 : wing == 3 ? 9 : 14)) * (0.55f - p.open * 0.3f); Vec2 body{0, -h * 0.5f + hov};
    float ws = std::max(w, h) * (wing >= 3 ? 1.35f : 1.12f), lean = p.lean + c.d.speed * 0.22f;
    part(c, Extra, body + Vec2{-w * 0.05f, -h * 0.14f}, ws, 0.5f + flap + p.open, {0.05f, 0.65f}, 0.7f, 0, true);
    if (wing == 5) part(c, Extra, body + Vec2{-w * 0.05f, -h * 0.05f}, ws * 0.8f, 0.05f + flap * 0.8f, {0.05f, 0.65f}, 0.6f, 0, true);
    for (int i = 0; i < 2; i++) part(c, Lower, body + Vec2{w * (0.02f + 0.13f * i), h * 0.18f}, h * 0.34f, 0.35f + std::sin(c.d.time * 4 + i) * 0.12f - p.crouch, {0.5f, 0.1f}, 0.75f + 0.25f * i);
    part(c, Body, body, h * 0.95f, lean);
    part(c, Head, body + Vec2{w * 0.1f, -h * 0.2f}, h * 0.52f, p.head + lean * 0.5f, {0.4f, 0.75f});
    part(c, Extra, body + Vec2{w * 0.02f, -h * 0.12f}, ws, 0.85f + flap * 1.1f + p.open, {0.05f, 0.65f}, 1, 0, true);
}
void Rig::floater(Ctx& c, const RigPose& p) const {
    float hov = std::sin(c.d.time * 2) * h * 0.035f, lean = p.lean + c.d.speed * 0.16f; Vec2 body{0, -h * 0.42f + hov}, sh = body + Vec2{0, -h * 0.17f};
    float arm = h * 0.17f, sway = std::sin(c.d.time * 1.8f) * 0.15f;
    auto toDown = [](float a) { return PI / 2 - a; };
    limb(c, sh + Vec2{-h * 0.11f, 0}, toDown(p.arm2) * 0.7f - 0.3f + sway, toDown(p.arm2) - sway, arm, true, 0.68f);
    part(c, Body, body, h * 0.94f, lean + sway * 0.12f, {0.5f, 0.45f}, 1, h * (0.98f + 0.03f * std::sin(c.d.time * 3)));
    part(c, Head, body + Vec2{h * 0.01f + std::sin(lean) * h * 0.2f, -h * 0.24f}, h * 0.46f, p.head + lean * 0.4f, {0.5f, 0.82f});
    if (hands) for (int i = 0; i < 6; i++) { float a = i * TAU / 6 + c.d.time * 0.4f; part(c, Claw, body + fromAngle(a, h * 0.62f), h * 0.24f, a - PI / 2, {0.5f, 0.3f}, 0.8f); }
    limb(c, sh + Vec2{h * 0.13f, 0}, toDown(p.arm) * 0.7f + 0.1f - sway, toDown(p.arm) + sway, arm, true, 1);
}
void Rig::construct(Ctx& c, const RigPose& p) const {
    float s = std::max(w, h) * 1.3f, hov = c.d.air ? std::sin(c.d.time * 2.4f) * h * 0.05f : 0; Vec2 body{0, -h * 0.5f + hov};
    float sw = std::sin(c.d.time * 1.5f) * 0.1f;
    limb(c, body + Vec2{-w * 0.36f, 0}, -0.55f + sw - p.open, 0.2f + sw, h * 0.2f, true, 0.65f);
    part(c, Body, body, s, p.spin + p.lean);
    limb(c, body + Vec2{w * 0.36f, 0}, 0.55f - sw + (PI / 2 - p.arm) * 0.3f, (PI / 2 - p.arm) * 0.8f, h * 0.2f, true, 1);
}
void Rig::plant(Ctx& c, const RigPose& p) const {
    float s = h * 1.12f, sway = std::sin(c.d.time * 1.4f) * 0.05f; Vec2 base{0, -h * 0.02f}, top{std::sin(p.lean + sway) * h * 0.6f, -h * 0.62f};
    int n = hands ? 8 : 4;
    for (int i = 0; i < n; i++) {               // vines or hands reaching out behind the body
        float a = PI + 0.15f + (PI - 0.3f) * i / (n - 1), l = h * (0.55f + 0.1f * std::sin(c.d.time * 1.3f + i)); Vec2 r = top * 0.75f + Vec2{0, h * 0.1f};
        part(c, Segment, r, l * 1.1f, a + std::sin(c.d.time * 2 + i * 1.7f) * 0.15f, {0.1f, 0.55f}, 0.7f);
        if (hands) part(c, Claw, r + fromAngle(a, l), h * 0.26f, a - PI / 2, {0.5f, 0.3f}, 0.8f);
    }
    for (int i = 0; i < 5; i++) if (!hands) part(c, Extra, top + Vec2{0, h * 0.06f}, h * 0.5f, -1.2f + i * 0.6f + sway * 2, {0.5f, 0.94f}, 0.72f);
    part(c, Body, base, s, p.lean * 0.4f + sway * 0.5f, {0.5f, 0.97f}, 1, s * (1 - p.squash));
    part(c, Head, top, h * 0.56f, p.head + p.lean + sway, {0.5f, 0.75f});
    // The striking vine follows the attack pose.
    Vec2 r = top * 0.8f + Vec2{w * 0.1f, h * 0.08f}; float a = p.arm, l = h * (0.62f + 0.75f * p.open);
    part(c, Segment, r, l * 1.12f, a, {0.1f, 0.55f}, 1, h * 0.66f);
    part(c, Claw, r + fromAngle(a, l), h * 0.27f, a - PI / 2, {0.5f, 0.3f});
}
void Rig::serpent(Ctx& c, const RigPose& p) const {
    float s = h * 1.3f; const auto* t = c.d.trail; int f = c.d.face; Vec2 cen{0, -h * 0.5f};
    int n = t ? (int)t->size() : 0;
    for (int i = n - 1; i >= 1; i--) {          // trail points are world-space; convert to this rig's local frame
        Vec2 q = (*t)[i] - c.d.feet, prev = (*t)[i - 1] - c.d.feet; q.x *= f; prev.x *= f;
        float k = 1 - 0.62f * i / n; part(c, Segment, q, s * k * 0.95f, (prev - q).angle(), {0.5f, 0.5f}, 0.75f + 0.2f * k);
    }
    float a = p.lean; part(c, Body, cen, s, a * 0.5f);
    part(c, Head, cen + fromAngle(a, h * 0.34f), h * 1.02f, a + 0.5f + p.head + std::sin(c.d.time * 6) * 0.04f, {0.4f, 0.6f});
}
void Rig::draw(Gfx& g, const RigPose& p, const RigDraw& d) const {
    Ctx c{g, d, {d.tint.r, d.tint.g, d.tint.b, d.alpha}};
    if (plan == "crawler") crawler(c, p);
    else if (plan == "beast") quadruped(c, p);
    else if (plan == "hopper") blob(c, p);
    else if (plan == "flyer") flyer(c, p);
    else if (plan == "floater") floater(c, p);
    else if (plan == "construct") construct(c, p);
    else if (plan == "plant") plant(c, p);
    else if (plan == "serpent") serpent(c, p);
    else humanoid(c, p, plan == "heavy");
}
