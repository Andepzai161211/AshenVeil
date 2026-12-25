#pragma once
// SDL3_mixer front end: pooled effects, cross-fading music with a combat stem, ambience loop.
#include "core/Math.h"
#include <SDL3_mixer/SDL_mixer.h>
#include <string>
#include <unordered_map>
#include <vector>

class Audio {
public:
    bool init(const std::string& assetRoot, bool silent);   // never fatal: without a device the game runs muted
    void shutdown();
    void update(float dt);
    // pan -1..1. Repeats of one sound within a few milliseconds are merged, voices per sound are limited.
    void play(const std::string& id, float vol = 1, float pitch = 1, float pan = 0);
    void music(const std::string& id, bool hasActionStem);
    void setIntensity(float target) { intensityTarget = target; }
    void ambience(const std::string& id);
    void duck(float amount, float seconds) { duckAmt = amount; duckT = seconds; }
    void stopMusic() { music("", false); }
    float master = 0.8f, musicVol = 0.7f, sfxVol = 0.85f;
    int loaded() const { return (int)sounds.size(); }
    const std::string& currentMusic() const { return song; }

private:
    struct Stream { MIX_Track* track = nullptr; MIX_Audio* audio = nullptr; float gain = 0, target = 0; bool stem = false; std::string id; };
    struct Voice { MIX_Track* track; std::string id; Uint64 started = 0; };
    MIX_Mixer* mixer = nullptr;
    std::string root, song, amb;
    std::unordered_map<std::string, MIX_Audio*> sounds;
    std::vector<Voice> voices;
    std::vector<Stream> streams;
    float intensity = 0, intensityTarget = 0, duckAmt = 0, duckT = 0;
    void open(const std::string& path, const std::string& id, bool stem);
};
