#include "ui/Ui.h"

// The world map is drawn from room metadata: visited rooms in full, their unseen neighbours as faint outlines.
void Ui::map(Rect r, bool travel) {
    const Profile& p = world->pf; const float CW = 34, CH = 20; panel(r, 0.75f); const RoomMeta* here = data.room(world->room.id()); float roomW = world->room.width(), roomH = world->room.height();
    Vec2 me{here->x + here->w * world->player.m.pos.x / roomW, here->y + here->h * (world->player.m.pos.y - 28) / roomH};
    if (!mapReady) { mapReady = true; mapPan = me; mapZoom = 1.5f; travelTo = p.hearths.count(here->id) ? here->id : ""; }
    std::vector<const RoomMeta*> lit; for (auto& m : data.rooms) if (p.hearths.count(m.id)) lit.push_back(&m);
    if (travel) { // jump between hearths in the pressed direction
        const RoomMeta* cur = data.room(travelTo); if (!cur && !lit.empty()) { cur = lit[0]; travelTo = cur->id; } Vec2 dir{(in.repeat(Act::Right) ? 1.f : 0.f) - (in.repeat(Act::Left) ? 1.f : 0.f), (in.repeat(Act::Down) ? 1.f : 0.f) - (in.repeat(Act::Up) ? 1.f : 0.f)};
        if (cur && dir.len() > 0.1f) { const RoomMeta* best = nullptr; float bs = 1e9f; for (auto* m : lit) { if (m == cur) continue; Vec2 d = m->hearthAt - cur->hearthAt; float along = dot(d, dir.norm()); if (along <= 0.2f) continue; float s = d.len() + std::fabs(dot(d, dir.norm().perp())) * 1.6f; if (s < bs) { bs = s; best = m; } } if (best) { travelTo = best->id; click("uimove"); } }
        if (cur) { const RoomMeta* t = data.room(travelTo); mapPan = lerp(mapPan, t->hearthAt, 0.16f); }
    } else { Vec2 d{in.axisX(), in.axisY()}; mapPan += d * (0.32f / mapZoom); if (in.mouseDown && usingMouse) mapPan -= Vec2{in.mouseDelta.x / (CW * mapZoom), in.mouseDelta.y / (CH * mapZoom)}; }
    float wheel = in.wheel; if (in.menuPressed(Act::Rite) || (in.usingPad && in.menuPressed(Act::Heavy))) wheel = mapZoom > 2.4f ? -9.f : 1.6f; if (wheel != 0) mapZoom = clampf(mapZoom * (1 + 0.16f * wheel), 0.6f, 3.2f);
    float Z = mapZoom; Vec2 mid = r.center(); auto at = [&](float x, float y) { return Vec2{mid.x + (x - mapPan.x) * CW * Z, mid.y + (y - mapPan.y) * CH * Z}; };
    std::set<std::string> hinted; for (auto& m : data.rooms) if (p.visited.count(m.id)) for (auto& l : m.links) if (!p.visited.count(l.to)) hinted.insert(l.to);
    auto clip = [&](Rect q) { float x0 = std::max(q.x, r.x + 4), y0 = std::max(q.y, r.y + 4), x1 = std::min(q.right(), r.right() - 4), y1 = std::min(q.bottom(), r.bottom() - 4); return Rect{x0, y0, x1 - x0, y1 - y0}; };
    for (auto& m : data.rooms) {
        bool seen = p.visited.count(m.id) > 0; if (!seen && !hinted.count(m.id)) continue; const BiomeDef& b = data.biomes.at(m.biome); Vec2 a = at(m.x, m.y); Rect q = clip({a.x + 1.5f, a.y + 1.5f, m.w * CW * Z - 3, m.h * CH * Z - 3}); if (q.w <= 2 || q.h <= 2) continue; bool cur = &m == here;
        if (seen) { Color f = lerp(b.fog, b.accent, 0.22f); g.rect(q, f.alpha(cur ? 0.95f : 0.62f)); g.frame(q, cur ? 2.f : 1.3f, lerp(b.accent, {1, 1, 1, 1}, cur ? 0.6f : 0.1f)); } else { g.frame(q, 1, b.accent.alpha(0.3f)); }
        if (seen) for (auto& l : m.links) { Vec2 d = at(l.x, l.y); if (r.inflated(-8).contains(d)) g.fx(Fx::Disc, d, {5 * Z, 5 * Z}, 0, hex(0xfff0d0, p.visited.count(l.to) ? 0.9f : 0.5f)); }
        if (seen && m.biome == here->biome && Z > 1.9f) { Vec2 c = at(m.x + m.w / 2, m.y + m.h); if (r.inflated(-60).contains(c)) g.text(m.name, {c.x, c.y - 19}, 13, hex(0xe8e2d8, 0.75f), Align::Center); }
    }
    auto mark = [&](int cell, Vec2 c, float s) { if (r.inflated(-14).contains(c)) icon(cell, c, s); };
    for (auto& m : data.rooms) if (p.visited.count(m.id)) {
        Vec2 c = at(m.x + m.w / 2, m.y + m.h / 2); if (m.hearth) mark(64, at(m.hearthAt.x, m.hearthAt.y - 0.3f), (p.hearths.count(m.id) ? 22.f : 13.f) * std::sqrt(Z)); if (m.boss && !p.has("boss_" + m.bossId)) mark(65, c, 22 * std::sqrt(Z)); if (m.mini && !p.has("mini_" + m.bossId)) mark(65, c + Vec2{0, -8}, 15 * std::sqrt(Z)); if (m.shop) mark(67, c + Vec2{16 * Z, 0}, 17 * std::sqrt(Z));
        int left = 0; for (auto& u : m.itemUids) left += !p.has("item_" + u); if (left && p.wears("lampkeeper") && r.inflated(-14).contains(c)) g.fx(Fx::Star, c + Vec2{0, 8 * Z}, {12, 12}, time, hex(0xffe090), Blend::Add);
    }
    if (!p.shadeRoom.empty() && p.shadeCash > 0) if (const RoomMeta* s = data.room(p.shadeRoom)) { Vec2 c = at(s->x + s->w * p.shadePos.x / (s->json.num("width", 40) * TILE), s->y + s->h * p.shadePos.y / (s->json.num("height", 23) * TILE)); if (r.inflated(-10).contains(c)) g.fx(Fx::Flame, c, {16, 24}, 0, hex(0x70a8ff), Blend::Add); }
    for (auto& pin : p.pins) mark(69, at(pin.x, pin.y) + Vec2{0, -10}, 24);
    Vec2 m0 = at(me.x, me.y); if (r.inflated(-10).contains(m0)) { g.glow(m0, 22, hex(0xffd080, 0.6f + 0.3f * std::sin(time * 5))); icon(68, m0, 24); }
    if (travel) {
        const RoomMeta* t = data.room(travelTo); if (t) { Vec2 c = at(t->hearthAt.x, t->hearthAt.y - 0.3f); g.ring(c, 18 + 2 * std::sin(time * 6), 3, hex(0xfff0d0)); g.text(t->name, {640, r.bottom() - 58}, 24, hex(0xfff0d0), Align::Center, Font::Title); g.text(data.biomes.at(t->biome).name, {640, r.bottom() - 28}, 17, hex(0xc8b8a0), Align::Center, Font::Italic); }
        for (auto* m : lit) { Vec2 c = at(m->hearthAt.x, m->hearthAt.y - 0.3f); if (in.mouseClicked && dist(c, in.mouse) < 20) travelTo = m->id; }
        hint(in.prompt(Act::Confirm) + " travel    " + in.prompt(Act::Back) + " back"); if (screenT > 0.15f && (in.menuPressed(Act::Confirm) || in.menuPressed(Act::Jump)) && t) { if (t == here) click("error"); else { stack.clear(); selStack.clear(); click("uiselect"); world->travel(travelTo); return; } } if (back()) close();
    } else {
        g.fx(Fx::Ring, mid, {16, 16}, 0, hex(0xfff0d0, 0.5f)); if (in.menuPressed(Act::Confirm)) { Profile& q = world->pf; bool removed = std::erase_if(q.pins, [&](Vec2 v) { return dist(v, mapPan) < 0.6f; }) > 0; if (!removed && q.pins.size() < 40) q.pins.push_back(mapPan); click("uiselect"); }
        g.text(data.biomes.at(here->biome).name + "  ·  " + here->name, {r.x + 18, r.y + 12}, 20, hex(0xf0c888)); g.text(std::to_string(p.visited.size()) + " / " + std::to_string(data.rooms.size()) + " rooms", {r.right() - 18, r.y + 14}, 17, hex(0x948c88), Align::Right); hint("Move to pan    " + in.prompt(Act::Rite) + " or wheel zooms    " + in.prompt(Act::Confirm) + " places a pin    " + in.prompt(Act::Map) + " closes");
    }
}
