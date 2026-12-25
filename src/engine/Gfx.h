#pragma once
// Batched 2D renderer on SDL_Renderer: world/screen views, soft primitives, light map, cached text.
#include "core/Math.h"
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

enum class Blend { Alpha, Add };
enum class Font { Body, Bold, Italic, Title };
enum class Align { Left, Center, Right };

struct TexDeleter { void operator()(SDL_Texture* t) const { if (t) SDL_DestroyTexture(t); } };
using TexPtr = std::unique_ptr<SDL_Texture, TexDeleter>;
struct Tex { SDL_Texture* t = nullptr; float w = 0, h = 0; explicit operator bool() const { return t != nullptr; } };

// Cells of assets/effects/effects.png.
namespace Fx { enum { Glow = 0, Disc, Ring, Smoke1, Smoke2, Smoke3, Streak, Star, Slash, SlashWide, Flame, Shard, Leaf, Gear, Moon, Bolt, Bone, Anvil, Rock, Feather, Burst, Bar, White, Snow, Bubble, Blossom, Hand, Trail }; }

class Gfx {
public:
    static constexpr float VW = 1280, VH = 720;

    bool init(SDL_Window* win, SDL_Renderer* ren, const std::string& assetRoot);
    void shutdown();
    // Loads once and caches; a missing file logs an error and yields an empty texture.
    Tex texture(const std::string& relPath);

    void beginFrame(float renderScale);
    void setWorldView(Vec2 topLeft, float zoom = 1);
    void setScreenView();
    void setUiView(float uiScale) { setWorldView({}, uiScale); }   // HUD space: (VW / scale) x (VH / scale) units
    Vec2 viewOrigin() const { return cam; }
    bool visible(const Rect& r) const { return r.x < cam.x + VW / zoom && r.right() > cam.x && r.y < cam.y + VH / zoom && r.bottom() > cam.y; }

    void sprite(const Tex& t, Rect src, Vec2 pos, Vec2 size, float rot = 0, Vec2 pivot = {0.5f, 0.5f}, Color c = {}, bool flip = false, Blend b = Blend::Alpha);
    void fx(int cell, Vec2 pos, Vec2 size, float rot, Color c, Blend b = Blend::Alpha);
    void glow(Vec2 pos, float radius, Color c) { fx(Fx::Glow, pos, {radius * 2, radius * 2}, 0, c, Blend::Add); }
    void rect(Rect r, Color c, Blend b = Blend::Alpha);
    void quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color ca, Color cb, Color cc, Color cd, Blend bl = Blend::Alpha);
    void frame(Rect r, float w, Color c);
    void line(Vec2 a, Vec2 b, float w, Color c, Blend bl = Blend::Alpha);
    void ribbon(const Vec2* p, int n, float w0, float w1, Color c0, Color c1, Blend bl = Blend::Alpha);
    void ring(Vec2 c, float r, float w, Color col, Blend bl = Blend::Alpha);

    void light(Vec2 worldPos, float radius, Color c) { lights.push_back({worldPos, radius, c}); }
    void applyLights(Color ambient);

    // Returns the advance width. Text is rasterised at output resolution and cached.
    float text(const std::string& s, Vec2 pos, float size, Color c, Align a = Align::Left, Font f = Font::Body, bool shadow = true);
    float textWidth(const std::string& s, float size, Font f = Font::Body);
    float paragraph(const std::string& s, Rect box, float size, Color c, Font f = Font::Body, int maxChars = -1);
    std::vector<std::string> wrap(const std::string& s, float width, float size, Font f = Font::Body);

    void present(Color flash, float desaturate);
    bool screenshot(const std::string& path);
    int drawCalls = 0;

private:
    struct Light { Vec2 p; float r; Color c; };
    struct TextEntry { TexPtr t; float w, h; Uint64 used; };
    SDL_Window* window = nullptr;
    SDL_Renderer* ren = nullptr;
    std::string root;
    std::unordered_map<std::string, std::pair<TexPtr, Tex>> cache;
    std::unordered_map<std::string, TextEntry> texts;
    std::unordered_map<int, TTF_Font*> fonts;
    std::vector<Light> lights;
    TexPtr scene, lightMap;
    int sceneW = 0, sceneH = 0;
    float scale = 1, zoom = 1;
    Vec2 cam;
    Tex effects;
    // Current batch.
    SDL_Texture* bt = nullptr; Blend bb = Blend::Alpha;
    std::vector<SDL_Vertex> verts; std::vector<int> idx;

    void flush();
    void push(SDL_Texture* t, Blend b, const Vec2 p[4], const Vec2 uv[4], const Color c[4]);
    Vec2 toPx(Vec2 p) const { return {(p.x - cam.x) * zoom * scale, (p.y - cam.y) * zoom * scale}; }
    TTF_Font* font(Font f, int px);
    TextEntry* textEntry(const std::string& s, float size, Font f);
};
