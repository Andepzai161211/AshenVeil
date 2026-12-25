// worldgen: turns world.txt into assets/maps/*.json and proves the result is completable.
//   worldgen <projectRoot> [--check] [--room id] [--tries N]
// --check validates the maps already on disk (use it after editing rooms by hand).
#include "Builder.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <mutex>
#include <set>
#include <thread>

static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

static void parallelFor(int n, const std::function<void(int)>& fn) {
    std::atomic<int> next{0};
    int threads = std::max(2, (int)std::thread::hardware_concurrency() - 2);
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; t++) pool.emplace_back([&] { for (int i; (i = next++) < n;) fn(i); });
    for (auto& t : pool) t.join();
}

static bool resolveDoors(const WorldSpec& w, std::vector<std::vector<Door>>& doors) {
    doors.assign(w.rooms.size(), {});
    bool ok = true;
    auto busy = [&](int room, char dir, int cell) { for (auto& d : doors[room]) if (d.dir == dir && d.cell == cell) return true; return false; };
    // Doors that share a border with only one option claim their slot first.
    for (int pass = 0; pass < 2; pass++) for (auto& l : w.links) {
        int ia = w.index.at(l.a), ib = w.index.at(l.b);
        auto &a = w.rooms[ia], &b = w.rooms[ib];
        std::vector<int> opts; char da = 0, db = 0;
        if (a.cx + a.cw == b.cx || b.cx + b.cw == a.cx) {
            for (int y = std::max(a.cy, b.cy); y < std::min(a.cy + a.ch, b.cy + b.ch); y++) opts.push_back(y);
            da = a.cx + a.cw == b.cx ? 'R' : 'L'; db = da == 'R' ? 'L' : 'R';
        }
        if (opts.empty() && (a.cy + a.ch == b.cy || b.cy + b.ch == a.cy)) {
            for (int x = std::max(a.cx, b.cx); x < std::min(a.cx + a.cw, b.cx + b.cw); x++) opts.push_back(x);
            da = a.cy + a.ch == b.cy ? 'D' : 'U'; db = da == 'D' ? 'U' : 'D';
        }
        if (opts.empty()) { if (!pass) std::printf("world.txt:%d: %s and %s do not touch\n", l.line, l.a.c_str(), l.b.c_str()); ok = false; continue; }
        if ((opts.size() == 1) != (pass == 0)) continue;
        bool horizontal = da == 'L' || da == 'R';
        if (!l.gate.empty() && !horizontal && l.gate != "slam" && l.gate != "lever") { std::printf("world.txt:%d: gate %s needs a side door\n", l.line, l.gate.c_str()); ok = false; }
        int pick = -1;
        for (int i = (int)opts.size() - 1; i >= 0; i--) {
            int ca = horizontal ? opts[i] - a.cy : opts[i] - a.cx, cb = horizontal ? opts[i] - b.cy : opts[i] - b.cx;
            if (!busy(ia, da, ca) && !busy(ib, db, cb)) { pick = opts[i]; break; }
        }
        if (pick < 0) { std::printf("world.txt:%d: no free border slot for %s - %s\n", l.line, l.a.c_str(), l.b.c_str()); ok = false; continue; }
        Door x, y;
        x.dir = da; y.dir = db; x.to = b.id; y.to = a.id; x.gate = y.gate = l.gate; x.gateHere = !l.gate.empty();
        x.cell = horizontal ? pick - a.cy : pick - a.cx; y.cell = horizontal ? pick - b.cy : pick - b.cx;
        if (l.gate == "lever") x.flag = y.flag = "gate_" + l.a + "_" + l.b;
        if (l.gate == "seal3" || l.gate == "throne") x.flag = y.flag = l.gate;
        x.toDoor = (int)doors[ib].size() + (ia == ib); y.toDoor = (int)doors[ia].size();
        doors[ia].push_back(x); doors[ib].push_back(y);
    }
    return ok;
}

// Checks one candidate with the biome's guaranteed abilities and again with everything unlocked.
static bool verify(BuiltRoom& r, const MotorParams& prm, std::string& why) {
    uint32_t base = r.spec->base;
    auto run = [&](Vec2 start, uint32_t ab, const char* tag) {
        std::vector<Rect> t; std::vector<int> idx;
        for (int i = 0; i < (int)r.goals.size(); i++) if ((r.goals[i].need & ~ab) == 0) { t.push_back(r.goals[i].r); idx.push_back(i); }
        auto res = explore(r.grid, r.grapples, r.plats, {start}, t, ab, prm);
        for (size_t i = 0; i < t.size(); i++) if (!res.targets[i]) { why = std::string(tag) + ": cannot reach " + r.goals[idx[i]].label; return false; }
        return true;
    };
    std::vector<Vec2> starts;
    for (auto& d : r.doors) starts.push_back(d.spawn(r.grid.h));
    for (size_t i = 0; i < starts.size(); i++) if (!run(starts[i], base | (r.doors[i].gateHere ? gateNeeds(r.doors[i].gate) : 0), ("from " + r.doors[i].to).c_str())) return false;
    if (!run(starts[0], AB_All, "all")) return false;
    // Gate integrity: the barrier must actually hold without its ability.
    for (auto& g : r.goals) if (g.door >= 0 && g.need) {
        Vec2 s = r.doors[g.door == 0 && r.doors.size() > 1 ? 1 : 0].spawn(r.grid.h);
        auto res = explore(r.grid, r.grapples, r.plats, {s}, {g.r}, base & ~(g.need & ~AB_Dash), prm);
        if (res.targets[0]) { why = "gate leaks: " + r.doors[g.door].gate; return false; }
    }
    return true;
}

static bool loadBuilt(const std::string& path, const RoomSpec& s, BuiltRoom& r) {
    std::string err; Json j = Json::load(path, &err);
    if (j.isNull()) { std::printf("%s\n", err.c_str()); return false; }
    r.spec = &s;
    std::vector<std::string> rows; for (auto& t : j["tiles"].items()) rows.push_back(t.str());
    r.grid.fromRows(rows);
    for (auto& d : j["doors"].items()) {
        Door x; x.dir = d["dir"].str()[0]; x.x = d["rect"][0].integer(); x.y = d["rect"][1].integer(); x.w = d["rect"][2].integer(); x.h = d["rect"][3].integer();
        x.to = d["to"].str(); x.toDoor = d["toDoor"].integer(); x.gate = d.str("gate", ""); r.doors.push_back(x);
    }
    for (auto& o : j["objects"].items()) {
        Obj x; x.type = o["type"].str(); x.arg = o.str("arg", ""); x.x = o.num("x", 0); x.y = o.num("y", 0); x.w = o.integer("w", 1); x.h = o.integer("h", 1);
        x.flag = o.str("flag", ""); x.need = o.str("need", ""); r.objects.push_back(x);
    }
    for (auto& p : j["platforms"].items()) {
        MovingPlatform m; m.a = {p.num("ax", 0) * TILE, p.num("ay", 0) * TILE}; m.b = {p.num("bx", 0) * TILE, p.num("by", 0) * TILE}; m.r = {m.a.x, m.a.y, p.num("w", 3) * TILE, 14}; r.plats.push_back(m);
    }
    for (auto& g : j["grapples"].items()) r.grapples.push_back({g[0].num() * TILE, g[1].num() * TILE});
    r.computeGoals();
    return true;
}

// Plays the whole world: keeps exploring with whatever has been earned until nothing new opens.
static bool playthrough(const WorldSpec& w, std::vector<BuiltRoom>& rooms, const Json& bosses, const MotorParams& prm) {
    uint32_t ab = 0; std::set<std::string> flags;
    std::vector<std::set<int>> entries(rooms.size());
    std::vector<std::vector<char>> got(rooms.size());
    std::map<std::pair<int, int>, std::string> doneAt;
    for (size_t i = 0; i < rooms.size(); i++) got[i].assign(rooms[i].goals.size(), 0);
    int start = 0;
    for (size_t i = 0; i < w.rooms.size(); i++) for (auto& c : w.rooms[i].contents) if (c.kind == "start") start = (int)i;
    entries[start].insert(-1);
    auto open = [&](const Obj& g) {
        if (g.flag == "seal3") return flags.count("seal_bloom") && flags.count("seal_frost") && flags.count("seal_ember");
        if (g.flag == "throne") return flags.count("key_throne") && flags.count("kings_brand");
        return flags.count(g.flag) > 0;
    };
    auto possible = [&](const BuiltRoom& r, const BuiltRoom::Goal& g) {
        if (g.need & ~ab) return false;
        if (g.door >= 0) for (auto& o : r.objects) if (o.type == "gate" && !open(o) && o.need == r.doors[g.door].gate) {
            auto& d = r.doors[g.door];
            if (std::fabs(o.x + o.w * 0.5f - d.x - d.w * 0.5f) < 8 && std::fabs(o.y + o.h * 0.5f - d.y - d.h * 0.5f) < 8) return false;
        }
        if (g.obj >= 0 && r.objects[g.obj].flag.rfind("vault_", 0) == 0 && !flags.count(r.objects[g.obj].flag)) return false;
        return true;
    };
    auto grant = [&](const std::string& what, const std::string& where, int step) {
        auto c = what.find(':'); std::string k = what.substr(0, c), v = c == std::string::npos ? "" : what.substr(c + 1);
        if (k == "ability") { uint32_t bit = abilityFromId(v); if (bit && !(ab & bit)) { ab |= bit; std::printf("  step %2d  %-11s from %s\n", step, v.c_str(), where.c_str()); } }
        if (k == "key" && flags.insert(v).second) std::printf("  step %2d  %-11s from %s\n", step, v.c_str(), where.c_str());
    };
    for (int step = 1; step < 60; step++) {
        struct Job { int room, entry; std::string sig; std::vector<char> hit; };
        std::vector<Job> jobs;
        for (int i = 0; i < (int)rooms.size(); i++) {
            if (w.rooms[i].has("heat") && !(ab & AB_Cinderskin)) continue;
            bool complete = true; for (char c : got[i]) if (!c) complete = false;
            if (complete) continue;
            std::string sig = std::to_string(ab);
            for (auto& o : rooms[i].objects) if (o.type == "gate") sig += open(o) ? '1' : '0';
            // Goals whose declared gate is still shut cannot be reached yet; do not search for them.
            bool any = false;
            for (size_t k = 0; k < rooms[i].goals.size(); k++) if (!got[i][k] && possible(rooms[i], rooms[i].goals[k])) any = true;
            if (!any) continue;
            for (int e : entries[i]) if (doneAt[{i, e}] != sig) jobs.push_back({i, e, sig, {}});
        }
        if (jobs.empty()) break;
        parallelFor((int)jobs.size(), [&](int k) {
            auto& jb = jobs[k]; auto& r = rooms[jb.room];
            TileGrid g = r.grid;
            for (auto& o : r.objects) if (o.type == "gate" && !open(o)) for (int y = 0; y < o.h; y++) for (int x = 0; x < o.w; x++) g.set((int)o.x + x, (int)o.y + y, '#');
            std::vector<Rect> t; std::vector<int> which; for (int q = 0; q < (int)r.goals.size(); q++) if (!got[jb.room][q] && possible(r, r.goals[q])) { t.push_back(r.goals[q].r); which.push_back(q); }
            Vec2 s = r.doors[0].spawn(g.h);
            if (jb.entry >= 0) {
                s = r.doors[jb.entry].spawn(g.h);
                if (r.doors[jb.entry].dir == 'D') for (int y = 0; y < g.h; y++) for (int x = 0; x < r.doors[jb.entry].w; x++) if (g.at(r.doors[jb.entry].x + x, y) == 'S' && y > r.doors[jb.entry].y) g.set(r.doors[jb.entry].x + x, y, '.');
            } else for (auto& o : r.objects) if (o.type == "hearth") s = {o.x * TILE, o.y * TILE};
            auto res = explore(g, r.grapples, r.plats, {s}, t, ab, prm); jb.hit.assign(r.goals.size(), 0); for (size_t q = 0; q < which.size(); q++) jb.hit[which[q]] = res.targets[q];
        });
        for (auto& jb : jobs) {
            doneAt[{jb.room, jb.entry}] = jb.sig;
            auto& r = rooms[jb.room];
            for (size_t i = 0; i < jb.hit.size(); i++) if (jb.hit[i] && !got[jb.room][i]) {
                auto& gl = r.goals[i];
                if (gl.door >= 0) { got[jb.room][i] = 1; auto& d = r.doors[gl.door]; entries[w.index.at(d.to)].insert(d.toDoor); continue; }
                auto& o = r.objects[gl.obj];
                got[jb.room][i] = 1;
                if (o.type == "item") grant(o.arg, r.spec->id, step);
                if (o.type == "lever") flags.insert(o.flag);
                if (o.type == "portal") entries[w.index.at(o.arg)].insert(-1);
                if (o.type == "boss") for (auto& rw : bosses[o.arg]["reward"].items()) grant(rw.str(), r.spec->id + " (" + o.arg + ")", step);
            }
            for (auto& o : r.objects) if (o.type == "brazier") {
                bool every = true;
                for (size_t i = 0; i < r.goals.size(); i++) if (r.goals[i].obj >= 0 && r.objects[r.goals[i].obj].type == "brazier" && !got[jb.room][i]) every = false;
                if (every) flags.insert(o.arg);
            }
        }
    }
    int missing = 0, total = 0;
    for (size_t i = 0; i < rooms.size(); i++) for (size_t k = 0; k < got[i].size(); k++) { total++; if (!got[i][k]) { missing++; std::printf("  UNREACHED %s: %s\n", rooms[i].spec->id.c_str(), rooms[i].goals[k].label.c_str()); } }
    std::printf("Playthrough: %d of %d goals reached, abilities %d/%d\n", total - missing, total, (int)__popcnt(ab), ABILITY_COUNT);
    return missing == 0;
}

int main(int argc, char** argv) {
    std::string root = argc > 1 ? argv[1] : ".", only, dump; bool check = false, fresh = false; int maxTries = 400;
    for (int i = 2; i < argc; i++) { std::string a = argv[i]; if (a == "--check") check = true; if (a == "--dump") dump = argv[++i]; if (a == "--fresh") fresh = true; if (a == "--room") only = argv[++i]; if (a == "--tries") maxTries = std::stoi(argv[++i]); }
    WorldSpec w; std::string err;
    if (!w.load(root + "/tools/worldgen/world.txt", err)) { std::printf("%s\n", err.c_str()); return 1; }
    std::vector<std::vector<Door>> doors;
    if (!resolveDoors(w, doors)) return 1;
    MotorParams prm; prm.load(Json::load(root + "/assets/data/movement.json"));
    std::vector<EnemyInfo> foes;
    Json ej = Json::load(root + "/assets/data/enemies.json", &err);
    for (auto& m : ej.members()) foes.push_back({m.first, m.second.str("biome", ""), m.second.str("place", "ground"), 1, m.second.boolean("mini", false)});
    Json bosses = Json::load(root + "/assets/data/bosses.json", &err);
    std::printf("%zu rooms, %zu links, %zu enemy types, %zu bosses\n", w.rooms.size(), w.links.size(), foes.size(), bosses.size());

    std::vector<BuiltRoom> built(w.rooms.size());
    std::filesystem::create_directories(root + "/assets/maps");
    auto file = [&](const RoomSpec& r) { std::string n = r.id; n[n.find('.')] = '_'; return root + "/assets/maps/" + n + ".json"; };
    std::atomic<int> failed{0}, reused{0}; std::mutex mu; double t0 = now();
    if (check) { for (size_t i = 0; i < w.rooms.size(); i++) if (!loadBuilt(file(w.rooms[i]), w.rooms[i], built[i])) return 1; }
    else {
        parallelFor((int)w.rooms.size(), [&](int i) {
            auto& r = w.rooms[i];
            if (!only.empty() && r.id != only) return;
            uint32_t h = 2166136261u; for (char c : r.id) h = (h ^ (uint8_t)c) * 16777619u;
            // Rooms whose specification has not changed are reused unless --fresh is given.
            std::string sig = r.name + r.tmpl + std::to_string(r.density) + std::to_string(r.base) + std::to_string(r.cw * 100 + r.ch);
            for (auto& c : r.contents) sig += c.kind + c.arg + c.place;
            for (auto& f : r.feats) sig += f;
            for (auto& d : doors[i]) sig += d.dir + d.to + d.gate + std::to_string(d.cell * 100 + d.toDoor) + (d.gateHere ? "!" : "") + d.flag;
            uint32_t sh = 2166136261u; for (char c : sig) sh = (sh ^ (uint8_t)c) * 16777619u;
            std::string stamp = std::to_string(sh);
            if (!fresh && std::filesystem::exists(file(r)) && Json::load(file(r)).str("spec", "") == stamp && loadBuilt(file(r), r, built[i])) { reused++; return; }
            std::string why; std::map<std::string, int> reasons; double s = now(); bool ok = false; int t = 0;
            for (; t < maxTries && now() - s < 25; t++) {
                BuiltRoom b;
                if (buildRoom(r, doors[i], h + t * 7919u, prm, foes, b, why) && verify(b, prm, why)) { built[i] = std::move(b); ok = true; break; }
                if (!dump.empty() && b.grid.w) b.toJson().save(dump);
                reasons[why]++;
            }
            std::lock_guard<std::mutex> lk(mu);
            if (ok) { if (now() - s > 8) std::printf("  %-14s ok after %d tries, %.1fs\n", r.id.c_str(), t + 1, now() - s); Json out = built[i].toJson(); out.set("spec", stamp); out.save(file(r)); }
            else { failed++; std::printf("  %-14s FAILED (%s, %d tries, %.1fs)\n", r.id.c_str(), r.tmpl.c_str(), t, now() - s); for (auto& [k, n] : reasons) if (n * 8 > t) std::printf("        %4dx %s\n", n, k.c_str()); }
        });
        std::printf("Rooms built in %.1fs, %d reused, %d failed\n", now() - t0, reused.load(), failed.load());
        if (failed || !only.empty()) return failed ? 1 : 0;
        Json idx = Json::object(); Json bj = Json::array(), rj = Json::array();
        for (auto& b : w.biomes) bj.push(b);
        for (auto& r : w.rooms) { std::string n = r.id; n[n.find('.')] = '_'; rj.push(n); for (auto& c : r.contents) if (c.kind == "start") idx.set("start", r.id); }
        idx.set("version", 1); idx.set("biomes", bj); idx.set("rooms", rj);
        idx.save(root + "/assets/maps/world.json");
    }
    t0 = now();
    bool ok = playthrough(w, built, bosses, prm);
    std::printf("Validated in %.1fs: %s\n", now() - t0, ok ? "WORLD IS COMPLETABLE" : "PROBLEMS FOUND");
    return ok ? 0 : 1;
}
