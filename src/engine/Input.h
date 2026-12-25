#pragma once
#include "core/Json.h"
#include "core/Math.h"
#include <SDL3/SDL.h>
#include <array>
#include <string>

enum class Act { Left, Right, Up, Down, Jump, Sprint, Light, Heavy, Dash, Interact, Rite, Heal, Grapple, NextRite, Map, Pause, Weapon1, Weapon2, Weapon3, Weapon4, Confirm, Back, TabL, TabR, Count };
constexpr int ACT_COUNT = (int)Act::Count;

// Actions are bound to one key or mouse button and one pad button/trigger each.
class Input {
public:
    void init();
    void shutdown();
    void newFrame();                          // clears per-frame edges used by menus
    void handle(const SDL_Event& e);
    void endStep();                           // consumes gameplay edges after a simulation step

    bool held(Act a) const { return state[(int)a].key || state[(int)a].pad || injected[(int)a]; }
    bool pressed(Act a) const { return state[(int)a].edge; }        // survives until a simulation step sees it
    bool menuPressed(Act a) const { return state[(int)a].frameEdge; }
    bool repeat(Act a);                       // auto-repeating navigation
    float axisX() const;
    float axisY() const;

    // Rebinding: capture the next key/button for an action.
    void beginCapture(Act a, bool isPad) { capture = (int)a; capturePad = isPad; }
    bool capturing() const { return capture >= 0; }
    std::string label(Act a, bool isPad) const;
    std::string prompt(Act a) const { return label(a, usingPad); }
    static const char* name(Act a);
    void resetBindings();
    Json save() const;
    void load(const Json& j);

    void inject(Act a, bool down);            // scripted input for automated tests
    void clear();
    void rumble(float strength, int ms);
    bool usingPad = false, rumbleOn = true;
    Vec2 mouse, mouseDelta; float wheel = 0; bool mouseMoved = false, mouseClicked = false, mouseDown = false;
    // Window pixels -> virtual 1280x720 coordinates; set by the application whenever the output size changes.
    Vec2 mouseOffset; float mouseScale = 1;

private:
    struct State { bool key = false, pad = false, edge = false, frameEdge = false; Uint64 since = 0, last = 0; };
    std::array<State, ACT_COUNT> state{};
    std::array<bool, ACT_COUNT> injected{};
    std::array<int, ACT_COUNT> keys{}, pads{};    // keys: scancode, or -button for the mouse; pads: button, or 100+axis
    SDL_Gamepad* pad = nullptr;
    float lx = 0, ly = 0; std::array<bool, 2> trig{};
    int capture = -1; bool capturePad = false;
    void change(int code, bool isPad, bool down);
};
