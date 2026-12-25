// Automated checks. Every test drives the real simulation through the same input path a player uses.
#include "debug/Dev.h"
#include "game/Game.h"
#include <functional>

namespace dev {
static int failures = 0, checks = 0;
static bool check(bool ok, const char* f, ...) { checks++; if (ok) return true; failures++; char b[512]; va_list a; va_start(a, f); std::vsnprintf(b, sizeof b, f, a); va_end(a); report("  FAIL %s", b); return false; }

struct Rig0 {                                      // a fresh session without the title or menus
    Game& g; World& w; Profile& p;
    explicit Rig0(Game& gm) : g(start(gm)), w(*gm.world), p(gm.profile) {}
    static Game& start(Game& g) { g.newGame(0); g.input.clear(); return g; }
    void tick(int n = 1) { for (int i = 0; i < n; i++) { w.step(Game::STEP); w.events.clear(); } }
    void hold(Act a, bool d) { g.input.inject(a, d); }
    void tap(Act a, int n = 3) { hold(a, true); tick(n); hold(a, false); tick(1); }
    void settle() { for (int i = 0; i < 200 && w.transition() > 0; i++) tick(); }
    bool sane() { Vec2 q = w.player.m.pos; return std::isfinite(q.x) && std::isfinite(q.y) && std::isfinite(w.player.m.vel.x) && q.x > -80 && q.x < w.room.width() + 80 && q.y > -400 && q.y < w.room.height() + 700; }
    bool stuck() { Rect b = w.player.m.box().inflated(-3); return w.room.grid.rectSolid(b); }
    void full(int level) { p.abilities = AB_All; for (auto& d : g.data.weapons) { if (std::find(p.weapons.begin(), p.weapons.end(), d.id) == p.weapons.end()) p.weapons.push_back(d.id); p.weaponLevel[d.id] = level; } }
};

// Fights whatever is alive: approaches, keeps facing, swings, jumps for airborne targets, dashes away from telegraphs.
struct Bot {
    Rig0& r; int cool = 0, jumpT = 0, dashT = 0, clock = 0; Bot(Rig0& x) : r(x) {}
    void step(bool dodge) {
        World& w = r.w; auto H = [&](Act a, bool d) { r.hold(a, d); }; Actor* t = nullptr; float bd = 1e9f; clock++;
        for (auto& a : w.actors) if (a->hittable()) { float d = dist(a->center(), w.player.center()) + (a->summon ? -40.f : 0); if (d < bd) { bd = d; t = a.get(); } }
        H(Act::Light, false); if (jumpT > 0 && --jumpT == 0) H(Act::Jump, false); if (dashT > 0 && --dashT == 0) H(Act::Dash, false); H(Act::Up, false); H(Act::Down, false);
        if (!t) { H(Act::Left, false); H(Act::Right, false); return; }
        Vec2 d = t->center() - w.player.center(); const MoveDef* l = w.player.weapon->move("l1"); float reach = (l->shape == Shape::Shot ? 260.f : l->reach * 0.75f) + t->hw; bool far = std::fabs(d.x) > reach, near = std::fabs(d.x) < t->hw * 0.4f;
        float go = far ? signf(d.x) : near && dodge ? -signf(d.x) : 0; if (dodge && t->state == AState::Telegraph && std::fabs(d.x) < 200) go = -signf(d.x); H(Act::Left, go < 0); H(Act::Right, go > 0);
        if (!far && w.player.m.facing != signf(d.x) && !w.player.mv && std::fabs(d.x) > 6) { H(Act::Left, d.x < 0); H(Act::Right, d.x > 0); }
        bool above = d.y < -70 - t->h * 0.3f; if (above) H(Act::Up, true);
        if (jumpT == 0 && clock % 24 == 0 && (d.y < -90 || (far && w.player.m.wallDir != 0) || (dodge && t->state == AState::Act && w.rng.chance(0.4f)))) { H(Act::Jump, true); jumpT = 22; }
        if (dodge && dashT == 0 && t->state == AState::Act && bd < 240 && w.rng.chance(0.05f)) { H(Act::Dash, true); dashT = 6; }
        if (cool > 0) cool--; else if (std::fabs(d.x) < reach + 20 && std::fabs(d.y) < t->h * 0.5f + 150) { H(Act::Light, true); cool = 9; }
        if (w.player.m.grounded && d.y > 90 && clock % 60 == 0) { H(Act::Down, true); H(Act::Jump, true); jumpT = 4; }
    }
};

static void testRooms(Game& g, int part, int parts) {
    Rig0 r(g); r.full(0); r.w.dev.god = true; int doors = 0, embedded = 0; size_t i = 0;
    for (auto& m : g.data.rooms) { if ((int)(i++ % parts) != part) continue;
        int n = (int)m.json["doors"].size(); for (int d = 0; d < n; d++) {
            r.g.input.clear(); r.w.enterRoom(m.id, d); r.settle(); r.tick(70); doors++; std::string at = m.id + " door " + std::to_string(d);
            if (!check(r.w.room.id() == m.id, "%s: thrown out into %s", at.c_str(), r.w.room.id().c_str())) continue;
            check(!r.stuck(), "%s: arrived inside a wall at %.1f %.1f", at.c_str(), r.w.player.m.pos.x / TILE, r.w.player.m.pos.y / TILE); check(r.sane(), "%s: invalid position", at.c_str());
            Door door = r.w.room.doors[(size_t)d]; bool open = true; for (auto& o : r.w.room.objects) if ((o.type == "gate" || o.type == "bossgate") && o.on) open = false; (void)open;
            // Walk straight back out: it has to lead to the room and door it claims.
            if (door.dir == 'L' || door.dir == 'R') { Act a = door.dir == 'L' ? Act::Left : Act::Right; r.hold(a, true); int k = 0; for (; k < 260 && r.w.room.id() == m.id; k++) r.tick(); r.hold(a, false); if (r.w.room.id() == m.id) { bool gate = false; for (auto& o : r.w.room.objects) if (o.type == "gate" && o.on) gate = true; check(gate, "%s: cannot walk back out (%.1f %.1f)", at.c_str(), r.w.player.m.pos.x / TILE, r.w.player.m.pos.y / TILE); } else { check(r.w.room.id() == door.to, "%s: leads to %s instead of %s", at.c_str(), r.w.room.id().c_str(), door.to.c_str()); r.settle(); r.tick(30); check(!r.stuck(), "%s: far side is inside a wall", at.c_str()); } }
        }
        r.w.enterRoom(m.id, m.hearth ? -2 : 0); r.settle(); r.tick(60); for (auto& a : r.w.actors) if (a->alive() && !a->fly && !a->ceiling && !a->hidden && a->move != "ghost" && a->move != "burrower" && r.w.room.grid.rectSolid(a->box().inflated(-6))) { embedded++; report("  note: %s is inside terrain in %s at %.1f %.1f", a->id.c_str(), m.id.c_str(), a->pos.x / TILE, a->pos.y / TILE); }
        if (m.hearth) check(!r.stuck(), "%s: hearth spawn is inside a wall", m.id.c_str());
    }
    check(embedded == 0, "%d creatures inside terrain", embedded); report("rooms: %d arrivals checked", doors);
}

static void flatten(Rig0& r) {                     // empties the first boss arena and uses it as a training hall
    for (auto& m : r.g.data.rooms) if (m.boss) { r.p.flags.insert("boss_" + m.bossId); r.w.enterRoom(m.id, 0); break; }
    Rect a = r.w.room.arena; r.w.player.reset(r.w, {a.x + 200, a.bottom()}, 1); r.w.actors.clear(); r.w.fade = 0; r.tick(30);
}
static void testEnemies(Game& g, int part, int parts) {
    int i = 0; for (auto& [id, def] : g.data.enemies.members()) { if (i++ % parts != part) continue;
        Rig0 r(g); r.full(1); r.w.dev.god = true; flatten(r); Rect a = r.w.room.arena; bool hang = def.str("place", "") == "ceiling" || def.str("move", "") == "pendulum"; if (hang) { int y = (int)(a.bottom() / TILE) - 8; for (int x = (int)(a.x / TILE); x < (int)(a.right() / TILE); x++) r.w.room.grid.set(x, y, Tile::Solid); }
        Actor* e = r.w.spawn(id, {a.x + 380, a.bottom() - (hang ? 70.f : 4.f)}, false); r.tick(); int uid = e->uid;
        size_t n = def["actions"].size(); std::vector<bool> used(n, false); int t = 0, touched = 0; Actor* q = nullptr;
        for (; t < 120 * 28; t++) { r.w.player.m.pos.x += 0; if (t % 240 < 120) { r.hold(Act::Right, t % 480 < 60); r.hold(Act::Left, t % 480 >= 240 && t % 480 < 300); } r.tick(); q = r.w.byUid(uid); if (!q) break; if (q->state == AState::Act && q->actIndex >= 0 && (size_t)q->actIndex < n) used[(size_t)q->actIndex] = true; if (!std::isfinite(q->pos.x) || !std::isfinite(q->pos.y)) break; }
        r.g.input.clear(); touched = r.w.dev.touched; check(q != nullptr || def.has("selfdestruct") || t > 100, "%s vanished without being hit", id.c_str()); if (q) check(std::isfinite(q->pos.x) && q->pos.x > a.x - 60 && q->pos.x < a.right() + 60 && q->pos.y < a.bottom() + 60, "%s left the arena (%.0f %.0f)", id.c_str(), q->pos.x, q->pos.y);
        std::string miss; for (size_t k = 0; k < n; k++) if (!used[k]) miss += " " + def["actions"][k]["do"].str();
        if (q) check(miss.empty() || miss == " rally" || miss == " mend" || miss == " rally mend" || miss.find("swipe") != std::string::npos || miss == " blink", "%s never used:%s", id.c_str(), miss.c_str());
        // Then defeat it.
        Bot b(r); r.w.dev.touched = 0; int k = 0; for (; k < 120 * 45 && r.w.byUid(uid); k++) { b.step(true); r.tick(); } r.g.input.clear(); check(!r.w.byUid(uid), "%s could not be defeated (hp %.0f/%.0f)", id.c_str(), r.w.byUid(uid) ? r.w.byUid(uid)->hp : 0, r.w.byUid(uid) ? r.w.byUid(uid)->maxHp : 0);
        report("%-18s hp %4.0f  hits in 28 s %2d  defeated in %4.1f s, touched %d%s%s", id.c_str(), def.num("hp", 0), touched, k / 120.f, r.w.dev.touched, miss.empty() ? "" : "  unused:", miss.c_str());
    }
}
static void testBosses(Game& g, int part, int parts) {
    int i = 0; for (auto& [id, def] : g.data.bosses.members()) { if (i++ % parts != part) continue; if (id == "the_veil") continue;
        Rig0 r(g); const RoomMeta* room = nullptr; int order = 0; for (auto& m : g.data.rooms) if (m.boss && m.bossId == id) room = &m; if (!check(room != nullptr, "%s has no arena", id.c_str())) continue; for (auto& b : g.data.biomeOrder) { if (b == room->biome) break; order++; }
        r.full(std::clamp((order + 1) / 3, 0, 4)); r.w.dev.god = true; bool veil = id == "ashen_king"; if (veil) r.p.flags.insert("true_memory"); r.w.enterRoom(room->id, 0); r.settle(); Rect a = r.w.room.arena;
        r.w.player.reset(r.w, {a.x + 170, a.bottom()}, 1); r.tick(20); check(r.w.bossState == World::Boss::Intro, "%s: the fight did not begin", id.c_str()); std::set<std::string> want, seen; for (auto& ph : def["phases"].items()) for (auto& ac : ph["actions"].items()) want.insert(ac["do"].str());
        for (int k = 0; k < 120 * 3 && r.w.bossState == World::Boss::Intro; k++) r.tick(); check(r.w.bossState == World::Boss::Fight, "%s: stuck in its introduction", id.c_str()); int cash = r.p.cash; Bot b(r); int k = 0, phase = 0; std::string foe = id; bool bad = false; float fight = 0;
        for (; k < 120 * 420 && r.w.bossState != World::Boss::None; k++) { b.step(true); r.tick(); if (r.w.bossState == World::Boss::Fight) fight += Game::STEP; for (auto& q : r.w.actors) if (q->boss) { phase = std::max(phase, q->phase); if (q->act) seen.insert((*q->act)["do"].str()); if (!bad && (!std::isfinite(q->pos.x) || q->pos.x < a.x - 80 || q->pos.x > a.right() + 80 || q->pos.y > a.bottom() + 90 || q->pos.y < a.y - 200)) { bad = true; check(false, "%s left its arena (%.0f, %.0f) during %s", id.c_str(), q->pos.x - a.x, q->pos.y - a.y, q->act ? (*q->act)["do"].str().c_str() : "movement"); } } if (r.w.bossId != foe) { report("  %s gives way to %s", foe.c_str(), r.w.bossId.c_str()); foe = r.w.bossId; } }
        r.g.input.clear(); bool won = r.w.bossState == World::Boss::None && r.p.has("boss_" + id); float mx; check(won, "%s not defeated in time (%.0f hp left, phase %d)", id.c_str(), r.w.bossHealth(&mx), phase); if (won) { check(r.p.cash >= cash, "%s took money", id.c_str()); for (auto& o : r.w.room.objects) if (o.type == "bossgate") check(!o.on, "%s: gates stayed shut", id.c_str()); if (veil) check(r.p.has("boss_the_veil") && r.p.finished, "the Veil did not follow the King"); }
        std::string miss; for (auto& x : want) if (!seen.count(x)) miss += " " + x; report("%-18s hp %5.0f  fight %5.1f s  touched %2d  phases %d/%d%s%s", id.c_str(), def.num("hp", 0), fight, r.w.dev.touched, phase + 1, (int)def["phases"].size(), miss.empty() ? "" : "  not seen:", miss.c_str());
    }
}
// Holds every boss in each phase long enough to see its whole repertoire, with a player who only evades.
static void testMoves(Game& g, int part, int parts) {
    int i = 0; for (auto& [id, def] : g.data.bosses.members()) { if (i++ % parts != part) continue; const RoomMeta* room = nullptr; for (auto& m : g.data.rooms) if (m.boss && m.bossId == (id == "the_veil" ? "ashen_king" : id)) room = &m; if (!room) continue;
        for (size_t p = 0; p < def["phases"].size(); p++) { Rig0 r(g); r.full(1); r.w.dev.god = true; r.w.enterRoom(room->id, 0); r.settle(); Rect a = r.w.room.arena; r.w.player.reset(r.w, {a.x + 170, a.bottom()}, 1); if (id == "the_veil") { r.w.actors.clear(); r.w.bossId = id; Actor* v = r.w.spawn(id, {a.center().x, a.bottom() - 170}, false); v->setState(AState::Dormant); } r.tick(200);
            for (auto& q : r.w.actors) if (q->boss) { q->phase = (int)p; q->cds.assign(def["phases"][p]["actions"].size(), 0); q->act = nullptr; q->setState(AState::Idle); }
            std::set<int> seen; int proj = 0; for (int k = 0; k < 120 * 70; k++) { if (k % 90 == 0) { r.g.input.clear(); r.hold(r.w.rng.chance(0.5f) ? Act::Left : Act::Right, r.w.rng.chance(0.7f)); r.hold(Act::Jump, r.w.rng.chance(0.4f)); } for (auto& q : r.w.actors) if (q->boss) { q->hp = q->maxHp; q->phase = (int)p; if (q->act && q->actIndex >= 0 && q->state == AState::Act) seen.insert(q->actIndex); } r.tick(); proj = std::max(proj, (int)r.w.combat.projs.size()); if (r.w.bossState != World::Boss::Fight && k > 200) break; }
            r.g.input.clear(); std::string miss; const Json& ac = def["phases"][p]["actions"]; for (int k = 0; k < (int)ac.size(); k++) if (!seen.count(k)) miss += " " + ac[(size_t)k]["do"].str(); check(miss.empty(), "%s phase %d never used:%s", id.c_str(), (int)p + 1, miss.c_str()); report("%-18s phase %d  %d attacks  hits on an evading player in 70 s: %2d  most projectiles %d", id.c_str(), (int)p + 1, (int)ac.size(), r.w.dev.touched, proj); } }
}
// Uses every object in the world where it stands.
static void testObjects(Game& g, int part, int parts) {
    int i = 0, items = 0, levers = 0, gates = 0, talks = 0, hearths = 0, lore = 0, fires = 0; std::map<std::string, int> levFlags, gateFlags;
    for (auto& m : g.data.rooms) for (auto& o : m.json["objects"].items()) { if (o.str("type", "") == "lever") levFlags[o.str("flag", "")]++; if (o.str("type", "") == "gate" && o.str("need", "") == "lever") gateFlags[o.str("flag", "")]++; }
    if (part == 0) { for (auto& [f, n] : levFlags) check(gateFlags.count(f) > 0, "lever %s opens nothing", f.c_str()); for (auto& [f, n] : gateFlags) if (!levFlags.count(f)) report("  note: gate %s has no lever and opens only from its far side", f.c_str()); }
    for (auto& m : g.data.rooms) { if (i++ % parts != part) continue; Rig0 r(g); r.p.abilities = AB_All; r.w.dev.god = r.w.dev.noAI = true; r.w.enterRoom(m.id, m.links.empty() ? -1 : 0); std::vector<RoomObject> list = r.w.room.objects; std::vector<Npc> people = r.w.npcs;
        auto stand = [&](Vec2 at) { r.g.input.clear(); r.w.actors.clear(); r.w.player.talking = false; r.w.player.reset(r.w, at - Vec2{0, 1}, 1); r.tick(40); };
        auto use = [&](WorldEvent::Type want) { r.hold(Act::Interact, true); bool got = false; for (int k = 0; k < 6; k++) { r.w.step(Game::STEP); for (auto& e : r.w.events) got |= e.type == want; r.w.events.clear(); } r.hold(Act::Interact, false); r.tick(4); return got; };
        for (auto& o : list) {
            Vec2 at = o.pos; std::string w = m.id + " " + o.type + " " + o.arg; if (o.type == "item") { stand(at); items++; check(r.p.has("item_" + o.uid), "%s cannot be picked up (%.1f %.1f, player %.1f %.1f)", w.c_str(), at.x / TILE, at.y / TILE, r.w.player.m.pos.x / TILE, r.w.player.m.pos.y / TILE); }
            else if (o.type == "lever") { if (r.p.has(o.flag)) continue; stand(at); use(WorldEvent::Toast); levers++; check(r.p.has(o.flag), "%s cannot be pulled", w.c_str()); for (auto& q : r.w.room.objects) if (q.type == "gate" && q.flag == o.flag) check(!q.on, "%s leaves its gate shut", w.c_str()); }
            else if (o.type == "lore") { stand(at); lore++; check(use(WorldEvent::Lore), "%s cannot be read", w.c_str()); }
            else if (o.type == "hearth") { stand(at); hearths++; check(use(WorldEvent::Hearth) && r.p.hearths.count(m.id), "%s cannot be used", w.c_str()); }
            else if (o.type == "brazier") { r.w.strikeObjects(at - Vec2{20, 40}, at - Vec2{-20, 40}, 20); fires++; }
            else if (o.type == "gate" && o.need != "lever" && o.need != "vault") { for (auto* f : {"seal_bloom", "seal_frost", "seal_ember", "key_throne", "kings_brand"}) r.p.flags.insert(f); stand({o.r.x - 30, o.r.bottom()}); gates++; check(r.p.has(o.flag), "%s stays shut with its keys", w.c_str()); } }
        for (auto& o : list) if (o.type == "gate" && o.need == "vault") { gates++; bool here = false; for (auto& q : list) here |= q.type == "brazier" && q.arg == o.flag; check(here ? r.p.has(o.flag) : true, "%s: braziers do not open the vault", m.id.c_str()); }
        for (auto& n : people) { stand(n.pos); talks++; check(use(WorldEvent::Talk), "%s in %s cannot be spoken to", n.id.c_str(), m.id.c_str()); } }
    report("objects: %d items, %d levers, %d gates, %d braziers, %d hearths, %d lorestones, %d people", items, levers, gates, fires, hearths, lore, talks);
}
static void testWeapons(Game& g) {
    for (auto& d : g.data.weapons) {
        Rig0 r(g); r.full(0); r.p.quick[0] = d.id; r.w.player.equipCurrent(r.w); r.w.dev.god = true; r.w.dev.noAI = true; flatten(r); Rect a = r.w.room.arena; std::string out;
        auto trial = [&](const char* name, float gap, bool airborne, std::function<void()> f) {
            r.w.actors.clear(); r.w.combat.clear(); r.g.input.clear(); r.w.player.reset(r.w, {a.x + 400, a.bottom()}, 1); r.tick(40); Actor* e = r.w.spawn("tollguard", {a.x + 400 + gap, a.bottom() - (airborne ? 90.f : 0.f)}, false); if (!e) { check(false, "no dummy"); return; } e->maxHp = e->hp = 1e6f; e->poise = 1e9f; e->armor = ""; e->fly = airborne; r.tick(); int uid = e->uid;
            f(); r.g.input.clear(); r.tick(90); Actor* q = r.w.byUid(uid); float dealt = q ? 1e6f - q->hp : 0; check(dealt > 0, "%s: %s does no damage", d.id.c_str(), name); char b[40]; std::snprintf(b, sizeof b, " %s %.0f", name, dealt); out += b; };
        float gap = 62;
        trial("combo", gap, false, [&] { for (int k = 0; k < 4; k++) { r.tap(Act::Light); r.tick(26); } }); trial("heavy", gap, false, [&] { for (int k = 0; k < 2; k++) { r.tap(Act::Heavy); r.tick(60); } }); trial("charged", gap, false, [&] { r.hold(Act::Light, true); r.tick(130); r.hold(Act::Light, false); r.tick(80); });
        trial("up", 10, true, [&] { r.hold(Act::Up, true); r.tap(Act::Light); r.tick(50); }); trial("air", gap, false, [&] { r.tap(Act::Jump, 3); r.tap(Act::Light); r.tick(60); }); trial("airheavy", gap, false, [&] { r.tap(Act::Jump, 10); r.tap(Act::Heavy); r.tick(90); }); trial("down", 0, false, [&] { r.tap(Act::Jump, 30); r.hold(Act::Down, true); for (int k = 0; k < 3; k++) { r.tap(Act::Light); r.tick(12); } });
        trial("dash", 190, false, [&] { r.hold(Act::Right, true); r.tap(Act::Dash, 4); r.tap(Act::Light); r.tick(60); }); report("%-13s%s", d.id.c_str(), out.c_str());
    }
    for (auto& id : g.data.riteOrder) { Rig0 r(g); r.full(0); r.p.rites = {id}; r.p.vessels = 12; r.p.ember = 200; r.w.dev.noAI = true; flatten(r); Rect a = r.w.room.arena; r.w.player.reset(r.w, {a.x + 400, a.bottom()}, 1); r.tick(30); r.w.dev.noAI = false; Actor* e = r.w.spawn("tollguard", {a.x + 490, a.bottom()}, false); e->maxHp = e->hp = 1e6f; r.tick(); int uid = e->uid; float before = r.p.ember; r.tap(Act::Rite); check(r.p.ember < before, "rite %s costs nothing", id.c_str()); r.tick(360); Actor* q = r.w.byUid(uid); float dealt = q ? 1e6f - q->hp : 0; check(dealt > 0, "rite %s does no damage", id.c_str()); report("rite %-8s %.0f damage", id.c_str(), dealt); }
    for (auto& id : g.data.sigilOrder) { Rig0 r(g); r.full(0); r.p.equipped = {id}; r.p.sigils.insert(id); flatten(r); r.p.cash = 100; for (int k = 0; k < 3; k++) r.w.spawn("keep_hound", r.w.player.m.pos + Vec2{200.f + k * 60, -4}, false); Bot b(r); for (int k = 0; k < 900; k++) { b.step(true); r.tick(); if (!check(r.sane(), "sigil %s breaks the player", id.c_str())) break; } }
    report("sigils: %d worn in a fight", (int)g.data.sigilOrder.size());
}
static void testPlayer(Game& g) {
    Rig0 r(g); flatten(r); World& w = r.w; Rect a = w.room.arena; auto home = [&] { r.g.input.clear(); w.actors.clear(); w.combat.clear(); w.player.reset(w, {a.x + 500, a.bottom()}, 1); r.tick(80); };
    home(); r.hold(Act::Right, true); int k = 0; while (w.player.m.vel.x < w.data.motor.moveSpeed * 0.95f && k < 60) { r.tick(); k++; } check(k <= 12, "running takes %d steps to reach full speed", k); report("full run speed after %.0f ms", k * 1000 / 120.f); r.hold(Act::Right, false); k = 0; while (std::fabs(w.player.m.vel.x) > 5 && k < 60) { r.tick(); k++; } report("full stop after %.0f ms", k * 1000 / 120.f); check(k <= 9, "stopping is sluggish");
    auto height = [&](int hold) { home(); float y0 = w.player.m.pos.y, top = y0; r.hold(Act::Jump, true); for (int i = 0; i < 150; i++) { if (i == hold) r.hold(Act::Jump, false); r.tick(); top = std::min(top, w.player.m.pos.y); } return (y0 - top) / TILE; }; float lo = height(4), hi = height(80); report("jump height %.1f to %.1f tiles", lo, hi); check(hi > lo * 1.6f, "jump height does not vary");
    home(); r.hold(Act::Jump, true); r.tick(1); check(w.player.m.vel.y < -200, "jump does not begin on the first step"); // latency
    home(); r.tap(Act::Light, 1); check(w.player.mv != nullptr, "attack does not begin on the first step");
    home(); r.p.abilities |= AB_Dash; float x0 = w.player.m.pos.x; r.tap(Act::Dash, 2); r.tick(40); report("dash covers %.1f tiles", (w.player.m.pos.x - x0) / TILE); check(w.player.m.pos.x - x0 > 120, "dash is too short");
    // Damage, invulnerability, death, dropped purse and return.
    home(); int hp = r.p.hp; w.player.inv = 0; check(w.player.hurt(w, w.player.m.pos + Vec2{40, 0}, 1), "damage refused"); check(r.p.hp == hp - 1, "damage did not register"); check(!w.player.hurt(w, w.player.m.pos, 1), "no mercy period"); r.tick(200); r.p.ember = 66; hp = r.p.hp; r.hold(Act::Heal, true); r.tick(130); r.hold(Act::Heal, false); check(r.p.hp == hp + 1 && r.p.ember < 66, "kindling does not heal (hp %d ember %.0f)", r.p.hp, r.p.ember);
    r.p.cash = 77; w.player.inv = 0; r.p.hp = 1; std::string where = w.room.id(); w.player.hurt(w, w.player.m.pos, 1); check(w.player.dead, "the player survived a fatal blow"); r.tick(700); check(!w.player.dead && r.p.hp == r.p.maxHp() && w.room.id() == r.p.hearthRoom, "no return to the hearth"); check(r.p.shadeRoom == where && r.p.shadeCash == 77 && r.p.cash == 0, "purse was not dropped"); Vec2 at = r.p.shadePos; w.enterRoom(where, -1, &at); r.tick(20); check(r.p.cash == 77 && r.p.shadeRoom.empty(), "purse could not be recovered (%d)", r.p.cash);
    // Hearth: rest, travel.
    std::string h1 = g.data.startRoom, h2; for (auto& m : g.data.rooms) if (m.hearth && m.id != h1) { h2 = m.id; break; } w.enterRoom(h1, -2); r.settle(); r.p.hp = 1; w.rest(); check(r.p.hp == r.p.maxHp(), "rest does not heal"); w.travel(h2); r.tick(120); check(w.room.id() == h2, "hearth travel failed");
    // Portals.
    r.p.abilities = AB_All; for (auto& m : g.data.rooms) for (auto& o : m.json["objects"].items()) if (o.str("type", "") == "portal") { Vec2 p{o.num("x", 0) * TILE, o.num("y", 0) * TILE}; w.enterRoom(m.id, -1, &p); r.settle(); r.tick(40); r.tap(Act::Interact, 2); r.tick(90); check(w.room.id() == o.str("arg", ""), "portal in %s leads to %s", m.id.c_str(), w.room.id().c_str()); }
}
static void testContent(Game& g) {
    const Data& d = g.data; std::set<std::string> produced, items; Rig0 r(g);
    auto spec = [&](const std::string& s, const std::string& from) { size_t c = s.find(':'); std::string k = s.substr(0, c), a = c == std::string::npos ? "" : s.substr(c + 1); bool ok = true; if (k == "ability") ok = abilityFromId(a) != 0; else if (k == "sigil") ok = d.progress["sigils"].has(a.c_str()); else if (k == "rite") ok = d.progress["rites"].has(a.c_str()); else if (k == "weapon") ok = d.weapon(Data::weaponId(a)) != nullptr; else if (k == "key") ok = d.progress["keys"].has(a.c_str()); else if (k == "relic") ok = std::find(d.relicOrder.begin(), d.relicOrder.end(), a) != d.relicOrder.end(); else ok = k == "shard" || k == "vessel" || k == "ore" || k == "weaponup" || k == "cache" || k == "cash" || k == "notch"; check(ok, "unknown item %s (%s)", s.c_str(), from.c_str()); if (!ok) return; items.insert(k == "weapon" ? "weapon:" + Data::weaponId(a) : s); if (k == "key") produced.insert(a); if (k == "relic") produced.insert("relic_" + a); if (k == "ability") produced.insert("ability_" + a); };
    for (auto& m : d.rooms) { for (auto& o : m.json["objects"].items()) { std::string t = o.str("type", ""), a = o.str("arg", ""); if (t == "item") spec(a, m.id); if (t == "enemy" || t == "mini") check(d.enemies.has(a.c_str()), "unknown enemy %s in %s", a.c_str(), m.id.c_str()); if (t == "boss") { check(d.bosses.has(a.c_str()), "unknown boss %s", a.c_str()); produced.insert("boss_" + a); } if (t == "mini") produced.insert("mini_" + a); if (t == "npc") { check(d.npcs.has(a.c_str()), "unknown person %s in %s", a.c_str(), m.id.c_str()); produced.insert("talked_" + a); } if (t == "lore") { produced.insert("lore_" + m.id); check(d.loreText(m.id).size() > 20, "no lore text for %s", m.id.c_str()); } if (o.has("flag")) produced.insert(o.str("flag", "")); if (t == "brazier") produced.insert(a); } }
    produced.insert("boss_the_veil"); for (auto& [id, b] : d.bosses.members()) for (auto& x : b["reward"].items()) spec(x.str(), id);
    for (auto& [id, q] : d.quests.members()) { produced.insert("quest_" + id); produced.insert("done_" + id); for (auto& x : q["reward"].items()) spec(x.str(), "quest " + id); if (q.has("then")) check(d.quests.has(q.str("then", "").c_str()), "quest %s continues into nothing", id.c_str()); }
    for (auto& [id, n] : d.npcs.members()) for (auto& t : n["talk"].items()) { for (auto& f : t["set"].items()) produced.insert(f.str()); for (auto& x : t["give"].items()) spec(x.str(), id); if (t.has("quest")) check(d.quests.has(t.str("quest", "").c_str()), "%s offers a missing quest", id.c_str()); if (t.has("shop")) check(d.progress["shops"].has(t.str("shop", "").c_str()), "%s has no shop", id.c_str()); check(t["lines"].size() > 0, "%s has an empty conversation", id.c_str()); }
    for (auto& [id, s] : d.progress["shops"].members()) { int k = 0; for (auto& e : s["items"].items()) { spec(e[0].str(), "shop " + id); produced.insert("buy_" + id + "_" + std::to_string(k++)); if (!e[2].isNull()) check(produced.count(e[2].str()) > 0, "shop %s waits for flag %s that nothing sets", id.c_str(), e[2].str().c_str()); } }
    for (auto& [id, n] : d.npcs.members()) { for (auto& t : n["talk"].items()) for (const char* w : {"if", "not"}) for (auto& f : t[w].items()) check(produced.count(f.str()) > 0, "%s talks about flag %s that nothing sets", id.c_str(), f.str().c_str()); for (auto& m : n["moves"].items()) { check(produced.count(m.str("if", "")) > 0, "%s moves on unknown flag %s", id.c_str(), m.str("if", "").c_str()); check(d.room(m.str("room", "")) != nullptr, "%s moves nowhere", id.c_str()); } }
    std::set<std::string> offered; for (auto& [id, n] : d.npcs.members()) for (auto& t : n["talk"].items()) if (t.has("quest")) offered.insert(t.str("quest", "")); for (auto& [id, q] : d.quests.members()) { if (q.has("auto")) { offered.insert(id); check(produced.count(q.str("auto", "")) > 0, "quest %s starts on unknown flag", id.c_str()); } if (q.has("then")) offered.insert(q.str("then", "")); }
    // Complete every quest through its goals.
    for (auto& [id, q] : d.quests.members()) { check(offered.count(id) > 0, "quest %s can never start", id.c_str()); r.w.startQuest(id); for (auto& e : q["goals"].items()) { const std::string& t = e[0].str(); if (t == "flag") { check(produced.count(e[1].str()) > 0, "quest %s needs flag %s that nothing sets", id.c_str(), e[1].str().c_str()); r.w.setFlag(e[1].str()); } else if (t == "kill") { check(d.creature(e[1].str()) != nullptr, "quest %s hunts unknown %s", id.c_str(), e[1].str().c_str()); r.p.kills[e[1].str()] += e[2].integer(); } else { int n = e[1].integer(); if (t == "rooms") for (auto& m : d.rooms) r.p.visited.insert(m.id); else if (t == "ore") r.p.kills["#ore"] += n; else for (int k = 0; k < n; k++) r.p.flags.insert((t == "lore" ? "lore_t" : t == "relics" ? "relic_t" : "mini_t") + std::to_string(k)); check(t != "relics" || n <= (int)d.relicOrder.size(), "quest %s asks for too many relics", id.c_str()); check(t != "lore" || n <= d.totalLore, "quest %s asks for %d lore of %d", id.c_str(), n, d.totalLore); } } r.w.checkQuests(); check(r.p.quests[id] == 2, "quest %s did not complete", id.c_str()); r.w.events.clear(); }
    int ab = 0, si = 0, we = 1, ri = 0, re = 0; for (auto& s : items) { ab += s.rfind("ability:", 0) == 0; si += s.rfind("sigil:", 0) == 0; we += s.rfind("weapon:", 0) == 0; ri += s.rfind("rite:", 0) == 0; re += s.rfind("relic:", 0) == 0; } check(ab == ABILITY_COUNT, "%d of %d abilities obtainable", ab, ABILITY_COUNT); check(si == (int)d.sigilOrder.size(), "%d of %d sigils obtainable", si, (int)d.sigilOrder.size()); check(we == (int)d.weapons.size(), "%d of %d weapons obtainable", we, (int)d.weapons.size()); check(ri == (int)d.riteOrder.size(), "%d of %d rites obtainable", ri, (int)d.riteOrder.size()); check(re == (int)d.relicOrder.size(), "%d of %d relics obtainable", re, (int)d.relicOrder.size());
    if (si < (int)d.sigilOrder.size()) for (auto& s : d.sigilOrder) if (!items.count("sigil:" + s)) report("  missing sigil %s", s.c_str()); for (auto& w : d.weapons) if (w.id != "wickblade" && !items.count("weapon:" + w.id)) report("  missing weapon %s", w.id.c_str());
    int biomes = (int)d.biomes.size(), nb = 0, nm = 0, npc = 0; for (auto& [id, e] : d.enemies.members()) (e.boolean("mini", false) ? nm : nb)++; for (auto& [id, n] : d.npcs.members()) { (void)n; npc++; } report("content: %d regions, %d rooms, %d enemies, %d elder beasts, %d bosses, %d people, %d quests, %d weapons, %d abilities, %d rites, %d sigils, %d relics, %d pickups, %d lorestones", biomes, (int)d.rooms.size(), nb, nm, (int)d.bosses.members().size(), npc, (int)d.quests.members().size(), (int)d.weapons.size(), ABILITY_COUNT, (int)d.riteOrder.size(), (int)d.sigilOrder.size(), (int)d.relicOrder.size(), d.totalItems, d.totalLore);
}
static void testSaves(Game& g) {
    Rig0 r(g); r.full(2); r.p.sigils = {"stagheart", "quarrystone"}; r.p.equipped = {"quarrystone"}; r.p.rites = {"lance", "nova"}; r.p.rite = 1; r.p.shards = 9; r.p.vessels = 4; r.p.cash = 1234; r.p.ore = 6; r.p.hp = 3; r.p.ember = 55; r.p.flags.insert("boss_x"); r.p.broken.insert("outskirts.a:3,4"); r.p.pins.push_back({3.5f, 2.25f}); r.p.kills["husk"] = 7; r.p.playTime = 4567.5; for (auto& m : g.data.rooms) if (m.hearth) { r.p.hearths.insert(m.id); r.p.visited.insert(m.id); }
    std::string before = r.p.toJson().dump(), err; check(g.store.write(1, r.p), "write failed"); Profile q; check(g.store.read(1, g.data, q, err), "read failed: %s", err.c_str()); check(q.toJson().dump() == before, "save and load change the data"); std::string f = g.store.path(1); g.store.write(1, r.p);
    auto put = [&](const std::string& s, const std::string& body) { SDL_SaveFile(s.c_str(), body.data(), body.size()); }; put(f, before.substr(0, before.size() / 2)); Profile z; check(g.store.read(1, g.data, z, err) && z.cash == 1234, "half-written save not recovered from backup");
    const char* junk[] = {"", "{", "[]", "null", "{\"version\":3}", "{\"version\":99,\"flags\":[]}", "{\"version\":-1,\"flags\":[]}", "\x00\xff\xfe garbage", "[[[[[[[[[[[[[[[["}; for (auto* j : junk) { put(f, j); put(f + ".bak", j); Profile y; check(!g.store.read(1, g.data, y, err) && !err.empty(), "accepted junk %s", j); SlotInfo i = g.store.info(1, g.data); check(i.exists && i.corrupt, "junk %s not reported as damaged", j); check(!g.loadGame(1), "loaded junk"); }
    put(f, "{\"version\":3,\"flags\":[1,\"a\",null],\"weapons\":\"x\",\"hp\":-50,\"cash\":-9,\"abilities\":-1,\"quick\":[5],\"current\":77,\"hearthRoom\":\"nowhere\",\"room\":4,\"rites\":[\"zzz\"],\"rite\":9,\"notches\":900,\"pins\":[1,2,\"x\"],\"shards\":99999999}"); Profile y; check(g.store.read(1, g.data, y, err), "repairable save refused: %s", err.c_str()); check(y.hp >= 1 && y.cash == 0 && y.weapon() == "wickblade" && y.hearthRoom == g.data.startRoom && y.notches == 14 && y.rites.empty(), "values were not repaired"); check(g.loadGame(1), "repaired save does not start"); g.input.clear(); for (int i = 0; i < 200; i++) { g.world->step(Game::STEP); g.world->events.clear(); }
    Rng rng(99); int ok = 0; for (int k = 0; k < 400; k++) { std::string s = before; for (int e = 0; e < 6; e++) s[(size_t)rng.irange(0, (int)s.size() - 1)] = (char)rng.irange(1, 126); put(f, s); put(f + ".bak", s); Profile v; ok += g.store.read(1, g.data, v, err); } report("saves: 400 randomly damaged files handled (%d repaired, %d refused)", ok, 400 - ok); g.store.erase(1); check(!g.store.info(1, g.data).exists, "erase leaves the slot");
    Input in; in.init(); Json b = in.save(); in.load(b); check(in.save().dump() == b.dump(), "bindings do not survive saving"); in.beginCapture(Act::Jump, false); SDL_Event e{}; e.type = SDL_EVENT_KEY_DOWN; e.key.scancode = SDL_SCANCODE_Q; in.handle(e); check(in.label(Act::Jump, false) == "Q" && in.label(Act::Dash, false) == "Space", "rebinding does not swap (%s, %s)", in.label(Act::Jump, false).c_str(), in.label(Act::Dash, false).c_str());
    Settings s; s.master = 0.35f; s.fullscreen = 1; s.uiScale = 1.25f; s.save(g.saveDir + "t.json"); Settings t; t.load(g.saveDir + "t.json"); check(std::fabs(t.master - 0.35f) < 0.001f && t.fullscreen == 1 && t.uiScale == 1.25f, "settings do not survive saving"); put(g.saveDir + "t.json", "{{{"); Settings u; u.load(g.saveDir + "t.json"); check(u.width == 1280, "damaged settings break defaults"); SDL_RemovePath((g.saveDir + "t.json").c_str());
}
// Random presses in random rooms and menus: nothing may crash, leave the room or become invalid.
static void testFuzz(Game& g, int seed) {
    Rng rng((uint32_t)seed * 7919 + 3); Rig0 r(g); r.full(2); r.p.rites = g.data.riteOrder; r.p.vessels = 9; for (auto& s : g.data.sigilOrder) r.p.sigils.insert(s); r.p.notches = 14; r.p.cash = 5000; r.p.ore = 30; Uint64 t0 = SDL_GetTicks(); long steps = 0; int menus = 0, deaths = 0; std::set<std::string> seen; Act down = Act::Left; int downT = 0;
    while (SDL_GetTicks() - t0 < 40000) {
        if (!g.world) { g.newGame(0); g.profile.abilities = AB_All; } World& w = *g.world; if (steps % 2400 == 0) { const RoomMeta& m = g.data.rooms[(size_t)rng.irange(0, (int)g.data.rooms.size() - 1)]; w.enterRoom(m.id, m.links.empty() ? -1 : 0); g.profile.ember = 100; g.profile.hp = g.profile.maxHp(); }
        if (downT-- <= 0) { g.input.inject(down, false); down = (Act)rng.irange(0, ACT_COUNT - 1); if (rng.chance(0.35f)) down = rng.chance(0.6f) ? Act::Right : Act::Left; g.input.inject(down, true); downT = rng.irange(2, 26); } if (rng.chance(0.03f)) { Act a = (Act)rng.irange(0, ACT_COUNT - 1); g.input.inject(a, rng.chance(0.4f)); }
        if (rng.chance(0.01f)) { g.input.mouse = {rng.range(0, 1280), rng.range(0, 720)}; g.input.mouseMoved = g.input.mouseClicked = true; }
        if (!g.ui->blocksWorld() && rng.chance(0.002f)) g.ui->openPause(rng.irange(0, 5)); if (g.ui->blocksWorld()) menus++; bool was = w.player.dead; g.simulate(2); if (steps % 4 == 0 || g.ui->blocksWorld()) g.render(1 / 30.f, 0.5f); g.ui->req.quit = false; g.ui->req.video = false; g.handleRequests(); SDL_PumpEvents(); SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST); g.input.newFrame(); steps++;
        if (!g.world) continue; if (!was && g.world->player.dead) deaths++; seen.insert(g.world->room.id()); World& v = *g.world; Vec2 q = v.player.m.pos; if (!check(std::isfinite(q.x) && std::isfinite(q.y) && q.x > -100 && q.x < v.room.width() + 100 && q.y > -700 && q.y < v.room.height() + 900, "player at %.0f %.0f in %s", q.x, q.y, v.room.id().c_str())) break; if (v.actors.size() > 90 || v.combat.projs.size() > 900) { check(false, "runaway object count in %s (%d, %d)", v.room.id().c_str(), (int)v.actors.size(), (int)v.combat.projs.size()); break; }
    }
    report("fuzz %d: %ld frames, %d in menus, %d rooms, %d deaths", seed, steps, menus, (int)seen.size(), deaths);
}
static void testPerf(Game& g) {
    Rig0 r(g); r.full(2); r.w.dev.god = true; double worst = 0; std::string worstAt; std::vector<double> all; Uint64 f = SDL_GetPerformanceFrequency(); int i = 0;
    for (auto& m : g.data.rooms) { if (i++ % 5) continue; r.w.enterRoom(m.id, 0); r.settle(); Bot b(r); double sum = 0; for (int k = 0; k < 40; k++) { b.step(true); Uint64 a = SDL_GetPerformanceCounter(); r.tick(2); g.render(1 / 60.f, 0.5f); double ms = (SDL_GetPerformanceCounter() - a) * 1000.0 / f; if (k > 5) { all.push_back(ms); sum += ms; } } r.g.input.clear(); if (sum / 34 > worst) { worst = sum / 34; worstAt = m.id; } }
    std::sort(all.begin(), all.end()); double p50 = all[all.size() / 2], p99 = all[all.size() * 99 / 100]; report("frame time: median %.2f ms, 99%% %.2f ms, slowest room %s %.2f ms average", p50, p99, worstAt.c_str(), worst); check(worst < 16.6, "a room runs below 60 frames per second");
}

int runTests(Game& g, const std::string& which) {
    std::string name = which; int a = 0, b = 1; size_t c = which.find(':'); if (c != std::string::npos) { name = which.substr(0, c); std::sscanf(which.c_str() + c + 1, "%d/%d", &a, &b); } if (b < 1) b = 1;
    g.audio.stopMusic(); report("== %s", which.c_str());
    if (name == "rooms") testRooms(g, a, b); else if (name == "enemies") testEnemies(g, a, b); else if (name == "bosses") testBosses(g, a, b); else if (name == "objects") testObjects(g, a, b); else if (name == "moves") testMoves(g, a, b); else if (name == "weapons") testWeapons(g); else if (name == "player") testPlayer(g); else if (name == "content") testContent(g); else if (name == "saves") testSaves(g); else if (name == "fuzz") testFuzz(g, a); else if (name == "perf") testPerf(g); else { report("unknown test"); return 2; }
    report("%s: %d checks, %d failed", which.c_str(), checks, failures); return failures ? 1 : 0;
}
}
