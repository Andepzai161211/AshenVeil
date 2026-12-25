#include "engine/Input.h"

static const char* NAMES[ACT_COUNT] = {"Move Left", "Move Right", "Look Up", "Look Down", "Jump", "Sprint", "Light Attack", "Heavy Attack", "Dash", "Interact", "Rite", "Kindle (Heal)", "Grapple", "Next Rite", "Map", "Pause", "Weapon 1", "Weapon 2", "Weapon 3", "Weapon 4", "Confirm", "Back", "Previous Tab", "Next Tab"};
const char* Input::name(Act a) { return NAMES[(int)a]; }

void Input::resetBindings() {
    keys = {SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_SPACE, SDL_SCANCODE_LSHIFT, -SDL_BUTTON_LEFT, -SDL_BUTTON_RIGHT, SDL_SCANCODE_Q, SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_F,
            SDL_SCANCODE_C, SDL_SCANCODE_X, SDL_SCANCODE_TAB, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_RETURN, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_Q, SDL_SCANCODE_E};
    pads = {SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_SOUTH, 100 + SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH, 100 + SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,
            SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_STICK, SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_START, -1, -1, -1, -1,
            SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER};
}
void Input::init() { resetBindings(); }
void Input::shutdown() { if (pad) SDL_CloseGamepad(pad); pad = nullptr; }
void Input::newFrame() { for (auto& s : state) s.frameEdge = false; mouseMoved = mouseClicked = false; mouseDelta = {}; wheel = 0; }
void Input::endStep() { for (auto& s : state) s.edge = false; }
void Input::clear() { for (auto& s : state) s = {}; injected.fill(false); }

void Input::change(int code, bool isPad, bool down) {
    if (!isPad) {                                         // arrow keys always work as directions unless rebound
        static const int arrows[4] = {SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN};
        for (int i = 0; i < 4; i++) if (code == arrows[i] && std::find(keys.begin(), keys.end(), code) == keys.end()) code = keys[i];
    }
    auto& map = isPad ? pads : keys;
    for (int i = 0; i < ACT_COUNT; i++) {
        if (map[i] != code) continue;
        State& s = state[i]; bool was = s.key || s.pad;
        (isPad ? s.pad : s.key) = down;
        if (down && !was) { s.edge = s.frameEdge = true; s.since = s.last = SDL_GetTicks(); }
    }
}
void Input::handle(const SDL_Event& e) {
    auto grab = [&](int code, bool isPad) {
        if (capture < 0 || isPad != capturePad) return false;
        auto& map = isPad ? pads : keys;
        // Swap with whichever gameplay action already owned this input, so nothing is left unbound.
        if (capture < (int)Act::Confirm) for (int i = 0; i < (int)Act::Confirm; i++) if (i != capture && map[i] == code) map[i] = map[capture];
        map[capture] = code; capture = -1; clear(); return true;
    };
    switch (e.type) {
        case SDL_EVENT_KEY_DOWN:
            if (e.key.repeat) break;
            usingPad = false;
            if (capture >= 0) { if (e.key.scancode == SDL_SCANCODE_ESCAPE) capture = -1; else grab(e.key.scancode, false); break; }
            change(e.key.scancode, false, true); break;
        case SDL_EVENT_KEY_UP: change(e.key.scancode, false, false); break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN: usingPad = false; if (capture >= 0 && grab(-(int)e.button.button, false)) break; if (e.button.button == SDL_BUTTON_LEFT) mouseClicked = mouseDown = true; change(-(int)e.button.button, false, true); break;
        case SDL_EVENT_MOUSE_BUTTON_UP: if (e.button.button == SDL_BUTTON_LEFT) mouseDown = false; change(-(int)e.button.button, false, false); break;
        case SDL_EVENT_MOUSE_MOTION: { Vec2 p = (Vec2{e.motion.x, e.motion.y} - mouseOffset) * mouseScale; mouseDelta += p - mouse; mouse = p; mouseMoved = true; break; }
        case SDL_EVENT_MOUSE_WHEEL: wheel += e.wheel.y; break;
        case SDL_EVENT_GAMEPAD_ADDED: if (!pad) pad = SDL_OpenGamepad(e.gdevice.which); break;
        case SDL_EVENT_GAMEPAD_REMOVED: if (pad && SDL_GetGamepadID(pad) == e.gdevice.which) { SDL_CloseGamepad(pad); pad = nullptr; lx = ly = 0; clear(); } break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN: usingPad = true; if (capture >= 0 && grab(e.gbutton.button, true)) break; change(e.gbutton.button, true, true); break;
        case SDL_EVENT_GAMEPAD_BUTTON_UP: change(e.gbutton.button, true, false); break;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
            float v = e.gaxis.value / 32767.0f;
            auto stick = [&](float& ax, Act neg, Act pos) {
                float old = ax; ax = std::fabs(v) < 0.22f ? 0 : v;
                if (ax != 0) usingPad = true;
                auto edge = [&](Act a) { State& s = state[(int)a]; s.frameEdge = true; s.since = s.last = SDL_GetTicks(); };
                if (ax < -0.55f && old >= -0.55f) edge(neg);
                if (ax > 0.55f && old <= 0.55f) edge(pos);
            };
            if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX) stick(lx, Act::Left, Act::Right);
            else if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY) stick(ly, Act::Up, Act::Down);
            else if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) {
                int k = e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER; bool d = v > (trig[k] ? 0.25f : 0.4f);
                if (d != trig[k]) { trig[k] = d; usingPad = true; if (!(d && capture >= 0 && grab(100 + e.gaxis.axis, true))) change(100 + e.gaxis.axis, true, d); }
            }
            break;
        }
        case SDL_EVENT_WINDOW_FOCUS_LOST: clear(); break;
        default: break;
    }
}
float Input::axisX() const { float k = (held(Act::Right) ? 1.f : 0.f) - (held(Act::Left) ? 1.f : 0.f); return k != 0 ? k : lx; }
float Input::axisY() const { float k = (held(Act::Down) ? 1.f : 0.f) - (held(Act::Up) ? 1.f : 0.f); return k != 0 ? k : ly; }
bool Input::repeat(Act a) {
    State& s = state[(int)a];
    if (s.frameEdge) return true;
    bool stick = (a == Act::Left && lx < -0.55f) || (a == Act::Right && lx > 0.55f) || (a == Act::Up && ly < -0.55f) || (a == Act::Down && ly > 0.55f);
    if (!held(a) && !stick) return false;
    Uint64 now = SDL_GetTicks();
    if (now - s.since > 380 && now - s.last > 85) { s.last = now; return true; }
    return false;
}
std::string Input::label(Act a, bool isPad) const {
    int c = (isPad ? pads : keys)[(int)a];
    if (isPad) {
        if (c < 0) return "-";
        if (c == 100 + SDL_GAMEPAD_AXIS_LEFT_TRIGGER) return "LT";
        if (c == 100 + SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) return "RT";
        static const char* n[] = {"A", "B", "X", "Y", "Back", "Guide", "Start", "L3", "R3", "LB", "RB", "Up", "Down", "Left", "Right"};
        return c < 15 ? n[c] : "Pad " + std::to_string(c);
    }
    if (c < 0) return c == -SDL_BUTTON_LEFT ? "Left Mouse" : c == -SDL_BUTTON_RIGHT ? "Right Mouse" : c == -SDL_BUTTON_MIDDLE ? "Middle Mouse" : "Mouse " + std::to_string(-c);
    if (c == SDL_SCANCODE_RETURN) return "Enter"; if (c == SDL_SCANCODE_ESCAPE) return "Esc";
    const char* n = SDL_GetScancodeName((SDL_Scancode)c);
    return n && *n ? n : "-";
}
Json Input::save() const { Json k = Json::array(), p = Json::array(), j = Json::object(); for (int v : keys) k.push(v); for (int v : pads) p.push(v); j.set("keys", k); j.set("pads", p); return j; }
void Input::load(const Json& j) { if (j["keys"].size() == ACT_COUNT) for (int i = 0; i < ACT_COUNT; i++) keys[i] = j["keys"][i].integer(); if (j["pads"].size() == ACT_COUNT) for (int i = 0; i < ACT_COUNT; i++) pads[i] = j["pads"][i].integer(); }
void Input::inject(Act a, bool down) {
    if (down && !injected[(int)a]) { state[(int)a].edge = state[(int)a].frameEdge = true; state[(int)a].since = state[(int)a].last = SDL_GetTicks(); }
    injected[(int)a] = down;
}
void Input::rumble(float s, int ms) { if (pad && usingPad && rumbleOn) SDL_RumbleGamepad(pad, (Uint16)(clamp01(s) * 65535), (Uint16)(clamp01(s * 0.7f) * 65535), (Uint32)ms); }
