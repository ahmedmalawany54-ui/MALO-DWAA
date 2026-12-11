#pragma once
#include <string>
#include <vector>
#include <cstdlib>
#include "Normalizer.hpp"   // we reuse appendUtf8 from here

// One JSON value: null, bool, number, string, array or object.
struct JsonValue {
    enum Type { Null, Bool, Number, String, Array, Object };
    Type type = Null;
    bool boolean = false;
    double number = 0;
    std::string text;                  // used when type == String
    std::vector<JsonValue> items;      // used when type == Array
    std::vector<std::string> keys;     // used when type == Object
    std::vector<JsonValue> values;     // object values (same order as keys)

    // Find a key inside an object (nullptr if missing).
    const JsonValue* get(const std::string& key) const {
        for (size_t i = 0; i < keys.size(); i++)
            if (keys[i] == key) return &values[i];
        return nullptr;
    }

    // Small helpers: return a default value if the key is missing or has another type.
    std::string getString(const std::string& key, const std::string& def = "") const {
        const JsonValue* v = get(key);
        return (v && v->type == String) ? v->text : def;
    }
    int getInt(const std::string& key, int def = 0) const {
        const JsonValue* v = get(key);
        return (v && v->type == Number) ? static_cast<int>(v->number) : def;
    }
    const std::vector<JsonValue>& getArray(const std::string& key) const {
        static const std::vector<JsonValue> empty;
        const JsonValue* v = get(key);
        return (v && v->type == Array) ? v->items : empty;
    }
};

// Recursive-descent parser: reads the text from left to right.
class JsonParser {
    const std::string& s;
    size_t pos;
    std::string err;

    void skipSpaces() {
        while (pos < s.size() &&
               (s[pos] == ' ' || s[pos] == '\n' || s[pos] == '\r' || s[pos] == '\t'))
            pos++;
    }

    bool fail(const std::string& msg) {
        if (err.empty()) err = msg + " (at position " + std::to_string(pos) + ")";
        return false;
    }

    // Reads a "string" including escapes like \n, \" and \u0628.
    bool parseString(std::string& out) {
        if (pos >= s.size() || s[pos] != '"') return fail("expected '\"'");
        pos++;
        out.clear();
        while (pos < s.size()) {
            char c = s[pos++];
            if (c == '"') return true;
            if (c != '\\') { out += c; continue; }
            if (pos >= s.size()) break;
            char e = s[pos++];
            switch (e) {
                case '"':  out += '"';  break;
                case '\\': out += '\\'; break;
                case '/':  out += '/';  break;
                case 'b':  out += '\b'; break;
                case 'f':  out += '\f'; break;
                case 'n':  out += '\n'; break;
                case 'r':  out += '\r'; break;
                case 't':  out += '\t'; break;
                case 'u': {
                    if (pos + 4 > s.size()) return fail("bad \\u escape");
                    unsigned long cp = std::strtoul(s.substr(pos, 4).c_str(), nullptr, 16);
                    appendUtf8(out, static_cast<uint32_t>(cp));
                    pos += 4;
                    break;
                }
                default: return fail("bad escape");
            }
        }
        return fail("string is not closed");
    }

    bool parseValue(JsonValue& out, int depth) {
        if (depth > 100) return fail("too deep");
        skipSpaces();
        if (pos >= s.size()) return fail("unexpected end");
        char c = s[pos];

        if (c == '{') return parseObject(out, depth);
        if (c == '[') return parseArray(out, depth);
        if (c == '"') { out.type = JsonValue::String; return parseString(out.text); }

        if (s.compare(pos, 4, "true") == 0)  { out.type = JsonValue::Bool; out.boolean = true;  pos += 4; return true; }
        if (s.compare(pos, 5, "false") == 0) { out.type = JsonValue::Bool; out.boolean = false; pos += 5; return true; }
        if (s.compare(pos, 4, "null") == 0)  { out.type = JsonValue::Null; pos += 4; return true; }

        // Otherwise it must be a number
        const char* start = s.c_str() + pos;
        char* end = nullptr;
        double d = std::strtod(start, &end);
        if (end == start) return fail("unexpected character");
        out.type = JsonValue::Number;
        out.number = d;
        pos += static_cast<size_t>(end - start);
        return true;
    }

    bool parseArray(JsonValue& out, int depth) {
        out.type = JsonValue::Array;
        pos++;                                   // skip '['
        skipSpaces();
        if (pos < s.size() && s[pos] == ']') { pos++; return true; }
        while (true) {
            JsonValue item;
            if (!parseValue(item, depth + 1)) return false;
            out.items.push_back(item);
            skipSpaces();
            if (pos < s.size() && s[pos] == ',') { pos++; continue; }
            if (pos < s.size() && s[pos] == ']') { pos++; return true; }
            return fail("expected ',' or ']'");
        }
    }

    bool parseObject(JsonValue& out, int depth) {
        out.type = JsonValue::Object;
        pos++;                                   // skip '{'
        skipSpaces();
        if (pos < s.size() && s[pos] == '}') { pos++; return true; }
        while (true) {
            skipSpaces();
            std::string key;
            if (!parseString(key)) return false;
            skipSpaces();
            if (pos >= s.size() || s[pos] != ':') return fail("expected ':'");
            pos++;
            JsonValue val;
            if (!parseValue(val, depth + 1)) return false;
            out.keys.push_back(key);
            out.values.push_back(val);
            skipSpaces();
            if (pos < s.size() && s[pos] == ',') { pos++; continue; }
            if (pos < s.size() && s[pos] == '}') { pos++; return true; }
            return fail("expected ',' or '}'");
        }
    }

public:
    explicit JsonParser(const std::string& text) : s(text), pos(0) {}

    bool parse(JsonValue& out, std::string& error) {
        bool ok = parseValue(out, 0);
        if (ok) {
            skipSpaces();
            if (pos != s.size()) ok = fail("extra text after the JSON");
        }
        if (!ok) error = err;
        return ok;
    }
};

// Easy helper: returns false and fills 'error' if the text is not valid JSON.
inline bool parseJson(const std::string& text, JsonValue& out, std::string& error) {
    JsonParser p(text);
    return p.parse(out, error);
}