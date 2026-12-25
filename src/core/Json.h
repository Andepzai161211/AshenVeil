#pragma once
// Minimal JSON document model used for every data file and for save games.
#include <string>
#include <utility>
#include <vector>

class Json {
public:
    enum Type { Null, Bool, Number, String, Array, Object };
    Type type = Null;

    Json() = default;
    Json(bool v) : type(Bool), b(v) {}
    Json(int v) : type(Number), n(v) {}
    Json(float v) : type(Number), n(v) {}
    Json(double v) : type(Number), n(v) {}
    Json(const char* v) : type(String), s(v) {}
    Json(std::string v) : type(String), s(std::move(v)) {}
    static Json array() { Json j; j.type = Array; return j; }
    static Json object() { Json j; j.type = Object; return j; }

    // Parsing never throws: on failure the result is Null and `error` describes the problem.
    static Json parse(const std::string& text, std::string* error = nullptr);
    static Json load(const std::string& path, std::string* error = nullptr);
    std::string dump(bool pretty = true) const;
    // Writes to a temporary file first so an interrupted write can never corrupt the target.
    bool save(const std::string& path, bool pretty = true) const;

    bool isNull() const { return type == Null; }
    bool isArray() const { return type == Array; }
    bool isObject() const { return type == Object; }
    bool isString() const { return type == String; }
    bool isNumber() const { return type == Number; }

    float num(float d = 0) const { return type == Number ? (float)n : (type == Bool ? (b ? 1.f : 0.f) : d); }
    int integer(int d = 0) const { return type == Number ? (int)n : d; }
    bool boolean(bool d = false) const { return type == Bool ? b : (type == Number ? n != 0 : d); }
    const std::string& str() const { return s; }
    std::string str(const std::string& d) const { return type == String ? s : d; }

    size_t size() const { return type == Array ? arr.size() : obj.size(); }
    const Json& operator[](size_t i) const { return type == Array && i < arr.size() ? arr[i] : nil(); }
    const Json& operator[](int i) const { return (*this)[(size_t)i]; }
    const Json& operator[](const char* k) const;
    const Json& operator[](const std::string& k) const { return (*this)[k.c_str()]; }
    bool has(const char* k) const { return !(*this)[k].isNull(); }
    void set(const std::string& k, Json v);
    void push(Json v) { type = Array; arr.push_back(std::move(v)); }

    const std::vector<Json>& items() const { return arr; }
    const std::vector<std::pair<std::string, Json>>& members() const { return obj; }

    float num(const char* k, float d) const { return (*this)[k].num(d); }
    int integer(const char* k, int d) const { return (*this)[k].integer(d); }
    bool boolean(const char* k, bool d) const { return (*this)[k].boolean(d); }
    std::string str(const char* k, const std::string& d) const { return (*this)[k].str(d); }

private:
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<Json> arr;
    std::vector<std::pair<std::string, Json>> obj;
    static const Json& nil();
    void write(std::string& out, int indent, bool pretty) const;
    friend struct JsonParser;
};
