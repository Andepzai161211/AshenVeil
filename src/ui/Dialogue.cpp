#include "ui/Ui.h"

static const Color GOLD = hex(0xf0c888), TEXT = hex(0xe8e2d8), DIM = hex(0x948c88);

void Ui::startTalk(const std::string& id) {
    const Json& n = data.npcs[id]; const Profile& p = world->pf; talk = nullptr; talkId = id;
    for (auto& e : n["talk"].items()) { bool ok = true; for (auto& f : e["if"].items()) ok &= p.has(f.str()); for (auto& f : e["not"].items()) ok &= !p.has(f.str()); if (ok) { talk = &e; break; } }
    if (!talk) return;
    line = 0; typed = 0; open(Screen::Dialogue);
}
void Ui::finishTalk() {
    const Json* t = talk; std::string id = talkId; talk = nullptr; stack.pop_back(); if (!selStack.empty()) { sel = selStack.back(); selStack.pop_back(); }
    world->setFlag("talked_" + id); for (auto& f : (*t)["set"].items()) world->setFlag(f.str()); if (t->has("quest")) world->startQuest(t->str("quest", "")); world->applyRewards((*t)["give"]); world->checkQuests(); if (t->has("shop")) { shopId = t->str("shop", ""); open(Screen::Shop); }
}
void Ui::dialogue(float dt) {
    if (!talk) { close(); return; } const Json& n = data.npcs[talkId]; const std::string text = (*talk)["lines"][(size_t)line].str(); float before = typed; typed += dt * 48; bool full = typed >= text.size(); if (!full && (int)(before / 4) != (int)(typed / 4)) { int v = n.integer("voice", 1); audio.play("talk" + std::to_string(v), 0.22f, world->rng.range(0.9f, 1.15f)); }
    Rect r{190, 508, 900, 172}; panel(r, 0.92f); float nw = g.textWidth(n.str("name", ""), 24, Font::Title); g.rect({r.x + 24, r.y - 22, nw + 40, 40}, hex(0x1c1620)); g.frame({r.x + 24, r.y - 22, nw + 40, 40}, 1.5f, hex(0x8a7050)); g.text(n.str("name", ""), {r.x + 44, r.y - 19}, 24, GOLD, Align::Left, Font::Title); g.text(n.str("role", ""), {r.right() - 24, r.y + 10}, 16, DIM, Align::Right, Font::Italic);
    g.paragraph(text, {r.x + 34, r.y + 34, r.w - 68, 120}, 23, TEXT, Font::Body, full ? -1 : (int)typed); if (full) g.fx(Fx::Flame, {r.right() - 34, r.bottom() - 28 + 2 * std::sin(time * 6)}, {15, 23}, 0, hex(0xffa848), Blend::Add);
    if (screenT > 0.12f && (confirm() || in.menuPressed(Act::Light) || in.mouseClicked)) { if (!full) typed = 1e6f; else if (++line >= (int)(*talk)["lines"].size()) finishTalk(); else { typed = 0; click("uimove"); } } else if (screenT > 0.2f && back()) finishTalk();
}
void Ui::shop() {
    World& w = *world; Profile& p = w.pf; const Json& s = data.progress["shops"][shopId]; backdrop(0.7f); Rect r{150, 80, 980, 560}; panel(r); g.text(s.str("title", "Shop"), {r.x + 34, r.y + 22}, 30, GOLD, Align::Left, Font::Title); icon(57, {r.right() - 150, r.y + 42}, 28); g.text(std::to_string(p.cash), {r.right() - 130, r.y + 28}, 22, TEXT); icon(52, {r.right() - 260, r.y + 42}, 28); g.text(std::to_string(p.ore), {r.right() - 240, r.y + 28}, 22, TEXT);
    struct Row { std::string name, desc, spec; int cost, ore, icon; bool sold; std::string flag, weapon; }; std::vector<Row> rows; int i = 0;
    if (s.boolean("forge", false)) for (auto& id : p.weapons) { int lv = p.weaponLevel.count(id) ? p.weaponLevel[id] : 0; const WeaponDef* wd = data.weapon(id); if (lv < 4) { const Json& c = data.progress["forge"][(size_t)lv]; static const float POW[] = {1, 1.35f, 1.75f, 2.2f, 2.7f}; rows.push_back({wd->name + " +" + std::to_string(lv + 1), "Hone the edge. Damage " + std::to_string((int)(wd->dmg * POW[lv] + 0.5f)) + " to " + std::to_string((int)(wd->dmg * POW[lv + 1] + 0.5f)) + ".", "", c[1].integer(), c[0].integer(), -1, false, "", id}); } }
    for (auto& e : s["items"].items()) { std::string flag = "buy_" + shopId + "_" + std::to_string(i++); if (!e[2].isNull() && !p.has(e[2].str())) continue; ItemInfo it = data.item(e[0].str()); rows.push_back({it.name, it.desc, e[0].str(), e[1].integer(), 0, it.icon, p.has(flag) || (e[0].str().rfind("sigil:", 0) == 0 && p.sigils.count(e[0].str().substr(6))), flag, ""}); }
    move(sel, (int)rows.size(), Act::Up, Act::Down); int first = std::max(0, std::min(sel - 4, (int)rows.size() - 9)); int buy = -1;
    for (int k = first; k < (int)rows.size() && k < first + 9; k++) { Row& o = rows[(size_t)k]; Rect c{r.x + 28, r.y + 84 + (k - first) * 50.f, 540, 46}; if (in.mouseMoved && c.contains(in.mouse)) sel = k; bool on = k == sel, can = !o.sold && p.cash >= o.cost && p.ore >= o.ore; if (on) { g.rect(c, hex(0xff9a40, 0.13f)); g.frame(c, 1, hex(0x8a7050)); } if (o.icon >= 0) icon(o.icon, {c.x + 26, c.center().y}, 38, o.sold ? Color{0.4f, 0.4f, 0.4f, 1} : Color{}); else weaponIcon(o.weapon, {c.x + 26, c.center().y}, 58); g.text(o.name, {c.x + 58, c.y + 9}, 21, o.sold ? hex(0x5a5458) : on ? hex(0xfff0d0) : TEXT); g.text(o.sold ? "sold" : std::to_string(o.cost) + (o.ore ? "  +" + std::to_string(o.ore) + " ore" : ""), {c.right() - 14, c.y + 10}, 19, o.sold ? hex(0x5a5458) : can ? GOLD : hex(0xc07060), Align::Right); if (in.mouseClicked && c.contains(in.mouse)) buy = k; }
    if (rows.empty()) g.text("Nothing left to sell.", {r.x + 40, r.y + 100}, 20, DIM, Align::Left, Font::Italic); else { Row& o = rows[(size_t)std::min(sel, (int)rows.size() - 1)]; Rect d{r.x + 600, r.y + 96, 340, 380}; if (o.icon >= 0) icon(o.icon, {d.center().x, d.y + 60}, 110); else weaponIcon(o.weapon, {d.center().x, d.y + 60}, 220); g.text(o.name, {d.center().x, d.y + 132}, 24, hex(0xfff0d0), Align::Center, Font::Title); g.paragraph(o.desc, {d.x + 10, d.y + 180, d.w - 20, 200}, 20, TEXT, Font::Italic); }
    if (screenT > 0.15f && confirm() && !rows.empty() && !in.mouseClicked) buy = sel;
    if (buy >= 0) { Row o = rows[(size_t)buy]; if (o.sold || p.cash < o.cost || p.ore < o.ore) click("error"); else { p.cash -= o.cost; p.ore -= o.ore; click("buy"); if (!o.weapon.empty()) { p.weaponLevel[o.weapon]++; w.toast(o.name, 52); } else { w.setFlag(o.flag); w.grant(o.spec); } w.saveRequested = true; } }
    hint(in.prompt(Act::Confirm) + " buy    " + in.prompt(Act::Back) + " leave"); if (screenT > 0.1f && back()) close();
}
void Ui::hearth() {
    backdrop(0.35f); g.text(data.room(world->room.id())->name, {640, 150}, 36, GOLD, Align::Center, Font::Title); g.text("The hearth remembers you.", {640, 200}, 20, hex(0xc8b8a0), Align::Center, Font::Italic); int k = list({"Rise", "Travel", "Weapons and Sigils", "Look at the Map"}, 640, 270, 52, 26); int lit = (int)world->pf.hearths.size(); if (lit < 2) g.text("Kindle another hearth to travel between them.", {640, 500}, 17, DIM, Align::Center);
    if (k == 0 || (screenT > 0.15f && back())) { world->player.anim.play("idle"); close(); return; } if (k == 1) { if (lit < 2) click("error"); else open(Screen::Travel); } if (k == 2) { tab = 2; open(Screen::Pause); } if (k == 3) { tab = 1; open(Screen::Pause); }
}
void Ui::lore() {
    backdrop(0.6f); Rect r{340, 180, 600, 330}; panel(r); g.fx(Fx::Glow, r.center(), {700, 420}, 0, world->room.biome->accent.alpha(0.12f), Blend::Add); g.text("Lorestone", {640, r.y + 24}, 24, GOLD, Align::Center, Font::Title); auto lines = g.wrap(loreBody, r.w - 90, 23, Font::Italic); float y = r.y + 80 + std::max(0.f, (180 - lines.size() * 30.f) / 2); for (auto& l : lines) { g.text(l, {640, y}, 23, TEXT, Align::Center, Font::Italic); y += 30; } hint(in.prompt(Act::Interact) + " close"); if (screenT > 0.2f && (confirm() || back() || in.mouseClicked)) close();
}
void Ui::card() {
    backdrop(0.72f); ItemInfo it = data.item(cardSpec); float t = easeOut(screenT * 1.6f); Vec2 c{640, 250}; for (int i = 0; i < 10; i++) g.fx(Fx::Trail, c, {520 * t, 26}, i * TAU / 10 + time * 0.12f, hex(0xffb050, 0.13f), Blend::Add); g.glow(c, 170 * t, hex(0xffa040, 0.5f)); bool weapon = cardSpec.rfind("weapon:", 0) == 0; if (weapon) weaponIcon(Data::weaponId(cardSpec.substr(7)), c, 330 * t); else icon(it.icon, c, 150 * t);
    bool ab = cardSpec.rfind("ability:", 0) == 0, rite = cardSpec.rfind("rite:", 0) == 0; g.text(ab ? "Ability learned" : rite ? "Rite learned" : weapon ? "Weapon found" : "Obtained", {640, 378}, 19, DIM, Align::Center, Font::Italic); g.text(it.name, {640, 402}, 42, hex(0xffe8c0, t), Align::Center, Font::Title); std::string d = it.desc; static const std::pair<const char*, Act> K[] = {{"{dash}", Act::Dash}, {"{jump}", Act::Jump}, {"{heavy}", Act::Heavy}, {"{grapple}", Act::Grapple}}; for (auto& [k, a] : K) for (size_t p; (p = d.find(k)) != std::string::npos;) d.replace(p, std::strlen(k), "[" + in.prompt(a) + "]");
    if (rite) d += "  Press [" + in.prompt(Act::Rite) + "] to cast."; if (weapon) d += "  Press 1-4 to switch weapons."; float y = 472; for (auto& l : g.wrap(d, 720, 23)) { g.text(l, {640, y}, 23, TEXT.alpha(t), Align::Center); y += 32; } if (screenT > 0.8f) { hint(in.prompt(Act::Confirm) + " continue"); if (confirm() || back() || in.mouseClicked) { if (!cardQueue.empty()) { cardSpec = cardQueue.front(); cardQueue.erase(cardQueue.begin()); screenT = 0; click("ability"); } else close(); } }
}
