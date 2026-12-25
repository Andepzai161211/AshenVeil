#pragma once
// One type for every non-player creature: enemies, elder beasts, bosses and summons. Behaviour is a movement brain
// (ActorMove.cpp) plus entries from the shared action library (combat/Actions*.cpp), both chosen by data.
#include "combat/Combat.h"
#include "entities/Rig.h"
#include "physics/TileGrid.h"

class World;
enum class AState { Dormant, Intro, Idle, Telegraph, Act, Recover, Stagger, Dying, Down, Dead };
const char* actorStateName(AState s);

struct Actor {
    int uid = 0; std::string id; const Json* def = nullptr; Rig rig;
    bool boss = false, mini = false, summon = false, npc = false, fly = false, ceiling = false;
    std::string move, armor;
    Vec2 pos, prev, vel, home; float hw = 16, h = 40, scale = 1; int face = -1;
    float hp = 10, maxHp = 10, speed = 80, sight = 300, poise = 12, poiseDmg = 0; int ash = 0;

    AState state = AState::Idle; float t = 0;      // time in state
    // Action in progress.
    const Json* act = nullptr; int actIndex = -1; float telTime = 0, recoverTime = 0;
    int n = 0; float nt = 0, aim = 0; Vec2 mark; bool struck = false;
    std::vector<float> cds; float globalCd = 1; int phase = 0; bool openerPending = false; Json chain;   // `chain`: synthetic follow-up action
    bool grounded = false, awake = false, hidden = false, guarding = false, invuln = false, ghosting = false; BodyContact contact;
    // Movement memory.
    float moveT = 0, dirT = 0, swing = 0, seenT = 0; int dir = 1; Vec2 goal; int revives = 0; float phaseSeed = 0;
    // Status effects.
    float chill = 0, burn = 0, burnTick = 0, rally = 0, flash = 0, hurtT = 0, showHp = 0, stunT = 0;
    // Animation.
    RigPose pose, want; float walk = 0, animT = 0, poseRate = 14, alpha = 1; std::vector<Vec2> trail; float telGlow = 0;
    int spawnObject = -1;

    Rect box() const { return {pos.x - hw, pos.y - h, hw * 2, h}; }
    Rect hurtBox() const { Rect b = box(); return boss || mini ? b : b.inflated(4); }
    Vec2 center() const { return {pos.x, pos.y - h * 0.5f}; }
    bool alive() const { return state != AState::Dying && state != AState::Dead && state != AState::Down; }
    bool hittable() const { return alive() && !hidden && state != AState::Dormant && state != AState::Intro; }
    bool aggressive() const { return hittable() && state != AState::Stagger; }
    void setState(AState s) { state = s; t = 0; }
    void toward(Vec2 p) { if (std::fabs(p.x - pos.x) > 4) face = p.x > pos.x ? 1 : -1; }

    void init(World& w, const std::string& id, Vec2 at);
    void step(World& w, float dt);
    void draw(World& w, Gfx& g, float alpha) const;
    // Applies damage, poise, knockback and death. Returns damage dealt (0 when blocked).
    float hit(World& w, const HitInfo& i);
    void die(World& w, Vec2 dir);
    void beginAction(World& w, const Json& a, int index);
    void endAction(World& w, float recover);

private:
    void think(World& w, float dt);
    void locomote(World& w, float dt);             // ActorMove.cpp
    void physics(World& w, float dt);
    void animate(World& w, float dt);
    void enterPhase(World& w, int p);
    const Json& actions() const;
};

// Runs the active part of an action; returns true when it has finished. Implemented in combat/Actions.cpp.
bool runAction(World& w, Actor& a, const Json& j, float dt);
// Pose shown while winding up, so each attack reads differently.
void telegraphPose(Actor& a, const Json& j, float k);
