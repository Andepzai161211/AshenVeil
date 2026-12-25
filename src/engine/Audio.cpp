#include "engine/Audio.h"
#include <filesystem>

bool Audio::init(const std::string& assetRoot, bool silent) {
    root = assetRoot + "audio/";
    if (silent) return true;
    if (!MIX_Init()) { SDL_Log("MIX_Init: %s", SDL_GetError()); return false; }
    mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (!mixer) { SDL_Log("No audio device: %s", SDL_GetError()); return false; }
    std::error_code ec;
    for (auto& e : std::filesystem::directory_iterator(root + "sfx", ec)) {
        MIX_Audio* a = MIX_LoadAudio(mixer, e.path().string().c_str(), true);
        if (a) sounds[e.path().stem().string()] = a;
    }
    for (int i = 0; i < 28; i++) if (MIX_Track* t = MIX_CreateTrack(mixer)) voices.push_back({t, "", 0});
    return true;
}
void Audio::shutdown() {
    if (!mixer) return;
    MIX_StopAllTracks(mixer, 0);
    for (auto& v : voices) MIX_DestroyTrack(v.track);
    for (auto& s : streams) { MIX_DestroyTrack(s.track); MIX_DestroyAudio(s.audio); }
    for (auto& s : sounds) MIX_DestroyAudio(s.second);
    voices.clear(); streams.clear(); sounds.clear();
    MIX_DestroyMixer(mixer); mixer = nullptr;
    MIX_Quit();
}
void Audio::play(const std::string& id, float vol, float pitch, float pan) {
    if (!mixer || sfxVol * master <= 0.001f) return;
    auto it = sounds.find(id);
    if (it == sounds.end()) { SDL_Log("missing sound: %s", id.c_str()); sounds[id] = nullptr; return; }
    if (!it->second) return;
    Uint64 now = SDL_GetTicks(); int same = 0; Voice* pick = nullptr; Voice* oldest = nullptr;
    for (auto& v : voices) {
        bool busy = MIX_TrackPlaying(v.track);
        if (busy && v.id == id) { if (now - v.started < 28) return; if (++same >= 4) return; }
        if (!busy && !pick) pick = &v;
        if (!oldest || v.started < oldest->started) oldest = &v;
    }
    if (!pick) pick = oldest;
    if (!pick) return;
    MIX_SetTrackAudio(pick->track, it->second);
    MIX_SetTrackGain(pick->track, clampf(vol, 0, 1.5f) * sfxVol * master);
    MIX_SetTrackFrequencyRatio(pick->track, clampf(pitch, 0.25f, 3));
    MIX_StereoGains sg{std::min(1.f, 1 - pan * 0.7f), std::min(1.f, 1 + pan * 0.7f)};
    MIX_SetTrackStereo(pick->track, &sg);
    MIX_PlayTrack(pick->track, 0);
    pick->id = id; pick->started = now;
}
void Audio::open(const std::string& path, const std::string& id, bool stem) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) { SDL_Log("missing music: %s", path.c_str()); return; }
    Stream s; s.audio = MIX_LoadAudio(mixer, path.c_str(), false); s.track = MIX_CreateTrack(mixer); s.stem = stem; s.id = id; s.target = 1;
    if (!s.audio || !s.track) { SDL_Log("music %s: %s", path.c_str(), SDL_GetError()); if (s.audio) MIX_DestroyAudio(s.audio); if (s.track) MIX_DestroyTrack(s.track); return; }
    MIX_SetTrackAudio(s.track, s.audio); MIX_SetTrackGain(s.track, 0);
    streams.push_back(s);
}
void Audio::music(const std::string& id, bool stemmed) {
    if (id == song) return;
    song = id;
    if (!mixer) return;
    for (auto& s : streams) if (s.id != "~amb") s.target = 0;
    if (id.empty()) return;
    size_t first = streams.size();
    open(root + "music/" + id + ".wav", id, false);
    if (stemmed) open(root + "music/" + id + "_action.wav", id, true);
    // Both stems start under one lock so they stay sample-aligned.
    SDL_PropertiesID p = SDL_CreateProperties(); SDL_SetNumberProperty(p, MIX_PROP_PLAY_LOOPS_NUMBER, -1);
    MIX_LockMixer(mixer);
    for (size_t i = first; i < streams.size(); i++) MIX_PlayTrack(streams[i].track, p);
    MIX_UnlockMixer(mixer);
    SDL_DestroyProperties(p);
}
void Audio::ambience(const std::string& id) {
    if (id == amb) return;
    amb = id;
    if (!mixer) return;
    for (auto& s : streams) if (s.id == "~amb") s.target = 0;
    if (id.empty()) return;
    size_t first = streams.size();
    open(root + "ambience/" + id + ".wav", "~amb", false);
    if (streams.size() > first) { SDL_PropertiesID p = SDL_CreateProperties(); SDL_SetNumberProperty(p, MIX_PROP_PLAY_LOOPS_NUMBER, -1); MIX_PlayTrack(streams.back().track, p); SDL_DestroyProperties(p); }
}
void Audio::update(float dt) {
    if (!mixer) return;
    intensity += (intensityTarget - intensity) * damp(intensityTarget > intensity ? 2.2f : 0.7f, dt);
    duckT = std::max(0.f, duckT - dt);
    float duck = 1 - duckAmt * clamp01(duckT * 2);
    for (size_t i = 0; i < streams.size();) {
        Stream& s = streams[i];
        s.gain = approach(s.gain, s.target, dt / (s.target > 0 ? 1.4f : 1.0f));
        if (s.target <= 0 && s.gain <= 0.001f) { MIX_StopTrack(s.track, 0); MIX_DestroyTrack(s.track); MIX_DestroyAudio(s.audio); streams.erase(streams.begin() + i); continue; }
        float v = s.gain * master * (s.id == "~amb" ? sfxVol * 0.5f : musicVol * duck * (s.stem ? intensity : 1));
        MIX_SetTrackGain(s.track, v); i++;
    }
}
