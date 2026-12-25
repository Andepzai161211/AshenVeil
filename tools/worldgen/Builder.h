#pragma once
#include "Reach.h"
#include "Spec.h"

struct Door {
    char dir = 'L';
    int x = 0, y = 0, w = 0, h = 0;       // opening, in tiles; y+h is the floor row for side doors
    int cell = 0;                         // cell row (L/R) or column (U/D) inside the room
    std::string to, gate, flag;           // gate geometry kind; flag for lever / seal doors
    int toDoor = 0;
    bool gateHere = false;                // this room contains the gate geometry (or the lever)
    Vec2 spawn(int roomH) const;
    Rect target(int roomW, int roomH) const;
};

struct Obj { std::string type, arg; float x = 0, y = 0; int w = 1, h = 1; std::string need, flag; float p = 0, q = 0; };

struct BuiltRoom {
    const RoomSpec* spec = nullptr;
    TileGrid grid;
    std::vector<Door> doors;
    std::vector<Obj> objects;
    std::vector<MovingPlatform> plats;
    std::vector<Vec2> grapples;
    Rect arena;                           // tiles; zero-sized when the room has no boss
    uint32_t seed = 0;

    struct Goal { Rect r; std::string label; uint32_t need = 0; int obj = -1, door = -1; };
    std::vector<Goal> goals;              // everything that must be reachable
    void computeGoals();
    Json toJson() const;
};

struct EnemyInfo { std::string id, biome, place; float weight = 1; bool mini = false; };

// Builds one candidate layout. Returns false when contents could not be placed with this seed.
bool buildRoom(const RoomSpec& spec, std::vector<Door> doors, uint32_t seed, const MotorParams& prm,
               const std::vector<EnemyInfo>& enemies, BuiltRoom& out, std::string& why);
uint32_t gateNeeds(const std::string& gate);
