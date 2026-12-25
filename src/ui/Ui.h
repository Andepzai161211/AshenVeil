#pragma once
// All interface screens. Each screen draws and handles input in one pass per rendered frame.
#include "game/World.h"

enum class Screen { None, Title, SlotsNew, SlotsLoad, Confirm, Settings, Bindings, Credits, Pause, Dialogue, Shop, Hearth, Travel, Lore, Card, Ending };

class Ui {
public:
    Ui(Gfx& g, Input& i, Audio& a, const Data& d, Settings& s, SaveStore& st) : g(g), in(i), audio(a), data(d), cfg(s), store(st) {}
    // Things only the application can do; read and cleared by Game each frame.
    struct Request { bool newGame = false, load = false, quit = false, toTitle = false, save = false, video = false, volume = false; int slot = -1; } req;

    void attach(World* w) { world = w; banners.clear(); toasts.clear(); bossName.clear(); }
    void open(Screen s);
    void openPause(int page) { tab = page; open(Screen::Pause); }
    void reset(Screen s) { stack.clear(); if (s != Screen::None) open(s); }
    Screen top() const { return stack.empty() ? Screen::None : stack.back(); }
    bool blocksWorld() const { return !stack.empty(); }
    void frame(float dt);                                        // draws HUD and screens over the finished world image
    int slot = 0;                                                // slot in use
    float fps = 0; float saveIcon = 0;

private:
    Gfx& g; Input& in; Audio& audio; const Data& data; Settings& cfg; SaveStore& store; World* world = nullptr;
    std::vector<Screen> stack; float time = 0, screenT = 0; int sel = 0, sel2 = 0, tab = 0; std::vector<int> selStack; bool usingMouse = false;

    // Widgets.cpp
    void icon(int cell, Vec2 at, float size, Color c = {});
    void panel(Rect r, float a = 0.9f);
    void heading(const std::string& s, float y);
    void hint(const std::string& s);
    bool hover(Rect r) const { return usingMouse && r.contains(in.mouse); }
    bool confirm() const; bool back() const;
    void click(const char* id) { audio.play(id, 0.5f); }
    int list(const std::vector<std::string>& items, float x, float y, float step, float size, Align al = Align::Center, const std::vector<bool>* off = nullptr);   // returns activated index
    void move(int& v, int n, Act a, Act b, bool wrap = true);
    void close(); void backdrop(float dim);
    void weaponIcon(const std::string& id, Vec2 at, float w, Color c = {});
    static std::string timeText(double s);

    // Hud.cpp
    struct Banner { std::string a, b; float t = 0; bool area = false; }; struct Toast { std::string s; int icon; float t = 0; };
    std::vector<Banner> banners; std::vector<Toast> toasts; std::string bossName, bossTitle; float bossTitleT = 0, bossShown = 0, hpShown = 5, emberShown = 0; int cashShown = -1; float cashT = 0; int lastHp = 0; float hpFlash = 0;
    void hud(float dt); void takeEvents(); void bossBar(float dt); void drawToasts(float dt);

    // Pause.cpp
    void pause(); void inventory(Rect r); void equipment(Rect r); void abilities(Rect r); void questLog(Rect r); std::string equipNote; float noteT = 0;
    // MapScreen.cpp
    void map(Rect r, bool travel); Vec2 mapPan; float mapZoom = 1; bool mapReady = false; std::string travelTo;
    // Dialogue.cpp
    std::string talkId; const Json* talk = nullptr; int line = 0; float typed = 0; std::string shopId, loreBody, cardSpec; std::vector<std::string> cardQueue; int forgeSel = 0;
    void dialogue(float dt); void startTalk(const std::string& npc); void finishTalk(); void shop(); void hearth(); void lore(); void card();
    // Title.cpp
    void title(); void slots(bool fresh); void confirmErase(); void settings(); void bindings(); void credits(float dt); void ending(float dt); std::string endingKind; float endT = 0, creditY = 0; std::vector<SlotInfo> infos; int eraseSlot = -1; bool eraseForNew = false; void refreshSlots();
    void creditLines(float y);
};
