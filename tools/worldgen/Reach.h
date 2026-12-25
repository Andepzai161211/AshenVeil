#pragma once
// Reachability by simulation: explores a room with the real player Motor and a library of
// input macros, so "reachable" means a human can physically perform the route.
#include "physics/Motor.h"

struct ReachTarget { Rect area; bool hit = false; };

struct ReachResult {
    std::vector<char> targets;
    int nodes = 0;
};

// `starts` are standing positions (feet). Exploration stops early once every target is touched.
ReachResult explore(const TileGrid& grid, const std::vector<Vec2>& grapples, const std::vector<MovingPlatform>& plats,
                    const std::vector<Vec2>& starts, const std::vector<Rect>& targets, uint32_t abilities, const MotorParams& prm,
                    std::vector<char>* visitedStand = nullptr);
