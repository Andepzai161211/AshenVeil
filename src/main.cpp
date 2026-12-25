#include "debug/Dev.h"
#include "game/Game.h"
#include <SDL3/SDL_main.h>

int main(int argc, char** argv) {
    LaunchOptions o;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i]; auto next = [&] { return i + 1 < argc ? std::string(argv[++i]) : std::string(); };
        if (a == "--save-dir") o.saveDir = next(); else if (a == "--mute") o.mute = true;
#ifdef ASHEN_DEV
        else if (a == "--dev") o.dev = true; else if (a == "--script") { o.script = next(); o.hidden = o.mute = true; } else if (a == "--test") { o.test = next(); o.hidden = o.mute = true; } else if (a == "--big") o.big = true; else if (a == "--sound") o.mute = false; else if (a == "--out") o.out = next(); else if (a == "--log") o.log = next();
#endif
    }
    if (!o.log.empty()) dev::openLog(o.log);
    int code = 0; Game g;
    if (!g.init(o)) code = 1;
    else if (!o.script.empty()) code = dev::runScript(g, o.script);
    else if (!o.test.empty()) code = dev::runTests(g, o.test);
    else g.run();
    if (g.ui || code == 0) g.shutdown();
    return code;
}
