#pragma once
#include <string>
#include <vector>
#include <algorithm>
#include <cstdio>
#include "Engine.hpp"

// ---------- Small helpers to WRITE json text ----------

// Escape a string so it is safe inside JSON "..."
inline std::string jsonEscape(const std::string& s) {
    std::string out;
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    return out;
}

// "text" with quotes, ready to put inside JSON
inline std::string quote(const std::string& s) {
    return "\"" + jsonEscape(s) + "\"";
}

// Join pieces with commas: a,b,c
inline std::string joinJson(const std::vector<std::string>& parts) {
    std::string out;
    for (size_t i = 0; i < parts.size(); i++) {
        if (i > 0) out += ",";
        out += parts[i];
    }
    return out;
}

inline std::string errorJson(const std::string& message) {
    return "{\"ok\":false,\"error\":" + quote(message) + "}";
}

// ---------- The API used by the web page ----------
class PharmaApi {
    DrugDatabase db;
    bool ready = false;
    std::string lastError;

    static const char* severityName(int s) {
        return s == 3 ? "major" : (s == 2 ? "moderate" : "minor");
    }

    static const char* kindName(MatchKind k) {
        switch (k) {
            case MatchKind::Exact:  return "exact";
            case MatchKind::Franco: return "franco";
            case MatchKind::Fuzzy:  return "fuzzy";
            default:                return "notFound";
        }
    }

    // {"id":..,"name":"paracetamol","nameAr":"..."}
    std::string drugJson(int id) const {
        const Drug& d = db.drugs()[id];
        return "{\"id\":" + std::to_string(id) +
               ",\"name\":" + quote(d.name) +
               ",\"nameAr\":" + quote(d.nameAr) + "}";
    }

public:
    // Load the dataset. Returns false if the file is not usable.
    bool init(const std::string& jsonText) {
        if (ready) { lastError = "already loaded"; return false; }
        std::string err;
        if (!db.load(jsonText, err)) { lastError = err; return false; }
        ready = true;
        lastError.clear();
        return true;
    }

    bool isReady() const { return ready; }
    const std::string& error() const { return lastError; }

    // Information about the loaded dataset.
    std::string info() const {
        if (!ready) return errorJson(lastError.empty() ? "database not loaded" : lastError);
        std::vector<std::string> warns;
        for (const std::string& w : db.warnings()) warns.push_back(quote(w));
        return "{\"ok\":true,\"drugCount\":" + std::to_string(db.drugCount()) +
               ",\"interactionCount\":" + std::to_string(db.interactionCount()) +
               ",\"version\":" + quote(db.dataVersion()) +
               ",\"status\":" + quote(db.dataStatus()) +
               ",\"loadWarnings\":[" + joinJson(warns) + "]}";
    }

    // Suggestions while the user types. Works with Arabic, English and Franco.
    std::string autocomplete(const std::string& prefix, size_t limit = 8) const {
        if (!ready) return "[]";
        std::string key = normalizeName(prefix);
        if (key.empty()) return "[]";

        // Ask for more than needed, then keep the shortest names
        std::vector<std::pair<std::string, int>> found =
            db.getTrie().autocomplete(key, limit * 4);
        if (isFranco(prefix)) {
            auto more = db.getTrie().autocomplete(francoToArabic(prefix), limit * 4);
            found.insert(found.end(), more.begin(), more.end());
        }
        std::stable_sort(found.begin(), found.end(),
            [](const std::pair<std::string, int>& a, const std::pair<std::string, int>& b) {
                return a.first.size() < b.first.size();
            });
        if (found.size() > limit) found.resize(limit);

        std::vector<std::string> items;
        for (const auto& p : found) {
            items.push_back("{\"name\":" + quote(p.first) +
                            ",\"drug\":" + drugJson(p.second) + "}");
        }
        return "[" + joinJson(items) + "]";
    }

    // Check the typed names. Input: a JSON array of strings, e.g. ["panadol","bnadol"]
    std::string check(const std::string& namesJson) const {
        if (!ready) return errorJson("database not loaded");

        JsonValue v;
        std::string err;
        if (!parseJson(namesJson, v, err) || v.type != JsonValue::Array)
            return errorJson("input must be a JSON array of names");
        if (v.items.size() > 15)
            return errorJson("too many drugs (maximum 15)");

        std::vector<std::string> names;
        for (const JsonValue& x : v.items)
            if (x.type == JsonValue::String) names.push_back(x.text);

        CheckReport rep = checkDrugs(db, names);

        // 1) How each typed name was understood
        std::vector<std::string> resolved;
        for (const Resolved& r : rep.resolved) {
            std::string s = "{\"input\":" + quote(r.input) +
                            ",\"kind\":" + quote(kindName(r.kind)) +
                            ",\"drugId\":" + std::to_string(r.drugId);
            if (r.drugId >= 0) {
                s += ",\"matched\":" + quote(r.matchedName) +
                     ",\"distance\":" + std::to_string(r.distance) +
                     ",\"drug\":" + drugJson(r.drugId);
            }
            std::vector<std::string> sg;
            for (const std::string& x : r.suggestions) sg.push_back(quote(x));
            s += ",\"suggestions\":[" + joinJson(sg) + "]}";
            resolved.push_back(s);
        }

        // 2) The different drugs found
        std::vector<std::string> drugs;
        for (int id : rep.drugIds) drugs.push_back(drugJson(id));

        // 3) Warnings (already ranked: most severe first, by the Max-Heap)
        std::vector<std::string> warnings;
        for (const PairWarning& w : rep.warnings) {
            const Interaction& it = db.interactions()[w.interactionId];
            warnings.push_back(
                "{\"severity\":" + quote(severityName(w.severity)) +
                ",\"level\":" + std::to_string(w.severity) +
                ",\"drugA\":" + drugJson(w.drugA) +
                ",\"drugB\":" + drugJson(w.drugB) +
                ",\"verified\":" + (it.verified ? "true" : "false") +
                ",\"summaryEn\":" + quote(it.summaryEn) +
                ",\"summaryAr\":" + quote(it.summaryAr) +
                ",\"actionEn\":" + quote(it.actionEn) +
                ",\"actionAr\":" + quote(it.actionAr) + "}");
        }

        // 4) Risky groups of 3+ drugs (found by DFS)
        std::vector<std::string> groups;
        for (const RiskGroup& g : rep.groups) {
            std::vector<std::string> ds;
            for (int id : g.drugs) ds.push_back(drugJson(id));
            groups.push_back(
                "{\"drugs\":[" + joinJson(ds) + "]" +
                ",\"totalSeverity\":" + std::to_string(g.totalSeverity) +
                ",\"maxSeverity\":" + std::to_string(g.maxSeverity) +
                ",\"pairCount\":" + std::to_string(g.pairCount) + "}");
        }

        // 5) Pairs with NO interaction in the dataset (never say "safe")
        std::vector<std::string> none;
        for (const auto& p : rep.noInteraction)
            none.push_back("{\"a\":" + drugJson(p.first) + ",\"b\":" + drugJson(p.second) + "}");

        // 6) The same drug typed more than once (indexes into "resolved")
        std::vector<std::string> same;
        for (const auto& p : rep.sameIngredient)
            same.push_back("{\"first\":" + std::to_string(p.first) +
                           ",\"second\":" + std::to_string(p.second) + "}");

        return "{\"ok\":true"
               ",\"dataVersion\":" + quote(db.dataVersion()) +
               ",\"dataStatus\":" + quote(db.dataStatus()) +
               ",\"resolved\":[" + joinJson(resolved) + "]" +
               ",\"drugs\":[" + joinJson(drugs) + "]" +
               ",\"warnings\":[" + joinJson(warnings) + "]" +
               ",\"groups\":[" + joinJson(groups) + "]" +
               ",\"noInteraction\":[" + joinJson(none) + "]" +
               ",\"sameIngredient\":[" + joinJson(same) + "]}";
    }
};