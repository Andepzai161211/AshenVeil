#pragma once
#include "engine/Gfx.h"
#include "world/Room.h"

// Draws a room: parallax backdrop, terrain with painted edges, growth, props and liquids.
class RoomView {
public:
    void load(Gfx& g, const Room& r);
    void rebuild(const Room& r);                             // after tiles change
    void drawBackground(Gfx& g, const Room& r, Vec2 camCentre, float time, float swap) const;
    void drawBack(Gfx& g, const Room& r, float time) const;  // props, climbables, back wall shading
    void drawTiles(Gfx& g, const Room& r, float time) const;
    void drawFront(Gfx& g, const Room& r, float time) const; // liquids, foreground growth
private:
    struct Deco { Vec2 p, size; Rect src; float sway, phase; bool flip, front, prop; Color c; };
    std::vector<Deco> deco; std::vector<Vec2> glows;
    Tex tiles, props, bg[3]; std::vector<uint8_t> depth; int depthW = 0;   // tiles to the nearest open space, capped
    void drawLiquid(Gfx& g, const Room& r, float time) const;
};
