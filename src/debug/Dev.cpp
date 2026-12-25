#include "debug/Dev.h"
#include "game/Game.h"
#include <cstdarg>
#include <fstream>
#include <sstream>

namespace dev {
static FILE* logFile = nullptr; static bool console = false; static std::string typed; static std::vector<std::string> replies, history; static int hist = 0;

void openLog(const std::string& p) { logFile = std::fopen(p.c_str(), "w"); }
void report(const char* f, ...) { char b[2048]; va_list a; va_start(a, f); std::vsnprintf(b, sizeof b, f, a); va_end(a); if (logFile) { std::fprintf(logFile, "%s\n", b); std::fflush(logFile); } else SDL_Log("%s", b); }
bool act(const std::string& n, int& out) { static const char* N[ACT_COUNT] = {"left", "right", "up", "down", "jump", "sprint", "light", "heavy", "dash", "interact", "rite", "heal", "grapple", "nextrite", "map", "pause", "w1", "w2", "w3", "w4", "confirm", "back", "tabl", "tabr"}; for (int i = 0; i < ACT_COUNT; i++) if (n == N[i]) { out = i; return true; } return false; }

std::string exec(Game& g, const std::string& cmd) {
    std::stringstream s(cmd); std::string c, a; s >> c >> a; if (c == "new") { g.newGame(3); return "new game in slot 4"; } if (c == "loadslot") return g.loadGame(std::atoi(a.c_str())) ? "loaded" : "failed"; if (c == "title") { g.toTitle(false); return "title"; }
    if (!g.world) return "no session"; World& w = *g.world; Profile& p = g.profile;
    if (c == "tp") { if (!g.data.room(a)) return "no such room"; float x, y; if (s >> x >> y) { Vec2 at{x * TILE, y * TILE}; w.enterRoom(a, -1, &at); } else { const RoomMeta* m = g.data.room(a); w.enterRoom(a, m->hearth ? -2 : m->links.empty() ? -1 : 0); } g.ui->reset(Screen::None); return "at " + a; }
    if (c == "give") { if (a == "all") { p.abilities = AB_All; for (auto& d : g.data.weapons) if (std::find(p.weapons.begin(), p.weapons.end(), d.id) == p.weapons.end()) p.weapons.push_back(d.id); for (size_t i = 0; i < 4 && i < p.weapons.size(); i++) p.quick[i] = p.weapons[i]; for (auto& id : g.data.sigilOrder) p.sigils.insert(id); p.rites = g.data.riteOrder; p.notches = 14; p.shards = 28; p.vessels = 9; p.ore = 60; p.cash = 9999; p.hp = p.maxHp(); p.ember = p.maxEmber(); return "everything"; } w.grant(a, a.find("ability") == std::string::npos); return "gave " + a; }
    if (c == "weapon") { std::string id = Data::weaponId(a); if (!g.data.weapon(id)) return "no such weapon"; p.quick[0] = id; p.current = 0; if (std::find(p.weapons.begin(), p.weapons.end(), id) == p.weapons.end()) p.weapons.push_back(id); w.player.equipCurrent(w); return id; }
    if (c == "level") { int v = std::atoi(a.c_str()); for (auto& id : p.weapons) p.weaponLevel[id] = v; return "weapon level " + a; }
    if (c == "sigil") { p.sigils.insert(a); if (!p.wears(a)) p.equipped.push_back(a); return a; }
    if (c == "rite") { p.rites = {a}; p.rite = 0; p.ember = p.maxEmber(); return a; }
    if (c == "flag") { w.setFlag(a); return "set " + a; } if (c == "unflag") { p.flags.erase(a); return "cleared " + a; }
    if (c == "hp") { p.hp = std::clamp(std::atoi(a.c_str()), 1, p.maxHp()); return "hp"; } if (c == "ember") { p.ember = p.maxEmber(); return "ember"; } if (c == "cash") { p.cash = std::atoi(a.c_str()); return "cash"; }
    if (c == "spawn") { Vec2 at = w.player.m.pos + Vec2{w.player.m.facing * 220.f, -10}; float x, y; if (s >> x >> y) at = {x * TILE, y * TILE}; Actor* n = w.spawn(a, at, false); if (!n) return "no such creature"; return "spawned " + a; }
    if (c == "boss") { for (auto& m : g.data.rooms) if (m.boss && m.bossId == a) { p.flags.erase("boss_" + a); w.enterRoom(m.id, 0); Vec2 at = {w.room.arena.x + 140, w.room.arena.bottom()}; w.player.reset(w, at, 1); w.cam.snap(at); return "facing " + a; } return "no such boss"; }
    if (c == "killall") { for (auto& e : w.actors) if (e->alive()) { HitInfo h; h.dmg = 1e6f; h.dir = {1, 0}; h.at = e->center(); e->invuln = false; e->hit(w, h); } return "done"; }
    if (c == "visitall") { for (auto& m : g.data.rooms) { p.visited.insert(m.id); if (m.hearth) p.hearths.insert(m.id); } return "map revealed"; }
    if (c == "god") { w.dev.god ^= 1; return w.dev.god ? "god on" : "god off"; } if (c == "noai") { w.dev.noAI ^= 1; return "ai toggled"; } if (c == "fly") { w.dev.fly ^= 1; return "fly toggled"; }
    if (c == "boxes") { w.dev.on = true; w.dev.hitboxes ^= 1; return "boxes"; } if (c == "tiles") { w.dev.on = true; w.dev.tiles ^= 1; return "tiles"; } if (c == "info") { w.dev.on = true; w.dev.info ^= 1; return "info"; } if (c == "fps") { w.dev.timing ^= 1; return "fps"; }
    if (c == "quest") { w.startQuest(a); return a; } if (c == "event") { w.events.push_back({a == "lore" ? WorldEvent::Lore : a == "hearth" ? WorldEvent::Hearth : a == "kindled" || a == "lifted" ? WorldEvent::Ending : WorldEvent::Talk, a == "lore" ? g.data.loreText(w.room.id()) : a}); return "sent"; }
    if (c == "ability") { w.events.push_back({WorldEvent::Ability, a}); return a; } if (c == "pause") { g.ui->openPause(std::atoi(a.c_str())); return "pause"; } if (c == "save") { g.save(); return "saved"; }
    return "commands: tp boss spawn give weapon level sigil rite flag unflag hp ember cash quest killall visitall god noai fly boxes tiles info fps save";
}
bool event(Game& g, const SDL_Event& e) {
    if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_GRAVE) { console = !console; if (console) SDL_StartTextInput(g.window); else SDL_StopTextInput(g.window); g.input.clear(); return true; }
    if (!console && e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) { static const std::pair<int, const char*> K[] = {{SDL_SCANCODE_F1, "info"}, {SDL_SCANCODE_F2, "boxes"}, {SDL_SCANCODE_F3, "tiles"}, {SDL_SCANCODE_F4, "fps"}, {SDL_SCANCODE_F5, "god"}, {SDL_SCANCODE_F6, "noai"}, {SDL_SCANCODE_F7, "fly"}, {SDL_SCANCODE_F8, "give all"}, {SDL_SCANCODE_F9, "visitall"}, {SDL_SCANCODE_F10, "killall"}}; for (auto& [k, c] : K) if ((int)e.key.scancode == k) { std::string r = exec(g, c); if (g.world) g.world->toast("dev: " + r); return true; } }
    if (!console) return false;
    if (e.type == SDL_EVENT_TEXT_INPUT) { if (e.text.text[0] != '`' && e.text.text[0] != '~') typed += e.text.text; return true; }
    if (e.type == SDL_EVENT_KEY_DOWN) {
        auto sc = e.key.scancode; if (sc == SDL_SCANCODE_BACKSPACE && !typed.empty()) typed.pop_back();
        else if (sc == SDL_SCANCODE_RETURN && !typed.empty()) { replies.push_back("> " + typed + "   " + exec(g, typed)); if (replies.size() > 8) replies.erase(replies.begin()); history.push_back(typed); hist = (int)history.size(); typed.clear(); }
        else if (sc == SDL_SCANCODE_UP && hist > 0) typed = history[(size_t)--hist]; else if (sc == SDL_SCANCODE_ESCAPE) { console = false; SDL_StopTextInput(g.window); }
        else if (sc == SDL_SCANCODE_TAB) { size_t k = typed.rfind(' '); std::string stem = k == std::string::npos ? "" : typed.substr(k + 1); std::vector<std::string> all; if (typed.rfind("tp ", 0) == 0) for (auto& r : g.data.rooms) all.push_back(r.id); if (typed.rfind("boss ", 0) == 0) for (auto& [i, v] : g.data.bosses.members()) all.push_back(i); if (typed.rfind("spawn ", 0) == 0) for (auto& [i, v] : g.data.enemies.members()) all.push_back(i); if (typed.rfind("weapon ", 0) == 0) for (auto& v : g.data.weapons) all.push_back(v.id); for (auto& x : all) if (x.rfind(stem, 0) == 0) { typed = typed.substr(0, k + 1) + x; break; } }
        return true;
    }
    return e.type == SDL_EVENT_KEY_UP;
}
void draw(Game& g, float) {
    Gfx& x = g.gfx; x.setScreenView();
    if (g.world && g.world->dev.info) { World& w = *g.world; char b[256]; float y = 150; auto row = [&](const std::string& s) { x.text(s, {24, y}, 16, hex(0xa0ffb0)); y += 19; }; const Motor& m = w.player.m;
        row("room " + w.room.id() + (w.room.hasArena ? "  (arena)" : "")); std::snprintf(b, sizeof b, "pos %.1f %.1f   vel %.0f %.0f", m.pos.x / TILE, m.pos.y / TILE, m.vel.x, m.vel.y); row(b); row(std::string("state ") + w.player.stateName() + (m.grounded ? "  grounded" : "") + (w.player.inv > 0 ? "  invulnerable" : "")); std::snprintf(b, sizeof b, "actors %d  shots %d  sim %.2f ms  draws %d", (int)w.actors.size(), (int)w.combat.projs.size(), w.simMs, x.drawCalls); row(b); }
    if (console) { x.rect({0, 470, 1280, 250}, {0, 0, 0, 0.8f}); float y = 482; for (auto& r : replies) { x.text(r, {20, y}, 17, hex(0xc0c8c0)); y += 22; } x.text("> " + typed + "_", {20, 690}, 19, hex(0xffe0a0)); }
}

// One command per line: console commands, plus wait/fast (60 Hz frames), hold/release/tap <action>, shot <name>.
int runScript(Game& g, const std::string& file) {
    std::ifstream in(file); if (!in) { report("script not found: %s", file.c_str()); return 2; } std::string line; int bad = 0; auto frame = [&](bool draw) { SDL_PumpEvents(); SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST); if (draw) { g.simulate(2); g.render(1 / 60.f, 1); g.handleRequests(); } else g.simulate(2); g.input.newFrame(); };
    while (std::getline(in, line)) { if (!line.empty() && line.back() == '\r') line.pop_back(); if (line.empty() || line[0] == '#') continue; std::stringstream s(line); std::string c, a; s >> c >> a; int k = 0;
        if (c == "wait") for (int i = 0; i < std::atoi(a.c_str()); i++) frame(true); else if (c == "fast") for (int i = 0; i < std::atoi(a.c_str()); i++) frame(false);
        else if (c == "real") for (int i = 0; i < std::atoi(a.c_str()); i++) { frame(true); SDL_Delay(16); }
        else if (c == "hold" || c == "release" || c == "tap") { if (!act(a, k)) { report("unknown action %s", a.c_str()); bad++; continue; } g.input.inject((Act)k, c != "release"); if (c == "tap") { frame(true); g.input.inject((Act)k, false); frame(true); } }
        else if (c == "shot") { frame(true); if (!g.gfx.screenshot(g.opt.out + "/" + a + ".png")) bad++; }
        else if (c == "state") { World* w = g.world.get(); if (w) report("%s: room %s pos %.1f %.1f vel %.0f %.0f %s hp %d ember %.0f cash %d actors %d screen %d", a.c_str(), w->room.id().c_str(), w->player.m.pos.x / TILE, w->player.m.pos.y / TILE, w->player.m.vel.x, w->player.m.vel.y, w->player.stateName(), g.profile.hp, g.profile.ember, g.profile.cash, (int)w->actors.size(), (int)g.ui->top()); }
        else { std::string r = exec(g, line); if (r.rfind("no such", 0) == 0 || r.rfind("commands", 0) == 0) { report("%s -> %s", line.c_str(), r.c_str()); bad++; } } }
    report("script finished, %d problems", bad); return bad ? 1 : 0;
}
}
