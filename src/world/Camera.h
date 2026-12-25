#pragma once
#include "core/Math.h"

// Follows with a dead zone, look-ahead and clamped bounds. Shake lives in a separate offset so it can never drift the camera.
class Camera {
public:
    Vec2 pos, prev;                          // centre of the view
    float zoom = 1;
    void setBounds(Rect r) { bounds = r; }
    void snap(Vec2 target);
    // `focus` (0..1) blends towards framing both the player and `other` (bosses, arenas).
    void step(float dt, Vec2 target, Vec2 vel, int facing, float lookY, bool grounded, Vec2 other, float focus);
    void shake(float amount) { trauma = std::min(1.f, trauma + amount); }
    void kick(Vec2 dir) { punch += dir; }
    Vec2 topLeft(float alpha, float shakeScale) const;
    Rect view() const;
private:
    Rect bounds; float trauma = 0, time = 0, ahead = 0, lookT = 0, look = 0; Vec2 punch;
    float baseY = 0;
    Vec2 clampTo(Vec2 p, float z) const;
};
