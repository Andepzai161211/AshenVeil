#pragma once
// Pooled particles, expanding rings, floating text and per-region ambient weather.
#include "engine/Gfx.h"
#include "game/Data.h"

struct Particle {
    Vec2 p, v; float life = 0, max = 1, size0 = 8, size1 = 0, rot = 0, spin = 0, grav = 0, drag = 0, stretch = 0;
    Color c0, c1; int cell = Fx::Disc; bool add = false, front = true;
};

class Particles {
public:
    static constexpr int CAP = 2600;
    Particles() { pool.resize(CAP); }
    void clear() { for (auto& p : pool) p.life = 0; rings.clear(); popups.clear(); arcs.clear(); }
    void spawn(const Particle& p);
    void step(float dt);
    void draw(Gfx& g, bool front, float ahead);        // `ahead`: seconds past the last simulation step
    int alive() const { return count; }

    // Presets.
    void burst(Vec2 at, int n, float speed, Color c, int cell = Fx::Disc, float life = 0.5f, float size = 7, float grav = 0, bool add = true);
    void sparks(Vec2 at, Vec2 dir, int n, Color c, float speed = 420);
    void dust(Vec2 at, float dir, int n = 5, Color c = {0.7f, 0.68f, 0.7f, 0.5f});
    void debris(Vec2 at, Color c, int n = 7);
    void splash(Vec2 at, Color c);
    void ring(Vec2 at, float r0, float r1, float time, Color c, float w = 6) { rings.push_back({at, r0, r1, 0, time, w, c}); }
    void slash(Vec2 at, float angle, float size, Color c);
    void text(Vec2 at, const std::string& s, Color c, float size = 22);
    void ambient(const BiomeDef& b, Rect view, float dt, const TileGrid& grid);

private:
    struct Ring { Vec2 p; float r0, r1, t, max, w; Color c; };
    struct Popup { Vec2 p; std::string s; Color c; float size, t; };
    struct Arc { Vec2 p; float a, size, t; Color c; };
    std::vector<Particle> pool; int cursor = 0, count = 0;
    std::vector<Ring> rings; std::vector<Popup> popups; std::vector<Arc> arcs;
    Rng rng{99}; float acc = 0;
};
