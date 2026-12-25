#include "game/World.h"

// ---- Session ------------------------------------------------------------------------------------
void World::begin() {
    player.anim.load(data.playerAnim); player.equipCurrent(*this);
    if (pf.hearthRoom.empty()) pf.hearthRoom = data.startRoom;
    pf.hp = std::clamp(pf.hp, 1, pf.maxHp()); pendingRespawn = false; transT = 0; fade = 1; transDir = -1;
    enterRoom(pf.hearthRoom, -2); if (pf.quests.empty() && !pf.has("talked_maerin")) toast("Move with " + input.prompt(Act::Left) + " / " + input.prompt(Act::Right) + ", jump with " + input.prompt(Act::Jump), 59);
}
void World::enterRoom(const std::string& id, int door, const Vec2* at, int facing) {
    const RoomMeta* meta = data.room(id); if (!meta) { SDL_Log("missing room %s", id.c_str()); return; }
    std::string oldBiome = room.meta ? room.meta->biome : "";
    room.load(data, *meta); pf.room = id; bool first = pf.visited.insert(id).second;
    for (auto it = pf.broken.lower_bound(id + ":"); it != pf.broken.end() && it->rfind(id + ":", 0) == 0; ++it) { int x = 0, y = 0; if (std::sscanf(it->c_str() + id.size() + 1, "%d,%d", &x, &y) == 2) room.grid.set(x, y, Tile::Empty); }
    actors.clear(); born.clear(); npcs.clear(); pickups.clear(); combat.clear(); fx.clear(); bossState = Boss::None; bossId.clear(); darkness = worldSwap = windT = 0; focusObj = focusNpc = -1; hitstop = slowmo = 0; frozen.clear(); freezeT = 0;
    applyRoomFlags();
    Vec2 feet{room.width() / 2, 100}; int face = facing;
    if (at) feet = *at;
    else if (door >= 0) {
        feet = room.arrival(door, face); const Door& d = room.doors[(size_t)std::min(door, (int)room.doors.size() - 1)];
        // Arriving from beneath a slam floor: the floor is already broken from this side.
        for (int y = (int)(d.r.y / TILE); y < (int)(d.r.bottom() / TILE); y++) for (int x = (int)(d.r.x / TILE); x < (int)(d.r.right() / TILE); x++) if (room.grid.at(x, y) == Tile::BreakSlam) { room.grid.set(x, y, Tile::Empty); pf.broken.insert(id + ":" + std::to_string(x) + "," + std::to_string(y)); }
        // A gate that "opens from the other side" gives way to anyone who comes from there.
        for (auto& o : room.objects) if (o.type == "gate" && o.on && o.r.inflated(TILE * 2).overlaps(d.r)) { room.setGate(o, false); pf.flags.insert(o.flag); events.push_back({WorldEvent::Toast, "A way back has been opened.", "", 53}); }
        if (d.dir == 'U' || d.dir == 'D') face = player.m.facing;
    } else for (auto& o : room.objects) if (o.type == "hearth") feet = o.pos + Vec2{-52, 0};
    spawnRoom(); view.load(gfx, room); player.reset(*this, feet, face);
    if (door >= 0 && room.doors[(size_t)std::min(door, (int)room.doors.size() - 1)].dir == 'D') player.m.bounce(0);
    cam.setBounds({0, 0, room.width(), room.height()}); cam.snap(player.m.pos);
    if (first || oldBiome != meta->biome) { if (oldBiome != meta->biome) events.push_back({WorldEvent::Area, room.biome->name, meta->name}); else events.push_back({WorldEvent::Banner, meta->name, ""}); }
    audio.ambience(room.biome->ambience); if (bossState == Boss::None || bossState == Boss::Waiting) audio.music(room.biome->id, true);
    if (first) checkQuests();
}
void World::applyRoomFlags() {
    for (auto& o : room.objects) {
        if (o.type == "gate") room.setGate(o, !pf.has(o.flag));
        else if (o.type == "bossgate") room.setGate(o, false);
        else if (o.type == "lever") o.on = pf.has(o.flag);
        else if (o.type == "brazier") o.on = pf.has(o.arg);
        else if (o.type == "item") o.gone = pf.has("item_" + o.uid);
        else if (o.type == "hearth") o.on = pf.hearths.count(room.id()) > 0;
        else if (o.type == "lore") o.on = pf.has("lore_" + room.id());
    }
}
void World::spawnRoom() {
    for (size_t i = 0; i < room.objects.size(); i++) {
        auto& o = room.objects[i];
        if (o.type == "enemy") { const Json* d = data.creature(o.arg); if (!d) { SDL_Log("unknown enemy %s", o.arg.c_str()); continue; } int pack = d->integer("pack", 1); for (int k = 0; k < pack; k++) spawn(o.arg, o.pos + Vec2{(k - (pack - 1) / 2.f) * 34, 0}, false); }
        else if (o.type == "mini" && !pf.has("mini_" + o.arg)) spawn(o.arg, o.pos, false);
        else if (o.type == "boss") {
            const Json& def = data.bosses[o.arg]; int cx = (int)(room.arena.center().x / TILE), fl = (int)(room.arena.bottom() / TILE + 0.5f);
            for (auto& p : def["arena"].items()) for (int k = 0; k < p[2].integer(); k++) room.grid.set(cx + p[0].integer() + k, fl - p[1].integer(), Tile::OneWay);
            if (pf.has("boss_" + o.arg)) continue;
            bossId = o.arg; bossMini = false; bossState = Boss::Waiting; int n = def.integer("bodies", 1);
            for (int k = 0; k < n; k++) { Vec2 at = o.pos + Vec2{(k - (n - 1) / 2.f) * 150, 0}; const std::string mv = def.str("move", ""); if (mv == "hover" || mv == "pendulum" || mv == "serpent") at.y -= 150; Actor* a = spawn(o.arg, at, false); a->setState(AState::Dormant); a->toward(player.m.pos); }
        } else if (o.type == "npc") {
            const Json& def = data.npcs[o.arg]; if (def.isNull()) continue;
            std::string where; bool dest = false; for (auto& m : def["moves"].items()) { if (m.str("room", "") == room.id()) dest = true; if (pf.has(m.str("if", ""))) where = m.str("room", ""); }
            if (where.empty() ? dest : where != room.id()) continue;
            Npc n; n.id = o.arg; n.def = &def; n.pos = o.pos; n.t = (float)i; Json d = Json::object(); d.set("art", def["art"]); Json sz = Json::array(); std::string plan = def["art"].str("plan", ""); sz.push(plan == "hopper" ? 40 : plan == "heavy" ? 64 : 38); sz.push(plan == "hopper" ? 38 : plan == "heavy" ? 84 : plan == "flyer" || plan == "construct" ? 44 : 68); d.set("size", sz); n.rig.init(gfx, "sprites/npc_" + o.arg + ".png", d); npcs.push_back(std::move(n));
        }
    }
    for (auto& a : born) actors.push_back(std::move(a));
    born.clear();
}
Actor* World::spawn(const std::string& id, Vec2 at, bool summon) {
    if (!data.creature(id)) { SDL_Log("unknown creature %s", id.c_str()); return nullptr; }
    auto a = std::make_unique<Actor>(); a->uid = nextUid++; a->summon = summon; a->init(*this, id, at); born.push_back(std::move(a)); return born.back().get();
}
void World::beginTransition(const std::string& r, int door) { if (transDir > 0) return; pendingRoom = r; pendingDoor = door; pendingRespawn = false; pendingHearth.clear(); transDir = 1; transT = 0.001f; }
void World::travel(const std::string& h) { if (transDir > 0 || !data.room(h)) return; pendingHearth = h; pendingRespawn = false; pendingRoom.clear(); transDir = 1; transT = 0.001f; sound("portal", player.m.pos, 0.8f); }
void World::respawn() { if (transDir > 0) return; pendingRespawn = true; pendingRoom.clear(); pendingHearth.clear(); transDir = 1; transT = 0.001f; }
void World::rest() {
    pf.hp = pf.maxHp(); pf.hearthRoom = room.id(); bool fresh = pf.hearths.insert(room.id()).second; player.spareUsed = false; player.regenT = 0;
    for (auto& o : room.objects) if (o.type == "hearth") { o.on = true; fx.ring(o.pos - Vec2{0, 24}, 10, 220, 0.7f, {1, 0.7f, 0.35f, 1}, 14); fx.burst(o.pos - Vec2{0, 30}, 26, 240, {1, 0.7f, 0.3f, 1}, Fx::Flame, 1.0f, 14, -160); }
    sound("hearth", player.m.pos, 0.9f); if (fresh) toast("Hearth kindled", 74);
    if (bossState == Boss::None || bossState == Boss::Waiting) { std::erase_if(actors, [](auto& a) { return !a->boss; }); combat.clear(); for (auto& o : room.objects) if (o.type == "enemy") { const Json* d = data.creature(o.arg); if (!d) continue; int pack = d->integer("pack", 1); for (int k = 0; k < pack; k++) spawn(o.arg, o.pos + Vec2{(k - (pack - 1) / 2.f) * 34, 0}, false); } else if (o.type == "mini" && !pf.has("mini_" + o.arg)) spawn(o.arg, o.pos, false); }
    saveRequested = true;
}

// ---- Fixed step ---------------------------------------------------------------------------------
void World::step(float dt) {
    pf.playTime += dt; saveT += dt; flashA = std::max(0.f, flashA - dt * 2.4f);
    // Screen transition: fade out, swap rooms, fade back in.
    if (transDir > 0) {
        transT += dt / 0.17f; fade = clamp01(transT);
        if (transT >= 1) {
            transDir = -1; std::string r = pendingRoom; Vec2 keep = player.m.vel;
            if (pendingRespawn) { bool died = player.dead; pf.hp = pf.maxHp(); if (died) pf.ember = std::min(pf.ember, 33.f); player.dead = false; player.spareUsed = false; enterRoom(pf.hearthRoom, -2); saveRequested = true; }
            else if (!pendingHearth.empty()) { pf.hearthRoom = pendingHearth; enterRoom(pendingHearth, -2); pf.hp = pf.maxHp(); saveRequested = true; }
            else if (pendingDoor == -3) { Vec2 at{room.width() / 2, 100}; const RoomMeta* m = data.room(r); for (auto& o : m->json["objects"].items()) if (o.str("type", "") == "portal") at = {o.num("x", 0) * TILE, o.num("y", 0) * TILE}; enterRoom(r, -1, &at, player.m.facing); }
            else { enterRoom(r, pendingDoor); char dir = room.doors.empty() ? 'L' : room.doors[(size_t)std::min(pendingDoor, (int)room.doors.size() - 1)].dir; if (dir == 'L' || dir == 'R') player.m.vel.x = keep.x; if (saveT > 45) saveRequested = true; }
            pendingRespawn = false; pendingHearth.clear(); pendingRoom.clear();
        }
    } else if (transDir < 0) { transT = std::max(0.f, transT - dt / 0.24f); fade = std::max(0.f, fade - dt / 0.24f); if (fade <= 0) { transDir = 0; transT = 0; } }

    if (hitstop > 0) { hitstop -= dt; cam.step(dt * 0.25f, player.m.pos, player.m.vel, player.m.facing, 0, player.m.grounded, {}, 0); return; }   // presses stay buffered in Input
    if (slowmo > 0) { slowmo -= dt; dt *= 0.32f; }
    time += dt; combatHeat = std::max(0.f, combatHeat - dt); darkness = std::max(0.f, darkness - dt); windT = std::max(0.f, windT - dt);
    if (freezeT > 0) { freezeT -= dt; if (freezeT <= 0) { for (auto& [x, y] : frozen) if (room.grid.at(x, y) == Tile::Ice) room.grid.set(x, y, Tile::Solid); frozen.clear(); } }
    if (worldSwap > 0) worldSwap = std::max(0.f, worldSwap - dt);
    room.step(dt); player.step(*this, dt);
    if (transDir > 0) { player.m.pos.x = clampf(player.m.pos.x, -50, room.width() + 50); player.m.pos.y = std::min(player.m.pos.y, room.height() + 90); }   // stay just out of view while the screen fades
    for (auto& a : actors) a->step(*this, dt);
    combat.step(*this, dt); stepObjects(dt); stepPickups(dt); stepBoss(dt); stepDoors(dt); fx.step(dt); fx.ambient(*room.biome, cam.view(), dt, room.grid); stepMusic(dt);
    std::erase_if(actors, [](auto& a) { return a->state == AState::Dead; });
    for (auto& a : born) actors.push_back(std::move(a));
    born.clear();
    questT += dt; if (questT > 0.5f) { questT = 0; checkQuests();
        // First-time hints, shown when they become useful.
        auto tip = [&](const char* id, const std::string& s) { if (pf.flags.insert(id).second) toast(s, 59); };
        if (combatHeat > 0) tip("tip_fight", "Strike with " + input.prompt(Act::Light) + ". Heavy blows: " + input.prompt(Act::Heavy)); if (pf.visited.size() == 3) tip("tip_map", input.prompt(Act::Map) + " opens the map"); if (pf.hp < pf.maxHp() && pf.ember >= 33) tip("tip_heal", "Hold " + input.prompt(Act::Heal) + " while standing to relight a candle"); if (pf.sigils.size() == 1) tip("tip_sigil", "Wear sigils from Equipment in the pause menu"); }
    Vec2 other = player.m.pos; float focus = 0; if (bossState == Boss::Intro || bossState == Boss::Fight || bossState == Boss::Victory) { Vec2 sum; int n = 0; for (auto& a : actors) if (a->boss) { sum += a->center(); n++; } if (n) { other = sum * (1.f / n); focus = bossState == Boss::Intro ? 0.9f : 0.55f; } }
    cam.step(dt, player.m.pos, player.m.vel, player.m.facing, player.busy() || !player.m.grounded || std::fabs(input.axisX()) > 0.2f || player.talking ? 0 : input.axisY(), player.m.grounded, other, focus);
    input.endStep();
}
void World::stepDoors(float) {
    if (transDir > 0 || player.dead) return;
    Vec2 p = player.m.pos; float W = room.width(), H = room.height(); char dir = 0;
    if (p.x < 6) dir = 'L'; else if (p.x > W - 6) dir = 'R'; else if (p.y < 28) dir = 'U'; else if (p.y > H + 20) dir = 'D';
    if (!dir) return;
    int best = -1; float bd = 1e9f;
    for (size_t i = 0; i < room.doors.size(); i++) { const Door& d = room.doors[i]; if (d.dir != dir) continue; float l = dir == 'L' || dir == 'R' ? std::fabs(d.r.center().y - (p.y - 28)) : std::fabs(d.r.center().x - p.x); if (l < bd) { bd = l; best = (int)i; } }
    if (best >= 0 && bd < 220) { beginTransition(room.doors[(size_t)best].to, room.doors[(size_t)best].toDoor); return; }
    if (dir == 'L') player.m.pos.x = 20; if (dir == 'R') player.m.pos.x = W - 20; if (dir == 'U') player.m.vel.y = std::max(player.m.vel.y, 40.f);
}
void World::stepMusic(float) { float heat = bossState == Boss::Fight || bossState == Boss::Intro ? 1 : clamp01(combatHeat / 1.2f); audio.setIntensity(heat); }

void World::hurtInZone(Zone& z) {
    auto hits = [&](const Rect& b) {
        switch (z.kind) {
            case Zone::Beam: return segmentRect(z.a, z.b, z.r * 0.8f, b);
            case Zone::Circle: case Zone::Slow: return circleRect(z.a, z.r * 0.92f, b);
            case Zone::Flood: { float lvl = std::min(1.f, (z.age - z.delay) * 1.6f) * clamp01((z.delay + z.active - z.age) / 0.6f); return lvl > 0.5f && Rect{z.box.x, z.box.bottom() - z.box.h * lvl * 0.85f, z.box.w, z.box.h * lvl}.overlaps(b); }
            default: return z.box.inflated(-3).overlaps(b);
        } };
    if (z.player) { for (auto& a : actors) if (a->hittable() && hits(a->hurtBox()) && std::find(z.hits.begin(), z.hits.end(), a->uid) == z.hits.end()) { z.hits.push_back(a->uid); HitInfo h; h.dmg = z.dmg; Vec2 c = z.kind == Zone::Circle ? z.a : z.box.center(); h.dir = (a->center() - c).norm(); h.kb = 280; h.launch = 260; h.stagger = 2.4f; h.at = a->center(); h.rite = true; h.heavy = true; h.color = z.st->c; h.hitstop = 0.05f; a->hit(*this, h); } return; }
    if (!hits(player.hurtBox())) return;
    if (z.kind == Zone::Slow) { player.slow = 0.12f; return; }
    if (z.dmg > 0) player.hurt(*this, z.kind == Zone::Beam ? lerp(z.a, z.b, 0.5f) : z.kind == Zone::Circle ? z.a : z.box.center(), z.dmg);
}
void World::freezeFloor(Rect a, float sec) {
    if (freezeT <= 0) { int y = (int)(a.bottom() / TILE + 0.5f); for (int x = (int)(a.x / TILE); x < (int)(a.right() / TILE); x++) if (room.grid.at(x, y) == Tile::Solid) { room.grid.set(x, y, Tile::Ice); frozen.push_back({x, y}); } }
    freezeT = sec;
}

// ---- Services -----------------------------------------------------------------------------------
void World::sound(const std::string& id, Vec2 at, float vol, float pitch) {
    Rect v = cam.view(); float dx = (at.x - v.center().x) / 640, dy = (at.y - v.center().y) / 360, d = std::max(std::fabs(dx), std::fabs(dy)); if (d > 2.4f) return;
    audio.play(id, vol * clampf(1.6f - d * 0.65f, 0, 1), pitch, clampf(dx * 0.6f, -0.8f, 0.8f));
}
void World::coins(Vec2 at, int amount) {
    if (amount <= 0) return; int n = std::clamp(amount, 1, 14); int left = amount;
    for (int i = 0; i < n; i++) { Pickup p; p.p = p.prev = at; p.v = {rng.range(-190, 190), rng.range(-420, -160)}; p.value = i == n - 1 ? left : amount / n; left -= p.value; pickups.push_back(p); }
}
void World::stepPickups(float dt) {
    bool magnet = pf.wears("goldenhour");
    for (auto& c : pickups) {
        c.prev = c.p; c.t += dt; Vec2 d = player.center() - c.p; float l = d.len();
        if (c.t > 0.45f && (l < 110 || (magnet && l < 420))) { c.v += d.norm() * 2600 * dt; c.v *= std::exp(-3 * dt); c.p += c.v * dt; }
        else { c.v.y = std::min(c.v.y + 1300 * dt, 800.f); BodyContact b = moveBody(room.grid, c.p, c.v, 5, 9, dt); if (b.ground) { c.v.y = std::fabs(c.v.y) > 60 ? -std::fabs(c.v.y) * 0.4f : 0; c.v.x *= std::exp(-7 * dt); } }
        if (c.t > 0.3f && l < 30 && !player.dead) { c.dead = true; pf.cash += c.value; sound("coin", c.p, 0.35f, rng.range(0.95f, 1.2f)); fx.burst(c.p, 3, 80, {1, 0.85f, 0.45f, 1}, Fx::Star, 0.25f, 8); }
        if (c.p.y > room.height() + 200) { c.dead = true; pf.cash += c.value; }
    }
    std::erase_if(pickups, [](auto& p) { return p.dead; });
}
void World::breakEffects(const std::vector<std::pair<int, int>>& tiles, char type) {
    if (tiles.empty()) return; Vec2 mid; for (auto& [x, y] : tiles) { pf.broken.insert(room.id() + ":" + std::to_string(x) + "," + std::to_string(y)); Vec2 p{(x + 0.5f) * TILE, (y + 0.5f) * TILE}; mid += p; fx.debris(p, room.biome->edge, 4); fx.dust(p, 0, 1); }
    mid = mid * (1.f / tiles.size()); sound("break", mid, 0.8f); shake(0.22f); (void)type;
}
void World::breakTiles(int x, int y, char type, Vec2) {
    std::vector<std::pair<int, int>> stack{{x, y}}, done;
    while (!stack.empty()) { auto [cx, cy] = stack.back(); stack.pop_back(); if (!room.grid.inside(cx, cy) || room.grid.at(cx, cy) != type) continue; room.grid.set(cx, cy, Tile::Empty); done.push_back({cx, cy}); for (auto [ox, oy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) stack.push_back({cx + ox, cy + oy}); }
    breakEffects(done, type);
}

// ---- Rewards, quests ----------------------------------------------------------------------------
void World::setFlag(const std::string& f) {
    if (!pf.flags.insert(f).second) return;
    for (auto& [id, q] : data.quests.members()) if (q.str("auto", "") == f) startQuest(id);
    for (auto& o : room.objects) if (o.type == "gate" && o.on && o.flag == f) { room.setGate(o, false); sound("gate", o.r.center(), 0.9f); shake(0.25f); for (int i = 0; i < 6; i++) fx.dust({o.r.x + rng.f() * o.r.w, o.r.y + rng.f() * o.r.h}, 0, 2); }
}
void World::grant(const std::string& spec, bool announce) {
    size_t c = spec.find(':'); std::string k = spec.substr(0, c), a = c == std::string::npos ? "" : spec.substr(c + 1); ItemInfo info = data.item(spec); bool card = false;
    if (k == "ability") { uint32_t b = abilityFromId(a); if (!(pf.abilities & b)) { pf.abilities |= b; setFlag("ability_" + a); card = true; } else announce = false; }
    else if (k == "key") { setFlag(a); card = true; }
    else if (k == "sigil") { if (!pf.sigils.insert(a).second) { pf.cash += 200; if (announce) toast("200 Ashmarks", 57); return; } }
    else if (k == "relic") setFlag("relic_" + a);
    else if (k == "shard") { int old = pf.maxHp(); pf.shards++; if (pf.maxHp() > old) { pf.hp = pf.maxHp(); if (announce) toast("A new candle is lit!", 60); sound("quest", player.m.pos, 0.8f); return; } info.desc = std::to_string(pf.shards % 4) + " / 4"; }
    else if (k == "vessel") { float old = pf.maxEmber(); pf.vessels++; if (pf.maxEmber() > old) { if (announce) toast("You can hold more ember!", 51); sound("quest", player.m.pos, 0.8f); return; } }
    else if (k == "ore") { pf.ore++; pf.kills["#ore"]++; }
    else if (k == "weaponup") { pf.ore += 2; pf.kills["#ore"] += 2; info.name += " x2"; }
    else if (k == "cache") { int i = 0; for (auto& b : data.biomeOrder) { if (b == room.biome->id) break; i++; } int v = 50 + i * 28; pf.cash += v; info.name = std::to_string(v) + " Ashmarks"; }
    else if (k == "cash") pf.cash += std::atoi(a.c_str());
    else if (k == "notch") pf.notches = std::min(14, pf.notches + 1);
    else if (k == "rite") { if (std::find(pf.rites.begin(), pf.rites.end(), a) == pf.rites.end()) { pf.rites.push_back(a); if (pf.rites.size() == 1) pf.rite = 0; card = true; } }
    else if (k == "weapon") { std::string id = Data::weaponId(a); if (data.weapon(id) && std::find(pf.weapons.begin(), pf.weapons.end(), id) == pf.weapons.end()) { pf.weapons.push_back(id); for (auto& q : pf.quick) if (q.empty()) { q = id; break; } card = true; } }
    else SDL_Log("unknown reward %s", spec.c_str());
    if (!announce) return;
    if (card) { events.push_back({WorldEvent::Ability, spec, "", info.icon}); sound("ability", player.m.pos, 0.9f); } else { toast(info.name + (k == "shard" ? "  " + info.desc : ""), info.icon); sound("pickup", player.m.pos, 0.6f); }
}
void World::applyRewards(const Json& list) { for (auto& r : list.items()) grant(r.str()); }
void World::startQuest(const std::string& id) {
    const Json& q = data.quests[id]; if (q.isNull() || pf.quests[id] != 0) return;
    pf.quests[id] = 1; toast("New quest: " + q.str("name", id), 59); sound("quest", player.m.pos, 0.5f); setFlag("quest_" + id);
}
float World::questProgress(const std::string& id, int g, float* need) const {
    const Json& e = data.quests[id]["goals"][(size_t)g]; const std::string& t = e[0].str(); float n = 1, v = 0; auto prefix = [&](const std::string& p) { float c = 0; for (auto it = pf.flags.lower_bound(p); it != pf.flags.end() && it->rfind(p, 0) == 0; ++it) c++; return c; };
    if (t == "flag") v = pf.has(e[1].str()); else if (t == "kill") { n = e[2].num(1); auto k = pf.kills.find(e[1].str()); v = k == pf.kills.end() ? 0.f : (float)k->second; }
    else { n = e[1].num(1); if (t == "rooms") v = (float)pf.visited.size(); else if (t == "lore") v = prefix("lore_"); else if (t == "relics") v = prefix("relic_"); else if (t == "minis") v = prefix("mini_"); else if (t == "ore") { auto k = pf.kills.find("#ore"); v = k == pf.kills.end() ? 0.f : (float)k->second; } }
    if (need) *need = n;
    return std::min(v, n);
}
void World::checkQuests() {
    std::vector<std::string> done; for (auto& [id, s] : pf.quests) { if (s != 1) continue; bool all = true; int n = (int)data.quests[id]["goals"].size(); for (int i = 0; i < n && all; i++) { float need; if (questProgress(id, i, &need) < need) all = false; } if (all) done.push_back(id); }
    for (auto& id : done) { pf.quests[id] = 2; const Json& q = data.quests[id]; toast("Quest complete: " + q.str("name", id), 59); sound("quest", player.m.pos, 0.9f); setFlag("done_" + id); applyRewards(q["reward"]); if (q.has("then")) startQuest(q.str("then", "")); saveRequested = true; }
}

// ---- Bosses -------------------------------------------------------------------------------------
void World::closeBossGates(bool closed) {
    for (auto& o : room.objects) if (o.type == "bossgate" && o.on != closed) {
        room.setGate(o, closed); fx.dust({o.r.x + 16, o.r.bottom()}, 0, 6); fx.dust({o.r.x + 16, o.r.y + 20}, 0, 6);
        if (closed && o.r.inflated(12).overlaps(player.m.box())) player.m.pos.x = o.r.center().x < room.arena.center().x ? o.r.right() + 26 : o.r.x - 26;
    }
    sound("gate", player.m.pos, 0.9f);
}
float World::bossHealth(float* mx) const { float h = 0, m = 0; for (auto& a : actors) if (a->boss && a->id == bossId) { h += std::max(0.f, a->hp); m += a->maxHp; } if (mx) *mx = std::max({m, 1.f, data.bosses[bossId].num("hp", 1) * data.bosses[bossId].integer("bodies", 1)}); return h; }
void World::startBoss() {
    bossState = Boss::Intro; bossT = 0; closeBossGates(true); const Json& d = data.bosses[bossId];
    events.push_back({WorldEvent::BossIntro, d.str("name", bossId), d.str("title", "")}); audio.music(d.str("music", "boss_iron"), false); for (auto& a : actors) if (a->boss) { a->setState(AState::Intro); a->toward(player.m.pos); }
}
void World::stepBoss(float dt) {
    if (bossState == Boss::None) return; bossT += dt;
    if (bossState == Boss::Waiting) { Rect a = room.arena; Vec2 p = player.m.pos; if (p.x > a.x + 110 && p.x < a.right() - 110 && p.y > a.y && p.y <= a.bottom() + 4 && (player.m.grounded || p.y > a.bottom() - 260) && !player.dead && transDir <= 0) startBoss(); return; }
    if (bossState == Boss::Intro) {
        for (auto& a : actors) if (a->boss) { a->want.head = bossT > 0.5f ? -0.4f : 0.3f; a->want.lean = bossT > 0.5f ? -0.3f : 0.1f; a->want.arm = bossT > 0.5f ? -1.8f : 1.2f; }
        if (bossT - dt < 0.6f && bossT >= 0.6f) { for (auto& a : actors) if (a->boss) { sound("roar", a->center(), 0.9f); fx.ring(a->center(), 20, 380, 0.7f, a->rig.glow, 16); } shake(0.5f); }
        if (bossT > 1.5f) bossState = Boss::Fight; return;
    }
    if (bossState == Boss::Fight) { combatHeat = 3; bool any = false; for (auto& a : actors) any |= a->boss && a->alive(); if (!any) { bossState = Boss::Victory; bossT = 0; combat.clearEnemy(); darkness = 0; for (auto& a : actors) if (!a->boss && a->alive()) a->die(*this, {0, -1}); } return; }
    if (bossState == Boss::Victory) {
        player.inv = std::max(player.inv, 0.2f); bool gone = true; for (auto& a : actors) gone &= !a->boss; if (!gone || bossT < 3.0f || player.dead) return;
        std::string id = bossId; const Json& d = data.bosses[id]; bossState = Boss::None; closeBossGates(false); audio.music(room.biome->id, true);
        pf.kills[id]++; setFlag("boss_" + id); applyRewards(d["reward"]); pf.hp = pf.maxHp(); if (!d.boolean("final", false)) events.push_back({WorldEvent::Banner, "Laid to rest", d.str("name", id)});
        if (id == "ashen_king") {
            if (pf.has("true_memory") && !pf.has("boss_the_veil")) { bossId = "the_veil"; Actor* a = spawn("the_veil", {room.arena.center().x, room.arena.bottom() - 170}, false); a->setState(AState::Dormant); for (auto& b : born) actors.push_back(std::move(b)); born.clear(); startBoss(); }
            else { pf.finished = true; events.push_back({WorldEvent::Ending, "kindled"}); }
        } else if (id == "the_veil") { pf.finished = true; events.push_back({WorldEvent::Ending, "lifted"}); }
        saveRequested = true; checkQuests();
    }
}
void World::onActorDead(Actor& a) {
    if (!a.summon) { pf.kills[a.id]++; player.kills++; }
    if (!a.mini) return;
    setFlag("mini_" + a.id); static const char* prize[] = {"ore", "shard", "vessel", "ore"}; int i = 0; for (auto& [id, d] : data.enemies.members()) { if (id == a.id) break; if (d.boolean("mini", false)) i++; } grant(prize[i % 4]); events.push_back({WorldEvent::Banner, "Elder felled", a.def->str("name", a.id)}); saveRequested = true;
}
