// Synthesised soundtrack and effects. Every region has an ambient stem and a synchronised action
// stem which the game fades in during combat. Loops are seamless: tails wrap around the buffer.
#include "Canvas.h"
#include <cstdio>
#include <filesystem>
#include <fstream>

namespace {
constexpr int SR = 24000;
struct Mix {
    int n; bool stereo; std::vector<float> l, r;
    Mix(float sec, bool st) : n((int)(sec * SR)), stereo(st), l(n, 0), r(st ? n : 0, 0) {}
    void put(int i, float v, float pan = 0) { i %= n; if (i < 0) i += n; if (!stereo) { l[i] += v; return; } l[i] += v * (1 - std::max(0.f, pan)); r[i] += v * (1 + std::min(0.f, pan)); }
};
void write(const std::string& path, const Mix& m, float peak) {
    float mx = 1e-4f; for (float v : m.l) mx = std::max(mx, std::fabs(v)); for (float v : m.r) mx = std::max(mx, std::fabs(v));
    int ch = m.stereo ? 2 : 1; std::vector<int16_t> d((size_t)m.n * ch);
    for (int i = 0; i < m.n; i++) { auto q = [&](float v) { return (int16_t)(std::tanh(v / mx * 1.25f) / std::tanh(1.25f) * peak * 32000); }; d[(size_t)i * ch] = q(m.l[i]); if (ch == 2) d[(size_t)i * 2 + 1] = q(m.r[i]); }
    std::ofstream f(path, std::ios::binary); auto u32 = [&](uint32_t v) { f.write((char*)&v, 4); }; auto u16 = [&](uint16_t v) { f.write((char*)&v, 2); };
    uint32_t bytes = (uint32_t)(d.size() * 2);
    f.write("RIFF", 4); u32(36 + bytes); f.write("WAVEfmt ", 8); u32(16); u16(1); u16((uint16_t)ch); u32(SR); u32(SR * ch * 2); u16((uint16_t)(ch * 2)); u16(16); f.write("data", 4); u32(bytes); f.write((char*)d.data(), bytes);
}
float midi(float n) { return 440 * std::pow(2.f, (n - 69) / 12); }
float saw(float ph) { return 2 * (ph - std::floor(ph)) - 1; }
float adsr(float t, float a, float hold, float rel) { return t < a ? t / a : t < hold ? 1 : std::max(0.f, 1 - (t - hold) / rel); }

// ---- Instruments --------------------------------------------------------------------------------------
void pad(Mix& m, float t0, float dur, float note, float vol, float bright, float pan) {
    float f = midi(note), lp = 0, lp2 = 0; int s0 = (int)(t0 * SR), len = (int)((dur + 1.6f) * SR);
    for (int i = 0; i < len; i++) { float t = (float)i / SR, e = adsr(t, 0.9f, dur, 1.6f); if (e <= 0 && t > 1) break;
        float v = saw(f * t) + saw(f * 1.004f * t + 0.3f) + saw(f * 0.996f * t + 0.6f) + 0.6f * std::sin(TAU * f * 0.5f * t);
        float k = clamp01((bright + 0.04f * std::sin(t * 1.3f + note)) * 0.5f); lp += (v - lp) * k; lp2 += (lp - lp2) * k; m.put(s0 + i, lp2 * e * vol * 0.3f, pan); }
}
void bell(Mix& m, float t0, float note, float vol, float dur, float ratio, float pan) {
    float f = midi(note); int s0 = (int)(t0 * SR), len = (int)(dur * SR);
    for (int i = 0; i < len; i++) { float t = (float)i / SR, e = std::exp(-t * 4.2f / dur) * std::min(1.f, t * 400); m.put(s0 + i, std::sin(TAU * f * t + 1.7f * std::exp(-t * 5) * std::sin(TAU * f * ratio * t)) * e * vol, pan); }
}
void pluck(Mix& m, float t0, float note, float vol, float dur, float damping, float pan, Rng& r) {
    int N = std::max(2, (int)(SR / midi(note))); std::vector<float> b(N); for (auto& v : b) v = r.range(-1, 1); int s0 = (int)(t0 * SR), len = (int)(dur * SR);
    for (int i = 0; i < len; i++) { int k = i % N; float v = b[k]; b[k] = (b[k] + b[(k + 1) % N]) * 0.5f * damping; m.put(s0 + i, v * vol * std::min(1.f, (len - i) / 800.f), pan); }
}
void bowed(Mix& m, float t0, float dur, float note, float vol, float pan) {
    float f = midi(note), lp = 0, ph = 0; int s0 = (int)(t0 * SR), len = (int)((dur + 0.3f) * SR);
    for (int i = 0; i < len; i++) { float t = (float)i / SR, e = adsr(t, 0.12f, dur, 0.3f); ph += f * (1 + 0.005f * std::sin(TAU * 5.2f * t) * std::min(1.f, t * 2)) / SR; float v = saw(ph) * 0.7f + saw(ph * 2) * 0.2f; lp += (v - lp) * 0.22f; m.put(s0 + i, lp * e * vol, pan); }
}
void choir(Mix& m, float t0, float dur, float note, float vol, float pan) {
    float f = midi(note); int s0 = (int)(t0 * SR), len = (int)((dur + 1.0f) * SR); const float form[3] = {650, 1080, 2650}, amp[3] = {1, 0.5f, 0.22f};
    std::vector<float> h; for (int k = 1; k * f < 5000 && k < 26; k++) { float a = 0; for (int q = 0; q < 3; q++) { float d = (k * f - form[q]) / 180; a += amp[q] * std::exp(-d * d); } h.push_back(a + 0.12f / k); }
    for (int i = 0; i < len; i++) { float t = (float)i / SR, e = adsr(t, 0.5f, dur, 1.0f), v = 0, vib = 0.012f * std::sin(TAU * 4.6f * t + note); for (size_t k = 0; k < h.size(); k++) v += h[k] * std::sin(TAU * f * (k + 1) * t + vib * (k + 1) * 6); m.put(s0 + i, v * e * vol * 0.4f, pan); }
}
void bass(Mix& m, float t0, float dur, float note, float vol, float grit) {
    float f = midi(note); int s0 = (int)(t0 * SR), len = (int)((dur + 0.08f) * SR);
    for (int i = 0; i < len; i++) { float t = (float)i / SR, e = adsr(t, 0.008f, dur, 0.08f) * (0.45f + 0.55f * std::exp(-t * 5)); m.put(s0 + i, std::tanh((std::sin(TAU * f * t) + grit * std::sin(TAU * f * 2 * t) + grit * 0.5f * saw(f * t)) * 1.5f) * e * vol); }
}
void drum(Mix& m, float t0, float f0, float f1, float dur, float vol, float noise, float pan, Rng& r) {
    int s0 = (int)(t0 * SR), len = (int)(dur * SR); float ph = 0, lp = 0;
    for (int i = 0; i < len; i++) { float t = (float)i / SR, e = std::exp(-t * 6 / dur); ph += (f1 + (f0 - f1) * std::exp(-t * 28)) / SR; lp += (r.range(-1, 1) - lp) * 0.5f; m.put(s0 + i, (std::sin(TAU * ph) * (1 - noise) + lp * noise * 1.4f * std::exp(-t * 20)) * e * vol, pan); }
}
void hat(Mix& m, float t0, float dur, float vol, float pan, Rng& r) { int s0 = (int)(t0 * SR), len = (int)(dur * SR); float prev = 0; for (int i = 0; i < len; i++) { float n = r.range(-1, 1); m.put(s0 + i, (n - prev) * 0.5f * std::exp(-(float)i / SR * 7 / dur) * vol, pan); prev = n; } }
void reverb(Mix& m, float wet, float size) {              // circular comb + allpass, so loops stay seamless
    auto run = [&](std::vector<float>& x, int off) {
        std::vector<float> out(x.size(), 0); const int comb[4] = {1187, 1283, 1423, 1559}; int n = (int)x.size(); if (n < 4000) return;
        for (int c = 0; c < 4; c++) { int D = (int)((comb[c] + off) * size); std::vector<float> b(D, 0); float lp = 0; for (int pass = 0; pass < 2; pass++) for (int i = pass ? 0 : n - std::min(n, SR * 3); i < n; i++) { int k = i % D; float y = b[k]; lp += (y - lp) * 0.6f; b[k] = x[i] + lp * 0.84f; if (pass) out[i] += y * 0.25f; } }
        for (int D : {347, 113}) { std::vector<float> b(D, 0); for (int i = 0; i < n; i++) { int k = i % D; float y = b[k], v = out[i] + y * 0.5f; b[k] = v; out[i] = y - v * 0.5f; } }
        for (int i = 0; i < n; i++) x[i] += out[i] * wet;
    };
    run(m.l, 0); if (m.stereo) run(m.r, 23);
}

// ---- Composition ---------------------------------------------------------------------------------------
struct Song { const char* id; float root, bpm; int beats; const char* scale; const char* chords; char lead, colour; float bright, energy; bool stems; };
// scale: d dorian, m natural minor, h harmonic minor, p phrygian, l lydian, w whole-tone-ish dream
const Song SONGS[] = {
    {"outskirts", 50, 72, 4, "m", "0 5 3 4 0 5 6 4", 'k', 'b', 0.10f, 0.5f, true}, {"forest", 45, 78, 4, "d", "0 3 0 6 0 3 4 6", 'k', 'v', 0.13f, 0.6f, true},
    {"catacombs", 43, 60, 4, "p", "0 1 0 6 3 1 0 1", 'c', 'b', 0.06f, 0.5f, true}, {"crystal", 52, 84, 4, "l", "0 1 4 1 0 1 5 4", 'b', 'k', 0.16f, 0.5f, true},
    {"citadel", 48, 76, 4, "h", "0 3 4 0 5 3 4 4", 'v', 'c', 0.12f, 0.8f, true}, {"machine", 41, 100, 4, "p", "0 0 1 0 5 5 1 0", 'k', 'b', 0.14f, 1.0f, true},
    {"garden", 53, 66, 3, "m", "0 5 2 6 3 5 4 4", 'v', 'k', 0.12f, 0.5f, true}, {"frozen", 47, 62, 4, "l", "0 4 1 5 0 4 1 1", 'b', 'c', 0.09f, 0.4f, true},
    {"volcanic", 40, 92, 4, "p", "0 1 3 1 0 1 6 1", 'v', 'k', 0.16f, 1.0f, true}, {"shadow", 42, 56, 4, "h", "0 5 1 4 0 3 1 4", 'c', 'b', 0.05f, 0.5f, true},
    {"capital", 46, 80, 3, "h", "0 3 4 0 5 1 4 4", 'v', 'b', 0.13f, 0.7f, true}, {"abyss", 38, 50, 4, "p", "0 1 0 1 5 1 0 0", 'c', 'c', 0.04f, 0.6f, true},
    {"dream", 55, 70, 3, "l", "0 1 0 4 5 1 3 4", 'b', 'k', 0.15f, 0.3f, true}, {"final", 44, 74, 4, "h", "0 5 3 4 0 5 1 4", 'c', 'v', 0.11f, 0.9f, true},
    {"boss_iron", 43, 132, 4, "h", "0 0 5 4 0 3 1 4", 'v', 'c', 0.2f, 1, false}, {"boss_wild", 45, 144, 4, "d", "0 6 3 4 0 6 5 4", 'k', 'v', 0.2f, 1, false}, {"boss_choir", 41, 120, 4, "p", "0 1 5 1 3 1 0 1", 'c', 'v', 0.14f, 1, false},
    {"boss_crystal", 52, 138, 4, "m", "0 5 2 6 3 5 4 4", 'b', 'k', 0.22f, 1, false}, {"boss_machine", 40, 150, 4, "p", "0 0 1 1 5 5 1 0", 'k', 'b', 0.2f, 1.1f, false}, {"boss_waltz", 50, 168, 3, "h", "0 3 4 0 5 1 4 4", 'v', 'b', 0.18f, 1, false},
    {"boss_abyss", 38, 126, 4, "p", "0 1 0 6 5 1 3 1", 'c', 'c', 0.12f, 1.1f, false}, {"boss_dream", 53, 140, 3, "l", "0 1 5 4 3 1 5 4", 'b', 'c', 0.18f, 0.9f, false}, {"boss_final", 44, 140, 4, "h", "0 5 3 4 0 5 1 4", 'c', 'v', 0.2f, 1.2f, false},
    {"menu", 50, 64, 4, "m", "0 5 3 4 0 5 6 4", 'b', 'c', 0.08f, 0, false}, {"ending", 53, 68, 4, "l", "0 4 5 3 0 4 1 4", 'v', 'c', 0.12f, 0.1f, false}};

const int* scaleOf(char c) { static const int d[7] = {0, 2, 3, 5, 7, 9, 10}, m[7] = {0, 2, 3, 5, 7, 8, 10}, h[7] = {0, 2, 3, 5, 7, 8, 11}, p[7] = {0, 1, 3, 5, 7, 8, 10}, l[7] = {0, 2, 4, 6, 7, 9, 11}; return c == 'd' ? d : c == 'h' ? h : c == 'p' ? p : c == 'l' ? l : m; }

void compose(const Song& s, const std::string& dir) {
    uint32_t seed = 7; for (const char* q = s.id; *q; q++) seed = seed * 31 + *q; Rng r(seed);
    bool boss = std::string(s.id).rfind("boss", 0) == 0; float beat = 60 / s.bpm, bar = beat * s.beats; int bars = boss ? 24 : 16; if (bar * bars < 36) bars += 8;
    int ch[8]; { const char* q = s.chords; for (int i = 0; i < 8; i++) { ch[i] = *q - '0'; q += 2; } }
    const int* sc = scaleOf(s.scale[0]); auto deg = [&](int d) { int o = (int)std::floor(d / 7.f); return s.root + sc[((d % 7) + 7) % 7] + 12.f * o; };
    Mix a(bar * bars, true), act(bar * bars, false); Mix& rhythm = s.stems ? act : a;
    auto lead = [&](char k, float t, float d, float n, float v, float pan) { if (k == 'b') bell(a, t, n + 12, v * 0.6f, 2.4f, 3.5f, pan); else if (k == 'k') pluck(a, t, n, v * 0.8f, 1.8f, 0.996f, pan, r); else if (k == 'v') bowed(a, t, d * 0.95f, n, v * 0.75f, pan); else choir(a, t, d, n, v * 0.7f, pan); };
    // A two-bar motif is stated, answered and varied; that repetition is what makes a tune memorable.
    struct N { float at, len; int step; }; std::vector<N> motif; float pos = 0; int step = r.irange(0, 2) * 2;
    while (pos < s.beats * 2 - 0.01f) { float l = r.chance(boss ? 0.6f : 0.25f) ? 0.5f : r.chance(0.6f) ? 1.f : 2.f; l = std::min(l, s.beats * 2 - pos); if (!r.chance(0.14f)) motif.push_back({pos, l, step}); step = std::clamp(step + r.irange(-2, 2), -2, 8); pos += l; }
    for (int b = 0; b < bars; b++) {
        float t = b * bar; int c = ch[b % 8]; bool melody = boss ? b >= 4 : b % 8 >= 2;
        for (int k = 0; k < 3; k++) pad(a, t, bar, deg(c + k * 2) + (k == 0 ? 0 : 0), boss ? 0.32f : 0.5f, s.bright, (k - 1) * 0.5f);
        if (s.colour == 'c') choir(a, t, bar, deg(c + 4) + 12, 0.16f, b % 2 ? 0.4f : -0.4f);
        if (s.colour == 'b' && b % 2 == 0) bell(a, t + beat * r.irange(0, s.beats - 1), deg(c + 2 * r.irange(0, 3)) + 24, 0.14f, 3.5f, 2.76f, r.range(-0.7f, 0.7f));
        if (s.colour == 'k') for (int q = 0; q < s.beats * 2; q++) if (r.chance(0.7f)) pluck(a, t + q * beat / 2, deg(c + (q % 4) * 2) + 12, 0.13f, 1.0f, 0.992f, q % 2 ? 0.5f : -0.5f, r);
        if (s.colour == 'v') bowed(a, t, bar, deg(c) - 12, 0.2f, -0.2f);
        if (melody && b % 2 == 0) { int vary = (b / 2) % 4; for (auto& n : motif) { int st = n.step + (vary == 1 ? 1 : vary == 3 ? -1 : 0); int cc = n.at >= s.beats ? ch[(b + 1) % 8] : c; float strong = std::fmod(n.at, 2.f) < 0.01f ? 1.f : 0.8f; int target = (int)strong == 1 ? cc + (st / 2) * 2 : cc + st; lead(s.lead, t + n.at * beat, n.len * beat, deg(target) + 12, 0.42f * strong, 0.15f); if (boss && b >= 12) lead(s.colour == 'b' ? 'v' : s.colour, t + n.at * beat, n.len * beat, deg(target + 2) + 12, 0.2f, -0.3f); } }
        if (s.energy <= 0.05f) continue;
        float e = s.energy; int root = c;
        for (int q = 0; q < s.beats * 2; q++) { float at = t + q * beat / 2; bool on = s.beats == 3 ? q % 6 == 0 || q % 2 == 0 : (q % 8 == 0 || q % 8 == 3 || q % 8 == 6 || boss); if (on) bass(rhythm, at, beat * 0.42f, deg(root + (q % 8 == 6 ? 4 : 0)) - 12, 0.5f * e, boss ? 0.5f : 0.25f); }
        for (int q = 0; q < s.beats * 4; q++) { float at = t + q * beat / 4; int w = q % (s.beats * 4); bool big = w == 0 || (s.beats == 4 && (w == 6 || w == 10)) || (s.beats == 3 && w == 8 && b % 2);
            if (big) drum(rhythm, at, 150, 46, 0.42f, 0.95f * e, 0.1f, 0, r); if (s.beats == 4 ? (w == 4 || w == 12) : (w == 4 || w == 8)) drum(rhythm, at, 240, 120, 0.24f, 0.5f * e, 0.65f, 0.1f, r);
            if (b % 4 == 3 && w >= s.beats * 4 - 4) drum(rhythm, at, 200.f - (w % 4) * 25, 80, 0.3f, 0.6f * e, 0.2f, (w % 4) * 0.2f - 0.3f, r); if (q % 2 == 0 || r.chance(0.35f * e)) hat(rhythm, at, q % 4 == 2 ? 0.12f : 0.05f, 0.16f * e, 0.3f, r); }
        if (std::string(s.id).find("machine") != std::string::npos) for (int q = 0; q < s.beats; q++) bell(rhythm, t + q * beat + beat * 0.5f, 84 + (q % 2) * 5.f, 0.12f, 0.3f, 1.41f, 0);
    }
    reverb(a, boss ? 0.35f : 0.75f, 1.6f); if (s.stems) reverb(act, 0.18f, 0.9f);
    write(dir + s.id + ".wav", a, 0.8f); if (s.stems) write(dir + s.id + "_action.wav", act, 0.85f);
}

// ---- Sound effects --------------------------------------------------------------------------------------
struct Fx { Mix m; Rng r; Fx(float d, uint32_t s) : m(d, false), r(s) {}
    void tone(float t0, float d, float f0, float f1, float v, float shape = 0, float decay = 5) { float ph = 0; for (int i = 0; i < d * SR; i++) { float t = (float)i / SR, k = t / d; ph += f0 * std::pow(f1 / f0, k) / SR; int s = (int)(t0 * SR) + i; if (s >= m.n) break; m.l[s] += (std::sin(TAU * ph) * (1 - shape) + saw(ph) * shape * 0.6f) * std::exp(-k * decay) * std::min(1.f, t * 500) * v; } }
    void noise(float t0, float d, float c0, float c1, float v, float decay = 5, float att = 0.003f, bool high = false) { float lp = 0, lp2 = 0; for (int i = 0; i < d * SR; i++) { float t = (float)i / SR, k = t / d, c = clamp01(TAU * lerp(c0, c1, k) / SR); float n = r.range(-1, 1); lp += (n - lp) * c; lp2 += (lp - lp2) * c; int s = (int)(t0 * SR) + i; if (s >= m.n) break; m.l[s] += (high ? n - lp2 : lp2 * 1.8f) * std::exp(-k * decay) * std::min(1.f, t / att) * v; } }
    void ring(float t0, float n, float v, float d, float ratio) { for (int i = 0; i < d * SR; i++) { float t = (float)i / SR, f = midi(n); int s = (int)(t0 * SR) + i; if (s >= m.n) break; m.l[s] += std::sin(TAU * f * t + 1.5f * std::exp(-t * 6) * std::sin(TAU * f * ratio * t)) * std::exp(-t * 5 / d) * v; } } };
using FxFn = std::function<void(Fx&)>;
struct Snd { const char* id; float len; float vol; FxFn fn; };
std::vector<Snd> sounds() { return {
    {"step1", 0.12f, 0.28f, [](Fx& f) { f.noise(0, 0.1f, 900, 300, 1, 7); f.tone(0, 0.06f, 130, 70, 0.5f); }}, {"step2", 0.12f, 0.28f, [](Fx& f) { f.noise(0, 0.1f, 1200, 350, 1, 7); f.tone(0, 0.06f, 150, 80, 0.4f); }}, {"step3", 0.12f, 0.28f, [](Fx& f) { f.noise(0, 0.09f, 760, 260, 1, 7); f.tone(0, 0.06f, 115, 65, 0.6f); }},
    {"jump", 0.25f, 0.4f, [](Fx& f) { f.noise(0, 0.22f, 700, 2600, 0.8f, 4); f.tone(0, 0.14f, 190, 360, 0.35f); }}, {"doublejump", 0.4f, 0.45f, [](Fx& f) { f.noise(0, 0.3f, 1200, 4200, 0.7f, 4); f.ring(0, 79, 0.3f, 0.35f, 2); f.ring(0.05f, 86, 0.25f, 0.3f, 2); }}, {"walljump", 0.25f, 0.42f, [](Fx& f) { f.noise(0, 0.08f, 2400, 700, 1, 6); f.noise(0.03f, 0.2f, 700, 2400, 0.6f, 4); }},
    {"land", 0.22f, 0.4f, [](Fx& f) { f.noise(0, 0.2f, 700, 160, 1, 6); f.tone(0, 0.12f, 120, 55, 0.9f); }}, {"landhard", 0.4f, 0.6f, [](Fx& f) { f.noise(0, 0.36f, 900, 120, 1, 5); f.tone(0, 0.25f, 110, 38, 1.2f); }},
    {"dash", 0.32f, 0.5f, [](Fx& f) { f.noise(0, 0.3f, 3800, 500, 1, 4, 0.01f); f.tone(0, 0.18f, 420, 110, 0.35f, 0.4f); }}, {"airdash", 0.36f, 0.5f, [](Fx& f) { f.noise(0, 0.34f, 1200, 5200, 0.9f, 3.5f, 0.01f); f.ring(0, 74, 0.2f, 0.3f, 1.5f); }}, {"charge", 0.7f, 0.4f, [](Fx& f) { f.tone(0, 0.68f, 90, 520, 0.8f, 0.4f, 0.4f); f.noise(0, 0.68f, 400, 3200, 0.3f, 0.3f, 0.3f); }}, {"chargeready", 0.5f, 0.5f, [](Fx& f) { f.ring(0, 88, 0.7f, 0.45f, 2); f.ring(0.02f, 95, 0.4f, 0.4f, 2); }}, {"launch", 0.8f, 0.7f, [](Fx& f) { f.noise(0, 0.75f, 6000, 500, 1, 3); f.tone(0, 0.5f, 700, 70, 0.8f, 0.5f); }},
    {"slam", 0.3f, 0.5f, [](Fx& f) { f.noise(0, 0.28f, 5200, 900, 1, 2, 0.05f); f.tone(0, 0.26f, 620, 120, 0.4f, 0.3f, 2); }}, {"slamland", 0.8f, 0.8f, [](Fx& f) { f.noise(0, 0.7f, 1600, 80, 1.2f, 5); f.tone(0, 0.5f, 130, 30, 1.6f); f.noise(0.05f, 0.4f, 4000, 1500, 0.3f, 6, 0.01f, true); }}, {"grapple", 0.35f, 0.5f, [](Fx& f) { f.noise(0, 0.2f, 5000, 2000, 0.6f, 4); f.ring(0.08f, 82, 0.6f, 0.25f, 3.3f); }}, {"glide", 0.5f, 0.35f, [](Fx& f) { f.noise(0, 0.48f, 500, 1800, 1, 2, 0.12f); }}, {"splash", 0.6f, 0.5f, [](Fx& f) { f.noise(0, 0.5f, 2600, 500, 1, 5); for (int i = 0; i < 6; i++) f.tone(0.05f + i * 0.06f, 0.08f, 500 + i * 130.f, 900 + i * 140.f, 0.2f); }}, {"ledge", 0.15f, 0.35f, [](Fx& f) { f.noise(0, 0.12f, 1800, 500, 1, 6); }}, {"wallgrab", 0.2f, 0.3f, [](Fx& f) { f.noise(0, 0.18f, 2600, 1200, 1, 4); }},
    {"swing1", 0.24f, 0.45f, [](Fx& f) { f.noise(0, 0.22f, 1500, 5200, 1, 5, 0.03f); }}, {"swing2", 0.24f, 0.45f, [](Fx& f) { f.noise(0, 0.22f, 4600, 1400, 1, 5, 0.03f); }}, {"swing3", 0.3f, 0.5f, [](Fx& f) { f.noise(0, 0.28f, 900, 4200, 1, 4, 0.05f); f.ring(0.04f, 90, 0.12f, 0.24f, 2.7f); }}, {"swingheavy", 0.45f, 0.6f, [](Fx& f) { f.noise(0, 0.42f, 420, 2600, 1.2f, 4, 0.08f); f.tone(0, 0.3f, 90, 190, 0.5f, 0.2f, 3); }},
    {"hit1", 0.28f, 0.6f, [](Fx& f) { f.noise(0, 0.14f, 5000, 700, 1.2f, 6); f.tone(0, 0.16f, 260, 70, 1); f.ring(0, 78, 0.18f, 0.2f, 3.1f); }}, {"hit2", 0.28f, 0.6f, [](Fx& f) { f.noise(0, 0.14f, 4200, 600, 1.2f, 6); f.tone(0, 0.18f, 220, 60, 1.1f); f.ring(0, 74, 0.18f, 0.2f, 2.6f); }}, {"hitheavy", 0.5f, 0.75f, [](Fx& f) { f.noise(0, 0.3f, 3600, 250, 1.3f, 6); f.tone(0, 0.34f, 190, 36, 1.6f); f.ring(0, 66, 0.25f, 0.4f, 2.2f); }}, {"armor", 0.45f, 0.5f, [](Fx& f) { f.ring(0, 86, 0.8f, 0.4f, 2.76f); f.ring(0, 93, 0.4f, 0.3f, 1.41f); f.noise(0, 0.05f, 8000, 4000, 0.8f, 4, 0.001f, true); }}, {"parry", 0.8f, 0.7f, [](Fx& f) { f.ring(0, 91, 0.9f, 0.75f, 2.76f); f.ring(0, 98, 0.5f, 0.6f, 3.5f); f.noise(0, 0.08f, 9000, 4000, 1, 4, 0.001f, true); }},
    {"hurt", 0.5f, 0.75f, [](Fx& f) { f.noise(0, 0.25f, 2400, 200, 1.2f, 5); f.tone(0, 0.4f, 330, 70, 1, 0.5f, 4); }}, {"death", 2.2f, 0.8f, [](Fx& f) { f.noise(0, 1.8f, 3000, 80, 0.8f, 3, 0.02f); f.tone(0, 1.6f, 300, 40, 0.8f, 0.3f, 3); for (int i = 0; i < 5; i++) f.ring(0.2f + i * 0.22f, 74.f - i * 5, 0.4f, 1.2f, 2); }}, {"heal", 1.0f, 0.5f, [](Fx& f) { for (int i = 0; i < 4; i++) f.ring(i * 0.08f, 67.f + i * 5, 0.5f, 0.8f, 2); f.noise(0, 0.8f, 500, 2600, 0.2f, 2, 0.2f); }}, {"focus", 0.8f, 0.3f, [](Fx& f) { f.tone(0, 0.78f, 180, 380, 0.6f, 0, 0.8f); f.noise(0, 0.78f, 600, 1800, 0.3f, 0.8f, 0.2f); }},
    {"coin", 0.3f, 0.32f, [](Fx& f) { f.ring(0, 93, 0.6f, 0.16f, 2); f.ring(0.05f, 98, 0.6f, 0.22f, 2); }}, {"pickup", 1.4f, 0.55f, [](Fx& f) { const int n[5] = {62, 69, 74, 78, 81}; for (int i = 0; i < 5; i++) f.ring(i * 0.09f, (float)n[i], 0.45f, 1.0f, 2); }}, {"ability", 3.4f, 0.7f, [](Fx& f) { const int n[8] = {50, 57, 62, 65, 69, 74, 77, 81}; for (int i = 0; i < 8; i++) { f.ring(i * 0.16f, (float)n[i], 0.4f, 2.2f, 2); } f.noise(0, 2.6f, 300, 3500, 0.25f, 1.4f, 0.9f); }}, {"quest", 1.6f, 0.5f, [](Fx& f) { const int n[4] = {65, 72, 77, 84}; for (int i = 0; i < 4; i++) f.ring(i * 0.13f, (float)n[i], 0.5f, 1.2f, 3); }},
    {"uimove", 0.08f, 0.22f, [](Fx& f) { f.ring(0, 84, 0.7f, 0.07f, 2); }}, {"uiselect", 0.3f, 0.35f, [](Fx& f) { f.ring(0, 76, 0.6f, 0.2f, 2); f.ring(0.05f, 83, 0.6f, 0.24f, 2); }}, {"uiback", 0.25f, 0.3f, [](Fx& f) { f.ring(0, 76, 0.6f, 0.15f, 2); f.ring(0.05f, 69, 0.6f, 0.2f, 2); }}, {"error", 0.3f, 0.35f, [](Fx& f) { f.tone(0, 0.12f, 170, 150, 1, 0.6f, 2); f.tone(0.14f, 0.14f, 140, 120, 1, 0.6f, 2); }}, {"buy", 0.6f, 0.45f, [](Fx& f) { for (int i = 0; i < 5; i++) f.ring(i * 0.05f, 88.f + (i * 5) % 9, 0.4f, 0.2f, 2); f.ring(0.25f, 81, 0.5f, 0.35f, 2); }},
    {"gate", 1.0f, 0.65f, [](Fx& f) { f.noise(0, 0.8f, 500, 200, 1, 2, 0.05f); f.tone(0, 0.7f, 70, 50, 0.8f, 0.5f, 2); f.noise(0.75f, 0.2f, 1600, 200, 1.5f, 6); f.tone(0.75f, 0.2f, 100, 40, 1.4f); }}, {"lever", 0.5f, 0.55f, [](Fx& f) { f.noise(0, 0.06f, 3000, 900, 1, 5); f.noise(0.18f, 0.1f, 2200, 400, 1.3f, 5); f.tone(0.18f, 0.16f, 160, 70, 1); f.ring(0.2f, 70, 0.3f, 0.3f, 2.7f); }}, {"hearth", 1.8f, 0.6f, [](Fx& f) { f.noise(0, 1.5f, 400, 1600, 0.8f, 2.5f, 0.08f); for (int i = 0; i < 4; i++) f.ring(0.1f + i * 0.14f, 57.f + i * 7, 0.4f, 1.4f, 2); }}, {"break", 0.6f, 0.65f, [](Fx& f) { f.noise(0, 0.5f, 2800, 200, 1.2f, 5); f.tone(0, 0.2f, 140, 50, 1); for (int i = 0; i < 5; i++) f.noise(0.08f + i * 0.07f, 0.06f, 2400 - i * 300.f, 600, 0.6f, 5); }}, {"crystal", 0.9f, 0.5f, [](Fx& f) { for (int i = 0; i < 6; i++) f.ring(i * 0.03f, 84.f + (i * 7) % 17, 0.4f, 0.7f, 2.76f); }}, {"portal", 1.8f, 0.6f, [](Fx& f) { f.tone(0, 1.7f, 110, 880, 0.5f, 0.2f, 1.5f); f.noise(0, 1.7f, 300, 5000, 0.5f, 1.5f, 0.5f); }}, {"page", 0.3f, 0.35f, [](Fx& f) { f.noise(0, 0.26f, 6000, 2400, 1, 4, 0.05f); }},
    {"talk1", 0.14f, 0.3f, [](Fx& f) { f.tone(0, 0.12f, 240, 200, 1, 0.5f, 3); }}, {"talk2", 0.14f, 0.3f, [](Fx& f) { f.tone(0, 0.12f, 330, 380, 1, 0.4f, 3); }}, {"talk3", 0.16f, 0.32f, [](Fx& f) { f.tone(0, 0.14f, 140, 120, 1, 0.6f, 3); }},
    {"telegraph", 0.35f, 0.35f, [](Fx& f) { f.ring(0, 81, 0.6f, 0.3f, 1.5f); f.tone(0, 0.3f, 300, 620, 0.4f, 0.3f, 2); }}, {"enemydie", 0.6f, 0.55f, [](Fx& f) { f.noise(0, 0.5f, 2200, 150, 1, 5); f.tone(0, 0.36f, 420, 60, 0.7f, 0.4f); }}, {"explosion", 1.1f, 0.8f, [](Fx& f) { f.noise(0, 1.0f, 2400, 60, 1.5f, 4.5f); f.tone(0, 0.6f, 110, 26, 1.6f); }}, {"shoot", 0.3f, 0.4f, [](Fx& f) { f.tone(0, 0.2f, 720, 190, 0.7f, 0.3f); f.noise(0, 0.2f, 3600, 900, 0.6f, 5); }}, {"laser", 0.9f, 0.55f, [](Fx& f) { f.tone(0, 0.86f, 170, 130, 0.8f, 0.9f, 1.4f); f.tone(0, 0.86f, 685, 640, 0.35f, 0.5f, 1.4f); f.noise(0, 0.86f, 5000, 3000, 0.25f, 1.4f); }}, {"quake", 1.0f, 0.75f, [](Fx& f) { f.noise(0, 0.95f, 420, 60, 1.6f, 3); f.tone(0, 0.8f, 64, 28, 1.4f, 0.2f, 3); }}, {"roar", 1.6f, 0.8f, [](Fx& f) { f.tone(0, 1.5f, 150, 62, 1, 1, 2); f.tone(0, 1.5f, 156, 58, 0.8f, 1, 2); f.noise(0, 1.5f, 1400, 300, 1.2f, 2, 0.1f); }}, {"bossdie", 3.2f, 0.85f, [](Fx& f) { f.noise(0, 3, 2400, 50, 1.2f, 3); f.tone(0, 2.6f, 200, 24, 1.2f, 0.4f, 3); for (int i = 0; i < 7; i++) f.ring(0.3f + i * 0.2f, 50.f + i * 5, 0.35f, 2.0f, 2); }}, {"blink", 0.4f, 0.45f, [](Fx& f) { f.tone(0, 0.36f, 1400, 200, 0.5f, 0.1f, 3); f.noise(0, 0.36f, 6000, 800, 0.6f, 4); }}, {"summon", 1.0f, 0.5f, [](Fx& f) { f.tone(0, 0.9f, 100, 300, 0.7f, 0.5f, 2); f.ring(0.1f, 63, 0.5f, 0.8f, 1.41f); f.ring(0.25f, 69, 0.5f, 0.7f, 1.41f); }}, {"wind", 2.0f, 0.5f, [](Fx& f) { f.noise(0, 1.95f, 500, 1300, 1, 1.4f, 0.5f); }}, {"bellhit", 2.4f, 0.7f, [](Fx& f) { f.ring(0, 45, 1, 2.3f, 2.76f); f.ring(0, 57, 0.5f, 1.8f, 3.76f); f.ring(0, 64, 0.3f, 1.2f, 5.4f); }}, {"rite", 0.7f, 0.6f, [](Fx& f) { f.noise(0, 0.6f, 1200, 5200, 0.8f, 3); f.tone(0, 0.4f, 200, 760, 0.7f, 0.3f, 3); f.ring(0.05f, 74, 0.4f, 0.5f, 2); }}};
}
void ambience(const std::string& id, const std::string& path) {
    Mix m(14, true); Rng r(id.size() * 77 + id[0]); auto bed = [&](float c, float v, float wob) { for (int ch = 0; ch < 2; ch++) { float lp = 0, lp2 = 0; auto& b = ch ? m.r : m.l; std::vector<float> raw(m.n); for (int i = 0; i < m.n; i++) { float t = (float)i / m.n * TAU, k = c * (1 + wob * std::sin(t * 2 + ch) + wob * 0.6f * std::sin(t * 5)); lp += (r.range(-1, 1) - lp) * clamp01(TAU * k / SR); lp2 += (lp - lp2) * clamp01(TAU * k / SR); raw[i] = lp2; } int X = SR; for (int i = 0; i < m.n; i++) { float w = i < X ? (float)i / X : 1; float v0 = raw[i] * w + (i < X ? raw[m.n - X + i] * (1 - w) : 0); if (i < m.n) b[i] += v0 * v; } } };
    if (id == "wind") bed(480, 2.2f, 0.5f);
    if (id == "drips") { bed(180, 1.4f, 0.2f); for (int i = 0; i < 16; i++) bell(m, r.range(0, 14), r.range(80, 98), 0.10f, 0.5f, 1.2f, r.range(-0.8f, 0.8f)); reverb(m, 1.2f, 2); }
    if (id == "machine") { bed(140, 2.4f, 0.1f); for (int i = 0; i < 28; i++) drum(m, i * 0.5f, 90, 50, 0.3f, i % 4 == 0 ? 0.3f : 0.12f, 0.5f, i % 2 ? 0.5f : -0.5f, r); }
    if (id == "fire") { bed(260, 2.0f, 0.3f); for (int i = 0; i < 160; i++) hat(m, r.range(0, 14), 0.03f, r.range(0.05f, 0.3f), r.range(-0.7f, 0.7f), r); }
    if (id == "void") { bed(90, 3.0f, 0.4f); for (int i = 0; i < 4; i++) pad(m, i * 3.5f, 3, 31.f + (i % 2), 0.3f, 0.03f, 0); }
    if (id == "leaves") { bed(1400, 0.7f, 0.6f); for (int i = 0; i < 9; i++) { float t = r.range(0, 13), n = r.range(88, 98); for (int k = 0; k < 3; k++) bell(m, t + k * 0.09f, n + k * 2, 0.04f, 0.2f, 1, r.range(-0.8f, 0.8f)); } }
    write(path, m, 0.5f);
}
}

void audioJobs(const std::string& root, std::vector<Job>& jobs) {
    std::string mus = root + "/assets/audio/music/", sfx = root + "/assets/audio/sfx/", amb = root + "/assets/audio/ambience/";
    for (auto& d : {mus, sfx, amb}) std::filesystem::create_directories(d);
    for (auto& s : SONGS) jobs.push_back({s.id, [=] { compose(s, mus); }});
    for (auto& s : sounds()) jobs.push_back({s.id, [=] { uint32_t h = 5; for (const char* q = s.id; *q; q++) h = h * 33 + *q; Fx f(s.len, h); s.fn(f); int fade = std::min(f.m.n, 300); for (int i = 0; i < fade; i++) f.m.l[f.m.n - 1 - i] *= (float)i / fade; write(sfx + s.id + ".wav", f.m, s.vol); }});
    for (const char* a : {"wind", "drips", "machine", "fire", "void", "leaves"}) { std::string id = a; jobs.push_back({id, [=] { ambience(id, amb + id + ".wav"); }}); }
}
