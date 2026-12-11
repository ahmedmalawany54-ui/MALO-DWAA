#pragma once
#include <string>
#include <vector>
#include <algorithm>
#include <utility>
#include "DrugDatabase.hpp"
#include "MaxHeap.hpp"
#include "RiskGroups.hpp"

// How a typed name was understood.
enum class MatchKind {
    Exact,      // the name exists in the dataset
    Franco,     // Franco-Arabic converted to Arabic, then found
    Fuzzy,      // spelling mistake corrected by the BK-Tree
    NotFound    // not found (or too many equal candidates)
};

// The result of understanding one typed name.
struct Resolved {
    std::string input;                      // exactly what the user typed
    int drugId = -1;                        // -1 if not found
    MatchKind kind = MatchKind::NotFound;
    std::string matchedName;                // the dataset name we matched to
    int distance = 0;                       // number of typos (Fuzzy only)
    std::vector<std::string> suggestions;   // "did you mean...?" when ambiguous
};

// How many typos we allow depends on the name length.
// Short names get fewer, because they are easy to confuse.
inline int allowedTypos(const std::string& key) {
    size_t len = utf8ToCodePoints(key).size();
    if (len <= 3) return 0;
    if (len <= 5) return 1;
    if (len <= 9) return 2;
    return 3;
}

// Understand one typed name: exact -> Franco -> fuzzy (BK-Tree).
inline Resolved resolveName(const DrugDatabase& db, const std::string& input) {
    Resolved r;
    r.input = input;

    std::string key = normalizeName(input);
    if (key.empty()) return r;

    // 1) Exact match (HashMap)
    int id = db.findDrug(key);
    if (id >= 0) {
        r.drugId = id; r.kind = MatchKind::Exact; r.matchedName = key;
        return r;
    }

    // 2) Franco-Arabic: convert to Arabic and try again
    std::string arabic;
    bool franco = isFranco(input);
    if (franco) {
        arabic = francoToArabic(input);
        id = db.findDrug(arabic);
        if (id >= 0) {
            r.drugId = id; r.kind = MatchKind::Franco; r.matchedName = arabic;
            return r;
        }
    }

    // 3) Typo-tolerant search (BK-Tree), for the typed text and its Arabic version
    std::vector<Match> all = db.getBKTree().search(key, allowedTypos(key));
    if (franco) {
        std::vector<Match> more = db.getBKTree().search(arabic, allowedTypos(arabic));
        all.insert(all.end(), more.begin(), more.end());
    }
    if (all.empty()) return r;

    std::stable_sort(all.begin(), all.end(),
                     [](const Match& a, const Match& b) { return a.dist < b.dist; });
    int best = all[0].dist;

    // Collect the different drugs that share the best distance
    std::vector<int> ids;
    std::vector<std::string> names;
    for (const Match& m : all) {
        if (m.dist != best) break;
        bool seen = false;
        for (int x : ids) if (x == m.id) seen = true;
        if (!seen) { ids.push_back(m.id); names.push_back(m.word); }
    }

    if (ids.size() == 1) {                  // one clear winner
        r.drugId = ids[0]; r.kind = MatchKind::Fuzzy;
        r.matchedName = names[0]; r.distance = best;
        return r;
    }
    // Several drugs are equally close: do NOT guess, only suggest.
    for (size_t i = 0; i < names.size() && i < 3; i++)
        r.suggestions.push_back(names[i]);
    return r;
}

// One interaction warning between two drugs (this is what goes in the Max-Heap).
struct PairWarning {
    int severity = 0;
    int interactionId = -1;
    int drugA = -1, drugB = -1;
    // "a < b" means a is LESS important than b.
    // Same severity: the smaller interaction id comes first (stable order).
    bool operator<(const PairWarning& o) const {
        if (severity != o.severity) return severity < o.severity;
        return interactionId > o.interactionId;
    }
};

// A risky group of 3+ drugs (also ranked with a Max-Heap).
struct GroupWarning {
    RiskGroup group;
    bool operator<(const GroupWarning& o) const {
        if (group.totalSeverity != o.group.totalSeverity)
            return group.totalSeverity < o.group.totalSeverity;
        return group.maxSeverity < o.group.maxSeverity;
    }
};

// Everything the interface needs to show.
struct CheckReport {
    std::vector<Resolved> resolved;                 // one per typed name
    std::vector<int> drugIds;                       // the different drugs found
    std::vector<PairWarning> warnings;              // most severe first
    std::vector<RiskGroup> groups;                  // most severe first
    std::vector<std::pair<int, int>> noInteraction; // pairs with NOTHING in the dataset
    std::vector<std::pair<int, int>> sameIngredient;// indexes into 'resolved'
};

// The main function: check a list of typed drug names.
inline CheckReport checkDrugs(const DrugDatabase& db,
                              const std::vector<std::string>& inputs) {
    CheckReport rep;

    // Step 1: understand every typed name
    for (const std::string& in : inputs)
        rep.resolved.push_back(resolveName(db, in));

    // Step 2: collect the different drugs; detect the same drug typed twice
    for (size_t i = 0; i < rep.resolved.size(); i++) {
        int id = rep.resolved[i].drugId;
        if (id < 0) continue;
        bool seen = false;
        for (size_t j = 0; j < i; j++) {
            if (rep.resolved[j].drugId == id) {
                if (!seen) rep.sameIngredient.push_back({(int)j, (int)i});
                seen = true;
            }
        }
        if (!seen) rep.drugIds.push_back(id);
    }

    // Step 3: check every pair in the Graph, rank the warnings with the Max-Heap
    MaxHeap<PairWarning> heap;
    for (size_t i = 0; i < rep.drugIds.size(); i++) {
        for (size_t j = i + 1; j < rep.drugIds.size(); j++) {
            int a = rep.drugIds[i], b = rep.drugIds[j];
            const Graph::Edge* e = db.getGraph().getEdge(a, b);
            if (e) {
                PairWarning w;
                w.severity = e->severity;
                w.interactionId = e->interactionId;
                w.drugA = a; w.drugB = b;
                heap.push(w);
            } else {
                rep.noInteraction.push_back({a, b});
            }
        }
    }
    while (!heap.empty()) { rep.warnings.push_back(heap.top()); heap.pop(); }

    // Step 4: risky groups of 3+ drugs (DFS), ranked with a Max-Heap too
    std::vector<RiskGroup> found = findRiskGroups(db.getGraph(), rep.drugIds);
    MaxHeap<GroupWarning> gheap;
    for (const RiskGroup& g : found) {
        GroupWarning gw;
        gw.group = g;
        gheap.push(gw);
    }
    while (!gheap.empty()) { rep.groups.push_back(gheap.top().group); gheap.pop(); }

    return rep;
}