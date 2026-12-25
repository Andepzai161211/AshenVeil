#pragma once
// Projectiles and timed danger zones. Melee volumes live with their owners (Player, action library).
#include "engine/Gfx.h"
#include <string>
#include <vector>

class World;
struct Actor;

// How a projectile or zone material looks: everything in the game is tagged with one of these by name.
struct Style { int cell; float size, stretch, spin, light; bool add, orient; Color c; };
const Style& styleOf(const std::string& name);

struct Proj {
    Vec2 p, prev, v; float r = 9, life = 3, age = 0, dmg = 1; const Style* st = nullptr; bool player = false;
    float grav = 0, home = 0, delay = 0, accel = 0, rot = 0, turnAt = 0, stagger = 1;
    bool pierce = false, ghost = false, wave = false, dead = false, unbreakable = false, pull = false, phantom = false; int bounces = 0;
    int owner = 0;                                 // actor uid; boomerangs return to it, orbiters circle it
    float orbitR = 0, orbitA = 0, orbitW = 0;      // orbiting while orbitR > 0
    float blast = 0; const Style* pool = nullptr;  // explode on impact / leave a burning patch
    std::vector<int> hits;
};

struct Zone {
    enum Kind { Box, Beam, Circle, Rise, Flood, Slow, Crush } kind = Box;
    Vec2 a, b; float r = 20; Rect box;             // Beam uses a-b with half width r, Circle uses a with radius r
    float delay = 0.6f, active = 0.3f, age = 0, dmg = 1, tick = 0, spin = 0, wait = 0; const Style* st = nullptr; bool player = false;
    int owner = 0; bool follow = false, dead = false, sounded = false; Vec2 offset; std::vector<int> hits;
    bool live() const { return age >= delay && age < delay + active; }
};

struct HitInfo {
    float dmg = 0; Vec2 dir; float kb = 0, launch = 0, stagger = 1, hitstop = 0.035f; int ember = 0;
    bool heavy = false, melee = false, rite = false, tip = false, back = false; Vec2 at; Color color{1, 1, 1, 1};
};

class Combat {
public:
    std::vector<Proj> projs; std::vector<Zone> zones;
    void clear() { projs.clear(); zones.clear(); newP.clear(); newZ.clear(); shapes.clear(); }
    Proj& shoot(Vec2 p, Vec2 v, const std::string& style, float r, float life);
    Zone& zone(Zone::Kind k, const std::string& style, float delay, float active);
    void step(World& w, float dt);
    void draw(World& w, Gfx& g, float alpha) const;
    void drawZones(World& w, Gfx& g) const;
    // Reflects or destroys enemy projectiles inside a player's strike. Returns true if any were hit.
    bool strikeProjectiles(World& w, Vec2 a, Vec2 b, float r, bool reflect);
    void clearEnemy() { for (auto& p : projs) if (!p.player) p.dead = true; for (auto& z : zones) if (!z.player) z.dead = true; }

    struct Shape { Vec2 a, b; float r; bool player; float t; };
    std::vector<Shape> shapes;                     // recent melee volumes, for the debug overlay
    void debugShape(Vec2 a, Vec2 b, float r, bool player) { if (keepShapes) shapes.push_back({a, b, r, player, 0.08f}); }
    bool keepShapes = false;
private:
    std::vector<Proj> newP; std::vector<Zone> newZ;   // spawned during iteration
    void impact(World& w, Proj& p);
};
