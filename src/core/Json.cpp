#include "core/Json.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;
static fs::path utf8Path(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }

const Json& Json::nil() { static const Json j; return j; }

const Json& Json::operator[](const char* k) const {
    if (type == Object) for (auto& m : obj) if (m.first == k) return m.second;
    return nil();
}
void Json::set(const std::string& k, Json v) {
    type = Object;
    for (auto& m : obj) if (m.first == k) { m.second = std::move(v); return; }
    obj.emplace_back(k, std::move(v));
}

struct JsonParser {
    const char* p; const char* end; const char* begin;
    std::string err;
    int depth = 0;

    bool fail(const char* m) {
        if (err.empty()) {
            int line = 1;
            for (const char* q = begin; q < p; q++) if (*q == '\n') line++;
            err = std::string(m) + " at line " + std::to_string(line);
        }
        return false;
    }
    // Whitespace plus // line comments, which keeps hand-edited data files documentable.
    void ws() {
        while (p < end) {
            if (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++;
            else if (*p == '/' && p + 1 < end && p[1] == '/') { while (p < end && *p != '\n') p++; }
            else break;
        }
    }
    bool string(std::string& out) {
        p++;
        while (p < end && *p != '"') {
            if (*p == '\\') {
                if (++p >= end) break;
                switch (*p) {
                    case 'n': out += '\n'; break;
                    case 't': out += '\t'; break;
                    case 'r': out += '\r'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'u': {
                        if (end - p < 5) return fail("bad unicode escape");
                        unsigned c = (unsigned)std::strtoul(std::string(p + 1, p + 5).c_str(), nullptr, 16);
                        if (c < 0x80) out += (char)c;
                        else if (c < 0x800) { out += (char)(0xC0 | (c >> 6)); out += (char)(0x80 | (c & 63)); }
                        else { out += (char)(0xE0 | (c >> 12)); out += (char)(0x80 | ((c >> 6) & 63)); out += (char)(0x80 | (c & 63)); }
                        p += 4;
                        break;
                    }
                    default: out += *p;
                }
                p++;
            } else out += *p++;
        }
        if (p >= end) return fail("unterminated string");
        p++;
        return true;
    }
    bool value(Json& j) {
        if (++depth > 128) return fail("nesting too deep");
        ws();
        if (p >= end) return fail("unexpected end");
        bool ok = true;
        if (*p == '{') {
            j.type = Json::Object; p++; ws();
            if (p < end && *p == '}') p++;
            else for (;;) {
                ws();
                if (p >= end || *p != '"') return fail("expected key");
                std::string k;
                if (!string(k)) return false;
                ws();
                if (p >= end || *p != ':') return fail("expected ':'");
                p++;
                Json v;
                if (!value(v)) return false;
                j.obj.emplace_back(std::move(k), std::move(v));
                ws();
                if (p < end && *p == ',') { p++; ws(); if (p < end && *p == '}') { p++; break; } continue; }
                if (p < end && *p == '}') { p++; break; }
                return fail("expected ',' or '}'");
            }
        } else if (*p == '[') {
            j.type = Json::Array; p++; ws();
            if (p < end && *p == ']') p++;
            else for (;;) {
                Json v;
                if (!value(v)) return false;
                j.arr.push_back(std::move(v));
                ws();
                if (p < end && *p == ',') { p++; ws(); if (p < end && *p == ']') { p++; break; } continue; }
                if (p < end && *p == ']') { p++; break; }
                return fail("expected ',' or ']'");
            }
        } else if (*p == '"') { j.type = Json::String; ok = string(j.s); }
        else if (end - p >= 4 && !std::strncmp(p, "true", 4)) { j = Json(true); p += 4; }
        else if (end - p >= 5 && !std::strncmp(p, "false", 5)) { j = Json(false); p += 5; }
        else if (end - p >= 4 && !std::strncmp(p, "null", 4)) p += 4;
        else {
            char* e = nullptr;
            double v = std::strtod(p, &e);
            if (e == p) return fail("unexpected character");
            j = Json(v); p = e;
        }
        depth--;
        return ok;
    }
};

Json Json::parse(const std::string& text, std::string* error) {
    JsonParser ps{text.data(), text.data() + text.size(), text.data(), {}, 0};
    Json j;
    if (!ps.value(j)) { if (error) *error = ps.err; return {}; }
    ps.ws();
    if (ps.p != ps.end) { ps.fail("trailing data"); if (error) *error = ps.err; return {}; }
    return j;
}
Json Json::load(const std::string& path, std::string* error) {
    std::ifstream f(utf8Path(path), std::ios::binary);
    if (!f) { if (error) *error = "cannot open " + path; return {}; }
    std::stringstream ss; ss << f.rdbuf();
    std::string e;
    Json j = parse(ss.str(), &e);
    if (!e.empty() && error) *error = path + ": " + e;
    return j;
}

static void quote(std::string& out, const std::string& s) {
    out += '"';
    for (char c : s) {
        if (c == '"' || c == '\\') { out += '\\'; out += c; }
        else if (c == '\n') out += "\\n";
        else if ((unsigned char)c < 32) { char b[8]; std::snprintf(b, 8, "\\u%04x", c); out += b; }
        else out += c;
    }
    out += '"';
}
void Json::write(std::string& out, int indent, bool pretty) const {
    auto nl = [&](int i) { if (pretty) { out += '\n'; out.append(i, ' '); } };
    switch (type) {
        case Null: out += "null"; break;
        case Bool: out += b ? "true" : "false"; break;
        case Number: {
            char buf[32];
            if (n == std::floor(n) && std::fabs(n) < 1e15) std::snprintf(buf, 32, "%.0f", n);
            else std::snprintf(buf, 32, "%.6g", n);
            out += buf; break;
        }
        case String: quote(out, s); break;
        case Array: {
            // Arrays of scalars stay on one line, except strings (tile rows read best stacked).
            bool flat = true;
            for (auto& v : arr) if (v.type >= String) flat = false;
            out += '[';
            for (size_t i = 0; i < arr.size(); i++) {
                if (i) out += flat && pretty ? ", " : ",";
                if (!flat) nl(indent + 1);
                arr[i].write(out, indent + 1, pretty && (arr[i].type != Object || indent < 2));
            }
            if (!flat) nl(indent);
            out += ']'; break;
        }
        case Object:
            out += '{';
            for (size_t i = 0; i < obj.size(); i++) {
                if (i) out += ',';
                nl(indent + 1);
                quote(out, obj[i].first); out += pretty ? ": " : ":";
                obj[i].second.write(out, indent + 1, pretty);
            }
            nl(indent); out += '}'; break;
    }
}
std::string Json::dump(bool pretty) const { std::string o; write(o, 0, pretty); return o; }

bool Json::save(const std::string& path, bool pretty) const {
    std::error_code ec;
    fs::path target = utf8Path(path), tmp = utf8Path(path + ".tmp");
    {
        std::ofstream f(tmp, std::ios::binary);
        if (!f) return false;
        std::string d = dump(pretty);
        f.write(d.data(), (std::streamsize)d.size());
        f.flush();
        if (!f) return false;
    }
    fs::rename(tmp, target, ec);
    if (ec) { fs::remove(tmp, ec); return false; }
    return true;
}
