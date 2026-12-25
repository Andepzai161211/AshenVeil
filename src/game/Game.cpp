#include "game/Game.h"
#include "debug/Dev.h"
#include <SDL3_image/SDL_image.h>

bool Game::fail(const std::string& what) {
    SDL_Log("fatal: %s", what.c_str());
    if (!opt.hidden) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Ashen Veil", what.c_str(), window);
    return false;
}
std::string Game::findAssets() const {
    const char* b = SDL_GetBasePath(); std::string base = b ? b : "";
    for (const char* rel : {"assets/", "../assets/", "../../assets/"}) if (SDL_GetPathInfo((base + rel + "data/movement.json").c_str(), nullptr)) return base + rel;
    return "";
}
bool Game::init(const LaunchOptions& o) {
    opt = o; SDL_SetAppMetadata("Ashen Veil", "1.0.0", "ashenveil");
    if (opt.mute) SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) return fail(std::string("SDL could not start: ") + SDL_GetError());
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) SDL_Log("audio unavailable: %s", SDL_GetError());
    assets = findAssets(); if (assets.empty()) return fail("The assets folder is missing. It must sit next to the game's executable.");
    if (!opt.saveDir.empty()) saveDir = opt.saveDir; else { char* p = SDL_GetPrefPath(nullptr, "AshenVeil"); saveDir = p ? p : ""; SDL_free(p); }
    if (!saveDir.empty() && saveDir.back() != '/' && saveDir.back() != '\\') saveDir += '/';
    SDL_CreateDirectory(saveDir.c_str()); settingsPath = saveDir + "settings.json"; settings.load(settingsPath); store.init(saveDir);
    std::string err; if (!data.load(assets, err)) return fail("Game data could not be read:\n" + err);
    SDL_WindowFlags fl = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY; if (opt.hidden) fl |= SDL_WINDOW_HIDDEN; else if (settings.fullscreen) fl |= SDL_WINDOW_FULLSCREEN;
    int w = opt.big ? 1920 : opt.hidden ? 1280 : settings.width, h = opt.big ? 1080 : opt.hidden ? 720 : settings.height;
    if (!opt.hidden && !settings.fullscreen) { SDL_Rect u; if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &u)) { w = std::min(w, u.w); h = std::min(h, u.h - 32); } }
    window = SDL_CreateWindow("Ashen Veil", w, h, fl); if (!window) return fail(std::string("No window could be opened: ") + SDL_GetError());
    renderer = SDL_CreateRenderer(window, nullptr); if (!renderer) return fail(std::string("No renderer is available: ") + SDL_GetError());
    SDL_SetWindowMinimumSize(window, 640, 360);
    if (SDL_Surface* ic = IMG_Load((assets + "ui/window.png").c_str())) { SDL_SetWindowIcon(window, ic); SDL_DestroySurface(ic); }
    if (!gfx.init(window, renderer, assets)) return fail("Graphics files are missing or damaged.");
    input.init(); if (!settings.bindings.isNull()) input.load(settings.bindings);
    audio.init(assets, opt.mute); applySound(); applyVideo();
    ui = std::make_unique<Ui>(gfx, input, audio, data, settings, store); SDL_Log("%s, %s, %d rooms, %d sounds", SDL_GetPlatform(), SDL_GetRendererName(renderer), (int)data.rooms.size(), audio.loaded());
    return true;
}
void Game::shutdown() {
    settings.bindings = input.save(); if (!settingsPath.empty()) settings.save(settingsPath);
    world.reset(); ui.reset(); audio.shutdown(); input.shutdown(); gfx.shutdown();
    if (renderer) SDL_DestroyRenderer(renderer); if (window) SDL_DestroyWindow(window); renderer = nullptr; window = nullptr; SDL_Quit();
}
void Game::applySound() { audio.master = settings.master; audio.musicVol = settings.music; audio.sfxVol = settings.sfx; input.rumbleOn = settings.rumble; }
void Game::applyVideo() {
    if (opt.hidden) { SDL_SetRenderVSync(renderer, 0); return; }
    SDL_SetWindowFullscreen(window, settings.fullscreen != 0); if (!settings.fullscreen) { SDL_SyncWindow(window); SDL_Rect u; int w = settings.width, h = settings.height; if (SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(window), &u)) { w = std::min(w, u.w); h = std::min(h, u.h - 32); } SDL_SetWindowSize(window, w, h); }
    vsyncOk = SDL_SetRenderVSync(renderer, settings.vsync ? 1 : 0) && settings.vsync;
}

// ---- Sessions -----------------------------------------------------------------------------------
void Game::newGame(int slot) {
    profile = Profile{}; profile.hearthRoom = data.startRoom; ui->slot = slot; ui->reset(Screen::None);
    world = std::make_unique<World>(gfx, input, audio, data, settings, profile); ui->attach(world.get()); world->begin(); save();
}
bool Game::loadGame(int slot) {
    Profile p; std::string err; if (!store.read(slot, data, p, err)) { SDL_Log("slot %d: %s", slot, err.c_str()); return false; }
    profile = std::move(p); ui->slot = slot; ui->reset(Screen::None);
    world = std::make_unique<World>(gfx, input, audio, data, settings, profile); ui->attach(world.get()); world->begin(); lastSave = SDL_GetTicks(); return true;
}
void Game::save() {
    if (!world || world->bossState == World::Boss::Fight) return;
    if (store.write(ui->slot, profile)) ui->saveIcon = 1.6f; else world->toast("Saving failed. Is the disk full?", 61);
    lastSave = SDL_GetTicks();
}
void Game::toTitle(bool keep) { if (world && keep) save(); ui->attach(nullptr); world.reset(); profile = Profile{}; ui->reset(Screen::Title); audio.music("menu", false); audio.ambience(""); audio.setIntensity(0); input.clear(); }
void Game::handleRequests() {
    auto r = ui->req; ui->req = {};
    if (r.video) applyVideo(); if (r.volume || r.video) { applySound(); settings.save(settingsPath); }
    if (r.quit) running = false; if (r.toTitle) { toTitle(true); return; } if (r.newGame) newGame(r.slot); if (r.load && !loadGame(r.slot)) ui->reset(Screen::Title);
}

// ---- Frame --------------------------------------------------------------------------------------
void Game::poll() {
    int ow = 1280, oh = 720; SDL_GetRenderOutputSize(renderer, &ow, &oh); float k = std::min(ow / Gfx::VW, oh / Gfx::VH), dens = SDL_GetWindowPixelDensity(window); if (dens <= 0) dens = 1;
    input.mouseOffset = {(ow - Gfx::VW * k) / 2 / dens, (oh - Gfx::VH * k) / 2 / dens}; input.mouseScale = dens / k; input.newFrame();
    for (SDL_Event e; SDL_PollEvent(&e);) {
        if (e.type == SDL_EVENT_QUIT) { if (world) save(); running = false; }
        if (e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat && (e.key.scancode == SDL_SCANCODE_F11 || (e.key.scancode == SDL_SCANCODE_RETURN && (e.key.mod & SDL_KMOD_ALT)))) { settings.fullscreen ^= 1; applyVideo(); continue; }
        if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST && world && !ui->blocksWorld() && !opt.hidden && !opt.dev) ui->openPause(5);
        if (opt.dev && dev::event(*this, e)) continue;
        input.handle(e);
    }
}
void Game::simulate(int steps) {
    if (!world) return; bool talk = ui->top() == Screen::Dialogue;
    if (ui->blocksWorld()) { input.endStep(); if (!talk) return; }
    for (int i = 0; i < steps; i++) { if (talk) input.endStep(); Uint64 t0 = SDL_GetPerformanceCounter(); world->step(STEP); world->simMs = lerp((float)world->simMs, (float)((SDL_GetPerformanceCounter() - t0) * 1000.0 / SDL_GetPerformanceFrequency()), 0.05f); if (!world->events.empty()) { bool opens = false; for (auto& e : world->events) opens |= e.type == WorldEvent::Talk || e.type == WorldEvent::Hearth || e.type == WorldEvent::Lore || e.type == WorldEvent::Ability || e.type == WorldEvent::Ending; if (opens) break; } }
}
void Game::render(float dt, float alpha) {
    gfx.beginFrame(settings.renderScale); float flash = 0; Color fc;
    if (world) { world->draw(alpha); flash = world->flashA; fc = world->flashC; }
    ui->frame(dt); if (opt.dev) dev::draw(*this, dt);
    audio.update(dt);
    gfx.present(fc.alpha(flash), 0);
}
void Game::run() {
    toTitle(false); Uint64 freq = SDL_GetPerformanceFrequency(), last = SDL_GetPerformanceCounter(); double acc = 0; float smooth = 60;
    while (running) {
        Uint64 now = SDL_GetPerformanceCounter(); double dt = std::min(0.1, (double)(now - last) / freq); last = now; if (dt > 0) smooth = lerp(smooth, (float)(1 / dt), 0.05f);
        poll();
        if (world && !ui->blocksWorld() && world->transition() <= 0.01f && !world->player.dead) { if (input.menuPressed(Act::Pause)) { ui->openPause(5); audio.play("uiselect", 0.4f); } else if (input.menuPressed(Act::Map)) ui->openPause(1); }
        acc += dt; int steps = (int)(acc / STEP); acc -= steps * (double)STEP; simulate(steps);
        ui->fps = opt.dev && world && world->dev.timing ? smooth : 0;
        render((float)dt, world && !ui->blocksWorld() ? (float)(acc / STEP) : 1);
        if (world && world->saveRequested && world->bossState != World::Boss::Fight) { world->saveRequested = false; save(); }
        if (world && SDL_GetTicks() - lastSave > 120000 && world->combatHeat <= 0 && !world->player.dead) save();
        handleRequests();
        // Without vertical sync, cap the rate so an idle menu does not spin a core.
        bool away = SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED; double target = away ? 1 / 15.0 : vsyncOk ? 0 : 1 / 240.0, used = (double)(SDL_GetPerformanceCounter() - now) / freq; if (used < target) SDL_DelayPrecise((Uint64)((target - used) * 1e9));
    }
    if (world) save();
}
