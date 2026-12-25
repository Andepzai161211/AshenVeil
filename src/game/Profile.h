#pragma once
// Everything that persists between sessions, plus the user settings file.
#include "game/Data.h"
#include <map>
#include <set>

struct Profile {
    static constexpr int VERSION = 3, SLOTS = 4;
    std::set<std::string> flags;              // story flags, taken items, opened gates, read lore, defeated bosses
    std::set<std::string> visited, hearths, broken;   // room ids; "room:x,y" for destroyed tiles
    uint32_t abilities = 0;
    std::vector<std::string> weapons{"wickblade"};
    std::map<std::string, int> weaponLevel;
    std::string quick[4] = {"wickblade", "", "", ""};
    int current = 0;
    std::set<std::string> sigils; std::vector<std::string> equipped; int notches = 3;
    std::vector<std::string> rites; int rite = 0;
    int shards = 0, vessels = 0, ore = 0, cash = 0;
    int hp = 5; float ember = 0;
    std::map<std::string, int> kills;
    std::map<std::string, int> quests;        // 1 active, 2 completed
    std::string hearthRoom, room;             // respawn point, last room
    std::string shadeRoom; Vec2 shadePos; int shadeCash = 0;
    double playTime = 0; int deaths = 0; bool finished = false;
    std::vector<Vec2> pins;                   // player-placed map markers

    int maxHp() const { return std::max(1, 5 + shards / 4 + (wears("stagheart") ? 1 : 0) - (wears("voidheart") ? 1 : 0)); }
    float maxEmber() const { return 100.f + 33.f * (vessels / 3); }
    bool has(const std::string& f) const { return flags.count(f) > 0; }
    bool wears(const std::string& s) const { for (auto& e : equipped) if (e == s) return true; return false; }
    int notchesUsed(const Data& d) const;
    const std::string& weapon() const { return quick[current].empty() ? quick[0] : quick[current]; }
    float weaponPower(const std::string& id) const;
    float completion(const Data& d) const;

    Json toJson() const;
    // Rejects malformed or future files; repairs out-of-range values and unknown ids.
    bool fromJson(const Json& j, const Data& d, std::string& error);
};

struct Settings {
    int width = 1280, height = 720, fullscreen = 0; bool vsync = true;     // fullscreen: 0 window, 1 borderless
    float shake = 1, uiScale = 1, renderScale = 1; bool damageNumbers = true, rumble = true, timer = false;
    float master = 0.8f, music = 0.7f, sfx = 0.85f;
    Json bindings;
    void load(const std::string& path);
    void save(const std::string& path) const;
};

struct SlotInfo { bool exists = false, corrupt = false; std::string room, error; double time = 0; float completion = 0; int hp = 0, cash = 0; bool finished = false; long long modified = 0; };
class SaveStore {
public:
    void init(const std::string& dir) { folder = dir; }
    std::string path(int slot) const { return folder + "slot" + std::to_string(slot) + ".json"; }
    bool write(int slot, const Profile& p) const;     // keeps the previous file as .bak
    bool read(int slot, const Data& d, Profile& out, std::string& error) const;   // falls back to .bak
    SlotInfo info(int slot, const Data& d) const;
    void erase(int slot) const;
    int latest(const Data& d) const;                  // most recently written valid slot, or -1
private:
    std::string folder;
};
