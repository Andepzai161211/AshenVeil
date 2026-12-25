#pragma once
// The application: window, fixed-step loop, saving, and the hand-over between title and world.
#include "ui/Ui.h"

struct LaunchOptions { bool dev = false, hidden = false, mute = false, big = false; std::string saveDir, script, test, out, log; };

class Game {
public:
    static constexpr float STEP = 1 / 120.f;
    LaunchOptions opt;
    SDL_Window* window = nullptr; SDL_Renderer* renderer = nullptr;
    Gfx gfx; Input input; Audio audio; Data data; Settings settings; SaveStore store; Profile profile;
    std::unique_ptr<World> world; std::unique_ptr<Ui> ui;
    std::string assets, saveDir; bool running = true;

    bool init(const LaunchOptions& o);
    void run();
    void shutdown();

    void newGame(int slot);
    bool loadGame(int slot);
    void save();
    void toTitle(bool keep);
    // Pieces of one frame, also driven directly by the automated tests.
    void poll();
    void simulate(int steps);
    void render(float dt, float alpha);
    void applyVideo(); void applySound();
    void handleRequests();

private:
    std::string settingsPath; Uint64 lastSave = 0; bool vsyncOk = false;
    bool fail(const std::string& what);
    std::string findAssets() const;
};
