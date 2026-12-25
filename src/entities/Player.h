#pragma once
#include "combat/Combat.h"
#include "engine/Input.h"
#include "game/Profile.h"
#include "physics/Motor.h"

class World;

// Joint angles in degrees, 0 = hanging straight down, positive swings towards the facing side.
struct PlayerPose {
    float torso = 0, head = 0, armF0 = 0, armF1 = 0, armB0 = 0, armB1 = 0, legF0 = 0, legF1 = 0, legB0 = 0, legB1 = 0, x = 0, y = 0, rot = 0, sx = 1, sy = 1;
    static PlayerPose mix(const PlayerPose& a, const PlayerPose& b, float k);
};
struct AnimEvent { float at; std::string id; };
struct AnimClip { std::string name; float length = 1, blend = 14; bool loop = true; std::vector<float> times; std::vector<PlayerPose> keys; std::vector<AnimEvent> events; PlayerPose sample(float t) const; };

class PlayerAnim {
public:
    void load(const Json& j);
    void step(World& w, class Player& p, float dt);
    void draw(World& w, Gfx& g, const class Player& p, Vec2 feet) const;
    // Forces a clip from its first frame (used for state entries that may repeat).
    void play(const std::string& clip) { if (cur != clip) time = 0; cur = clip; }
    std::string cur = "idle"; float time = 0;
private:
    std::unordered_map<std::string, AnimClip> clips; PlayerPose pose; float weaponAng = 60, tail = 0, tailV = 0, squash = 0, squashV = 0; float clock = 0, bladeAng = 0;
    friend class Player;
    struct Ghost { Vec2 feet; int face; PlayerPose pose; float t; Color c; };
    std::vector<Ghost> ghosts; float ghostT = 0;
    static float m_lean(const Player& p);
    std::vector<Vec2> blade0, blade1;              // recent hilt and tip positions for the swing trail
    void drawBody(World& w, Gfx& g, const Player& p, const PlayerPose& ps, Vec2 feet, int face, Color tint, bool solid, float flash) const;
};

class Player {
public:
    Motor m; PlayerAnim anim;
    // Attack state.
    const WeaponDef* weapon = nullptr; const MoveDef* mv = nullptr;
    float at = 0, atkSpeed = 1, lastAngle = 0; bool airAttack = false, plunging = false, shotDone = false, quaked = false; std::vector<int> hits; float multiT = 0; int multiLeft = 0;
    float lightBuf = 0, heavyBuf = 0, chargeT = 0, comboT = 0; std::string nextSlot, nextHeavy; int combo = 0; float comboDecay = 0; int aimY = 0;
    // Condition.
    float inv = 0, healT = 0, riteT = 0, ward = 0, slow = 0, stillT = 0, regenT = 0, empower = 0, swapT = 0, hazardT = 0, deadT = 0, heatT = 0, echoT = 0; bool dead = false, healing = false, spareUsed = false;
    std::string riteCast; Vec2 safe; float safeT = 0; float flash = 0; const MoveDef* echoMove = nullptr; bool talking = false; float dashWish = 0;
    int kills = 0;

    void reset(World& w, Vec2 feet, int facing);
    void step(World& w, float dt);
    void draw(World& w, Gfx& g, float alpha);
    // Returns true when the blow lands (not dodged, warded or during mercy time).
    bool hurt(World& w, Vec2 from, float dmg, bool hazard = false);
    Rect hurtBox() const { return {m.pos.x - 10, m.pos.y - 50, 20, 46}; }
    Vec2 center() const { return m.center(); }
    bool dodging(World& w) const;
    void gainEmber(World& w, float v);
    void equipCurrent(World& w);
    bool busy() const { return mv || healing || riteT > 0; }
    float damageScale(World& w) const;
    const char* stateName() const { return dead ? "Dead" : mv ? mv->slot.c_str() : healing ? "Heal" : riteT > 0 ? "Rite" : motorStateName(m.state); }

private:
    void startMove(World& w, const std::string& slot);
    void endMove();
    void stepAttack(World& w, float dt);
    void strike(World& w, const MoveDef& d, float progress, float angleNow, float dmgScale, std::vector<int>& hitList);
    void shootMove(World& w, const MoveDef& d);
    void quake(World& w, Vec2 at, float radius, float dmg);
    void castRite(World& w);                       // PlayerRites.cpp
    void stepRite(World& w, float dt);
    void movementFeedback(World& w);
    void hazards(World& w, float dt);
    void die(World& w);
    friend class PlayerAnim;
};
