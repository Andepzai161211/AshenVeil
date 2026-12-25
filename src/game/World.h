#pragma once
// The running game session: the current room and everything alive in it.
#include "combat/Combat.h"
#include "effects/Particles.h"
#include "engine/Audio.h"
#include "engine/Input.h"
#include "entities/Actor.h"
#include "entities/Player.h"
#include "game/Profile.h"
#include "world/Camera.h"
#include "world/Room.h"
#include "world/RoomView.h"
#include <memory>

struct WorldEvent {                                // things only the interface can handle
    enum Type { Toast, Banner, Area, Talk, Hearth, Lore, Ability, Ending, BossIntro } type;
    std::string a, b; int icon = -1;
};
struct Pickup { Vec2 p, prev, v; int kind = 0, value = 1; float t = 0; std::string item; bool dead = false; };   // kind 0 coin, 1 reward item
struct Npc { std::string id; const Json* def; Rig rig; Vec2 pos; int face = 1; float t = 0; };

class World {
public:
    World(Gfx& g, Input& i, Audio& a, const Data& d, Settings& s, Profile& p) : gfx(g), input(i), audio(a), data(d), cfg(s), pf(p) {}
    Gfx& gfx; Input& input; Audio& audio; const Data& data; Settings& cfg; Profile& pf;

    Room room; RoomView view; Player player; Combat combat; Particles fx; Camera cam;
    std::vector<std::unique_ptr<Actor>> actors; std::vector<Npc> npcs; std::vector<Pickup> pickups; std::vector<WorldEvent> events;
    Rng rng{12345};
    float time = 0, hitstop = 0, slowmo = 0, fade = 1, flashA = 0, combatHeat = 0, darkness = 0, worldSwap = 0, windT = 0; Vec2 wind; Color flashC{1, 1, 1, 1};
    bool swimSwap = false;

    // --- Session ---
    void begin();                                  // spawn from the current profile
    void enterRoom(const std::string& id, int door, const Vec2* at = nullptr, int facing = 1);
    void travel(const std::string& hearthRoom);
    void respawn();
    void rest();                                   // hearth: heal, reset enemies, set respawn
    void step(float dt);
    void draw(float alpha);
    bool saveRequested = false;
    float transition() const { return transT; }

    // --- Services used by entities ---
    Actor* spawn(const std::string& id, Vec2 at, bool summon);
    Actor* byUid(int uid) { for (auto& a : actors) if (a->uid == uid) return a.get(); return nullptr; }
    int countOf(const std::string& id) const { int n = 0; for (auto& a : actors) n += a->alive() && a->id == id; return n; }
    void sound(const std::string& id, Vec2 at, float vol = 1, float pitch = 1);
    void shake(float v) { cam.shake(v * 1.0f); if (v > 0.15f) input.rumble(v, 110); }
    void stop(float t) { hitstop = std::max(hitstop, t); }
    void flash(Color c, float a) { flashC = c; flashA = std::max(flashA, a); }
    void toast(const std::string& s, int icon = -1) { events.push_back({WorldEvent::Toast, s, "", icon}); }
    void grant(const std::string& spec, bool announce = true);          // any item string
    void setFlag(const std::string& f);
    void coins(Vec2 at, int amount);
    void breakTiles(int x, int y, char type, Vec2 dir);
    void breakEffects(const std::vector<std::pair<int, int>>& tiles, char type);
    void hurtInZone(Zone& z);
    void freezeFloor(Rect area, float seconds);    // turns the arena floor to ice for a while
    bool strikeObjects(Vec2 a, Vec2 b, float r);   // levers and braziers answer to weapon blows
    Rect arenaRect() const { return room.arena; }
    float floorAt(float x, float y) const { return room.grid.floorBelow({x, y}); }

    // --- Bosses ---
    enum class Boss { None, Waiting, Intro, Fight, Victory } bossState = Boss::None;
    std::string bossId; float bossT = 0; bool bossMini = false;
    float bossHealth(float* maximum = nullptr) const;
    void startBoss();
    void onActorDead(Actor& a);

    // --- Quests and people ---
    void startQuest(const std::string& id);
    void checkQuests();
    float questProgress(const std::string& id, int goal, float* need) const;
    void applyRewards(const Json& list);
    const RoomObject* interactable() const { return focusObj >= 0 ? &room.objects[focusObj] : nullptr; }
    std::string interactLabel() const;
    int focusNpc = -1;

    // Developer switches; always off in normal play.
    struct Dev { bool on = false, hitboxes = false, tiles = false, info = false, god = false, noAI = false, fly = false, timing = false; int touched = 0; } dev;
    double simMs = 0;

private:
    int nextUid = 1, focusObj = -1; float transT = 0, transDir = 0; std::string pendingRoom; int pendingDoor = -1; bool pendingRespawn = false; int pendingFace = 1; std::string pendingHearth;
    std::vector<std::unique_ptr<Actor>> born;
    float questT = 0, saveT = 0, freezeT = 0; std::vector<std::pair<int, int>> frozen;
    void spawnRoom();
    void applyRoomFlags();
    void stepObjects(float dt);                    // Objects.cpp
    void interact();
    void drawObjects(float alpha, bool front);
    void drawPickups(float alpha);
    void stepPickups(float dt);
    void stepBoss(float dt);
    void stepDoors(float dt);
    void stepMusic(float dt);
    void beginTransition(const std::string& room, int door);
    void closeBossGates(bool closed);
    void drawLighting(float alpha);
    void drawDebug();
};
