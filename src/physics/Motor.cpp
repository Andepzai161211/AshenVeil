#include "physics/Motor.h"

static const char* ABILITY_IDS[ABILITY_COUNT] = {
    "dash", "wallcling", "airdash", "doublejump", "climb", "slam", "grapple", "tide",
    "chargedash", "glide", "veilstep", "cinderskin", "lucideye", "lantern"};
const char* abilityId(int i) { return ABILITY_IDS[i]; }
uint32_t abilityFromId(const std::string& id) {
    for (int i = 0; i < ABILITY_COUNT; i++) if (id == ABILITY_IDS[i]) return 1u << i;
    return 0;
}
const char* motorStateName(MState s) {
    static const char* n[] = {"Ground", "Air", "WallSlide", "LedgeHang", "LedgeClimb", "Climb", "Dash", "Charge",
                              "ChargeDash", "Grapple", "Slam", "Glide", "Swim", "Stunned"};
    return n[(int)s];
}

void MotorParams::load(const Json& j) {
#define P(name) name = j.num(#name, name)
    P(gravity); P(jumpForce); P(doubleJumpForce); P(fallMultiplier); P(maxFall); P(apexSpeed); P(apexGravity); P(jumpCut);
    P(moveSpeed); P(sprintSpeed); P(groundAccel); P(groundDecel); P(turnAccel); P(airAccel); P(airDecel); P(coyote); P(jumpBuffer);
    P(dashSpeed); P(dashTime); P(dashCooldown); P(dashExit); P(wallSlideSpeed); P(wallJumpX); P(wallJumpY); P(wallJumpLock);
    P(wallCoyote); P(chargeTime); P(chargeSpeed); P(chargeMax); P(slamSpeed); P(slamWindup); P(grappleRange); P(grappleSpeed);
    P(glideFall); P(updraft); P(climbSpeed); P(swimSpeed); P(cornerNudge);
#undef P
}

void Motor::teleport(Vec2 feet) {
    pos = prevPos = feet; vel = {}; grounded = false; ridePlat = -1; dropTimer = 0; stunT = 0;
    coyote = jumpBuf = dashBuf = wallCoy = wallLock = 0; jumping = glideArmed = chargeReady = false; chargeAmount = 0;
    veiled = false; wasInWater = false; extDash = 0;
    setState(MState::Air); refreshAir();
}
void Motor::refreshAir() { airJumps = 1; airDashReady = true; }
void Motor::cancelDash() { if (dashing()) { vel.x *= 0.4f; veiled = false; setState(grounded ? MState::Ground : MState::Air); } }
void Motor::stun(float t, Vec2 v) {
    stunT = t; vel = v; if (v.y < 0) grounded = false;
    jumping = false; chargeAmount = 0; chargeReady = false; veiled = false; jumpBuf = dashBuf = 0;
    setState(MState::Stunned);
}
void Motor::bounce(float speed) {
    vel.y = -speed; jumping = false; grounded = false; coyote = 0; refreshAir();
    if (state == MState::Slam || state == MState::Glide) setState(MState::Air);
}

bool Motor::solidTile(const TileGrid& g, int x, int y) const {
    char c = g.at(x, y);
    if (c == Tile::Veil && veiled) return false;
    return TileGrid::isSolid(c);
}
bool Motor::boxSolid(const TileGrid& g, const Rect& r) const {
    int x0 = (int)std::floor(r.x / TILE), x1 = (int)std::floor((r.right() - 0.01f) / TILE);
    int y0 = (int)std::floor(r.y / TILE), y1 = (int)std::floor((r.bottom() - 0.01f) / TILE);
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (solidTile(g, x, y)) return true;
    return false;
}
void Motor::probeWalls(const TileGrid& g) {
    wallDir = 0;
    if (grounded) return;
    // Both chest and hip must touch so the player never clings to a floor lip.
    for (int d : {facing, -facing}) {
        int tx = (int)std::floor((pos.x + d * (HW + 3)) / TILE);
        if (solidTile(g, tx, (int)std::floor((pos.y - 42) / TILE)) && solidTile(g, tx, (int)std::floor((pos.y - 14) / TILE))) { wallDir = d; return; }
    }
}
void Motor::breakGroup(TileGrid& g, int x, int y, char type) {
    if (!g.inside(x, y) || g.at(x, y) != type) return;
    std::vector<std::pair<int, int>> stack{{x, y}};
    while (!stack.empty()) {
        auto [cx, cy] = stack.back(); stack.pop_back();
        if (!g.inside(cx, cy) || g.at(cx, cy) != type) continue;
        g.set(cx, cy, Tile::Empty);
        broken.push_back({cx, cy});
        for (auto [ox, oy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) stack.push_back({cx + ox, cy + oy});
    }
    events |= ME_Broke;
}
void Motor::doJump(float force, uint32_t ev) {
    vel.y = -force; grounded = false; coyote = 0; jumpBuf = 0; jumping = true; ridePlat = -1;
    events |= ev; setState(MState::Air); stateTime = 0;
}
void Motor::startDash(const MotorInput& in) {
    dashBuf = 0;
    dashDir = std::fabs(in.x) > 0.3f ? (in.x > 0 ? 1 : -1) : facing;
    if (state == MState::WallSlide && wallDir) dashDir = -wallDir;
    facing = dashDir;
    events |= grounded ? ME_Dash : ME_AirDash;
    if (!grounded) airDashReady = false;
    dashT = 0; extDash = 0; jumping = false;
    setState(MState::Dash); stateTime = 0;
}
void Motor::land() {
    if (!grounded) { landSpeed = vel.y; events |= ME_Land; }
    grounded = true; jumping = false; glideArmed = false; airTime = 0; refreshAir();
}

void Motor::moveX(MotorWorld& w, float dx) {
    TileGrid& g = *w.grid;
    int n = 1 + (int)(std::fabs(dx) / 12);
    for (int s = 0; s < n; s++) {
        float nx = pos.x + dx / n;
        Rect r{nx - HW, pos.y - H, HW * 2, H - 1};
        if (boxSolid(g, r)) {
            int d = dx > 0 ? 1 : -1;
            int tx = (int)std::floor((nx + d * HW - (d > 0 ? 0.01f : 0)) / TILE);
            // Step over the lip at the top of a slope (and tiny seams) instead of stopping dead.
            if (grounded) {
                Rect up{nx - HW, pos.y - H - 18, HW * 2, H - 1};
                char below = g.atPoint({pos.x, pos.y - 2}), under = g.atPoint({pos.x, pos.y + 2});
                if ((TileGrid::isSlope(below) || TileGrid::isSlope(under)) && !boxSolid(g, up)) { pos.x = nx; continue; }
            }
            if (state == MState::ChargeDash)
                for (int y = (int)std::floor((pos.y - H) / TILE); y <= (int)std::floor((pos.y - 1) / TILE); y++)
                    if (g.at(tx, y) == Tile::BreakCharge) { breakGroup(g, tx, y, Tile::BreakCharge); }
            if (!boxSolid(g, r)) { pos.x = nx; continue; }
            pos.x = d > 0 ? tx * TILE - HW - 0.01f : (tx + 1) * TILE + HW + 0.01f;
            if (state == MState::ChargeDash) { events |= ME_ChargeHit; setState(MState::Air); vel = {-d * 160.0f, -220}; }
            else vel.x = 0;
            return;
        }
        pos.x = nx;
    }
}

void Motor::moveY(MotorWorld& w, float dy) {
    TileGrid& g = *w.grid;
    bool wasGround = grounded;
    if (dy >= 0) { grounded = false; onOneWay = false; }
    int n = 1 + (int)(std::fabs(dy) / 12);
    for (int s = 0; s < n; s++) {
        float prev = pos.y, ny = pos.y + dy / n;
        Rect r{pos.x - HW, ny - H, HW * 2, H};
        if (dy < 0) {
            if (boxSolid(g, r)) {
                // Corner correction: slide around a ceiling edge clipped by a few pixels.
                for (float o = 1; o <= 11; o += 1) for (float sg : {1.0f, -1.0f}) {
                    Rect t = r; t.x += o * sg;
                    if (!boxSolid(g, t)) { pos.x += o * sg; pos.y = ny; goto next; }
                }
                pos.y = (std::floor((ny - H) / TILE) + 1) * TILE + H + 0.01f;
                vel.y = 0; jumping = false;
                return;
            }
            pos.y = ny;
        } else {
            int ty = (int)std::floor(ny / TILE);
            int x0 = (int)std::floor((pos.x - HW) / TILE), x1 = (int)std::floor((pos.x + HW - 0.01f) / TILE);
            // Slopes take precedence: feet centre follows the diagonal and sticks when walking down.
            for (int cy : {(int)std::floor((ny - 0.01f) / TILE), ty}) {
                int cx = (int)std::floor(pos.x / TILE);
                char t = g.at(cx, cy);
                if (!TileGrid::isSlope(t)) continue;
                float fx = pos.x / TILE - cx, sy = (cy + (t == '/' ? 1 - fx : fx)) * TILE;
                if (ny >= sy - (wasGround ? 14.0f : 0.0f) && prev <= sy + 24) { pos.y = sy; land(); vel.y = 0; return; }
            }
            bool hit = false, plat = true;
            for (int x = x0; x <= x1; x++) {
                char t = g.at(x, ty);
                if (solidTile(g, x, ty)) {
                    // Beside a slope the box overlaps its neighbour block; ignore it until the centre arrives.
                    char side = g.at((int)std::floor(pos.x / TILE), ty);
                    if (TileGrid::isSlope(side) && x != (int)std::floor(pos.x / TILE)) continue;
                    if (state == MState::Slam && t == Tile::BreakSlam) { breakGroup(g, x, ty, t); continue; }
                    hit = true; plat = false;
                } else if (state == MState::Slam && g.at(x, ty + 1) == Tile::BreakSlam) continue;  // grate over a cracked floor
                else if (TileGrid::isPlatform(t) && dropTimer <= 0 && prev <= ty * TILE + 0.6f) hit = true;
            }
            if (hit) { pos.y = ty * TILE; onOneWay = plat; land(); vel.y = 0; return; }
            if (dropTimer <= 0) for (int i = 0; i < (int)w.platforms.size(); i++) {
                const Rect& p = w.platforms[i].r;
                if (pos.x + HW > p.x && pos.x - HW < p.right() && prev <= p.y + 6 && ny >= p.y) {
                    pos.y = p.y; ridePlat = i; onOneWay = true; land(); vel.y = 0; return;
                }
            }
            pos.y = ny;
        }
        next:;
    }
    // Small steps down keep contact rather than triggering a one-frame fall.
    if (wasGround && !grounded && dy >= 0 && dy < 6 && dropTimer <= 0) {
        int cx = (int)std::floor(pos.x / TILE), cy = (int)std::floor((pos.y + 12) / TILE);
        char t = g.at(cx, cy);
        if (TileGrid::isSlope(t)) {
            float fx = pos.x / TILE - cx, sy = (cy + (t == '/' ? 1 - fx : fx)) * TILE;
            if (sy - pos.y < 14 && sy >= pos.y - 2) { pos.y = sy; grounded = true; }
        }
    }
}

bool Motor::tryLedge(const MotorInput& in, const TileGrid& g) {
    if (regrabT > 0 || vel.y < -60 || std::fabs(in.x) < 0.3f || in.y > 0.4f) return false;
    int d = in.x > 0 ? 1 : -1;
    int cx = (int)std::floor((pos.x + d * (HW + 5)) / TILE);
    float hand = pos.y - H + 4;
    int ry = (int)std::floor((hand + 16) / TILE);
    float top = ry * TILE;
    if (top < hand - 6 || top > hand + 16) return false;
    char c = g.at(cx, ry);
    if (!TileGrid::isSolid(c) || c == Tile::Veil || solidTile(g, cx, ry - 1) || solidTile(g, cx, ry - 2)) return false;
    if (TileGrid::isHazard(g.at(cx, ry - 1))) return false;
    Vec2 to{(cx + 0.5f) * TILE - d * 1.0f, top};
    if (boxSolid(g, {to.x - HW, to.y - H, HW * 2, H - 1})) return false;
    if (boxSolid(g, {pos.x - HW, top - H, HW * 2, H - 1})) return false;
    facing = d; ledgeTo = to; pos.y = top + H - 4; vel = {}; jumping = false; refreshAir();
    events |= ME_LedgeGrab; setState(MState::LedgeHang);
    return true;
}
bool Motor::tryGrapple(const MotorInput& in, MotorWorld& w, const MotorParams& p) {
    float best = 1e9f; int bi = -1;
    Vec2 c = center();
    for (int i = 0; i < (int)w.grapples.size(); i++) {
        Vec2 d = w.grapples[i] - c;
        float l = d.len();
        if (l > p.grappleRange || l < 40 || !w.grid->lineOfSight(c, w.grapples[i])) continue;
        // Prefer points ahead of the player and above.
        float dirX = std::fabs(in.x) > 0.3f ? signf(in.x) : (float)facing;
        float score = l - dirX * d.x * 0.8f + d.y * 0.4f;
        if (d.x * dirX < -90) score += 400;
        if (score < best) { best = score; bi = i; }
    }
    if (bi < 0) return false;
    grapplePoint = w.grapples[bi];
    facing = grapplePoint.x >= pos.x ? 1 : -1;
    grounded = false; jumping = false; events |= ME_GrappleStart; setState(MState::Grapple); stateTime = 0;
    return true;
}

void Motor::step(const MotorInput& in, MotorWorld& w, const MotorParams& p, uint32_t ab, float dt) {
    events = 0; broken.clear(); prevPos = pos;
    TileGrid& g = *w.grid;
    stateTime += dt; airTime = grounded ? 0 : airTime + dt;
    auto tick = [dt](float& t) { t = std::max(0.0f, t - dt); };
    tick(wallLock); tick(dropTimer); tick(dashCd); tick(regrabT); tick(wallCoy);
    jumpBuf = in.jumpPressed ? p.jumpBuffer : std::max(0.0f, jumpBuf - dt);
    dashBuf = in.dashPressed ? 0.1f : std::max(0.0f, dashBuf - dt);
    coyote = grounded ? p.coyote : std::max(0.0f, coyote - dt);
    if (in.jumpPressed && !grounded) glideArmed = true;

    if (ridePlat >= 0) {
        if (grounded && ridePlat < (int)w.platforms.size()) {
            Vec2 v = w.platforms[ridePlat].vel;
            Rect r{pos.x + v.x * dt - HW, pos.y + v.y * dt - H, HW * 2, H - 1};
            if (!boxSolid(g, r)) { pos.x += v.x * dt; pos.y = w.platforms[ridePlat].r.y; }
        }
        ridePlat = -1;
    }
    auto isWater = [&](float up) { return g.atPoint({pos.x, pos.y - up}) == Tile::Water; };
    bool inWater = isWater(H * 0.55f);
    if (inWater != wasInWater) { events |= ME_Splash; wasInWater = inWater; if (inWater) refreshAir(); }

    if (state == MState::Stunned) {
        stunT -= dt;
        vel.x = approach(vel.x, 0, 900 * dt);
        vel.y = std::min(vel.y + p.gravity * dt, p.maxFall);
        moveX(w, vel.x * dt); moveY(w, vel.y * dt);
        if (stunT <= 0) setState(grounded ? MState::Ground : MState::Air);
        return;
    }

    bool canDash = (ab & AB_Dash) && dashCd <= 0 && (grounded || ((ab & AB_AirDash) && airDashReady) || (inWater && (ab & AB_Tide)));
    if (in.grapplePressed && (ab & AB_Grapple) && state != MState::Grapple && !tryGrapple(in, w, p)) events |= ME_GrappleMiss;

    switch (state) {
    case MState::LedgeHang: {
        vel = {};
        bool climb = in.y < -0.4f || jumpBuf > 0 || (in.x * facing > 0.3f && stateTime > 0.07f);
        if (in.y > 0.5f || in.x * facing < -0.5f) { regrabT = 0.25f; setState(MState::Air); }
        else if (climb) { jumpBuf = 0; ledgeFrom = pos; setState(MState::LedgeClimb); }
        return;
    }
    case MState::LedgeClimb: {
        float t = clamp01(stateTime / 0.17f);
        // Up first, then over: an arc that never clips the corner.
        pos.y = lerp(ledgeFrom.y, ledgeTo.y, easeOut(t * 1.5f));
        pos.x = lerp(ledgeFrom.x, ledgeTo.x, smooth((t - 0.35f) / 0.65f));
        if (t >= 1) {
            pos = ledgeTo; vel = {in.x * p.moveSpeed * 0.7f, 0};
            grounded = true; refreshAir(); coyote = p.coyote; setState(MState::Ground);
        }
        return;
    }
    case MState::Dash: {
        dashT += dt;
        veiled = (ab & AB_VeilStep) != 0;
        vel = {dashDir * p.dashSpeed, 0};
        if (jumpBuf > 0 && (grounded || coyote > 0)) {      // dash-jump keeps a burst of speed
            veiled = false; dashCd = p.dashCooldown * dashCooldownScale;
            vel.x = dashDir * p.sprintSpeed * 1.12f; sprinting = true; doJump(p.jumpForce, ME_Jump);
            break;
        }
        bool inside = false;
        moveX(w, vel.x * dt);
        if (grounded) moveY(w, 2);
        if (veiled) {
            Rect b = box(); b.h -= 1;
            veiled = false; inside = boxSolid(g, b); veiled = true;   // still within a veil barrier?
        }
        if (inside) extDash += dt;
        if ((dashT >= p.dashTime && !inside) || extDash > 0.5f || (std::fabs(vel.x) < 1 && !inside)) {
            veiled = false; dashCd = p.dashCooldown * dashCooldownScale;
            vel.x = dashDir * p.moveSpeed * p.dashExit * (in.sprint ? 1.3f : 1);
            setState(grounded ? MState::Ground : MState::Air);
            if ((ab & AB_ChargeDash) && in.dashHeld && grounded) { setState(MState::Charge); chargeAmount = 0; chargeReady = false; }
        }
        return;
    }
    case MState::Charge: {
        vel.x = approach(vel.x, 0, p.groundDecel * dt);
        if (std::fabs(in.x) > 0.3f) facing = in.x > 0 ? 1 : -1;
        chargeAmount = clamp01(chargeAmount + dt / p.chargeTime);
        if (chargeAmount >= 1 && !chargeReady) { chargeReady = true; events |= ME_ChargeReady; }
        moveX(w, vel.x * dt); moveY(w, 2);
        if (!grounded || jumpBuf > 0) { chargeAmount = 0; setState(MState::Air); break; }
        if (!in.dashHeld) {
            if (chargeReady) { dashDir = facing; events |= ME_ChargeLaunch; setState(MState::ChargeDash); pos.y -= 2; grounded = false; }
            else setState(MState::Ground);
            chargeAmount = 0; chargeReady = false;
        }
        return;
    }
    case MState::ChargeDash:
        vel = {dashDir * p.chargeSpeed, 0};
        veiled = (ab & AB_VeilStep) != 0;
        moveX(w, vel.x * dt);
        if (state != MState::ChargeDash) { veiled = false; return; }
        if (jumpBuf > 0 || stateTime > p.chargeMax || in.x * dashDir < -0.5f) {
            Rect b = box(); veiled = false;
            if (boxSolid(g, b)) { veiled = true; return; }
            jumpBuf = 0; vel = {dashDir * p.sprintSpeed, -p.jumpForce * 0.55f}; refreshAir(); sprinting = true; setState(MState::Air);
        }
        return;
    case MState::Grapple: {
        Vec2 d = grapplePoint - center();
        vel = d.norm() * p.grappleSpeed;
        float before = d.len();
        moveX(w, vel.x * dt);
        if (state == MState::Grapple) moveY(w, vel.y * dt);
        bool arrived = before < 46 || stateTime > 0.7f || (stateTime > 0.06f && dist(center(), grapplePoint) > before - 1);
        if (arrived || jumpBuf > 0) {
            jumpBuf = 0; grounded = false;
            vel = {facing * std::max(p.moveSpeed, std::fabs(vel.x) * 0.5f), -p.jumpForce * 0.82f};
            refreshAir(); events |= ME_GrappleEnd; setState(MState::Air); sprinting = true;
        }
        return;
    }
    case MState::Slam:
        if (dashBuf > 0 && canDash) { startDash(in); return; }
        vel.x = approach(vel.x, 0, 5000 * dt);
        vel.y = stateTime < p.slamWindup ? -60 : p.slamSpeed;
        moveX(w, vel.x * dt); moveY(w, vel.y * dt);
        if (grounded) { events |= ME_SlamLand; setState(MState::Ground); }
        else if (inWater) setState(MState::Swim);
        return;
    case MState::Climb: {
        bool on = g.atPoint({pos.x, pos.y - 30}) == Tile::Climb || g.atPoint({pos.x, pos.y - 6}) == Tile::Climb;
        vel = {in.x * p.climbSpeed * 0.7f, in.y * p.climbSpeed};
        if (in.x != 0) facing = in.x > 0 ? 1 : -1;
        refreshAir();
        if (jumpBuf > 0 && in.y > 0.4f) { jumpBuf = 0; regrabT = 0.3f; setState(MState::Air); break; }
        if (jumpBuf > 0) { regrabT = 0.22f; vel.x = in.x * p.moveSpeed; doJump(p.jumpForce * 0.92f, ME_Jump); break; }
        if (dashBuf > 0 && canDash) { startDash(in); return; }
        // At the top of a vine, a gentle hop carries the player over the lip.
        if (!on) { setState(MState::Air); if (in.y < 0) vel.y = -p.jumpForce * 0.62f; break; }
        moveX(w, vel.x * dt); moveY(w, vel.y * dt);
        if (grounded && in.y > 0) setState(MState::Ground);
        return;
    }
    default: break;
    }

    // ---- Shared free movement: ground, air, wall, glide, swim -------------------------------------
    if (in.slamPressed && (ab & AB_Slam) && !grounded && !inWater) { events |= ME_SlamStart; jumping = false; setState(MState::Slam); vel.x *= 0.3f; return; }
    if (dashBuf > 0 && canDash) { startDash(in); return; }
    if ((ab & AB_Climb) && regrabT <= 0 && std::fabs(in.y) > 0.5f && g.atPoint({pos.x, pos.y - 30}) == Tile::Climb && !(grounded && in.y > 0)) {
        grounded = false; jumping = false; setState(MState::Climb); return;
    }

    char under = grounded ? g.atPoint({pos.x, pos.y + 4}) : '.';
    bool ice = under == Tile::Ice;
    float ix = wallLock > 0 ? 0 : in.x;
    if (std::fabs(ix) < 0.2f) ix = 0;
    if (ix != 0 && !lockFacing) facing = ix > 0 ? 1 : -1;

    if (inWater) {
        setState(MState::Swim); sprinting = false;
        bool atSurface = !isWater(H);
        if (ab & AB_Tide) {
            Vec2 want{ix * p.swimSpeed, (std::fabs(in.y) > 0.2f ? in.y : (in.jumpHeld ? -0.8f : 0.08f)) * p.swimSpeed};
            vel.x = approach(vel.x, want.x, 1900 * dt); vel.y = approach(vel.y, want.y, 1900 * dt);
        } else {
            // Without Tideskin the player bobs like a cork: no diving, no progress while submerged.
            vel.x = approach(vel.x, atSurface ? ix * p.moveSpeed * 0.55f : 0.0f, 4000 * dt);
            vel.y = approach(vel.y, atSurface ? 0.0f : -300.0f, 6500 * dt);
        }
        if (jumpBuf > 0 && atSurface) doJump(p.jumpForce * 0.92f, ME_Jump);
        moveX(w, vel.x * dt); moveY(w, vel.y * dt);
        if (!grounded && state == MState::Swim) tryLedge(in, g);
        return;
    }

    // Horizontal control.
    if (grounded) sprinting = in.sprint && ix != 0;
    else if (ix == 0 || ix * vel.x < 0) sprinting = false;
    float top = (sprinting ? p.sprintSpeed : p.moveSpeed) * speedBonus * (grounded ? moveScale : std::max(moveScale, 0.75f));
    float target = ix * top;
    float acc;
    if (grounded) acc = ix == 0 ? p.groundDecel : (ix * vel.x < 0 ? p.turnAccel : p.groundAccel);
    else acc = ix == 0 ? p.airDecel : (std::fabs(vel.x) > top && ix * vel.x > 0 ? 900.0f : p.airAccel);
    if (ice) acc *= ix == 0 ? 0.09f : 0.28f;
    if (wallLock <= 0) vel.x = approach(vel.x, target, acc * dt);

    probeWalls(g);
    // Jump family.
    if (jumpBuf > 0) {
        if (grounded && onOneWay && in.y > 0.5f) {
            jumpBuf = 0; dropTimer = 0.16f; grounded = false; coyote = 0; vel.y = 120; events |= ME_DropThrough;
        } else if (coyote > 0) {
            if (!grounded) { /* coyote jump */ }
            doJump(p.jumpForce, ME_Jump);
        } else if ((ab & AB_WallCling) && (wallDir || wallCoy > 0)) {
            int d = wallDir ? wallDir : wallCoyDir;
            facing = -d; vel.x = -d * p.wallJumpX; wallLock = p.wallJumpLock; wallCoy = 0; refreshAir();
            doJump(p.wallJumpY, ME_WallJump);
        } else if ((ab & AB_DoubleJump) && airJumps > 0) {
            airJumps--; doJump(p.doubleJumpForce, ME_DoubleJump);
        }
    }
    if (jumping && !in.jumpHeld && vel.y < 0) { vel.y *= p.jumpCut; jumping = false; }
    if (vel.y >= 0) jumping = false;

    // Vertical forces.
    if (!grounded) {
        bool updraft = g.atPoint({pos.x, pos.y - 28}) == Tile::Updraft;
        bool gliding = (ab & AB_Glide) && in.jumpHeld && (glideArmed || updraft) && (vel.y > 0 || updraft) && airTime > 0.12f;
        bool slide = (ab & AB_WallCling) && wallDir && ix * wallDir > 0 && vel.y > 0;
        if (gliding) {
            if (state != MState::Glide) events |= ME_GlideStart;
            setState(MState::Glide);
            vel.y = updraft ? approach(vel.y, -p.updraft, 2600 * dt) : approach(vel.y, p.glideFall, 3800 * dt);
        } else if (slide) {
            if (state != MState::WallSlide) { events |= ME_WallGrab; refreshAir(); }
            setState(MState::WallSlide); facing = wallDir; wallCoy = p.wallCoyote; wallCoyDir = wallDir;
            vel.y = vel.y > p.wallSlideSpeed ? approach(vel.y, p.wallSlideSpeed, 5200 * dt) : std::min(vel.y + p.gravity * 0.5f * dt, p.wallSlideSpeed);
        } else {
            setState(MState::Air);
            float grav = p.gravity;
            if (vel.y > 0) grav *= p.fallMultiplier;
            if (std::fabs(vel.y) < p.apexSpeed && in.jumpHeld) grav *= p.apexGravity;
            if (holdGravity) grav *= 0.35f;
            vel.y = std::min(vel.y + grav * dt, in.y > 0.6f ? p.maxFall * 1.12f : p.maxFall);
        }
        if (tryLedge(in, g)) return;
    } else {
        setState(MState::Ground);
        vel.y = 0;
    }

    float carry = under == Tile::ConveyR ? 150.0f : (under == Tile::ConveyL ? -150.0f : 0.0f);
    moveX(w, vel.x * dt);
    if (carry != 0) { float keep = vel.x; moveX(w, carry * dt); vel.x = keep; }
    // While grounded a small downward probe keeps contact with floors, slopes and lifts.
    moveY(w, grounded ? 3.0f : vel.y * dt);
    if (grounded) setState(MState::Ground);
}
