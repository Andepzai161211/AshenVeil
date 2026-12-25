#pragma once
#include "core/Math.h"
#include <string>
#include <vector>

constexpr float TILE = 32.0f;

// Room files store one character per tile; the character is the tile type.
namespace Tile {
constexpr char Empty = '.', Solid = '#', OneWay = '=', Ice = 'i', Crumble = 'x';
constexpr char SpikeUp = '^', SpikeDown = 'v', SpikeLeft = '<', SpikeRight = '>';  // direction the points face
constexpr char SlopeR = '/', SlopeL = '\\';                                        // rises to the right / to the left
constexpr char Water = '~', Lava = 'L', Climb = 'c', Updraft = 'u', Heat = 'h';
constexpr char Break = 'b', BreakCharge = 'B', BreakSlam = 'S';                    // destructible blocks
constexpr char Veil = 'V';                                                         // passable while veil-dashing
constexpr char ConveyR = 'R', ConveyL = 'Q';
}

class TileGrid {
public:
    int w = 0, h = 0;
    void resize(int nw, int nh, char fill = Tile::Empty) { w = nw; h = nh; cells.assign((size_t)nw * nh, fill); }
    void fromRows(const std::vector<std::string>& rows);
    std::vector<std::string> toRows() const;

    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
    // Outside the room the nearest edge column/row is extended, so doorways stay open past the border.
    char at(int x, int y) const {
        if (w == 0) return Tile::Empty;
        return cells[(size_t)std::clamp(y, 0, h - 1) * w + std::clamp(x, 0, w - 1)];
    }
    void set(int x, int y, char c) { if (inside(x, y)) cells[(size_t)y * w + x] = c; }
    char atPoint(Vec2 p) const { return at((int)std::floor(p.x / TILE), (int)std::floor(p.y / TILE)); }

    static bool isSolid(char c) {
        switch (c) {
            case Tile::Solid: case Tile::Ice: case Tile::Break: case Tile::BreakCharge: case Tile::BreakSlam:
            case Tile::Veil: case Tile::ConveyR: case Tile::ConveyL: return true;
            default: return false;
        }
    }
    static bool isHazard(char c) { return c == '^' || c == 'v' || c == '<' || c == '>' || c == 'L'; }
    static bool isSlope(char c) { return c == '/' || c == '\\'; }
    static bool isPlatform(char c) { return c == Tile::OneWay || c == Tile::Crumble; }
    bool solid(int x, int y) const { return isSolid(at(x, y)); }

    bool rectSolid(const Rect& r) const;
    // Hazard boxes are inset from the tile so contact always looks deserved.
    bool rectHazard(const Rect& r, char* which = nullptr) const;
    bool lineOfSight(Vec2 a, Vec2 b) const;
    // Distance travelled along `dir` before solid ground is met.
    float raycast(Vec2 from, Vec2 dir, float maxDist) const;
    // World y of the first floor under `p`.
    float floorBelow(Vec2 p, float maxDist = 2000) const;
    float width() const { return w * TILE; }
    float height() const { return h * TILE; }

private:
    std::vector<char> cells;
};

// Axis-separated mover used by enemies, bosses, pickups and debris.
struct BodyContact { bool ground = false, ceiling = false, wallL = false, wallR = false; };
BodyContact moveBody(const TileGrid& g, Vec2& feet, Vec2& vel, float hw, float h, float dt, bool platforms = true);
