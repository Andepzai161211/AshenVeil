#pragma once
// Assembles creatures from their painted part sheets. The same eight parts are posed differently per body plan.
#include "core/Json.h"
#include "engine/Gfx.h"
#include <vector>

struct RigPose {                              // angles in radians; positive leans or swings forward and down
    float arm = 0.9f, arm2 = 0.7f, lean = 0, squash = 0, head = 0, crouch = 0, open = 0, spin = 0;
    static RigPose blend(const RigPose& a, const RigPose& b, float k);
};
struct RigDraw {
    Vec2 feet; int face = 1; float time = 0, walk = 0, speed = 0; bool air = false;
    float flash = 0, alpha = 1, scaleY = 1; Color tint{1, 1, 1, 1};
    const std::vector<Vec2>* trail = nullptr; // body path for serpents
};

class Rig {
public:
    void init(Gfx& g, const std::string& sheet, const Json& def);
    void draw(Gfx& g, const RigPose& p, const RigDraw& d) const;
    float weaponLength() const { return wlen; }
    Color glow, trim, main; std::string plan, weapon;
    float w = 40, h = 60;

private:
    enum Part { Body, Head, Upper, Lower, Extra, Weapon, Segment, Claw };
    Tex tex; float cell = 128, wlen = 0; bool cape = false, shield = false, hands = false; int legs = 4, wing = 0;
    struct Ctx { Gfx& g; const RigDraw& d; Color c; };
    void part(Ctx& c, Part p, Vec2 at, float size, float rot, Vec2 pivot = {0.5f, 0.5f}, float shade = 1, float sizeY = 0, bool mirror = false) const;
    // Two-segment limb from `root`; angles are measured from straight down, positive towards the facing side.
    Vec2 limb(Ctx& c, Vec2 root, float a0, float a1, float len, bool claw, float shade) const;
    void drawWeapon(Ctx& c, Vec2 hand, float angle, float shade) const;
    void humanoid(Ctx& c, const RigPose& p, bool heavy) const;
    void quadruped(Ctx& c, const RigPose& p) const;
    void crawler(Ctx& c, const RigPose& p) const;
    void blob(Ctx& c, const RigPose& p) const;
    void flyer(Ctx& c, const RigPose& p) const;
    void floater(Ctx& c, const RigPose& p) const;
    void construct(Ctx& c, const RigPose& p) const;
    void plant(Ctx& c, const RigPose& p) const;
    void serpent(Ctx& c, const RigPose& p) const;
};
