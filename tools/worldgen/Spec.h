#pragma once
#include "physics/Motor.h"
#include <map>
#include <string>
#include <vector>

constexpr int CELL_W = 40, CELL_H = 23;

struct Content { std::string kind, arg, place; };         // shard / sigil:x / boss:x ... + placement

struct RoomSpec {
    std::string id, biome, name, tmpl;
    int cx = 0, cy = 0, cw = 0, ch = 0;                   // world grid cells
    std::vector<Content> contents;
    int density = 0;
    std::vector<std::string> feats;
    uint32_t base = 0;
    bool has(const char* f) const { for (auto& s : feats) if (s == f) return true; return false; }
    int w() const { return cw * CELL_W; }
    int h() const { return ch * CELL_H; }
};
struct LinkSpec { std::string a, b, gate; int line = 0; };

struct WorldSpec {
    std::vector<RoomSpec> rooms;
    std::vector<LinkSpec> links;
    std::map<std::string, int> index;
    std::vector<std::string> biomes;
    bool load(const std::string& path, std::string& err);
};
