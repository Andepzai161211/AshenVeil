#include "Spec.h"
#include <fstream>
#include <sstream>

static std::string trim(std::string s) {
    size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
static std::vector<std::string> words(const std::string& s) {
    std::stringstream ss(s); std::vector<std::string> v; std::string w;
    while (ss >> w) v.push_back(w);
    return v;
}

bool WorldSpec::load(const std::string& path, std::string& err) {
    std::ifstream f(path);
    if (!f) { err = "cannot open " + path; return false; }
    std::string line, biome;
    int gx = 0, gy = 0, row = 0, ln = 0;
    uint32_t base = 0;
    bool inGrid = false;
    std::map<std::string, std::vector<std::pair<int, int>>> cells;
    auto fail = [&](const std::string& m) { err = "world.txt:" + std::to_string(ln) + ": " + m; return false; };
    auto full = [&](const std::string& r) { return r.find('.') == std::string::npos ? biome + "." + r : r; };

    while (std::getline(f, line)) {
        ln++;
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        auto w = words(line);
        if (w[0] == "biome") {
            biome = w[1]; gx = std::stoi(w[2]); gy = std::stoi(w[3]); row = 0; inGrid = true; base = 0;
            biomes.push_back(biome);
            std::string b = w.size() > 4 ? w[4].substr(5) : "", tok;
            std::stringstream bs(b);
            while (std::getline(bs, tok, ',')) { uint32_t bit = abilityFromId(tok); if (!bit) return fail("ability " + tok); base |= bit; }
        } else if (w[0] == "link") {
            links.push_back({full(w[1]), full(w[2]), w.size() > 3 ? w[3] : "", ln});
        } else if (inGrid && w.size() == 1) {
            for (int x = 0; x < (int)line.size(); x++) if (line[x] != '.') cells[biome + "." + line[x]].push_back({gx + x, gy + row});
            row++;
        } else {
            inGrid = false;
            RoomSpec r;
            r.biome = biome; r.id = biome + "." + w[0]; r.tmpl = w[1]; r.base = base;
            std::vector<std::string> parts; std::string p;
            std::stringstream ps(line.substr(line.find(w[1], 1) + w[1].size()));
            while (std::getline(ps, p, '|')) parts.push_back(trim(p));
            parts.resize(4);
            r.name = parts[0];
            for (auto& c : words(parts[1])) {
                Content k; std::string s = c;
                if (auto e = s.find('!'); e != std::string::npos) { k.place = s.substr(e + 1); s = s.substr(0, e); }
                if (auto e = s.find(':'); e != std::string::npos) { k.arg = s.substr(e + 1); s = s.substr(0, e); }
                k.kind = s; r.contents.push_back(k);
            }
            r.density = parts[2].empty() ? 0 : std::stoi(parts[2]);
            r.feats = words(parts[3]);
            index[r.id] = (int)rooms.size();
            rooms.push_back(r);
        }
    }
    std::map<std::pair<int, int>, std::string> used;
    for (auto& r : rooms) {
        auto it = cells.find(r.id);
        if (it == cells.end()) { err = r.id + " missing from grid"; return false; }
        int x0 = 999, y0 = 999, x1 = -1, y1 = -1;
        for (auto [x, y] : it->second) {
            x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y);
            if (used.count({x, y})) { err = r.id + " overlaps " + used[{x, y}]; return false; }
            used[{x, y}] = r.id;
        }
        r.cx = x0; r.cy = y0; r.cw = x1 - x0 + 1; r.ch = y1 - y0 + 1;
        if ((int)it->second.size() != r.cw * r.ch) { err = r.id + " is not a rectangle"; return false; }
    }
    for (auto& [id, c] : cells) if (!index.count(id)) { err = id + " drawn but not described"; return false; }
    for (auto& l : links) if (!index.count(l.a) || !index.count(l.b)) { err = "link " + l.a + " " + l.b + ": unknown room"; return false; }
    return true;
}
