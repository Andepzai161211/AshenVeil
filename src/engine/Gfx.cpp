#include "engine/Gfx.h"
#include <SDL3_image/SDL_image.h>
#include <sstream>

bool Gfx::init(SDL_Window* w, SDL_Renderer* r, const std::string& assetRoot) {
    window = w; ren = r; root = assetRoot;
    if (!TTF_Init()) { SDL_Log("TTF_Init: %s", SDL_GetError()); return false; }
    effects = texture("effects/effects.png");
    return (bool)effects;
}
void Gfx::shutdown() {
    texts.clear(); cache.clear(); scene.reset(); lightMap.reset();
    for (auto& f : fonts) TTF_CloseFont(f.second);
    fonts.clear();
    TTF_Quit();
}
Tex Gfx::texture(const std::string& rel) {
    auto it = cache.find(rel);
    if (it != cache.end()) return it->second.second;
    Tex t;
    TexPtr p(IMG_LoadTexture(ren, (root + rel).c_str()));
    if (!p) SDL_Log("texture %s: %s", rel.c_str(), SDL_GetError());
    else { SDL_SetTextureScaleMode(p.get(), SDL_SCALEMODE_LINEAR); t.t = p.get(); SDL_GetTextureSize(t.t, &t.w, &t.h); }
    cache.emplace(rel, std::make_pair(std::move(p), t));
    return t;
}

void Gfx::beginFrame(float renderScale) {
    int ow = 1280, oh = 720;
    SDL_GetRenderOutputSize(ren, &ow, &oh);
    float fit = std::min(ow / VW, oh / VH) * renderScale;
    fit = clampf(fit, 0.75f, 2.0f);
    int sw = (int)(VW * fit + 0.5f), sh = (int)(VH * fit + 0.5f);
    if (!scene || sw != sceneW || sh != sceneH) {
        sceneW = sw; sceneH = sh; scale = fit;
        scene.reset(SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, sw, sh));
        lightMap.reset(SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 320, 180));
        SDL_SetTextureScaleMode(scene.get(), SDL_SCALEMODE_LINEAR);
        SDL_SetTextureScaleMode(lightMap.get(), SDL_SCALEMODE_LINEAR);
        SDL_SetTextureBlendMode(lightMap.get(), SDL_BLENDMODE_MOD);
        SDL_SetTextureBlendMode(scene.get(), SDL_BLENDMODE_NONE);
        texts.clear();
        for (auto& f : fonts) TTF_CloseFont(f.second);
        fonts.clear();
    }
    drawCalls = 0; lights.clear();
    SDL_SetRenderTarget(ren, scene.get());
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    setScreenView();
}
void Gfx::setWorldView(Vec2 tl, float z) { flush(); cam = tl; zoom = z; }
void Gfx::setScreenView() { flush(); cam = {}; zoom = 1; }

void Gfx::flush() {
    if (idx.empty()) return;
    SDL_SetTextureBlendMode(bt, bb == Blend::Add ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(ren, bt, verts.data(), (int)verts.size(), idx.data(), (int)idx.size());
    drawCalls++; verts.clear(); idx.clear();
}
void Gfx::push(SDL_Texture* t, Blend b, const Vec2 p[4], const Vec2 uv[4], const Color c[4]) {
    if (!t) return;
    if (t != bt || b != bb || verts.size() > 16000) { flush(); bt = t; bb = b; }
    int base = (int)verts.size();
    for (int i = 0; i < 4; i++) {
        Vec2 q = toPx(p[i]);
        verts.push_back({{q.x, q.y}, {c[i].r, c[i].g, c[i].b, clamp01(c[i].a)}, {uv[i].x, uv[i].y}});
    }
    for (int k : {0, 1, 2, 0, 2, 3}) idx.push_back(base + k);
}

void Gfx::sprite(const Tex& t, Rect s, Vec2 pos, Vec2 size, float rot, Vec2 pv, Color c, bool flip, Blend b) {
    if (!t.t || c.a <= 0.003f) return;
    float x0 = -pv.x * size.x, y0 = -pv.y * size.y, x1 = x0 + size.x, y1 = y0 + size.y;
    if (flip) { x0 = pv.x * size.x; x1 = x0 - size.x; }
    float cs = std::cos(rot), sn = std::sin(rot);
    auto R = [&](float x, float y) { return Vec2{pos.x + x * cs - y * sn, pos.y + x * sn + y * cs}; };
    Vec2 p[4] = {R(x0, y0), R(x1, y0), R(x1, y1), R(x0, y1)};
    float u0 = s.x / t.w, v0 = s.y / t.h, u1 = s.right() / t.w, v1 = s.bottom() / t.h;
    Vec2 uv[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
    Color col[4] = {c, c, c, c};
    push(t.t, b, p, uv, col);
}
void Gfx::fx(int cell, Vec2 pos, Vec2 size, float rot, Color c, Blend b) {
    sprite(effects, {(cell % 8) * 128.f + 0.5f, (cell / 8) * 128.f + 0.5f, 127, 127}, pos, size, rot, {0.5f, 0.5f}, c, false, b);
}
static const Vec2 WHITE_UV{(6 * 128 + 64) / 1024.f, (2 * 128 + 64) / 512.f};
void Gfx::rect(Rect r, Color c, Blend b) {
    Vec2 p[4] = {{r.x, r.y}, {r.right(), r.y}, {r.right(), r.bottom()}, {r.x, r.bottom()}}, uv[4] = {WHITE_UV, WHITE_UV, WHITE_UV, WHITE_UV};
    Color k[4] = {c, c, c, c}; push(effects.t, b, p, uv, k);
}
void Gfx::quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color ca, Color cb, Color cc, Color cd, Blend bl) {
    Vec2 p[4] = {a, b, c, d}, uv[4] = {WHITE_UV, WHITE_UV, WHITE_UV, WHITE_UV}; Color k[4] = {ca, cb, cc, cd}; push(effects.t, bl, p, uv, k);
}
void Gfx::frame(Rect r, float w, Color c) { rect({r.x, r.y, r.w, w}, c); rect({r.x, r.bottom() - w, r.w, w}, c); rect({r.x, r.y + w, w, r.h - 2 * w}, c); rect({r.right() - w, r.y + w, w, r.h - 2 * w}, c); }
void Gfx::ribbon(const Vec2* p, int n, float w0, float w1, Color c0, Color c1, Blend bl) {
    // The bar cell fades towards its long edges, which anti-aliases every ribbon.
    const float u = (5 * 128 + 64) / 1024.f, v0 = (2 * 128 + 6) / 512.f, v1 = (2 * 128 + 122) / 512.f;
    Vec2 pl, pr; Color pc;
    for (int i = 0; i < n; i++) {
        Vec2 d = i == 0 ? p[1] - p[0] : (i == n - 1 ? p[n - 1] - p[n - 2] : p[i + 1] - p[i - 1]);
        float t = n > 1 ? (float)i / (n - 1) : 0, w = lerp(w0, w1, t) * 0.75f + 0.5f;
        Vec2 o = d.norm().perp() * w, l = p[i] + o, r = p[i] - o; Color c = lerp(c0, c1, t);
        if (i) { Vec2 q[4] = {pl, l, r, pr}, uv[4] = {{u, v0}, {u, v0}, {u, v1}, {u, v1}}; Color k[4] = {pc, c, c, pc}; push(effects.t, bl, q, uv, k); push(effects.t, bl, q, uv, k); }
        pl = l; pr = r; pc = c;
    }
}
void Gfx::line(Vec2 a, Vec2 b, float w, Color c, Blend bl) { Vec2 p[2] = {a, b}; ribbon(p, 2, w, w, c, c, bl); }
void Gfx::ring(Vec2 c, float r, float w, Color col, Blend bl) {
    Vec2 p[33]; for (int i = 0; i <= 32; i++) p[i] = c + fromAngle(i * TAU / 32, r);
    ribbon(p, 33, w, w, col, col, bl);
}

void Gfx::applyLights(Color amb) {
    flush();
    SDL_SetRenderTarget(ren, lightMap.get());
    SDL_SetRenderDrawColorFloat(ren, amb.r, amb.g, amb.b, 1);
    SDL_RenderClear(ren);
    float keep = scale; scale = 320 / VW;
    for (auto& l : lights) fx(Fx::Glow, l.p, {l.r * 2, l.r * 2}, 0, l.c, Blend::Add);
    flush();
    scale = keep; lights.clear();
    SDL_SetRenderTarget(ren, scene.get());
    SDL_RenderTexture(ren, lightMap.get(), nullptr, nullptr);
}

TTF_Font* Gfx::font(Font f, int px) {
    int key = (int)f * 1000 + px;
    auto it = fonts.find(key);
    if (it != fonts.end()) return it->second;
    static const char* files[] = {"fonts/CrimsonText-Regular.ttf", "fonts/CrimsonText-SemiBold.ttf", "fonts/CrimsonText-Italic.ttf", "fonts/Cinzel.ttf"};
    TTF_Font* t = TTF_OpenFont((root + files[(int)f]).c_str(), (float)px);
    if (!t) SDL_Log("font: %s", SDL_GetError());
    fonts[key] = t;
    return t;
}
Gfx::TextEntry* Gfx::textEntry(const std::string& s, float size, Font f) {
    if (s.empty()) return nullptr;
    int px = std::max(8, (int)(size * scale + 0.5f));
    std::string key = std::to_string((int)f * 1000 + px) + '|' + s;
    auto it = texts.find(key);
    if (it != texts.end()) { it->second.used = SDL_GetTicks(); return &it->second; }
    TTF_Font* fo = font(f, px);
    if (!fo) return nullptr;
    SDL_Surface* sf = TTF_RenderText_Blended(fo, s.c_str(), s.size(), {255, 255, 255, 255});
    if (!sf) return nullptr;
    TextEntry e; e.t.reset(SDL_CreateTextureFromSurface(ren, sf)); e.w = sf->w / scale; e.h = sf->h / scale; e.used = SDL_GetTicks();
    SDL_DestroySurface(sf);
    SDL_SetTextureScaleMode(e.t.get(), SDL_SCALEMODE_LINEAR);
    if (texts.size() > 500) {                             // evict strings unseen for a few seconds
        flush(); Uint64 now = SDL_GetTicks();
        for (auto i = texts.begin(); i != texts.end();) i = now - i->second.used > 3000 ? texts.erase(i) : std::next(i);
    }
    return &texts.emplace(key, std::move(e)).first->second;
}
float Gfx::textWidth(const std::string& s, float size, Font f) {
    TTF_Font* fo = font(f, std::max(8, (int)(size * scale + 0.5f))); int w = 0, h = 0;
    if (fo && !s.empty()) TTF_GetStringSize(fo, s.c_str(), s.size(), &w, &h);
    return w / scale;
}
float Gfx::text(const std::string& s, Vec2 pos, float size, Color c, Align a, Font f, bool shadow) {
    TextEntry* e = textEntry(s, size, f);
    if (!e) return 0;
    if (a == Align::Center) pos.x -= e->w / 2;
    if (a == Align::Right) pos.x -= e->w;
    Tex t{e->t.get(), e->w * scale, e->h * scale}; Rect src{0, 0, t.w, t.h};
    if (shadow) sprite(t, src, pos + Vec2{1.5f, 1.5f}, {e->w, e->h}, 0, {0, 0}, {0, 0, 0, c.a * 0.7f});
    sprite(t, src, pos, {e->w, e->h}, 0, {0, 0}, c);
    return e->w;
}
std::vector<std::string> Gfx::wrap(const std::string& s, float width, float size, Font f) {
    std::vector<std::string> out; std::stringstream paras(s); std::string para;
    while (std::getline(paras, para)) {
        std::stringstream ws(para); std::string w, line;
        while (ws >> w) { std::string t = line.empty() ? w : line + " " + w; if (!line.empty() && textWidth(t, size, f) > width) { out.push_back(line); line = w; } else line = t; }
        out.push_back(line);
    }
    return out;
}
float Gfx::paragraph(const std::string& s, Rect box, float size, Color c, Font f, int maxChars) {
    float y = box.y; int left = maxChars < 0 ? 1 << 30 : maxChars;
    for (auto& l : wrap(s, box.w, size, f)) {
        if (left <= 0) break;
        std::string part = l.substr(0, (size_t)left); left -= (int)l.size() + 1;
        // Never cut a multi-byte character in half.
        while (!part.empty() && ((unsigned char)part.back() & 0xC0) == 0x80 && part.size() < l.size()) part.pop_back();
        text(part, {box.x, y}, size, c, Align::Left, f); y += size * 1.28f;
    }
    return y;
}

void Gfx::present(Color flash, float desat) {
    setScreenView();
    if (flash.a > 0.003f) rect({0, 0, VW, VH}, flash);
    if (desat > 0.003f) rect({0, 0, VW, VH}, {0.02f, 0.02f, 0.04f, desat});
    flush();
    SDL_SetRenderTarget(ren, nullptr);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    int ow, oh; SDL_GetRenderOutputSize(ren, &ow, &oh);
    float k = std::min(ow / VW, oh / VH);
    SDL_FRect d{(ow - VW * k) / 2, (oh - VH * k) / 2, VW * k, VH * k};
    SDL_RenderTexture(ren, scene.get(), nullptr, &d);
    SDL_RenderPresent(ren);
}
bool Gfx::screenshot(const std::string& path) {
    flush();
    SDL_SetRenderTarget(ren, scene.get());
    SDL_Surface* s = SDL_RenderReadPixels(ren, nullptr);
    SDL_SetRenderTarget(ren, nullptr);
    if (!s) { SDL_Log("screenshot: %s", SDL_GetError()); return false; }
    bool ok = IMG_SavePNG(s, path.c_str());
    SDL_DestroySurface(s);
    return ok;
}
