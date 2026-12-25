#include "game/Data.h"
#include <algorithm>
#include <cstdlib>

Color parseColor(const std::string& s) { return hex((uint32_t)std::strtoul(s.c_str(), nullptr, 16)); }

static Shape shapeOf(const std::string& s) {
    if (s == "thrust") return Shape::Thrust;
    if (s == "spin") return Shape::Spin;
    if (s == "whip") return Shape::Whip;
    if (s == "slam") return Shape::Slam;
    if (s == "shot") return Shape::Shot;
    if (s == "orbit") return Shape::Orbit;
    return Shape::Arc;
}
static MoveDef readMove(const std::string& slot, const Json& j) {
    MoveDef m; m.slot = slot; m.shape = shapeOf(j.str("shape", "arc"));
#define N(f) m.f = j.num(#f, m.f)
#define B(f) m.f = j.boolean(#f, m.f)
#define S(f) m.f = j.str(#f, "")
    N(t); N(a); N(r); N(cancel); N(reach); N(a0); N(a1); N(w); N(ang); N(dmg); N(kb); N(step); N(launch); N(hop); N(bounce);
    N(plunge); N(dive); N(quake); N(stagger); N(push); N(speed); N(radius); N(life); N(spread);
    m.multi = j.integer("multi", 1); m.n = j.integer("n", 1); m.ember = j.integer("ember", 0);
    B(heavy); B(stall); B(tip); B(back); B(pierce); B(ghost); B(turn); B(hook); B(armor); B(ring); B(homing); B(full);
    S(next); S(nextH); S(wave); S(kind);
#undef N
#undef B
#undef S
    if (m.heavy && m.stagger == 1) m.stagger = 1.8f;
    return m;
}

bool Data::load(const std::string& r, std::string& err) {
    root = r;
    auto need = [&](Json& out, const char* file) {
        std::string e; out = Json::load(root + "data/" + file, &e);
        if (out.isNull()) err += std::string(file) + ": " + e + "\n";
    };
    Json w, b, m;
    need(enemies, "enemies.json"); need(bosses, "bosses.json"); need(npcs, "npcs.json"); need(progress, "progress.json");
    need(quests, "quests.json"); need(lore, "lore.json"); need(w, "weapons.json"); need(b, "biomes.json"); need(m, "movement.json");
    need(playerAnim, "../animations/player.json");
    if (!err.empty()) return false;
    motor.load(m);
    for (auto& [id, j] : w.members()) {
        WeaponDef d; d.id = id; d.name = j.str("name", id); d.cls = j.str("class", ""); d.desc = j.str("desc", ""); d.special = j.str("special", "");
        d.dmg = j.num("dmg", 10); d.trail = parseColor(j.str("trail", "ffffff"));
        for (auto& [slot, mv] : j["moves"].members()) d.moves[slot] = readMove(slot, mv);
        for (const char* must : {"l1", "h1", "c", "u", "a", "ah", "d", "s"}) if (!d.moves.count(must)) err += "weapons.json: " + id + " lacks move " + must + "\n";
        for (auto& [slot, mv] : d.moves) for (auto& n : {mv.next, mv.nextH}) if (!n.empty() && !d.moves.count(n)) err += "weapons.json: " + id + "." + slot + " leads to unknown move " + n + "\n";
        weapons.push_back(std::move(d));
    }
    static const std::unordered_map<std::string, std::string> AMB = {
        {"outskirts", "wind"}, {"forest", "leaves"}, {"catacombs", "drips"}, {"crystal", "drips"}, {"citadel", "wind"}, {"machine", "machine"}, {"garden", "leaves"},
        {"frozen", "wind"}, {"volcanic", "fire"}, {"shadow", "void"}, {"capital", "wind"}, {"abyss", "void"}, {"dream", "void"}, {"final", "wind"}};
    for (auto& [id, j] : b.members()) {
        BiomeDef d; d.id = id; d.name = j.str("name", id); d.motif = j.str("motif", ""); d.particle = j.str("particle", "ash");
        auto c = [&](const char* k) { return parseColor(j.str(k, "808080")); };
        d.sky0 = c("sky0"); d.sky1 = c("sky1"); d.fog = c("fog"); d.rock = c("rock"); d.edge = c("edge"); d.accent = c("accent"); d.ambient = c("ambient");
        auto a = AMB.find(id); d.ambience = a == AMB.end() ? "wind" : a->second;
        biomes[id] = d; biomeOrder.push_back(id);
    }
    std::string e; Json world = Json::load(root + "maps/world.json", &e);
    if (world.isNull()) { err += "world.json: " + e + "\n"; return false; }
    startRoom = world.str("start", "");
    for (auto& f : world["rooms"].items()) {
        RoomMeta rm; rm.json = Json::load(root + "maps/" + f.str() + ".json", &e);
        if (rm.json.isNull()) { err += f.str() + ".json: " + e + "\n"; continue; }
        const Json& j = rm.json; rm.id = j.str("id", f.str()); rm.biome = j.str("biome", ""); rm.name = j.str("name", rm.id);
        rm.x = j["cell"][0].num(); rm.y = j["cell"][1].num(); rm.w = j["cell"][2].num(); rm.h = j["cell"][3].num();
        float W = j.num("width", 40), H = j.num("height", 23);
        for (auto& d : j["doors"].items()) rm.links.push_back({d.str("to", ""), d.str("dir", "L")[0],
            rm.x + rm.w * (d["rect"][0].num() + d["rect"][2].num() / 2) / W, rm.y + rm.h * (d["rect"][1].num() + d["rect"][3].num() / 2) / H});
        for (auto& o : j["objects"].items()) {
            std::string t = o.str("type", ""), arg = o.str("arg", "");
            if (t == "hearth") { rm.hearth = true; rm.hearthAt = {rm.x + rm.w * o.num("x", 0) / W, rm.y + rm.h * o.num("y", 0) / H}; }
            if (t == "npc") for (auto& tk : npcs[arg]["talk"].items()) if (tk.has("shop")) rm.shop = true;
            if (t == "boss") { rm.boss = true; rm.bossId = arg; }
            if (t == "mini") { rm.mini = true; rm.bossId = arg; }
            if (t == "item") { rm.items++; totalItems++; rm.itemUids.push_back(o.str("uid", "")); }
            if (t == "lore") totalLore++;
        }
        roomIndex[rm.id] = (int)rooms.size(); rooms.push_back(std::move(rm));
    }
    for (auto& rm : rooms) for (auto& l : rm.links) if (!roomIndex.count(l.to)) err += rm.id + ": door to unknown room " + l.to + "\n";
    if (!roomIndex.count(startRoom)) err += "world.json: unknown start room\n";
    for (auto& s : progress["sigils"].members()) sigilOrder.push_back(s.first);
    for (auto& s : progress["relics"].members()) relicOrder.push_back(s.first);
    for (auto& s : progress["rites"].members()) riteOrder.push_back(s.first);
    return err.empty();
}
const WeaponDef* Data::weapon(const std::string& id) const { for (auto& w : weapons) if (w.id == id) return &w; return nullptr; }
const RoomMeta* Data::room(const std::string& id) const { auto it = roomIndex.find(id); return it == roomIndex.end() ? nullptr : &rooms[it->second]; }
const Json* Data::creature(const std::string& id, bool* boss) const {
    if (boss) *boss = false;
    if (!enemies[id].isNull()) return &enemies[id];
    if (!bosses[id].isNull()) { if (boss) *boss = true; return &bosses[id]; }
    if (!npcs[id].isNull()) return &npcs[id];
    return nullptr;
}
std::string Data::weaponId(const std::string& a) {
    static const std::unordered_map<std::string, std::string> alias = {{"dual", "twinembers"}, {"spear", "longvigil"}, {"scythe", "harrow"}, {"bow", "emberbow"}, {"greatsword", "gravetide"}, {"hammer", "toll"}, {"whip", "lashvine"}, {"chain", "anchorchain"}, {"dagger", "quietneedle"}};
    auto it = alias.find(a); return it == alias.end() ? a : it->second;
}
ItemInfo Data::item(const std::string& spec) const {
    size_t c = spec.find(':'); std::string k = spec.substr(0, c), a = c == std::string::npos ? "" : spec.substr(c + 1);
    if (k == "weapon") { const WeaponDef* w = weapon(weaponId(a)); return w ? ItemInfo{w->name, w->cls + ". " + w->special, 60} : ItemInfo{a, "", 59}; }
    auto idx = [](const std::vector<std::string>& v, const std::string& s) { for (size_t i = 0; i < v.size(); i++) if (v[i] == s) return (int)i; return 0; };
    if (k == "ability") { int i = 0; while (i < ABILITY_COUNT - 1 && a != abilityId(i)) i++; const Json& j = progress["abilities"][a]; return {j.str("name", a), j.str("desc", ""), i}; }
    if (k == "rite") { const Json& j = progress["rites"][a]; return {j.str("name", a), j.str("desc", ""), 14 + idx(riteOrder, a)}; }
    if (k == "sigil") { const Json& j = progress["sigils"][a]; return {j.str("name", a), j.str("desc", ""), 20 + idx(sigilOrder, a) % 30}; }
    if (k == "relic") return {progress["relics"].str(a.c_str(), a), "A keepsake. Useless, and loved.", 55};
    if (k == "key") { const Json& j = progress["keys"][a]; return {j[0].str(a), j[1].str(""), 58}; }
    if (k == "cash") return {a + " Ashmarks", "", 57};
    if (k == "shard") return {"Wax Shard", "Four shards make a new candle.", 50};
    if (k == "vessel") return {"Ember Vessel", "Three vessels let you hold more ember.", 51};
    if (k == "ore" || k == "weaponup") return {"Starfall Ore", "A smith can use this to hone a weapon.", 52};
    if (k == "cache") return {"Ashmark Cache", "Somebody's savings.", 54};
    if (k == "notch") return {"Deeper Wax", "Room for one more point of sigils.", 59};
    return {spec, "", 59};
}
std::string Data::loreText(const std::string& roomId) const {
    const RoomMeta* r = room(roomId); if (!r) return "";
    int n = 0;
    for (auto& m : rooms) { if (m.id == roomId) break; if (m.biome == r->biome) for (auto& o : m.json["objects"].items()) if (o.str("type", "") == "lore") n++; }
    const Json& t = lore[r->biome];
    return t.size() ? t[(size_t)n % t.size()].str() : "The words have worn away.";
}
