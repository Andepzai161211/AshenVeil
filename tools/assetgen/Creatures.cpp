// Part sheets for the player, enemies, bosses and NPCs. The game animates the parts as jointed rigs.
// Sheet layout (4 x 2 cells): body, head, upper limb, lower limb / extra (wing, cape, petal), weapon, segment, claw.
#include "Canvas.h"
#include <filesystem>

namespace {
struct Art { std::string plan, weapon; Color main, trim, glow; int head, horns, wing, shell, legs; bool shield, asym; uint32_t seed; };

Art readArt(const std::string& id, const Json& j) {
    Art a; a.plan = j.str("plan", "biped"); a.weapon = j.str("weapon", "none");
    a.main = hexs(j.str("main", "505060")); a.trim = hexs(j.str("trim", "a0a0b0")); a.glow = hexs(j.str("glow", "ffb060"));
    a.head = j.integer("head", 0); a.horns = j.integer("horns", 0); a.wing = j.integer("wing", 1); a.shell = j.integer("shell", 0); a.legs = j.integer("legs", 4);
    a.shield = j.boolean("shield", false); a.asym = j.boolean("asym", false);
    a.seed = 2166136261u; for (char c : id) a.seed = (a.seed ^ (uint8_t)c) * 16777619u;
    return a;
}

struct Pen {                                              // normalised drawing space: cell spans -1..1
    Canvas& c; float s; Art a; Rng r;
    Pen(Canvas& cv, const Art& art, int salt) : c(cv), s(cv.w * 0.5f), a(art), r(art.seed + salt) {}
    Vec2 P(float x, float y) const { return {s + x * s, s + y * s}; }
    Brush brush(Color top, Color bottom, float depth = 0.22f) const {
        Brush b; b.top = top; b.bottom = bottom; b.depth = depth * s; b.rim = mix(a.trim, {1, 1, 1, 1}, 0.35f); b.rimAmount = 0.5f;
        b.outline = std::max(1.6f, 0.03f * s); b.outlineColor = a.main.scaled(0.22f); b.grain = 0.2f; b.grainScale = 5.f / s; b.seed = a.seed & 0xffff; return b;
    }
    Brush skin() const { return brush(mix(a.main, a.trim, 0.25f), a.main.scaled(0.62f)); }
    Brush trim() const { return brush(mix(a.trim, {1, 1, 1, 1}, 0.12f), mix(a.trim, a.main, 0.5f), 0.12f); }
    void draw(const Sdf& f, const Brush& b) { c.shape(f, {0, 0, (float)c.w, (float)c.h}, b); }
    void capsule(float x0, float y0, float x1, float y1, float r0, float r1, const Brush& b) { Vec2 p = P(x0, y0), q = P(x1, y1); float a0 = r0 * s, a1 = r1 * s; draw([=](Vec2 v) { return sdf::capsule(v, p, q, a0, a1); }, b); }
    void ellipse(float x, float y, float rx, float ry, const Brush& b) { Vec2 p = P(x, y); float X = rx * s, Y = ry * s; draw([=](Vec2 v) { return sdf::ellipse(v, p, X, Y); }, b); }
    void curve(float x0, float y0, float x1, float y1, float x2, float y2, float r0, float r1, const Brush& b) { Vec2 p = P(x0, y0), q = P(x1, y1), t = P(x2, y2); float A = r0 * s, B = r1 * s; draw([=](Vec2 v) { return sdf::curve(v, p, q, t, A, B); }, b); }
    void poly(std::vector<Vec2> pts, const Brush& b, float round = 0) { for (auto& p : pts) p = P(p.x, p.y); float R = round * s; draw([=](Vec2 v) { return sdf::polygon(v, pts) - R; }, b); }
    void eye(float x, float y, float rx, float ry) {
        Vec2 p = P(x, y); float X = rx * s, Y = ry * s;
        c.glow(p, X * 3.2f, a.glow.alpha(0.5f), 2.2f);
        c.flat([=](Vec2 v) { return sdf::ellipse(v, p, X, Y); }, {0, 0, (float)c.w, (float)c.h}, mix(a.glow, {1, 1, 1, 1}, 0.45f), 1.5f);
    }
    void dark(float x, float y, float rx, float ry, float al = 0.85f) { Vec2 p = P(x, y); float X = rx * s, Y = ry * s; c.flat([=](Vec2 v) { return sdf::ellipse(v, p, X, Y); }, {0, 0, (float)c.w, (float)c.h}, a.main.scaled(0.16f).alpha(al), 2.0f); }
};

void body(Pen& p) {
    const std::string& k = p.a.plan; Brush b = p.skin(), t = p.trim();
    if (k == "crawler") {
        p.ellipse(0, 0.12f, 0.86f, 0.5f, b);
        int plates = 3 + (p.a.seed & 1);
        for (int i = 0; i < plates; i++) { float x = -0.55f + 1.1f * i / (plates - 1); p.ellipse(x, -0.06f, 0.3f, 0.4f - std::fabs(x) * 0.2f, i % 2 ? b : t); }
        if (p.a.shell == 2) for (int i = 0; i < 6; i++) p.curve(-0.6f + i * 0.24f, -0.3f, -0.6f + i * 0.24f, -0.5f, -0.5f + i * 0.2f, -0.66f, 0.05f, 0.01f, t);
        if (p.a.shell == 3) for (int i = 0; i < 5; i++) { float x = -0.6f + i * 0.3f, h = 0.45f + 0.3f * (i % 2); p.poly({{x - 0.13f, -0.1f}, {x - 0.05f, -0.2f - h}, {x + 0.1f, -0.1f - h * 0.8f}, {x + 0.15f, -0.1f}}, t); }
        if (p.a.shell == 1) for (int i = 0; i < 4; i++) p.eye(-0.5f + i * 0.33f, 0.02f, 0.05f, 0.09f);
    } else if (k == "beast") {
        p.draw([&, S = p.s, A = p.P(-0.5f, 0.05f), B2 = p.P(0.42f, -0.08f)](Vec2 v) { return sdf::smin(sdf::circle(v, A, 0.36f * S), sdf::circle(v, B2, 0.46f * S), 0.3f * S); }, b);
        for (int i = 0; i < 7; i++) { float x = -0.72f + i * 0.2f; p.curve(x, -0.26f, x - 0.02f, -0.5f, x - 0.14f, -0.62f - 0.1f * (i % 2), 0.07f, 0.01f, t); }
        if (p.a.shell) for (int i = 0; i < 4; i++) p.ellipse(-0.5f + i * 0.32f, -0.3f, 0.24f, 0.2f, t);
    } else if (k == "hopper") {
        p.draw([&, S = p.s, C = p.P(0, 0.12f)](Vec2 v) { return sdf::ellipse(v, C, 0.78f * S, 0.68f * S) + (valueNoise(v.x * 6 / S, v.y * 6 / S, 3) - 0.5f) * 0.1f * S; }, b);
        for (int i = 0; i < 5; i++) p.ellipse(p.r.range(-0.5f, 0.5f), p.r.range(-0.35f, 0.4f), p.r.range(0.06f, 0.15f), p.r.range(0.05f, 0.12f), t);
        if (p.a.head == 7) for (int i = 0; i < 6; i++) { float x = -0.6f + i * 0.24f, h = p.r.range(0.3f, 0.55f), l = x * 0.5f; p.poly({{x - 0.1f, -0.35f}, {x + l - 0.02f, -0.4f - h}, {x + 0.1f, -0.35f}}, t, 0.02f); }
        p.dark(0.15f, 0.32f, 0.36f, 0.12f);
        p.eye(0.02f, -0.06f, 0.08f, 0.11f); p.eye(0.4f, -0.06f, 0.08f, 0.11f);
    } else if (k == "flyer") {
        p.capsule(-0.1f, -0.15f, 0.05f, 0.5f, 0.34f, 0.12f, b);
        for (int i = 0; i < 4; i++) p.capsule(-0.26f + i * 0.02f, 0.02f + i * 0.14f, 0.2f - i * 0.02f, 0.04f + i * 0.14f, 0.045f, 0.03f, t);
        p.ellipse(-0.05f, -0.22f, 0.36f, 0.2f, t);
    } else if (k == "floater") {
        p.draw([&, S = p.s, A = p.P(0, -0.3f), B2 = p.P(0, 0.5f)](Vec2 v) { float d = sdf::capsule(v, A, B2, 0.36f * S, 0.52f * S); float hem = v.y - (B2.y + std::sin(v.x * 11 / S) * 0.1f * S); return std::max(d, hem); }, b);
        for (int i = 0; i < 5; i++) { float x = -0.4f + i * 0.2f; p.curve(x * 0.5f, -0.3f, x * 0.9f, 0.1f, x, 0.46f, 0.03f, 0.015f, t); }
        p.ellipse(0, -0.42f, 0.42f, 0.14f, t);
    } else if (k == "construct") {
        float S = p.s; Vec2 C = p.P(0, 0); int teeth = p.a.head == 3 ? 0 : 10;
        p.draw([=](Vec2 v) { Vec2 q = v - C; float w = teeth ? (std::sin(q.angle() * teeth) > 0 ? 0.08f * S : 0) : std::sin(q.angle() * 6) * 0.06f * S; return q.len() - 0.68f * S - w; }, b);
        p.draw([=](Vec2 v) { return std::fabs(dist(v, C) - 0.5f * S) - 0.06f * S; }, t);
        if (p.a.head == 2) { p.poly({{-0.5f, 0.5f}, {-0.36f, -0.5f}, {0.36f, -0.5f}, {0.5f, 0.5f}, {0.62f, 0.66f}, {-0.62f, 0.66f}}, t, 0.04f); p.capsule(-0.5f, 0.42f, 0.5f, 0.42f, 0.05f, 0.05f, b); p.dark(0, 0.1f, 0.26f, 0.32f); }
        p.dark(0, 0.02f, 0.27f, 0.27f); p.eye(0, 0.02f, 0.16f, 0.16f);
    } else if (k == "plant") {
        for (int i = 0; i < 7; i++) { float x = -0.7f + i * 0.23f; p.curve(x * 0.4f, 0.4f, x, 0.3f, x * 1.25f, 0.95f, 0.13f, 0.03f, b); }
        p.capsule(0, -0.2f, 0, 0.6f, 0.34f, 0.46f, b);
        for (int i = 0; i < 6; i++) { float y = -0.3f + i * 0.16f, g = i % 2 ? 1.f : -1.f; p.curve(g * 0.2f, y, g * 0.5f, y - 0.05f, g * 0.62f, y - 0.22f, 0.07f, 0.01f, t); }
        if (p.a.shell || p.a.seed % 3 == 0) p.eye(0, 0.2f, 0.09f, 0.14f);
    } else if (k == "serpent") {
        p.ellipse(0, 0, 0.7f, 0.62f, b); for (int i = 0; i < 3; i++) p.curve(-0.4f + i * 0.4f, -0.45f, -0.4f + i * 0.4f, -0.8f, -0.62f + i * 0.4f, -0.92f, 0.11f, 0.02f, t);
        p.ellipse(0, 0.3f, 0.5f, 0.2f, t);
    } else if (k == "heavy") {
        p.poly({{-0.62f, -0.5f}, {0.62f, -0.5f}, {0.5f, 0.3f}, {0.34f, 0.7f}, {-0.34f, 0.7f}, {-0.5f, 0.3f}}, b, 0.16f);
        p.ellipse(-0.55f, -0.48f, 0.34f, 0.27f, t); p.ellipse(0.55f, -0.48f, 0.34f, 0.27f, t);
        p.capsule(-0.4f, 0.42f, 0.4f, 0.42f, 0.09f, 0.09f, t); p.dark(0, -0.05f, 0.22f, 0.26f, 0.6f); p.eye(0, -0.05f, 0.08f, 0.12f);
        if (p.a.shell) for (int i = 0; i < 5; i++) { float x = -0.6f + i * 0.3f; p.poly({{x - 0.1f, -0.5f}, {x + x * 0.3f, -0.96f}, {x + 0.1f, -0.5f}}, t, 0.02f); }
        if (p.a.asym) for (int i = 0; i < 4; i++) p.capsule(0.1f + i * 0.1f, -0.3f + i * 0.2f, 0.42f, -0.36f + i * 0.2f, 0.035f, 0.02f, t);
    } else {
        p.poly({{-0.36f, -0.62f}, {0.36f, -0.62f}, {0.3f, 0.0f}, {0.44f, 0.72f}, {-0.44f, 0.72f}, {-0.3f, 0.0f}}, b, 0.1f);
        p.ellipse(-0.34f, -0.56f, 0.22f, 0.17f, t); p.ellipse(0.34f, -0.56f, 0.22f, 0.17f, t);
        p.capsule(-0.3f, 0.05f, 0.3f, 0.05f, 0.06f, 0.06f, t); p.capsule(0, 0.12f, 0, 0.66f, 0.07f, 0.1f, t);
    }
}

void head(Pen& p) {                                       // faces right; neck at (0, 0.7)
    Brush b = p.skin(), t = p.trim(); float ex = 0.24f, ey = 0.05f, er = 0.085f;
    switch (p.a.horns) {
        case 1: for (float g : {-1.f, 1.f}) p.curve(g * 0.3f, -0.35f, g * 0.55f, -0.6f, g * 0.45f, -0.88f, 0.1f, 0.02f, t); break;
        case 2: for (float g : {-1.f, 1.f}) p.curve(g * 0.3f, -0.4f, g * 1.0f, -0.75f, g * 0.86f, 0.05f, 0.14f, 0.03f, t); break;
        case 3: for (int i = 0; i < 7; i++) { float x = -0.54f + i * 0.18f; p.curve(x, -0.35f, x * 1.2f, -0.65f, x * 1.5f, -0.86f - 0.08f * (i % 2), 0.06f, 0.01f, t); } break;
        case 4: for (float g : {-1.f, 1.f}) { p.curve(g * 0.2f, -0.4f, g * 0.62f, -0.55f, g * 0.7f, -0.96f, 0.08f, 0.02f, t); p.curve(g * 0.5f, -0.58f, g * 0.8f, -0.55f, g * 0.94f, -0.78f, 0.05f, 0.01f, t); p.curve(g * 0.32f, -0.48f, g * 0.34f, -0.7f, g * 0.26f, -0.92f, 0.05f, 0.01f, t); } break;
        case 5: { Vec2 C = p.P(0, -0.3f); float S = p.s; p.draw([=](Vec2 v) { Vec2 q = v - C; float a = std::fabs(std::sin(q.angle() * 6)); return std::fabs(q.len() - 0.58f * S) - 0.035f * S - (a > 0.9f ? 0.09f * S : 0); }, t); break; }
        default: break;
    }
    switch (p.a.head) {
        case 0: p.ellipse(0, 0, 0.52f, 0.54f, b); break;
        case 1: p.poly({{-0.46f, -0.3f}, {0.2f, -0.46f}, {0.66f, 0.1f}, {0.5f, 0.42f}, {-0.36f, 0.5f}}, b, 0.1f); p.capsule(0.05f, 0.34f, 0.62f, 0.26f, 0.05f, 0.03f, t); break;
        case 2: p.poly({{-0.44f, -0.36f}, {0.0f, -0.6f}, {0.46f, -0.3f}, {0.44f, 0.4f}, {0.1f, 0.62f}, {-0.4f, 0.4f}}, t, 0.08f); p.dark(0.18f, 0.02f, 0.36f, 0.08f, 1); p.capsule(0.12f, 0.2f, 0.12f, 0.55f, 0.03f, 0.03f, b); break;
        case 3: p.poly({{-0.4f, -0.3f}, {0.1f, -0.52f}, {0.5f, -0.1f}, {0.34f, 0.5f}, {0.0f, 0.68f}, {-0.36f, 0.3f}}, t, 0.06f); for (int i = 0; i < 5; i++) p.curve(-0.4f + i * 0.16f, -0.35f, -0.56f + i * 0.2f, -0.6f, -0.7f + i * 0.28f, -0.84f, 0.08f, 0.01f, b); break;
        case 4: p.capsule(0, 0.05f, 0.04f, 0.45f, 0.32f, 0.24f, b); p.draw([S = p.s, C = p.P(0, -0.06f)](Vec2 v) { return std::max(sdf::ellipse(v, C, 0.8f * S, 0.6f * S), v.y - C.y - 0.05f * S); }, t); for (int i = 0; i < 4; i++) p.ellipse(-0.45f + i * 0.3f, -0.34f + 0.1f * (i % 2), 0.08f, 0.06f, b); ey = 0.2f; break;
        case 5: p.poly({{-0.4f, -0.34f}, {0.1f, -0.42f}, {0.96f, 0.16f}, {0.1f, 0.4f}, {-0.36f, 0.34f}}, b, 0.06f); p.poly({{0.2f, -0.1f}, {0.98f, 0.16f}, {0.2f, 0.24f}}, t, 0.01f); ex = 0.08f; ey = -0.06f; break;
        case 6: p.ellipse(-0.02f, -0.1f, 0.54f, 0.48f, t); p.poly({{-0.2f, 0.2f}, {0.5f, 0.16f}, {0.46f, 0.6f}, {-0.1f, 0.62f}}, t, 0.05f); p.dark(0.2f, 0.36f, 0.32f, 0.08f, 1); for (int i = 0; i < 5; i++) p.poly({{-0.06f + i * 0.12f, 0.28f}, {-0.02f + i * 0.12f, 0.42f}, {0.03f + i * 0.12f, 0.28f}}, t); p.dark(0.22f, -0.06f, 0.17f, 0.17f, 1); er = 0.07f; ex = 0.23f; ey = -0.05f; break;
        default: p.poly({{0, -0.72f}, {0.42f, -0.3f}, {0.46f, 0.24f}, {0.06f, 0.66f}, {-0.38f, 0.24f}, {-0.4f, -0.3f}}, t, 0.03f); p.poly({{0.04f, -0.6f}, {0.34f, -0.24f}, {0.1f, 0.5f}}, b, 0.01f); for (int i = 0; i < 3; i++) p.poly({{-0.34f + i * 0.28f, -0.42f - 0.12f * (i == 1)}, {-0.24f + i * 0.28f, -0.94f + 0.12f * (i != 1)}, {-0.12f + i * 0.28f, -0.42f - 0.12f * (i == 1)}}, t); break;
    }
    if (p.a.head == 2) p.eye(ex, 0.02f, 0.1f, 0.05f);
    else { p.eye(ex, ey, er, er * 1.35f); if (p.a.head != 5) p.eye(ex - 0.3f, ey, er * 0.85f, er * 1.2f); }
}

void limb(Pen& p, bool lower) {                           // hangs from (0,-0.85) to (0,0.8)
    Brush b = p.skin(), t = p.trim(); bool big = p.a.plan == "heavy" || p.a.plan == "beast"; float w = big ? 0.3f : 0.2f;
    if (p.a.plan == "crawler") { if (!lower) p.curve(0, -0.8f, 0.3f, -0.2f, 0, 0.7f, 0.17f, 0.12f, b); else p.capsule(0, -0.8f, 0, 0.8f, 0.14f, 0.02f, t); return; }
    p.capsule(0, -0.76f, 0, 0.68f, w, lower ? w * 0.72f : w * 0.86f, b);
    if (lower) { p.ellipse(0, -0.3f, w * 1.06f, 0.36f, t); p.ellipse(big ? 0.1f : 0.08f, 0.76f, w * 1.25f, 0.16f, b); }
    else p.ellipse(0, -0.66f, w * 1.2f, 0.24f, t);
}

void extra(Pen& p) {
    Brush b = p.skin(), t = p.trim(); const std::string& k = p.a.plan;
    if (k == "flyer") {                                   // wing: root at (-0.9, 0.3), extends right
        Color thin = mix(p.a.trim, p.a.glow, 0.3f); Brush m = p.brush(thin, mix(p.a.main, p.a.trim, 0.5f), 0.1f); m.top.a = 0.88f;
        switch (p.a.wing) {
            case 1: p.draw([S = p.s, C = p.P(-0.05f, 0)](Vec2 v) { Vec2 q = v - C; return sdf::ellipse({q.x + q.y * 0.3f, q.y}, {0, 0}, 0.86f * S, 0.32f * S); }, m); break;
            case 2: p.poly({{-0.9f, 0.3f}, {-0.2f, -0.5f}, {0.95f, -0.62f}, {0.5f, -0.1f}, {0.62f, 0.12f}, {0.1f, 0.16f}, {0.05f, 0.4f}}, m, 0.03f); break;
            case 3: p.draw([S = p.s, A = p.P(0.1f, -0.25f), B2 = p.P(-0.1f, 0.42f)](Vec2 v) { return sdf::smin(sdf::ellipse(v, A, 0.76f * S, 0.5f * S), sdf::ellipse(v, B2, 0.46f * S, 0.38f * S), 0.1f * S); }, m); p.eye(0.4f, -0.25f, 0.13f, 0.13f); break;
            case 4: p.poly({{-0.9f, 0.1f}, {-0.3f, -0.6f}, {0.9f, -0.7f}, {0.62f, 0.02f}, {0.36f, -0.06f}, {0.2f, 0.34f}, {-0.1f, 0.12f}, {-0.36f, 0.5f}}, m, 0.02f); for (int i = 0; i < 3; i++) p.capsule(-0.3f, -0.55f, 0.6f - i * 0.4f, 0.0f + i * 0.14f, 0.04f, 0.02f, t); break;
            default: for (int i = 0; i < 6; i++) { float a = -0.62f + i * 0.24f; p.curve(-0.86f, 0.25f, -0.1f, 0.1f + a * 0.6f, 0.92f - i * 0.12f, a, 0.12f, 0.05f, i % 2 ? m : t); } break;
        }
        for (int i = 0; i < 3; i++) p.curve(-0.86f, 0.26f, -0.2f, -0.2f + i * 0.2f, 0.5f - i * 0.1f, -0.4f + i * 0.3f, 0.03f, 0.008f, b);
        return;
    }
    if (k == "plant" || p.a.shield) {                     // petal / shield
        if (p.a.shield) { p.poly({{-0.5f, -0.76f}, {0.5f, -0.76f}, {0.54f, 0.1f}, {0, 0.88f}, {-0.54f, 0.1f}}, b, 0.06f); p.poly({{-0.34f, -0.58f}, {0.34f, -0.58f}, {0.36f, 0.04f}, {0, 0.62f}, {-0.36f, 0.04f}}, t, 0.02f); p.eye(0, -0.08f, 0.1f, 0.16f); }
        else { p.curve(0, 0.85f, 0.35f, 0, 0, -0.9f, 0.2f, 0.03f, t); p.curve(0, 0.85f, -0.3f, 0, 0, -0.8f, 0.16f, 0.02f, b); }
        return;
    }
    // Cape / tail cloth panel, attached along the top edge.
    p.draw([S = p.s, C = p.P(0, 0)](Vec2 v) { Vec2 q{(v.x - C.x) / S, (v.y - C.y) / S}; float half = 0.34f + 0.3f * (q.y + 0.9f) * 0.5f; float hem = 0.78f + 0.12f * std::sin(q.x * 13) + 0.06f * std::sin(q.x * 31); return std::max({std::fabs(q.x) - half, -0.9f - q.y, q.y - hem}) * S; }, b);
    for (int i = 0; i < 4; i++) { float x = -0.3f + i * 0.2f; p.curve(x * 0.7f, -0.8f, x, 0, x * 1.4f, 0.7f, 0.025f, 0.01f, t); }
}

void weapon(Pen& p) {                                     // grip at (-0.8, 0), extends right
    Brush b = p.skin(), t = p.trim(), h = p.brush(hex(0x6a5644), hex(0x33271f), 0.08f); const std::string& k = p.a.weapon;
    Brush st = p.brush(mix(p.a.trim, {1, 1, 1, 1}, 0.4f), mix(p.a.trim, p.a.main, 0.3f), 0.08f);
    if (k == "none") return;
    if (k == "spear" || k == "glaive" || k == "banner") {
        p.capsule(-0.96f, 0, 0.7f, 0, 0.035f, 0.035f, h);
        if (k == "spear") p.poly({{0.56f, -0.1f}, {0.98f, 0}, {0.56f, 0.1f}, {0.62f, 0}}, st);
        if (k == "glaive") p.curve(0.46f, 0.02f, 0.8f, -0.05f, 0.94f, -0.4f, 0.12f, 0.02f, st);
        if (k == "banner") { p.poly({{0.0f, 0.03f}, {0.66f, 0.03f}, {0.62f, 0.56f}, {0.46f, 0.42f}, {0.32f, 0.62f}, {0.16f, 0.44f}, {0.02f, 0.56f}}, t); p.eye(0.33f, 0.24f, 0.07f, 0.07f); }
    } else if (k == "sword" || k == "rapier" || k == "greatsword") {
        float w = k == "rapier" ? 0.035f : k == "sword" ? 0.08f : 0.16f; p.capsule(-0.92f, 0, -0.62f, 0, 0.045f, 0.045f, h);
        p.poly({{-0.56f, -w}, {0.74f, -w * 0.8f}, {0.97f, 0}, {0.74f, w * 0.8f}, {-0.56f, w}}, st); p.capsule(-0.58f, -w - 0.1f, -0.58f, w + 0.1f, 0.045f, 0.045f, t);
        if (k == "greatsword") p.capsule(-0.4f, 0, 0.6f, 0, 0.025f, 0.01f, b);
    } else if (k == "twin") { p.capsule(-0.92f, 0, -0.7f, 0, 0.05f, 0.05f, h); p.curve(-0.66f, 0, 0.1f, -0.22f, 0.5f, 0.16f, 0.1f, 0.01f, st); }
    else if (k == "scythe") { p.capsule(-0.96f, 0, 0.7f, 0, 0.04f, 0.035f, h); p.curve(0.62f, 0, 0.98f, 0.2f, 0.36f, 0.82f, 0.11f, 0.01f, st); }
    else if (k == "hammer" || k == "gatehammer" || k == "club") {
        p.capsule(-0.96f, 0, 0.5f, 0, 0.05f, 0.05f, h);
        if (k == "club") p.capsule(0.1f, 0, 0.74f, 0, 0.1f, 0.24f, b);
        else p.poly({{0.36f, -0.36f}, {0.84f, -0.36f}, {0.84f, 0.36f}, {0.36f, 0.36f}}, k == "gatehammer" ? t : st, 0.04f);
        if (k == "gatehammer") for (int i = 0; i < 3; i++) p.capsule(0.44f + i * 0.16f, -0.3f, 0.44f + i * 0.16f, 0.3f, 0.025f, 0.025f, b);
    } else if (k == "whip") p.curve(-0.9f, 0, 0, -0.4f, 0.9f, 0.1f, 0.05f, 0.012f, t);
    else if (k == "bow") { p.curve(-0.5f, -0.8f, 0.2f, 0, -0.5f, 0.8f, 0.06f, 0.05f, h); p.capsule(-0.5f, -0.8f, -0.5f, 0.8f, 0.012f, 0.012f, t); p.capsule(-0.5f, 0, 0.6f, 0, 0.03f, 0.02f, st); }
    else if (k == "claw") for (int i = 0; i < 3; i++) p.curve(-0.8f, -0.1f + i * 0.1f, 0, -0.4f + i * 0.4f, 0.5f, -0.1f + i * 0.16f, 0.1f, 0.015f, st);
    else { p.capsule(-0.8f, 0, -0.2f, 0, 0.2f, 0.3f, b); p.ellipse(0.0f, 0, 0.36f, 0.34f, t); }
}

void segment(Pen& p) {
    Brush b = p.skin(), t = p.trim();
    if (p.a.plan == "serpent") { p.ellipse(0, 0, 0.62f, 0.56f, b); p.curve(0, -0.4f, -0.1f, -0.7f, -0.34f, -0.86f, 0.13f, 0.01f, t); p.ellipse(0, 0.3f, 0.4f, 0.16f, t); return; }
    p.curve(-0.8f, 0.1f, 0, -0.3f, 0.85f, 0.2f, 0.2f, 0.03f, b);
    for (int i = 0; i < 4; i++) p.curve(-0.6f + i * 0.3f, -0.02f, -0.5f + i * 0.3f, -0.26f, -0.3f + i * 0.3f, -0.34f, 0.05f, 0.008f, t);
}
void claw(Pen& p) { Brush b = p.skin(), t = p.trim(); p.ellipse(0, -0.2f, 0.44f, 0.4f, b); for (int i = 0; i < 4; i++) { float x = -0.42f + i * 0.28f; p.curve(x, 0, x * 1.4f, 0.4f, x * 0.9f, 0.86f, 0.12f, 0.02f, t); } }

void sheet(const Art& a, int cell, const std::string& path) {
    Canvas out(cell * 4, cell * 2);
    void (*fn[8])(Pen&) = {body, head, [](Pen& p) { limb(p, false); }, [](Pen& p) { limb(p, true); }, extra, weapon, segment, claw};
    for (int i = 0; i < 8; i++) { Canvas c(cell, cell); Pen p(c, a, i * 77); fn[i](p); out.blit(c, (i % 4) * cell, (i / 4) * cell); }
    out.save(path);
}

// The Wick: a small lamplighter whose tall hood curls like a snuffed candle, ember burning at the tip.
void playerSheet(const std::string& path) {
    const int C = 160; Canvas out(C * 4, C * 2);
    Art a; a.main = hex(0x2c3150); a.trim = hex(0xe8dcc8); a.glow = hex(0xffa23c); a.seed = 77; a.head = a.horns = a.wing = a.shell = a.legs = 0; a.shield = a.asym = false;
    auto cell = [&](int i, auto fn) { Canvas c(C, C); Pen p(c, a, i); fn(p); out.blit(c, (i % 4) * C, (i / 4) * C); };
    Color cloth = hex(0x39406a), deep = hex(0x1d2038), wax = hex(0xf2e8d6);
    cell(0, [&](Pen& p) {   // torso and high collar
        Brush b = p.brush(cloth, deep); p.poly({{-0.34f, -0.7f}, {0.34f, -0.7f}, {0.28f, 0.0f}, {0.4f, 0.74f}, {-0.4f, 0.74f}, {-0.28f, 0.0f}}, b, 0.1f);
        Brush g = p.brush(hex(0xd9a35a), hex(0x8a5a30), 0.08f); p.capsule(-0.3f, 0.12f, 0.3f, 0.12f, 0.055f, 0.055f, g); for (int i = 0; i < 3; i++) p.ellipse(0.12f, -0.42f + i * 0.2f, 0.05f, 0.05f, g);
        p.curve(-0.34f, -0.62f, 0, -0.44f, 0.36f, -0.64f, 0.1f, 0.1f, p.brush(hex(0x50588c), cloth)); });
    cell(1, [&](Pen& p) {   // hood and mask
        Brush b = p.brush(hex(0x424a7a), deep); b.rim = hex(0xaab4ff);
        p.draw([S = p.s, A = p.P(-0.02f, 0.22f), B1 = p.P(-0.12f, -0.42f), B2 = p.P(-0.34f, -0.72f), B3 = p.P(-0.74f, -0.66f)](Vec2 v) { return sdf::smin(sdf::ellipse(v, A, 0.56f * S, 0.52f * S), sdf::curve(v, B1, B2, B3, 0.34f * S, 0.05f * S), 0.16f * S); }, b);
        p.dark(0.16f, 0.26f, 0.38f, 0.38f, 1);
        Brush m = p.brush(wax, hex(0xb8a890), 0.16f); m.outline = 1; p.poly({{-0.08f, 0.02f}, {0.36f, 0.0f}, {0.47f, 0.26f}, {0.22f, 0.6f}, {-0.02f, 0.4f}}, m, 0.05f);
        p.dark(0.31f, 0.24f, 0.055f, 0.13f, 1); p.dark(0.08f, 0.24f, 0.05f, 0.12f, 1);
        Vec2 e1 = p.P(0.31f, 0.26f), e2 = p.P(0.08f, 0.26f); for (Vec2 e : {e1, e2}) { p.c.glow(e, 13, hex(0xffb050, 0.8f), 1.6f); p.c.flat([=](Vec2 v) { return sdf::ellipse(v, e, 2.4f, 6); }, {0, 0, 160, 160}, hex(0xffe6b0), 1.5f); }
        p.curve(0.2f, 0.02f, 0.24f, 0.12f, 0.18f, 0.2f, 0.015f, 0.005f, p.brush(hex(0x6a5a50), hex(0x4a3a30))); });
    cell(2, [&](Pen& p) { p.capsule(0, -0.76f, 0, 0.66f, 0.2f, 0.17f, p.brush(cloth, deep)); });
    cell(3, [&](Pen& p) { p.capsule(0, -0.76f, 0, 0.5f, 0.17f, 0.13f, p.brush(hex(0x4a4058), hex(0x2a2434))); p.ellipse(0.02f, 0.68f, 0.17f, 0.18f, p.brush(wax, hex(0xa89880), 0.1f)); });
    cell(4, [&](Pen& p) { p.capsule(0, -0.76f, 0, 0.7f, 0.21f, 0.16f, p.brush(hex(0x343a60), deep)); });
    cell(5, [&](Pen& p) { p.capsule(0, -0.76f, 0, 0.6f, 0.18f, 0.14f, p.brush(hex(0x5a4638), hex(0x30241e))); p.draw([S = p.s, A = p.P(0.12f, 0.74f)](Vec2 v) { return sdf::box(v, A, 0.3f * S, 0.12f * S, 0.1f * S); }, p.brush(hex(0x6a5040), hex(0x2a1e18))); p.capsule(-0.18f, -0.1f, 0.18f, -0.1f, 0.05f, 0.05f, p.brush(hex(0xd9a35a), hex(0x8a5a30))); });
    cell(6, [&](Pen& p) {   // lantern
        Brush g = p.brush(hex(0xe0b060), hex(0x7a5028), 0.08f); Vec2 c = p.P(0, 0.1f); p.c.glow(c, 70, hex(0xffa040, 0.6f), 1.8f);
        p.draw([S = p.s, c](Vec2 v) { return std::fabs(sdf::box(v, c, 0.3f * S, 0.42f * S, 0.1f * S)) - 0.035f * S; }, g); p.capsule(-0.3f, -0.36f, 0.3f, -0.36f, 0.06f, 0.06f, g); p.capsule(-0.34f, 0.54f, 0.34f, 0.54f, 0.06f, 0.06f, g); p.curve(-0.18f, -0.42f, 0, -0.86f, 0.18f, -0.42f, 0.03f, 0.03f, g);
        p.c.flat([=](Vec2 v) { return sdf::curve(v, c + Vec2{0, 24}, c + Vec2{8, 0}, c + Vec2{0, -26}, 11, 1); }, {0, 0, 160, 160}, hex(0xffe2a0), 3); });
    cell(7, [&](Pen& p) {   // coat tail
        p.draw([S = p.s, C0 = p.P(0, 0)](Vec2 v) { Vec2 q{(v.x - C0.x) / S, (v.y - C0.y) / S}; return std::max({std::fabs(q.x) - 0.2f - 0.14f * (q.y + 0.9f), -0.9f - q.y, q.y - 0.8f + 0.5f * std::fabs(q.x)}) * S; }, p.brush(cloth, deep)); });
    out.save(path);
}
}

void creatureJobs(const std::string& root, std::vector<Job>& jobs) {
    for (const char* d : {"enemies", "bosses", "sprites"}) std::filesystem::create_directories(root + "/assets/" + d);
    Json e = Json::load(root + "/assets/data/enemies.json"), b = Json::load(root + "/assets/data/bosses.json"), n = Json::load(root + "/assets/data/npcs.json");
    for (auto& m : e.members()) { Art a = readArt(m.first, m.second["art"]); int c = m.second.boolean("mini", false) ? 200 : 128; jobs.push_back({m.first, [=] { sheet(a, c, root + "/assets/enemies/" + m.first + ".png"); }}); }
    for (auto& m : b.members()) { Art a = readArt(m.first, m.second["art"]); jobs.push_back({m.first, [=] { sheet(a, 256, root + "/assets/bosses/" + m.first + ".png"); }}); }
    for (auto& m : n.members()) { Art a = readArt(m.first, m.second["art"]); jobs.push_back({m.first, [=] { sheet(a, 128, root + "/assets/sprites/npc_" + m.first + ".png"); }}); }
    jobs.push_back({"player", [=] { playerSheet(root + "/assets/sprites/player.png"); }});
}
