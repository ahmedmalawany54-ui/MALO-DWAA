#pragma once
#include <vector>
#include <cstddef>
#include "Graph.hpp"

// A risky group: 3+ drugs where EVERY pair has a known interaction.
struct RiskGroup {
    std::vector<int> drugs;   // drug ids inside the group
    int totalSeverity;        // sum of the severities of all pairs
    int maxSeverity;          // the most severe pair in the group
    int pairCount;            // number of pairs inside the group
};

// Finds risky groups among the drugs the user selected.
// Uses DFS with backtracking: grow a group one drug at a time,
// and go back (pop) when no more drugs can be added.
class RiskGroupFinder {
    const Graph& g;
    const std::vector<int>& selected;   // drug ids chosen by the user
    size_t minSize;
    std::vector<int> current;           // positions inside 'selected'
    std::vector<RiskGroup> result;

    // Does candidate 'c' interact with every drug already in the group?
    bool connectsToAll(size_t c) const {
        for (size_t idx : current)
            if (!g.hasEdge(selected[idx], selected[c])) return false;
        return true;
    }

    bool inCurrent(size_t c) const {
        for (size_t idx : current) if (idx == c) return true;
        return false;
    }

    // A group is maximal if no other selected drug can still be added.
    // (So a group of 4 is not also reported as four groups of 3.)
    bool isMaximal() const {
        for (size_t c = 0; c < selected.size(); c++)
            if (!inCurrent(c) && connectsToAll(c)) return false;
        return true;
    }

    void record() {
        RiskGroup grp;
        grp.totalSeverity = 0;
        grp.maxSeverity = 0;
        grp.pairCount = 0;
        for (size_t idx : current) grp.drugs.push_back(selected[idx]);
        for (size_t i = 0; i < grp.drugs.size(); i++) {
            for (size_t j = i + 1; j < grp.drugs.size(); j++) {
                int s = g.getSeverity(grp.drugs[i], grp.drugs[j]);
                grp.totalSeverity += s;
                if (s > grp.maxSeverity) grp.maxSeverity = s;
                grp.pairCount++;
            }
        }
        result.push_back(grp);
    }

    // DFS: try to add each drug from position 'start' onward.
    // Going only forward means every group is found exactly once.
    void dfs(size_t start) {
        for (size_t next = start; next < selected.size(); next++) {
            if (!connectsToAll(next)) continue;
            current.push_back(next);                       // go deeper
            if (current.size() >= minSize && isMaximal()) record();
            dfs(next + 1);
            current.pop_back();                            // backtrack
        }
    }

public:
    RiskGroupFinder(const Graph& graph, const std::vector<int>& sel, size_t minGroupSize = 3)
        : g(graph), selected(sel), minSize(minGroupSize) {}

    std::vector<RiskGroup> find() {
        result.clear();
        current.clear();
        dfs(0);
        return result;
    }
};

// Easy helper to call from other files.
inline std::vector<RiskGroup> findRiskGroups(const Graph& g,
                                             const std::vector<int>& selected,
                                             size_t minSize = 3) {
    RiskGroupFinder finder(g, selected, minSize);
    return finder.find();
}