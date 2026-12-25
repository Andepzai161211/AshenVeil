// Player weapons, interface icons and the effects atlas.
#include "Canvas.h"
#include <filesystem>

namespace {
Brush metal(Color a, Color b, float depth = 8) { Brush q; q.top = a; q.bottom = b; q.depth = depth; q.rim = {1, 1, 1, 1}; q.rimAmount = 0.55f; q.outline = 2; q.outlineColor = hex(0x101018); q.grain = 0.15f; return q; }

// 320x128, grip centre at (40,64), blade towards +x.
void weaponSprite(const std::string& id, const std::string& path) {
    Canvas c(320, 128); Rect all{0, 0, 320, 128};
    Brush steel = metal(hex(0xdfe6f2), hex(0x5a6478)), gold = metal(hex(0xf0c878), hex(0x7a5028), 5), wood = metal(hex(0x7a5c44), hex(0x33241c), 5), dark = metal(hex(0x5a5470), hex(0x1c1828));
    auto draw = [&](Sdf f, const Brush& b) { c.shape(f, all, b); };
    auto grip = [&](float x0, float x1, float r = 5) { draw([=](Vec2 v) { return sdf::capsule(v, {x0, 64}, {x1, 64}, r, r); }, wood); };
    auto blade = [&](std::vector<Vec2> p, const Brush& b) { draw([=](Vec2 v) { return sdf::polygon(v, p) - 1; }, b); };
    auto glowLine = [&](Vec2 a, Vec2 b, Color k) { c.flat([=](Vec2 v) { return sdf::capsule(v, a, b, 2.2f, 1); }, all, k, 3); };
    if (id == "wickblade") { grip(20, 58); blade({{62, 55}, {200, 56}, {236, 64}, {200, 72}, {62, 73}}, steel); draw([](Vec2 v) { return sdf::curve(v, {60, 40}, {74, 64}, {60, 88}, 4, 4); }, gold); glowLine({76, 64}, {206, 64}, hex(0xffb050)); }
    else if (id == "gravetide") { grip(8, 66, 6); blade({{68, 38}, {240, 34}, {300, 64}, {240, 94}, {68, 90}}, metal(hex(0x9aa4b8), hex(0x3a4050), 16)); draw([](Vec2 v) { return sdf::box(v, {68, 64}, 6, 34, 4); }, gold); glowLine({90, 64}, {262, 64}, hex(0x8fc8ff)); for (int i = 0; i < 4; i++) c.flat([=](Vec2 v) { return sdf::circle(v, {110.f + i * 36, 64}, 6); }, all, hex(0x1c2030)); }
    else if (id == "twinembers") { grip(22, 52); draw([](Vec2 v) { return sdf::curve(v, {54, 64}, {110, 34}, {172, 62}, 11, 1); }, metal(hex(0xffc890), hex(0x8a3a20))); draw([](Vec2 v) { return sdf::circle(v, {54, 64}, 8); }, gold); glowLine({64, 60}, {150, 50}, hex(0xffd080)); }
    else if (id == "longvigil") { grip(4, 230, 4); blade({{226, 50}, {262, 46}, {316, 64}, {262, 82}, {226, 78}, {238, 64}}, steel); draw([](Vec2 v) { return sdf::box(v, {222, 64}, 5, 14, 3); }, gold); glowLine({244, 64}, {300, 64}, hex(0xa0e0c0)); }
    else if (id == "harrow") { grip(4, 226, 5); draw([](Vec2 v) { return sdf::curve(v, {220, 62}, {300, 66}, {190, 124}, 14, 1); }, metal(hex(0xc8d8d0), hex(0x40585a), 10)); draw([](Vec2 v) { return sdf::circle(v, {220, 64}, 9); }, gold); }
    else if (id == "lashvine") { grip(16, 56, 6); draw([](Vec2 v) { return sdf::curve(v, {58, 64}, {150, 20}, {190, 74}, 6, 4); }, metal(hex(0xa8d080), hex(0x3a5030), 5)); draw([](Vec2 v) { return sdf::curve(v, {190, 74}, {230, 120}, {304, 60}, 4, 1); }, metal(hex(0xa8d080), hex(0x3a5030), 4)); for (int i = 0; i < 6; i++) c.glow({84.f + i * 38, 50.f + 24 * std::sin(i * 1.3f)}, 8, hex(0xff90b8, 0.9f), 1.2f); }
    else if (id == "quietneedle") { grip(24, 50, 4); blade({{52, 59}, {150, 62}, {176, 64}, {150, 66}, {52, 69}}, metal(hex(0xc0b0f0), hex(0x483a78), 5)); draw([](Vec2 v) { return std::fabs(sdf::circle(v, {50, 64}, 11)) - 3; }, gold); }
    else if (id == "toll") { grip(4, 200, 6); draw([](Vec2 v) { return sdf::polygon(v, {{196, 22}, {256, 14}, {268, 114}, {184, 114}, {190, 60}}) - 5; }, metal(hex(0xd8a858), hex(0x5a3a1c), 18)); c.flat([](Vec2 v) { return sdf::ellipse(v, {226, 70}, 14, 20); }, all, hex(0x2a1a10)); glowLine({226, 56}, {226, 84}, hex(0xffb050)); }
    else if (id == "anchorchain") { for (int i = 0; i < 7; i++) draw([=](Vec2 v) { return std::fabs(sdf::ellipse(v, {36.f + i * 27, 64}, 15, i % 2 ? 5.f : 9.f)) - 3; }, dark); draw([](Vec2 v) { return std::min(sdf::capsule(v, {218, 64}, {290, 64}, 7, 6), sdf::curve(v, {262, 20}, {318, 64}, {262, 108}, 4, 4)); }, metal(hex(0x7ac0c0), hex(0x1c3038), 8)); }
    else if (id == "emberbow") { draw([](Vec2 v) { return sdf::curve(v, {40, 4}, {150, 64}, {40, 124}, 6, 6); }, wood); draw([](Vec2 v) { return sdf::capsule(v, {40, 6}, {40, 122}, 1, 1); }, steel); c.glow({96, 64}, 36, hex(0xffa040, 0.7f), 1.8f); draw([](Vec2 v) { return sdf::box(v, {92, 64}, 8, 14, 4); }, gold); }
    else if (id == "veilglass") { grip(20, 56); Brush g = metal(hex(0xe0d0ff), hex(0x7a6ad0), 12); g.top.a = 0.85f; blade({{60, 64}, {92, 44}, {210, 50}, {262, 64}, {210, 78}, {92, 84}}, g); glowLine({80, 64}, {244, 64}, hex(0xffffff)); c.glow({150, 64}, 62, hex(0xc0a0ff, 0.25f), 1.6f); }
    else { grip(14, 60); Brush f = metal(hex(0xfff0c0), hex(0xff6a20), 14); draw([](Vec2 v) { return sdf::curve(v, {62, 64}, {180, 40}, {284, 60}, 20, 1) + std::sin(v.x * 0.12f) * 3; }, f); c.glow({160, 60}, 64, hex(0xff9030, 0.4f), 1.5f); draw([](Vec2 v) { return sdf::curve(v, {58, 36}, {80, 64}, {58, 92}, 5, 5); }, gold); }
    c.save(path);
}

// Icon atlas: 10 columns of 96px cells. Rows are documented in src/ui/Icons.h.
void icons(const std::string& path) {
    Canvas out(960, 96 * 8);
    auto cell = [&](int i, int row, auto fn) { Canvas c(96, 96); fn(c); out.blit(c, i * 96, row * 96); };
    Rect all{0, 0, 96, 96};
    Brush ivory = metal(hex(0xf6ead2), hex(0x9a8468), 7), ember = metal(hex(0xffd890), hex(0xc05a20), 8), blue = metal(hex(0xc0f0ff), hex(0x3a7aa8), 8), gold = metal(hex(0xf4d084), hex(0x80562a), 7), iron = metal(hex(0xaab0c0), hex(0x3a3e50), 8), violet = metal(hex(0xd8c0ff), hex(0x5a3a98), 8);
    auto plate = [&](Canvas& c, Color k) { c.flat([](Vec2 v) { return sdf::circle(v, {48, 48}, 43); }, all, hex(0x161722, 0.94f), 1.5f); c.glow({48, 48}, 44, k.alpha(0.22f), 1.1f); Brush b = gold; b.outline = 1; c.shape([](Vec2 v) { return std::fabs(sdf::circle(v, {48, 48}, 42)) - 2; }, all, b); };
    using F = std::function<float(Vec2)>;
    auto cap = [](Vec2 a, Vec2 b, float r0, float r1) -> F { return [=](Vec2 v) { return sdf::capsule(v, a, b, r0, r1); }; };
    auto cur = [](Vec2 a, Vec2 b, Vec2 d, float r0, float r1) -> F { return [=](Vec2 v) { return sdf::curve(v, a, b, d, r0, r1); }; };
    auto uni = [](std::vector<F> fs) -> F { return [=](Vec2 v) { float d = 1e9f; for (auto& f : fs) d = std::min(d, f(v)); return d; }; };
    // Row 0-1: traversal abilities in Ability order.
    std::vector<std::pair<F, Brush>> ab = {
        {uni({cap({22, 48}, {62, 48}, 2, 7), cap({62, 48}, {78, 48}, 11, 2), cap({20, 34}, {46, 36}, 1, 3), cap({20, 62}, {46, 60}, 1, 3)}), ember},
        {uni({cap({30, 18}, {30, 78}, 5, 5), cur({36, 34}, {62, 30}, {70, 46}, 5, 2), cur({36, 48}, {62, 46}, {70, 60}, 5, 2), cur({36, 62}, {58, 62}, {64, 74}, 5, 2)}), ivory},
        {uni({cur({18, 62}, {44, 20}, {76, 40}, 3, 7), cap({70, 30}, {80, 42}, 3, 3), cap({66, 52}, {80, 42}, 3, 3), cap({20, 74}, {50, 66}, 1, 3)}), blue},
        {uni({cur({24, 58}, {30, 24}, {48, 22}, 9, 3), cur({72, 58}, {66, 24}, {48, 22}, 9, 3), cap({48, 26}, {48, 72}, 4, 2)}), ivory},
        {uni({cur({36, 80}, {20, 48}, {44, 18}, 4, 3), cur({36, 58}, {62, 60}, {70, 40}, 5, 2), cur({32, 40}, {56, 38}, {60, 20}, 5, 2)}), metal(hex(0xc8e8a0), hex(0x486838), 7)},
        {uni({cap({48, 18}, {48, 56}, 5, 8), cap({32, 52}, {48, 72}, 4, 5), cap({64, 52}, {48, 72}, 4, 5), cap({22, 80}, {74, 80}, 3, 3)}), ember},
        {uni({cur({26, 76}, {40, 50}, {60, 36}, 3, 4), cur({60, 36}, {78, 14}, {76, 46}, 6, 2), cur({60, 36}, {38, 18}, {38, 44}, 6, 2)}), iron},
        {uni({cur({16, 40}, {34, 24}, {48, 40}, 5, 5), cur({48, 40}, {62, 56}, {80, 40}, 5, 5), cur({16, 64}, {34, 48}, {48, 64}, 5, 5), cur({48, 64}, {62, 80}, {80, 64}, 5, 5)}), blue},
        {uni({cap({16, 48}, {60, 48}, 2, 13), cap({60, 48}, {84, 48}, 16, 2)}), blue},
        {uni({cur({14, 52}, {30, 18}, {48, 36}, 3, 10), cur({82, 52}, {66, 18}, {48, 36}, 3, 10), cap({48, 38}, {48, 74}, 4, 1)}), metal(hex(0xffd0e0), hex(0xa04a78), 8)},
        {[](Vec2 v) { return std::fabs(sdf::ellipse(v, {48, 48}, 14, 30)) - 4 + 2 * std::sin(v.y * 0.4f); }, violet},
        {[](Vec2 v) { return std::max(sdf::circle(v, {48, 50}, 27), -sdf::circle(v, {48, 50}, 15)) + 3 * std::sin((v - Vec2{48, 50}).angle() * 7); }, ember},
        {[](Vec2 v) { return std::min(std::fabs(sdf::ellipse(v, {48, 48}, 32, 18)) - 3.5f, sdf::circle(v, {48, 48}, 9)); }, violet},
        {uni({[](Vec2 v) { return std::fabs(sdf::box(v, {48, 54}, 16, 20, 6)) - 3; }, cur({38, 34}, {48, 10}, {58, 34}, 2, 2), cap({48, 64}, {48, 46}, 7, 1)}), gold}};
    for (int i = 0; i < 14; i++) cell(i % 10, i / 10, [&](Canvas& c) { plate(c, hex(0xffb060)); c.shape(ab[i].first, all, ab[i].second); });
    // Row 1 cells 4-9: rites (lance, nova, wisps, pillar, ward) and heal.
    std::vector<std::pair<F, Brush>> rites = {
        {uni({cap({18, 72}, {74, 24}, 2, 8), cap({70, 28}, {82, 16}, 6, 1)}), ember},
        {[](Vec2 v) { Vec2 q = v - Vec2{48, 48}; return q.len() - 18 - 12 * std::pow(std::fabs(std::cos(q.angle() * 4)), 3.f); }, ember},
        {uni({[](Vec2 v) { return sdf::circle(v, {34, 40}, 9); }, [](Vec2 v) { return sdf::circle(v, {62, 34}, 7); }, [](Vec2 v) { return sdf::circle(v, {54, 64}, 10); }, cur({34, 40}, {20, 60}, {28, 74}, 5, 1), cur({62, 34}, {76, 48}, {72, 62}, 4, 1)}), violet},
        {uni({cap({30, 78}, {30, 42}, 8, 1), cap({48, 78}, {48, 18}, 10, 1), cap({66, 78}, {66, 36}, 8, 1)}), blue},
        {[](Vec2 v) { return std::fabs(sdf::polygon(v, {{48, 18}, {74, 30}, {70, 60}, {48, 80}, {26, 60}, {22, 30}})) - 4; }, gold},
        {cur({48, 80}, {24, 52}, {50, 16}, 17, 1), ember}};
    for (int i = 0; i < 6; i++) cell(4 + i, 1, [&](Canvas& c) { plate(c, hex(0xff9050)); c.shape(rites[i].first, all, rites[i].second); });
    // Row 2-4: thirty sigils, each a distinct wax seal grown from its index.
    for (int i = 0; i < 30; i++) cell(i % 10, 2 + i / 10, [&](Canvas& c) {
        Rng r(900 + i * 37); float hue = i * 0.618f; Color k{0.55f + 0.4f * std::sin(hue * TAU), 0.55f + 0.4f * std::sin(hue * TAU + 2.1f), 0.55f + 0.4f * std::sin(hue * TAU + 4.2f), 1};
        Brush wax = metal(mix(k, {1, 1, 1, 1}, 0.25f), k.scaled(0.4f), 14); wax.rimAmount = 0.35f; float wob = r.range(0, 9);
        c.shape([=](Vec2 v) { Vec2 q = v - Vec2{48, 48}; return q.len() - 37 - 3.5f * std::sin(q.angle() * 5 + wob) * std::sin(q.angle() * 3); }, all, wax);
        int sym = 2 + i % 5; float a1 = r.range(8, 18), a2 = r.range(18, 27), tw = r.range(-0.6f, 0.6f), rad = r.range(4, 8); int style = i % 4; Brush in = metal(mix(k, {1, 1, 1, 1}, 0.75f), mix(k, {1, 1, 1, 1}, 0.2f), 4); in.outline = 1.5f; in.outlineColor = k.scaled(0.25f);
        c.shape([=](Vec2 v) { Vec2 q = v - Vec2{48, 48}; float sec = TAU / sym, a = std::fmod(q.angle() + TAU * 2 + PI / 2, sec) - sec / 2; Vec2 f = fromAngle(std::fabs(a), q.len());
            Vec2 p1 = fromAngle(0, a1), p2 = fromAngle(tw, a2); float d = sdf::capsule(f, p1, p2, rad * 0.6f, 1.6f);
            if (style == 0) d = std::min(d, sdf::circle(f, fromAngle(0, a2), rad * 0.7f)); if (style == 1) d = std::min(d, std::fabs(q.len() - a1) - 2); if (style == 2) d = std::min(d, q.len() - rad); if (style == 3) d = std::min(d, sdf::capsule(f, fromAngle(0.3f, a1), fromAngle(0, a2 + 3), 2.4f, 1));
            return d; }, all, in); });
    // Row 5: collectibles - shard, vessel, ore, key, cache, relic, lore, coin, seal, ember.
    std::vector<std::pair<F, Brush>> it = {
        {[](Vec2 v) { return sdf::polygon(v, {{48, 12}, {66, 36}, {58, 80}, {40, 84}, {30, 40}}) - 2; }, ivory},
        {uni({[](Vec2 v) { return sdf::circle(v, {48, 58}, 22); }, cap({48, 40}, {48, 20}, 8, 6), cap({38, 16}, {58, 16}, 4, 4)}), blue},
        {[](Vec2 v) { return sdf::polygon(v, {{22, 60}, {34, 34}, {58, 26}, {76, 48}, {68, 72}, {38, 78}}) - 2; }, iron},
        {uni({[](Vec2 v) { return std::fabs(sdf::circle(v, {48, 28}, 13)) - 4; }, cap({48, 42}, {48, 82}, 4, 4), cap({48, 68}, {62, 68}, 4, 4), cap({48, 80}, {60, 80}, 4, 4)}), gold},
        {uni({[](Vec2 v) { return sdf::box(v, {48, 58}, 28, 18, 5); }, [](Vec2 v) { return std::max(sdf::ellipse(v, {48, 42}, 30, 20), v.y - 42); }}), gold},
        {uni({[](Vec2 v) { return sdf::circle(v, {48, 52}, 20); }, cur({30, 40}, {48, 6}, {66, 40}, 4, 4)}), violet},
        {[](Vec2 v) { return sdf::polygon(v, {{26, 82}, {26, 26}, {48, 12}, {70, 26}, {70, 82}}) - 2; }, iron},
        {[](Vec2 v) { return std::max(sdf::circle(v, {48, 48}, 26), -(sdf::box(v, {48, 48}, 7, 7, 1))); }, gold},
        {[](Vec2 v) { Vec2 q = v - Vec2{48, 48}; return q.len() - 24 - 6 * std::cos(q.angle() * 6); }, ember},
        {cur({48, 82}, {22, 54}, {52, 14}, 18, 1), ember}};
    for (int i = 0; i < 10; i++) cell(i, 5, [&](Canvas& c) { c.glow({48, 50}, 46, hex(0xffc070, 0.3f), 1.6f); c.shape(it[i].first, all, it[i].second); if (i == 6) for (int k = 0; k < 4; k++) c.flat([=](Vec2 v) { return sdf::capsule(v, {36, 40.f + k * 10}, {60.f - (k % 2) * 8, 40.f + k * 10}, 1.8f, 1.8f); }, all, hex(0x181a24, 0.8f)); });
    // Row 6: health candle full, empty, broken, ember ring, markers (hearth, boss, npc, shop, player, pin).
    cell(0, 6, [&](Canvas& c) { c.glow({48, 26}, 34, hex(0xffa040, 0.75f), 1.6f); c.shape([](Vec2 v) { return sdf::box(v, {48, 66}, 13, 24, 5) + std::sin(v.x * 0.5f) * 0.8f; }, all, ivory); c.shape(cur({48, 44}, {36, 30}, {50, 8}, 9, 0.5f), all, ember); c.flat(cur({48, 42}, {43, 34}, {49, 22}, 4, 0.5f), all, hex(0xfff6d8), 2); });
    cell(1, 6, [&](Canvas& c) { Brush b = metal(hex(0x5a5868), hex(0x22222c), 7); c.shape([](Vec2 v) { return sdf::box(v, {48, 66}, 13, 24, 5) + std::sin(v.x * 0.5f) * 0.8f; }, all, b); c.flat(cur({48, 44}, {46, 38}, {50, 32}, 1.8f, 1), all, hex(0x14141a)); });
    cell(2, 6, [&](Canvas& c) { c.glow({48, 26}, 34, hex(0x60b0ff, 0.7f), 1.6f); c.shape([](Vec2 v) { return sdf::box(v, {48, 66}, 13, 24, 5); }, all, blue); c.shape(cur({48, 44}, {36, 30}, {50, 8}, 9, 0.5f), all, blue); });
    cell(3, 6, [&](Canvas& c) { c.shape([](Vec2 v) { return std::fabs(sdf::circle(v, {48, 48}, 38)) - 4 - 2 * std::fabs(std::sin((v - Vec2{48, 48}).angle() * 6)); }, all, gold); });
    std::vector<std::pair<F, Brush>> mk = {{cur({48, 80}, {22, 54}, {52, 14}, 18, 1), ember}, {uni({[](Vec2 v) { return sdf::circle(v, {48, 42}, 24); }, [](Vec2 v) { return sdf::box(v, {48, 68}, 14, 12, 3); }, cur({28, 30}, {14, 20}, {20, 6}, 6, 1), cur({68, 30}, {82, 20}, {76, 6}, 6, 1)}), metal(hex(0xff9a90), hex(0x8a2020), 8)}, {uni({[](Vec2 v) { return sdf::circle(v, {48, 30}, 14); }, cap({48, 52}, {48, 78}, 14, 20)}), blue}, {uni({[](Vec2 v) { return sdf::box(v, {48, 56}, 24, 20, 4); }, [](Vec2 v) { return std::fabs(sdf::circle(v, {48, 36}, 14)) - 4; }}), gold}, {[](Vec2 v) { return sdf::polygon(v, {{48, 10}, {74, 80}, {48, 64}, {22, 80}}) - 2; }, ivory}, {uni({[](Vec2 v) { return sdf::circle(v, {48, 34}, 18); }, cap({48, 44}, {48, 84}, 9, 1)}), violet}};
    for (int i = 0; i < 6; i++) cell(4 + i, 6, [&](Canvas& c) { c.shape(mk[i].first, all, mk[i].second); if (i == 1) for (float x : {38.f, 58.f}) c.flat([=](Vec2 v) { return sdf::ellipse(v, {x, 42}, 6, 8); }, all, hex(0x200808)); });
    out.save(path);
}

// Effects atlas, 8x4 cells of 128px, white so the game can tint them.
void effects(const std::string& path) {
    Canvas out(1024, 512); Rect all{0, 0, 128, 128}; Color W{1, 1, 1, 1};
    auto cell = [&](int i, auto fn) { Canvas c(128, 128, {1, 1, 1, 0}); fn(c); out.blit(c, (i % 8) * 128, (i / 8) * 128); };
    auto field = [&](Canvas& c, auto f) { for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++) c.px[(size_t)y * 128 + x] = Color{1, 1, 1, clamp01(f(Vec2{x + 0.5f, y + 0.5f}))}; };
    const Vec2 C{64, 64};
    cell(0, [&](Canvas& c) { field(c, [&](Vec2 v) { return std::pow(std::max(0.f, 1 - dist(v, C) / 63), 2.2f); }); });                       // glow
    cell(1, [&](Canvas& c) { field(c, [&](Vec2 v) { return clamp01((58 - dist(v, C)) / 3); }); });                                         // disc
    cell(2, [&](Canvas& c) { field(c, [&](Vec2 v) { float d = std::fabs(dist(v, C) - 52); return clamp01(1 - d / 7); }); });              // ring
    for (int k = 0; k < 3; k++) cell(3 + k, [&](Canvas& c) { field(c, [&](Vec2 v) { float n = fbm(v.x * 0.045f, v.y * 0.045f, 5, 40 + k * 9); return clamp01((n * 1.5f - 0.35f)) * std::pow(std::max(0.f, 1 - dist(v, C) / 62), 1.1f); }); });  // smoke
    cell(6, [&](Canvas& c) { field(c, [&](Vec2 v) { Vec2 q = v - C; return std::max(0.f, 1 - std::fabs(q.y) / (7 * std::max(0.02f, 1 - std::fabs(q.x) / 62))) * (std::fabs(q.x) < 62); }); });   // spark streak
    cell(7, [&](Canvas& c) { field(c, [&](Vec2 v) { Vec2 q = v - C; float a = std::fabs(q.x), b = std::fabs(q.y); return clamp01(1.6f - (a * b * 0.03f + (a + b) * 0.028f)) * clamp01(1.3f - q.len() / 60); }); });  // star
    // Crescent slashes: outer edge crisp, inner edge dissolving into brushed streaks.
    for (int k = 0; k < 2; k++) cell(8 + k, [&](Canvas& c) { field(c, [&](Vec2 v) { Vec2 q = v - Vec2{20, 64}; float r = q.len(), a = q.angle(); float wid = 34 * std::max(0.f, 1 - std::pow(std::fabs(a) / (k ? 1.25f : 1.0f), 2.f)); float d = (100 - r) / std::max(0.5f, wid); if (r > 101 || d > 1) return 0.f; float streak = 0.6f + 0.5f * valueNoise(r * 0.45f, a * 2, 3); return clamp01((101 - r) / 2) * std::pow(1 - d, 1.4f) * streak * 1.3f; }); });
    cell(10, [&](Canvas& c) { c.flat([](Vec2 v) { return sdf::curve(v, {64, 116}, {20, 60}, {70, 8}, 26, 1); }, all, W, 3); });                                                  // flame
    cell(11, [&](Canvas& c) { c.flat([](Vec2 v) { return sdf::polygon(v, {{64, 6}, {82, 56}, {64, 122}, {46, 56}}); }, all, W, 2); });                                          // shard
    cell(12, [&](Canvas& c) { c.flat([](Vec2 v) { return std::max(sdf::circle(v, {40, 64}, 52), sdf::circle(v, {88, 64}, 52)); }, all, W, 2); c.flat([](Vec2 v) { return sdf::capsule(v, {64, 24}, {64, 110}, 1.5f, 1.5f); }, all, {0, 0, 0, 0.35f}); });   // leaf
    cell(13, [&](Canvas& c) { c.flat([](Vec2 v) { Vec2 q = v - Vec2{64, 64}; float a = std::sin(q.angle() * 8); return std::max(q.len() - 46 - (a > 0 ? 12.f : 0.f), 16 - q.len()); }, all, W, 2); });   // gear
    cell(14, [&](Canvas& c) { c.flat([](Vec2 v) { return std::max(sdf::circle(v, {64, 64}, 54), 46 - dist(v, {88, 54})); }, all, W, 2); });                                        // moon
    cell(15, [&](Canvas& c) { c.flat([](Vec2 v) { return sdf::capsule(v, {14, 64}, {114, 64}, 3, 9); }, all, W, 2); c.flat([](Vec2 v) { return sdf::polygon(v, {{96, 44}, {126, 64}, {96, 84}}); }, all, W, 2); });  // bolt
    cell(16, [&](Canvas& c) { c.flat([](Vec2 v) { return std::min(sdf::capsule(v, {24, 40}, {104, 88}, 9, 9), std::min(std::min(sdf::circle(v, {20, 34}, 13), sdf::circle(v, {32, 26}, 11)), std::min(sdf::circle(v, {108, 94}, 13), sdf::circle(v, {96, 102}, 11)))); }, all, W, 2); });  // bone
    cell(17, [&](Canvas& c) { c.flat([](Vec2 v) { return sdf::box(v, {64, 40}, 48, 20, 6); }, all, W, 2); c.flat([](Vec2 v) { return sdf::polygon(v, {{44, 58}, {84, 58}, {76, 84}, {104, 104}, {24, 104}, {52, 84}}); }, all, W, 2); });   // anvil
    cell(18, [&](Canvas& c) { field(c, [&](Vec2 v) { Vec2 q = v - C; return clamp01((56 - q.len() - 8 * valueNoise(v.x * 0.07f, v.y * 0.07f, 5)) / 2.5f); }); });                   // rock
    cell(19, [&](Canvas& c) { c.flat([](Vec2 v) { return sdf::curve(v, {10, 100}, {40, 30}, {120, 20}, 14, 1); }, all, W, 2); for (int i = 0; i < 5; i++) c.flat([=](Vec2 v) { return sdf::capsule(v, {30.f + i * 14, 76.f - i * 11}, {46.f + i * 14, 84.f - i * 10}, 4, 1); }, all, W, 2); });   // feather
    cell(20, [&](Canvas& c) { field(c, [&](Vec2 v) { Vec2 q = v - C; float a = q.angle(); return clamp01(1 - std::fabs(q.len() - 40 - 8 * std::sin(a * 6)) / 6) + 0.4f * clamp01(1 - q.len() / 40); }); });   // burst ring
    cell(21, [&](Canvas& c) { field(c, [&](Vec2 v) { return clamp01(1 - std::fabs(v.y - 64) / 62) * 1.0f; }); });                                                          // soft horizontal bar (AA line profile)
    cell(22, [&](Canvas& c) { field(c, [&](Vec2 v) { return v.x > 4 && v.y > 4 && v.x < 124 && v.y < 124 ? 1.f : 0.f; }); });                                               // solid white
    cell(23, [&](Canvas& c) { for (int i = 0; i < 6; i++) c.flat([=](Vec2 v) { return sdf::capsule(v, C, C + fromAngle(i * PI / 3, 54), 4, 2); }, all, W, 2); for (int i = 0; i < 6; i++) for (float g : {-0.5f, 0.5f}) c.flat([=](Vec2 v) { Vec2 m = C + fromAngle(i * PI / 3, 34); return sdf::capsule(v, m, m + fromAngle(i * PI / 3 + g, 16), 3, 1); }, all, W, 2); });   // snowflake
    cell(24, [&](Canvas& c) { field(c, [&](Vec2 v) { Vec2 q = v - C; return clamp01(1 - std::fabs(q.len() - 48) / 4) + 0.5f * std::max(0.f, 1 - dist(v, {46, 44}) / 14) + 0.12f * (q.len() < 48); }); });     // bubble
    cell(25, [&](Canvas& c) { for (int i = 0; i < 5; i++) c.flat([=](Vec2 v) { Vec2 q = C + fromAngle(i * TAU / 5, 26); return sdf::ellipse(v, q, 22, 22); }, all, W, 2); c.flat([&](Vec2 v) { return sdf::circle(v, C, 12); }, all, {0.6f, 0.5f, 0.4f, 1}, 2); });   // blossom
    cell(26, [&](Canvas& c) { c.flat([](Vec2 v) { return sdf::ellipse(v, {64, 78}, 26, 34); }, all, W, 2); for (int i = 0; i < 5; i++) c.flat([=](Vec2 v) { return sdf::capsule(v, {44.f + i * 10, 56}, {34.f + i * 15, 14.f + std::fabs(i - 2.f) * 7}, 7, 5); }, all, W, 2); });     // hand
    cell(27, [&](Canvas& c) { field(c, [&](Vec2 v) { float x = v.x / 128; return std::pow(1 - x, 1.5f) * clamp01(1 - std::fabs(v.y - 64) / (62 * (0.3f + 0.7f * (1 - x)))); }); });                       // trail cone
    out.save(path);
}
}

void itemJobs(const std::string& root, std::vector<Job>& jobs) {
    for (const char* d : {"weapons", "ui", "effects"}) std::filesystem::create_directories(root + "/assets/" + d);
    for (const char* w : {"wickblade", "gravetide", "twinembers", "longvigil", "harrow", "lashvine", "quietneedle", "toll", "anchorchain", "emberbow", "veilglass", "firstflame"}) {
        std::string id = w; jobs.push_back({id, [=] { weaponSprite(id, root + "/assets/weapons/" + id + ".png"); }});
    }
    jobs.push_back({"icons", [=] { icons(root + "/assets/ui/icons.png"); }});
    jobs.push_back({"effects", [=] { effects(root + "/assets/effects/effects.png"); }});
}
