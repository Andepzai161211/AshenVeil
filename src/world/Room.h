#pragma once
#include "game/Data.h"

struct Door { char dir = 'L'; Rect r; std::string to, gate; int toDoor = 0; };
struct RoomObject {
    std::string type, arg, uid, flag, need;
    Vec2 pos;                                 // feet position in pixels
    Rect r;                                   // covered area for gates and crushers
    float t = 0, phase = 0, floor = 0; bool on = false, gone = false; float prevY = 0, vy = 0;
};

// The live copy of one room: tiles can break, gates move, objects change state.
class Room {
public:
    const RoomMeta* meta = nullptr; const BiomeDef* biome = nullptr;
    MotorWorld phys;                          // grapples and moving platforms, shared with the player controller
    TileGrid grid;
    std::vector<Door> doors; std::vector<RoomObject> objects;
    Rect arena; bool hasArena = false, dark = false, heat = false;
    std::vector<std::pair<int, int>> crumbling; std::vector<float> crumbleT;   // tiles about to fall, or waiting to return

    void load(const Data& d, const RoomMeta& m);
    void step(float dt);
    float width() const { return grid.width(); }
    float height() const { return grid.height(); }
    const std::string& id() const { return meta->id; }
    // Feet position for a player arriving through a door, and the direction they walk in.
    Vec2 arrival(int door, int& facing) const;
    void setGate(RoomObject& g, bool closed);
};
