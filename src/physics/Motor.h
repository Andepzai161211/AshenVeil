#pragma once
// The player's movement controller. It has no rendering or audio dependencies: the game feeds it
// input each fixed step, and tools/worldgen feeds it scripted input to prove rooms are traversable.
#include "core/Json.h"
#include "physics/TileGrid.h"

enum Ability : uint32_t {
    AB_Dash = 1 << 0, AB_WallCling = 1 << 1, AB_AirDash = 1 << 2, AB_DoubleJump = 1 << 3,
    AB_Climb = 1 << 4, AB_Slam = 1 << 5, AB_Grapple = 1 << 6, AB_Tide = 1 << 7,
    AB_ChargeDash = 1 << 8, AB_Glide = 1 << 9, AB_VeilStep = 1 << 10, AB_Cinderskin = 1 << 11,
    AB_LucidEye = 1 << 12, AB_Lantern = 1 << 13,
    AB_All = (1 << 14) - 1
};
constexpr int ABILITY_COUNT = 14;
const char* abilityId(int index);
uint32_t abilityFromId(const std::string& id);

struct MotorInput {
    float x = 0, y = 0;                       // y: -1 up, +1 down
    bool jumpHeld = false, jumpPressed = false;
    bool dashHeld = false, dashPressed = false;
    bool sprint = false, grapplePressed = false, slamPressed = false;
};

struct MovingPlatform { Rect r; Vec2 vel; Vec2 a, b; float speed = 60, phase = 0; bool crushing = false; };

struct MotorWorld {
    TileGrid* grid = nullptr;                 // mutable: slams and charged dashes break tiles
    std::vector<Vec2> grapples;
    std::vector<MovingPlatform> platforms;
};

// Tunables, loaded from assets/data/movement.json.
struct MotorParams {
    float gravity = 2000, jumpForce = 850, doubleJumpForce = 760, fallMultiplier = 1.38f, maxFall = 980;
    float apexSpeed = 95, apexGravity = 0.52f, jumpCut = 0.42f;
    float moveSpeed = 400, sprintSpeed = 610, groundAccel = 5200, groundDecel = 7600, turnAccel = 11000;
    float airAccel = 3500, airDecel = 2100, coyote = 0.11f, jumpBuffer = 0.12f;
    float dashSpeed = 1020, dashTime = 0.17f, dashCooldown = 0.34f, dashExit = 0.95f;
    float wallSlideSpeed = 135, wallJumpX = 440, wallJumpY = 790, wallJumpLock = 0.13f, wallCoyote = 0.12f;
    float chargeTime = 0.5f, chargeSpeed = 1320, chargeMax = 1.5f;
    float slamSpeed = 1450, slamWindup = 0.12f;
    float grappleRange = 400, grappleSpeed = 1150;
    float glideFall = 92, updraft = 420, climbSpeed = 230, swimSpeed = 310;
    float cornerNudge = 11;
    void load(const Json& j);
};

enum class MState { Ground, Air, WallSlide, LedgeHang, LedgeClimb, Climb, Dash, Charge, ChargeDash, Grapple, Slam, Glide, Swim, Stunned };
const char* motorStateName(MState s);

enum MotorEvent : uint32_t {
    ME_Jump = 1, ME_DoubleJump = 2, ME_WallJump = 4, ME_Land = 8, ME_Dash = 16, ME_AirDash = 32,
    ME_ChargeReady = 64, ME_ChargeLaunch = 128, ME_ChargeHit = 256, ME_SlamStart = 512, ME_SlamLand = 1024,
    ME_GrappleStart = 2048, ME_GrappleEnd = 4096, ME_LedgeGrab = 8192, ME_Splash = 16384, ME_WallGrab = 32768,
    ME_Broke = 65536, ME_GlideStart = 131072, ME_GrappleMiss = 262144, ME_DropThrough = 524288
};

class Motor {
public:
    static constexpr float HW = 13, H = 56;

    Vec2 pos, prevPos, vel;                   // pos is the centre of the feet
    int facing = 1;
    MState state = MState::Air;
    float stateTime = 0;
    bool grounded = false, sprinting = false, veiled = false;
    int wallDir = 0;                          // side of the wall currently touched (-1/0/1)
    uint32_t events = 0;
    float landSpeed = 0;                      // impact speed of the last landing
    float moveScale = 1;                      // combat slows ground control during attacks
    bool lockFacing = false, holdGravity = false;
    float chargeAmount = 0;
    Vec2 grapplePoint;
    std::vector<std::pair<int, int>> broken;  // tiles destroyed this step
    float speedBonus = 1, dashCooldownScale = 1;

    void teleport(Vec2 feet);
    void step(const MotorInput& in, MotorWorld& world, const MotorParams& prm, uint32_t abilities, float dt);
    void stun(float time, Vec2 velocity);
    void bounce(float speed);                 // pogo: launches up and refreshes air actions
    void refreshAir();
    void push(float vx) { vel.x = vx; }
    void cancelDash();
    bool dashing() const { return state == MState::Dash || state == MState::ChargeDash; }
    Rect box() const { return {pos.x - HW, pos.y - H, HW * 2, H}; }
    Vec2 center() const { return {pos.x, pos.y - H * 0.5f}; }

private:
    float coyote = 0, jumpBuf = 0, dashBuf = 0, wallCoy = 0, wallLock = 0, dropTimer = 0;
    float dashCd = 0, dashT = 0, stunT = 0, regrabT = 0, airTime = 0, extDash = 0;
    int wallCoyDir = 0, airJumps = 0, dashDir = 1, ridePlat = -1;
    bool airDashReady = true, jumping = false, glideArmed = false, chargeReady = false;
    bool onOneWay = false, wasInWater = false;
    Vec2 ledgeFrom, ledgeTo;

    void setState(MState s) { if (state != s) { state = s; stateTime = 0; } }
    bool solidTile(const TileGrid& g, int x, int y) const;
    bool boxSolid(const TileGrid& g, const Rect& r) const;
    void probeWalls(const TileGrid& g);
    void doJump(float force, uint32_t ev);
    void startDash(const MotorInput& in);
    void moveX(MotorWorld& w, float dx);
    void moveY(MotorWorld& w, float dy);
    bool tryLedge(const MotorInput& in, const TileGrid& g);
    bool tryGrapple(const MotorInput& in, MotorWorld& w, const MotorParams& p);
    void breakGroup(TileGrid& g, int x, int y, char type);
    void land();
};
