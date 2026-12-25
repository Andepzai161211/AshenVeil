#include "world/Camera.h"

static constexpr float VW = 1280, VH = 720;

Vec2 Camera::clampTo(Vec2 p, float z) const {
    float hw = VW / z / 2, hh = VH / z / 2;
    // Rooms smaller than the view are centred.
    p.x = bounds.w <= hw * 2 ? bounds.center().x : clampf(p.x, bounds.x + hw, bounds.right() - hw);
    p.y = bounds.h <= hh * 2 ? bounds.center().y : clampf(p.y, bounds.y + hh, bounds.bottom() - hh);
    return p;
}
void Camera::snap(Vec2 t) { zoom = 1; ahead = look = lookT = 0; punch = {}; baseY = t.y - 70; pos = prev = clampTo({t.x, baseY}, zoom); }

void Camera::step(float dt, Vec2 t, Vec2 vel, int facing, float lookY, bool grounded, Vec2 other, float focus) {
    prev = pos; time += dt; trauma = std::max(0.f, trauma - dt * 1.7f);
    punch *= std::exp(-14 * dt);
    float want = facing * 70.f + clampf(vel.x * 0.24f, -170, 170);
    ahead += (want - ahead) * damp(std::fabs(vel.x) > 60 ? 2.6f : 1.1f, dt);
    lookT = std::fabs(lookY) > 0.6f ? lookT + dt : 0;
    look += ((lookT > 0.45f ? lookY * 190 : 0) - look) * damp(5, dt);
    // Vertical dead zone: small hops leave the horizon still; landings and long falls recentre it.
    float ty = t.y - 70, dy = ty - baseY;
    if (grounded) baseY += dy * damp(6, dt);
    else if (dy > 40) baseY += (dy - 40) * damp(14, dt);
    else if (dy < -120) baseY += (dy + 120) * damp(9, dt);
    Vec2 goal{t.x + ahead, baseY + look + (vel.y > 700 ? (vel.y - 700) * 0.25f : 0)};
    float z = 1;
    if (focus > 0) {
        Vec2 mid = lerp(t, other, 0.4f); mid.y = lerp(goal.y, other.y, 0.35f);
        goal = lerp(goal, mid, focus);
        z = lerp(1.f, clampf(1020.f / std::max(700.f, std::fabs(t.x - other.x) + 420), 0.86f, 1.f), focus);
        // Never zoom out beyond the room itself.
        z = std::max(z, std::max(VW / std::max(1.f, bounds.w), VH / std::max(1.f, bounds.h)));
        z = std::min(z, 1.f);
    }
    zoom += (z - zoom) * damp(2.2f, dt);
    goal = clampTo(goal, zoom);
    pos.x += (goal.x - pos.x) * damp(7.5f, dt);
    pos.y += (goal.y - pos.y) * damp(9, dt);
    pos = clampTo(pos, zoom);
}
Vec2 Camera::topLeft(float alpha, float k) const {
    Vec2 c = lerp(prev, pos, alpha) - Vec2{VW / zoom / 2, VH / zoom / 2} + punch * k;
    float s = trauma * trauma * 26 * k;
    c.x += (valueNoise(time * 26, 0, 1) - 0.5f) * 2 * s; c.y += (valueNoise(time * 26, 9, 2) - 0.5f) * 2 * s;
    return c;
}
Rect Camera::view() const { return Rect::around(pos, VW / zoom / 2, VH / zoom / 2); }
