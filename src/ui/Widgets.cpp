#include "ui/Ui.h"

static const Color GOLD = hex(0xf0c888), TEXT = hex(0xe8e2d8), DIM = hex(0x948c88);

void Ui::icon(int c, Vec2 at, float s, Color k) { g.sprite(g.texture("ui/icons.png"), {(c % 10) * 96.f + 0.5f, (c / 10) * 96.f + 0.5f, 95, 95}, at, {s, s}, 0, {0.5f, 0.5f}, k); }
void Ui::weaponIcon(const std::string& id, Vec2 at, float w, Color c) { if (!id.empty()) g.sprite(g.texture("weapons/" + id + ".png"), {0, 0, 320, 128}, at, {w, w * 0.4f}, -0.62f, {0.5f, 0.5f}, c); }
void Ui::panel(Rect r, float a) {
    g.rect(r, hex(0x12101a, a)); g.frame(r, 1.5f, hex(0x8a7050, a)); g.frame(r.inflated(-5), 1, hex(0x4a3e38, a * 0.8f));
    for (Vec2 c : {Vec2{r.x, r.y}, Vec2{r.right(), r.y}, Vec2{r.x, r.bottom()}, Vec2{r.right(), r.bottom()}}) g.fx(Fx::Star, c, {20, 20}, 0, GOLD.alpha(a));
}
void Ui::heading(const std::string& s, float y) { g.text(s, {640, y}, 34, GOLD, Align::Center, Font::Title); float w = g.textWidth(s, 34, Font::Title) / 2 + 26; for (int i : {-1, 1}) g.fx(Fx::Streak, {640 + i * (w + 50), y + 24}, {110, 10}, 0, GOLD.alpha(0.7f), Blend::Add); }
void Ui::hint(const std::string& s) { g.text(s, {640, 686}, 17, DIM, Align::Center); }
bool Ui::confirm() const { return in.menuPressed(Act::Confirm) || in.menuPressed(Act::Jump) || (top() != Screen::Pause && in.menuPressed(Act::Interact)); }
bool Ui::back() const { return in.menuPressed(Act::Back) || in.menuPressed(Act::Pause); }
void Ui::move(int& v, int n, Act a, Act b, bool wrap) {
    if (n <= 0) return; int o = v; if (in.repeat(a)) v--; if (in.repeat(b)) v++;
    if (wrap) v = (v % n + n) % n; else v = std::clamp(v, 0, n - 1);
    if (v != o) { click("uimove"); usingMouse = false; }
}
int Ui::list(const std::vector<std::string>& items, float x, float y, float step, float size, Align al, const std::vector<bool>* off) {
    move(sel, (int)items.size(), Act::Up, Act::Down); int hit = -1; auto dead = [&](int i) { return off && (*off)[(size_t)i]; };
    for (int i = 0; i < (int)items.size(); i++) {
        float w = g.textWidth(items[(size_t)i], size, Font::Bold); Rect r{al == Align::Center ? x - w / 2 - 30 : x - 14, y + i * step - 4, w + 60, step - 2};
        if (in.mouseMoved && r.contains(in.mouse)) { usingMouse = true; if (sel != i) { sel = i; click("uimove"); } }
        bool s = i == sel; Color c = dead(i) ? hex(0x5a5458) : s ? hex(0xfff0d0) : hex(0xb8aea4);
        if (s) { float cx = al == Align::Center ? x : x + w / 2; g.fx(Fx::Glow, {cx, y + i * step + size * 0.62f}, {w + 170, step * 1.5f}, 0, hex(0xff9a40, 0.20f), Blend::Add); if (al == Align::Center) for (int k : {-1, 1}) g.fx(Fx::Flame, {x + k * (w / 2 + 24), y + i * step + size * 0.58f}, {13, 20 + 2 * std::sin(time * 9 + k)}, 0, hex(0xffa848), Blend::Add); else g.fx(Fx::Flame, {x - 16, y + i * step + size * 0.58f}, {13, 20 + 2 * std::sin(time * 9)}, 0, hex(0xffa848), Blend::Add); }
        g.text(items[(size_t)i], {x, y + i * step}, size, c, al, Font::Bold);
        if (in.mouseClicked && r.contains(in.mouse)) { sel = i; hit = i; }
    }
    if (!in.mouseClicked && screenT > 0.12f && confirm()) hit = sel;
    if (hit >= 0 && dead(hit)) { click("error"); return -1; }
    if (hit >= 0) click("uiselect");
    return hit;
}
std::string Ui::timeText(double s) { int m = (int)(s / 60); char b[32]; std::snprintf(b, sizeof b, "%d:%02d", m / 60, m % 60); return b; }
void Ui::backdrop(float dim) { g.rect({0, 0, 1280, 720}, hex(0x07060c, dim * std::min(1.f, screenT * 6))); }

void Ui::open(Screen s) { selStack.push_back(sel); stack.push_back(s); sel = sel2 = 0; screenT = 0; if (s == Screen::Title) infos.clear(); if (s == Screen::SlotsNew || s == Screen::SlotsLoad) refreshSlots(); if (s == Screen::Pause || s == Screen::Travel) mapReady = false; if (s == Screen::Credits) creditY = 0; }
void Ui::close() { if (stack.empty()) return; stack.pop_back(); sel = selStack.empty() ? 0 : selStack.back(); if (!selStack.empty()) selStack.pop_back(); screenT = 0; click("uiback"); }

void Ui::frame(float dt) {
    time += dt; screenT += dt; if (in.mouseMoved) usingMouse = true; if (in.usingPad) usingMouse = false;
    if (world) { takeEvents(); if (top() != Screen::Ending && top() != Screen::Title) hud(dt); }
    g.setScreenView();
    switch (top()) {
        case Screen::None: break;
        case Screen::Title: title(); break;
        case Screen::SlotsNew: slots(true); break;
        case Screen::SlotsLoad: slots(false); break;
        case Screen::Confirm: confirmErase(); break;
        case Screen::Settings: settings(); break;
        case Screen::Bindings: bindings(); break;
        case Screen::Credits: credits(dt); break;
        case Screen::Pause: pause(); break;
        case Screen::Dialogue: dialogue(dt); break;
        case Screen::Shop: shop(); break;
        case Screen::Hearth: hearth(); break;
        case Screen::Travel: backdrop(0.86f); heading("Travel between Hearths", 26); map({60, 90, 1160, 560}, true); break;
        case Screen::Lore: lore(); break;
        case Screen::Card: card(); break;
        case Screen::Ending: ending(dt); break;
    }
    if (saveIcon > 0) { saveIcon -= dt; float a = clamp01(saveIcon * 2); g.fx(Fx::Flame, {1236, 676}, {26, 36 + 4 * std::sin(time * 10)}, 0, hex(0xffa848, a), Blend::Add); g.text("Saved", {1214, 668}, 16, TEXT.alpha(a * 0.8f), Align::Right); }
}
