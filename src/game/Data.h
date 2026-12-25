#pragma once
// Read-only game content, loaded once from assets/data and assets/maps.
#include "core/Json.h"
#include "core/Math.h"
#include "physics/Motor.h"
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

enum class Shape { Arc, Thrust, Spin, Whip, Slam, Shot, Orbit };

struct MoveDef {
    std::string slot, next, nextH, wave, kind;
    Shape shape = Shape::Arc;
    float t = 0.05f, a = 0.1f, r = 0.15f, cancel = 0.15f;     // startup, active, recovery, earliest cancel
    float reach = 100, a0 = -90, a1 = 60, w = 24, ang = 0;
    float dmg = 1, kb = 0, step = 0, launch = 0, hop = 0, bounce = 0, plunge = 0, dive = 0, quake = 0, stagger = 1, push = 0;
    float speed = 0, radius = 10, life = 1, spread = 0;
    int multi = 1, n = 1, ember = 0;
    bool heavy = false, stall = false, tip = false, back = false, pierce = false, ghost = false, turn = false, hook = false;
    bool armor = false, ring = false, homing = false, full = false;
    float total() const { return t + a + r; }
};
struct WeaponDef {
    std::string id, name, cls, desc, special;
    float dmg = 10; Color trail;
    std::map<std::string, MoveDef> moves;
    const MoveDef* move(const std::string& slot) const { auto it = moves.find(slot); return it == moves.end() ? nullptr : &it->second; }
};
struct BiomeDef { std::string id, name, motif, particle, ambience; Color sky0, sky1, fog, rock, edge, accent, ambient; };

struct RoomLink { std::string to; char dir; float x, y; };
struct RoomMeta {
    std::string id, biome, name; float x, y, w, h;            // position on the world map, in cells
    bool hearth = false, shop = false, boss = false, mini = false; std::string bossId;
    int items = 0; std::vector<std::string> itemUids; Vec2 hearthAt;
    std::vector<RoomLink> links; Json json;
};
struct ItemInfo { std::string name, desc; int icon = 0; };

class Data {
public:
    std::string root;
    Json enemies, bosses, npcs, progress, quests, lore, playerAnim;
    MotorParams motor;
    std::vector<WeaponDef> weapons;
    std::unordered_map<std::string, BiomeDef> biomes;
    std::vector<std::string> biomeOrder;
    std::vector<RoomMeta> rooms;
    std::unordered_map<std::string, int> roomIndex;
    std::string startRoom;
    std::vector<std::string> sigilOrder, relicOrder, riteOrder;

    bool load(const std::string& assetRoot, std::string& error);
    const WeaponDef* weapon(const std::string& id) const;
    static std::string weaponId(const std::string& worldName);   // rooms use generic names such as "spear"
    const RoomMeta* room(const std::string& id) const;
    const Json* creature(const std::string& id, bool* boss = nullptr) const;
    // Name, description and icon cell for any item string used by rooms, rewards and shops.
    ItemInfo item(const std::string& spec) const;
    std::string loreText(const std::string& roomId) const;
    int totalItems = 0, totalLore = 0;
};
Color parseColor(const std::string& hex6);
