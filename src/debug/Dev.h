#pragma once
// Developer console, overlay and automated checks. Nothing here is reachable unless the game is started with
// --dev, --script or --test.
#include "core/Json.h"
#include <SDL3/SDL.h>
#include <string>

class Game;
namespace dev {
    bool event(Game& g, const SDL_Event& e);                     // true when the overlay consumed the event
    void draw(Game& g, float dt);
    std::string exec(Game& g, const std::string& command);       // runs one console command, returns the reply
    int runScript(Game& g, const std::string& file);             // scripted input and screenshots
    int runTests(Game& g, const std::string& which);             // "all" or a comma-separated list
    void report(const char* fmt, ...);                           // goes to the log file and stdout
    void openLog(const std::string& path);
    bool act(const std::string& name, int& out);
}
