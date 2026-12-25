#include "ui/Ui.h"

void Ui::takeEvents() {
    for (auto& e : world->events) switch (e.type) {
        case WorldEvent::Toast: toasts.push_back({e.a, e.icon}); if (toasts.size() > 6) toasts.erase(toasts.begin()); break;
        case WorldEvent::Banner: banners.push_back({e.a, e.b}); break;
        case WorldEvent::Area: banners.clear(); banners.push_back({e.a, e.b, 0, true}); break;
        case WorldEvent::Talk: startTalk(e.a); break;
        case WorldEvent::Hearth: open(Screen::Hearth); break;
        case WorldEvent::Lore: loreBody = e.a; open(Screen::Lore); break;
        case WorldEvent::Ability: if (top() == Screen::Card) cardQueue.push_back(e.a); else { cardSpec = e.a; open(Screen::Card); } break;
        case WorldEvent::Ending: audio.music("ending", false); audio.setIntensity(0); creditY = 0; endingKind = e.a; endT = 0; stack.clear(); open(Screen::Ending); break;
        case WorldEvent::BossIntro: banners.clear(); bossName = e.a; bossTitle = e.b; bossTitleT = 3.4f; bossShown = 0; break;
    }
    world->events.clear(); world->player.talking = !stack.empty();
}
void Ui::hud(float dt) {
    World& w = *world; const Profile& p = w.pf; float S = cfg.uiScale; g.setUiView(S); const float W = Gfx::VW / S, H = Gfx::VH / S; Tex icons = g.texture("ui/icons.png"); (void)icons;
    if (p.hp != lastHp) { hpFlash = 0.5f; lastHp = p.hp; } hpFlash = std::max(0.f, hpFlash - dt);
    // Candles.
    int mx = p.maxHp(); float x0 = 40, y0 = 40; int perRow = 12;
    for (int i = 0; i < mx; i++) { Vec2 at{x0 + (i % perRow) * 31.f, y0 + (i / perRow) * 40.f}; bool lit = i < p.hp, blue = p.wears("stagheart") && i == mx - 1; float wob = lit ? std::sin(time * 6 + i * 1.7f) * 0.8f : 0; if (lit) g.glow(at - Vec2{0, 8}, 20, blue ? hex(0x60a0ff, 0.35f) : hex(0xff9030, 0.35f)); icon(lit ? (blue ? 62 : 60) : 61, at + Vec2{0, wob}, 42); if (hpFlash > 0 && (i == p.hp || i == p.hp - 1)) g.glow(at, 40, hex(0xff6040, hpFlash)); }
    float y = y0 + 34 + ((mx - 1) / perRow) * 40;
    // Ember gauge with a tick at every cast.
    emberShown += (p.ember - emberShown) * damp(10, dt); float bw = 150 * p.maxEmber() / 100; Rect b{24, y, bw, 13}; g.rect(b.inflated(2), hex(0x100c12, 0.8f)); float k = emberShown / p.maxEmber(); g.quad({b.x, b.y}, {b.x + bw * k, b.y}, {b.x + bw * k, b.bottom()}, {b.x, b.bottom()}, hex(0xc03a14), hex(0xffb040), hex(0xffa030), hex(0xa02c10)); if (k > 0.01f) g.glow({b.x + bw * k, b.y + 6}, 18, hex(0xffb050, 0.6f)); for (float e = 33; e < p.maxEmber(); e += 33) g.rect({b.x + bw * e / p.maxEmber(), b.y, 1.5f, 13}, hex(0x100c12, 0.9f)); g.frame(b.inflated(2), 1, hex(0x9a7a50));
    if (p.hp < p.maxHp() && p.ember >= 33 && w.player.m.grounded && w.combatHeat <= 0 && p.hp <= p.maxHp() / 2) g.text(in.prompt(Act::Heal) + "  Kindle", {b.right() + 14, y - 5}, 16, hex(0xffd8a0, 0.7f + 0.3f * std::sin(time * 4)));
    // Rite, weapon and purse.
    float rx = 46, ry = y + 44; if (!p.rites.empty()) { const std::string& id = p.rites[(size_t)p.rite % p.rites.size()]; bool can = p.ember >= data.progress["rites"][id].num("cost", 33) * (p.wears("overclock") ? 0.75f : 1); icon(data.item("rite:" + id).icon, {rx, ry}, 44, can ? Color{} : Color{0.45f, 0.42f, 0.45f, 1}); g.text(in.prompt(Act::Rite), {rx + 18, ry + 6}, 13, hex(0xe8e2d8)); rx += 60; }
    weaponIcon(p.weapon(), {rx + 6, ry}, 74); if (p.weapons.size() > 1 && w.player.swapT > 0) { float a = clamp01(w.player.swapT * 3); for (int i = 0; i < 4; i++) if (!p.quick[i].empty()) { Vec2 q{rx + 90 + i * 66.f, ry}; g.fx(Fx::Disc, q, {60, 60}, 0, hex(0x14101a, 0.75f * a)); weaponIcon(p.quick[i], q, 60, Color{1, 1, 1, (i == p.current ? 1.f : 0.5f) * a}); g.text(std::to_string(i + 1), q + Vec2{0, 18}, 14, hex(0xf0c888, a), Align::Center); } g.text(w.player.weapon->name, {rx + 90 - 24, ry + 38}, 18, hex(0xf0c888, a)); }
    if (cashShown < 0) cashShown = p.cash; if (cashShown != p.cash) { cashT = 2; int d = p.cash - cashShown; cashShown += std::abs(d) < 8 ? (d > 0 ? 1 : -1) : d / 8; } cashT = std::max(0.f, cashT - dt); icon(57, {W - 130, 34}, 26); g.text(std::to_string(cashShown), {W - 112, 22}, 21 + 2 * clamp01(cashT), lerp(hex(0xe8e2d8), hex(0xffd070), clamp01(cashT)));
    if (w.player.combo > 3) g.text(std::to_string(w.player.combo) + " hits", {W - 30, 58}, 20, hex(0xffc878, clamp01(w.player.comboDecay)), Align::Right, Font::Bold);
    if (cfg.timer) g.text(timeText(p.playTime), {W - 30, H - 34}, 16, hex(0xb0a8a0), Align::Right);
    if (fps > 0) g.text(std::to_string((int)(fps + 0.5f)) + " fps", {W - 30, H - 54}, 15, hex(0x90e090), Align::Right);
    // Prompt above whatever can be used here.
    std::string label = w.interactLabel(); if (!label.empty() && stack.empty()) { Vec2 at = (w.player.m.pos - Vec2{0, 104} - w.cam.topLeft(1, 0)) * (w.cam.zoom / S); std::string key = in.prompt(Act::Interact); float kw = g.textWidth(key, 17, Font::Bold) + 16, tw = g.textWidth(label, 18) + kw + 12; Rect r{at.x - tw / 2, at.y, kw, 25}; g.rect(r, hex(0xf0c888)); g.text(key, {r.center().x, r.y + 1}, 17, hex(0x1a1210), Align::Center, Font::Bold, false); g.text(label, {r.right() + 9, r.y}, 18, hex(0xf4ecdc)); }
    bossBar(dt); drawToasts(dt);
    // Area names and announcements.
    if (!banners.empty() && stack.empty()) {
        Banner& n = banners.front(); n.t += dt; float life = n.area ? 4.2f : 2.6f, a = clamp01(n.t * 2) * clamp01((life - n.t) * 1.6f); float cy = n.area ? H * 0.26f : H * 0.2f, sz = n.area ? 50.f : 30.f; float tw = g.textWidth(n.a, sz, Font::Title);
        g.fx(Fx::Glow, {W / 2, cy + sz * 0.6f}, {tw * 1.7f + 200, sz * 3.4f}, 0, hex(0x000000, 0.5f * a)); g.text(n.a, {W / 2, cy}, sz, hex(0xf6e6c8, a), Align::Center, Font::Title); if (!n.b.empty()) g.text(n.b, {W / 2, cy + sz * 1.35f}, 21, hex(0xc8b8a0, a), Align::Center, Font::Italic); float lw = (tw + 120) * easeOut(n.t * 0.8f); g.fx(Fx::Streak, {W / 2, cy + sz * 1.28f}, {lw, 7}, 0, hex(0xffb868, a * 0.9f), Blend::Add); if (n.t > life) banners.erase(banners.begin());
    }
    g.setScreenView();
    if (w.fade > 0.001f) g.rect({0, 0, 1280, 720}, {0.015f, 0.01f, 0.025f, w.fade});
}
void Ui::bossBar(float dt) {
    World& w = *world; float S = cfg.uiScale, W = Gfx::VW / S, H = Gfx::VH / S; bool on = w.bossState == World::Boss::Intro || w.bossState == World::Boss::Fight; float mx = 1, hp = 0; std::string name = bossName; bool elder = false;
    if (on) hp = w.bossHealth(&mx); else for (auto& a : w.actors) if (a->mini && a->awake && a->alive() && std::fabs(a->pos.x - w.player.m.pos.x) < 760 && std::fabs(a->pos.y - w.player.m.pos.y) < 420) { on = elder = true; hp = a->hp; mx = a->maxHp; name = a->def->str("name", a->id); }
    if (on) { bossShown = bossShown > hp / mx ? std::max(hp / mx, bossShown - dt * 0.22f) : std::min(hp / mx, bossShown + dt * 0.9f); float bw = elder ? 480.f : 680.f, k = clamp01(hp / mx); Rect r{W / 2 - bw / 2, H - 52, bw, elder ? 9.f : 13.f}; g.text(name, {W / 2, r.y - 34}, elder ? 20.f : 24.f, hex(0xf0dcc0), Align::Center, Font::Title); g.rect(r.inflated(3), hex(0x0c080c, 0.85f)); g.rect({r.x, r.y, bw * std::max(k, bossShown), r.h}, hex(0xf0c080, 0.8f)); float kk = std::min(k, bossShown); g.quad({r.x, r.y}, {r.x + bw * kk, r.y}, {r.x + bw * kk, r.bottom()}, {r.x, r.bottom()}, hex(0x8a1c1c), hex(0xe05030), hex(0xb03020), hex(0x601010)); g.frame(r.inflated(3), 1.2f, hex(0xa88858)); for (int i : {-1, 1}) g.fx(Fx::Star, {W / 2 + i * (bw / 2 + 8), r.center().y}, {26, 26}, 0, hex(0xf0c888)); }
    if (bossTitleT > 0) { bossTitleT -= dt; float a = clamp01((3.4f - bossTitleT) * 2.4f) * clamp01(bossTitleT * 1.4f); g.fx(Fx::Glow, {W / 2, H * 0.17f + 50}, {W * 0.9f, 260}, 0, {0, 0, 0, 0.7f * a}); g.fx(Fx::Streak, {W / 2, H * 0.17f + 68}, {620 * easeOut(3.4f - bossTitleT), 7}, 0, hex(0xff7040, a), Blend::Add); g.text(bossName, {W / 2, H * 0.17f + 6}, 44, hex(0xffe4b8, a), Align::Center, Font::Title); g.text(bossTitle, {W / 2, H * 0.17f + 76}, 22, hex(0xd0b8a0, a), Align::Center, Font::Italic); }
}
void Ui::drawToasts(float dt) {
    float S = cfg.uiScale, W = Gfx::VW / S, y = 88; for (auto& t : toasts) { t.t += dt; float life = 3.6f + t.s.size() * 0.02f, a = clamp01(t.t * 5) * clamp01((life - t.t) * 2.5f), w = g.textWidth(t.s, 18) + (t.icon >= 0 ? 48 : 24); Rect r{W - 24 - w * easeOut(t.t * 4), y, w, 34}; g.rect(r, hex(0x14101a, 0.82f * a)); g.rect({r.x, r.y, 3, 34}, hex(0xf0a850, a)); if (t.icon >= 0) { if (t.icon >= 60 && t.icon < 63) icon(t.icon, {r.x + 22, r.y + 17}, 30, {1, 1, 1, a}); else icon(t.icon, {r.x + 22, r.y + 17}, 28, {1, 1, 1, a}); } g.text(t.s, {r.x + (t.icon >= 0 ? 40.f : 14.f), r.y + 4}, 18, hex(0xece4d8, a)); y += 40; if (t.t > life) t.t = 1e9f; }
    std::erase_if(toasts, [](auto& t) { return t.t > 1e8f; });
}
