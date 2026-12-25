#pragma once
// Shared helpers for the action library.
#include "game/World.h"
#include <unordered_map>

namespace act {
struct Ctx { World& w; Actor& a; const Json& j; float dt; };
using Fn = bool (*)(Ctx&);
void registerMelee(std::unordered_map<std::string, Fn>& t);
void registerRanged(std::unordered_map<std::string, Fn>& t);

bool touch(World& w, Actor& a, Vec2 p, Vec2 q, float r, float dmg);          // damages the player if the capsule overlaps
float gravityArc(World& w, Actor& a, Vec2 target, float time, float maxX);
float heavyDamage(const Actor& a);
void shockwaves(World& w, Actor& a, float x, float y, const std::string& kind = "wave");
Rect arena(World& w, const Actor& a);                                        // fight area, or a screen around ordinary enemies
float ground(World& w, const Actor& a, float x);
inline bool trailReset(Actor& a) { for (auto& p : a.trail) p = a.center() + Vec2{0, a.h * 0.6f}; return false; }
}
