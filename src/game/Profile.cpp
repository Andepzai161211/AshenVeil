#include "game/Profile.h"
#include <SDL3/SDL.h>

int Profile::notchesUsed(const Data& d) const { int n = 0; for (auto& s : equipped) n += d.progress["sigils"][s].integer("cost", 1); return n; }
float Profile::weaponPower(const std::string& id) const {
    static const float POWER[] = {1, 1.35f, 1.75f, 2.2f, 2.7f};
    auto it = weaponLevel.find(id); return POWER[it == weaponLevel.end() ? 0 : std::clamp(it->second, 0, 4)];
}
float Profile::completion(const Data& d) const {
    float bosses = 0, nb = 0, items = 0, ab = 0;
    for (auto& r : d.rooms) { if (r.boss || r.mini) { nb++; bosses += has((r.boss ? "boss_" : "mini_") + r.bossId); } for (auto& u : r.itemUids) items += has("item_" + u); }
    for (int i = 0; i < ABILITY_COUNT; i++) ab += (abilities >> i) & 1;
    return 100.f * (0.35f * bosses / std::max(1.f, nb) + 0.25f * items / std::max(1, d.totalItems) + 0.2f * ab / ABILITY_COUNT + 0.2f * visited.size() / std::max<size_t>(1, d.rooms.size()));
}

template <class C> static Json list(const C& c) { Json a = Json::array(); for (auto& s : c) a.push(s); return a; }
template <class M> static Json table(const M& m) { Json o = Json::object(); for (auto& [k, v] : m) o.set(k, v); return o; }
Json Profile::toJson() const {
    Json j = Json::object();
    j.set("version", VERSION); j.set("flags", list(flags)); j.set("visited", list(visited)); j.set("hearths", list(hearths)); j.set("broken", list(broken));
    j.set("abilities", (int)abilities); j.set("weapons", list(weapons)); j.set("weaponLevel", table(weaponLevel));
    Json q = Json::array(); for (auto& s : quick) q.push(s); j.set("quick", q); j.set("current", current);
    j.set("sigils", list(sigils)); j.set("equipped", list(equipped)); j.set("notches", notches); j.set("rites", list(rites)); j.set("rite", rite);
    j.set("shards", shards); j.set("vessels", vessels); j.set("ore", ore); j.set("cash", cash); j.set("hp", hp); j.set("ember", ember);
    j.set("kills", table(kills)); j.set("quests", table(quests)); j.set("hearthRoom", hearthRoom); j.set("room", room);
    j.set("shadeRoom", shadeRoom); j.set("shadeX", shadePos.x); j.set("shadeY", shadePos.y); j.set("shadeCash", shadeCash);
    j.set("playTime", playTime); j.set("deaths", deaths); j.set("finished", finished);
    Json p = Json::array(); for (auto& v : pins) { Json e = Json::array(); e.push(v.x); e.push(v.y); p.push(e); } j.set("pins", p);
    return j;
}
bool Profile::fromJson(const Json& j, const Data& d, std::string& err) {
    if (!j.isObject() || !j["version"].isNumber() || !j["flags"].isArray()) { err = "not an Ashen Veil save"; return false; }
    int ver = j.integer("version", 0);
    if (ver > VERSION) { err = "saved by a newer version of the game"; return false; }
    if (ver < 1) { err = "unsupported version"; return false; }
    *this = Profile();
    auto set = [&](const char* k, std::set<std::string>& s) { for (auto& e : j[k].items()) if (e.isString()) s.insert(e.str()); };
    set("flags", flags); set("visited", visited); set("hearths", hearths); set("broken", broken); set("sigils", sigils);
    for (auto it = visited.begin(); it != visited.end();) it = d.room(*it) ? std::next(it) : visited.erase(it);
    for (auto it = hearths.begin(); it != hearths.end();) it = d.room(*it) && d.room(*it)->hearth ? std::next(it) : hearths.erase(it);
    for (auto it = sigils.begin(); it != sigils.end();) it = d.progress["sigils"].has(it->c_str()) ? std::next(it) : sigils.erase(it);
    abilities = (uint32_t)j.integer("abilities", 0) & AB_All;
    weapons.clear(); for (auto& e : j["weapons"].items()) if (d.weapon(e.str())) weapons.push_back(e.str());
    if (weapons.empty()) weapons.push_back("wickblade");
    auto owns = [&](const std::string& w) { return std::find(weapons.begin(), weapons.end(), w) != weapons.end(); };
    for (auto& [k, v] : j["weaponLevel"].members()) if (owns(k)) weaponLevel[k] = std::clamp(v.integer(), 0, 4);
    for (int i = 0; i < 4; i++) { std::string w = j["quick"][i].str(); quick[i] = owns(w) ? w : ""; }
    if (quick[0].empty()) quick[0] = weapons[0];
    current = std::clamp(j.integer("current", 0), 0, 3); if (quick[current].empty()) current = 0;
    notches = std::clamp(j.integer("notches", 3), 3, 14);
    for (auto& e : j["equipped"].items()) if (sigils.count(e.str()) && !wears(e.str())) { equipped.push_back(e.str()); if (notchesUsed(d) > notches) equipped.pop_back(); }
    for (auto& e : j["rites"].items()) if (d.progress["rites"].has(e.str().c_str())) rites.push_back(e.str());
    rite = rites.empty() ? 0 : std::clamp(j.integer("rite", 0), 0, (int)rites.size() - 1);
    shards = std::clamp(j.integer("shards", 0), 0, 200); vessels = std::clamp(j.integer("vessels", 0), 0, 100); ore = std::max(0, j.integer("ore", 0)); cash = std::max(0, j.integer("cash", 0));
    hp = std::clamp(j.integer("hp", 5), 1, maxHp()); ember = clampf(j.num("ember", 0), 0, maxEmber());
    for (auto& [k, v] : j["kills"].members()) kills[k] = std::max(0, v.integer());
    for (auto& [k, v] : j["quests"].members()) if (d.quests.has(k.c_str())) quests[k] = std::clamp(v.integer(), 0, 2);
    hearthRoom = j.str("hearthRoom", ""); room = j.str("room", "");
    if (!d.room(hearthRoom) || !d.room(hearthRoom)->hearth) hearthRoom = d.startRoom;
    if (!d.room(room)) room = hearthRoom;
    shadeRoom = j.str("shadeRoom", ""); shadePos = {j.num("shadeX", 0), j.num("shadeY", 0)}; shadeCash = std::max(0, j.integer("shadeCash", 0));
    if (!d.room(shadeRoom)) { shadeRoom.clear(); shadeCash = 0; }
    playTime = std::max(0.f, j.num("playTime", 0)); deaths = j.integer("deaths", 0); finished = j.boolean("finished", false);
    for (auto& p : j["pins"].items()) if (pins.size() < 40) pins.push_back({p[0].num(), p[1].num()});
    return true;
}

void Settings::load(const std::string& path) {
    Json j = Json::load(path); if (!j.isObject()) return;
    width = std::clamp(j.integer("width", 1280), 640, 7680); height = std::clamp(j.integer("height", 720), 360, 4320);
    fullscreen = std::clamp(j.integer("fullscreen", 0), 0, 1); vsync = j.boolean("vsync", true);
    shake = clampf(j.num("shake", 1), 0, 1.5f); uiScale = clampf(j.num("uiScale", 1), 0.75f, 1.5f); renderScale = clampf(j.num("renderScale", 1), 0.5f, 1);
    damageNumbers = j.boolean("damageNumbers", true); rumble = j.boolean("rumble", true); timer = j.boolean("timer", false);
    master = clamp01(j.num("master", master)); music = clamp01(j.num("music", music)); sfx = clamp01(j.num("sfx", sfx)); bindings = j["bindings"];
}
void Settings::save(const std::string& path) const {
    Json j = Json::object();
    j.set("width", width); j.set("height", height); j.set("fullscreen", fullscreen); j.set("vsync", vsync); j.set("shake", shake); j.set("uiScale", uiScale); j.set("renderScale", renderScale);
    j.set("damageNumbers", damageNumbers); j.set("rumble", rumble); j.set("timer", timer); j.set("master", master); j.set("music", music); j.set("sfx", sfx); j.set("bindings", bindings);
    if (!j.save(path)) SDL_Log("could not write settings to %s", path.c_str());
}

bool SaveStore::write(int slot, const Profile& p) const {
    std::string f = path(slot);
    // Only a file that still parses is worth keeping as the backup.
    if (Json::load(f).isObject()) SDL_CopyFile(f.c_str(), (f + ".bak").c_str());
    Json j = p.toJson(); SDL_Time now = 0; SDL_GetCurrentTime(&now); j.set("saved", (double)(now / 1000000000));
    if (!j.save(f)) { SDL_Log("save failed: %s", f.c_str()); return false; }
    return true;
}
bool SaveStore::read(int slot, const Data& d, Profile& out, std::string& err) const {
    std::string f = path(slot), first;
    for (const std::string& file : {f, f + ".bak"}) {
        std::string e; Json j = Json::load(file, &e);
        if (!j.isNull() && out.fromJson(j, d, e)) { if (file != f) SDL_Log("slot %d restored from backup (%s)", slot, first.c_str()); return true; }
        if (first.empty()) first = e;
    }
    err = first.empty() ? "the file holds no save data" : first; return false;
}
SlotInfo SaveStore::info(int slot, const Data& d) const {
    SlotInfo s; SDL_PathInfo pi;
    if (!SDL_GetPathInfo(path(slot).c_str(), &pi) && !SDL_GetPathInfo((path(slot) + ".bak").c_str(), &pi)) return s;
    s.exists = true; s.modified = pi.modify_time; Profile p;
    if (!read(slot, d, p, s.error)) { s.corrupt = true; return s; }
    const RoomMeta* r = d.room(p.room); s.room = r ? r->name : p.room; s.time = p.playTime; s.completion = p.completion(d); s.hp = p.maxHp(); s.cash = p.cash; s.finished = p.finished;
    return s;
}
void SaveStore::erase(int slot) const { SDL_RemovePath(path(slot).c_str()); SDL_RemovePath((path(slot) + ".bak").c_str()); }
int SaveStore::latest(const Data& d) const {
    int best = -1; long long when = -1;
    for (int i = 0; i < Profile::SLOTS; i++) { SlotInfo s = info(i, d); if (s.exists && !s.corrupt && s.modified > when) { when = s.modified; best = i; } }
    return best;
}
