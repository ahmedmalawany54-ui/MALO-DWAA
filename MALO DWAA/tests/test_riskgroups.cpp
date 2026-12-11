#include <iostream>
#include <cassert>
#include <vector>
#include "../src/RiskGroups.hpp"

int main() {
    // ---------- Case 1: a triangle of MINOR interactions ----------
    // Each pair is mild, but the three drugs together are a risky group.
    {
        Graph g;
        g.addEdge(0, 1, 1, 10);
        g.addEdge(1, 2, 1, 11);
        g.addEdge(0, 2, 1, 12);
        std::vector<int> sel = {0, 1, 2};
        auto groups = findRiskGroups(g, sel);
        assert(groups.size() == 1);
        assert(groups[0].drugs.size() == 3);
        assert(groups[0].pairCount == 3);
        assert(groups[0].totalSeverity == 3);
        assert(groups[0].maxSeverity == 1);
    }

    // ---------- Case 2: only a pair -> no group of 3 ----------
    {
        Graph g;
        g.addEdge(0, 1, 3, 10);
        std::vector<int> sel = {0, 1};
        assert(findRiskGroups(g, sel).empty());
    }

    // ---------- Case 3: a path (0-1, 1-2) is NOT a group ----------
    // Drug 0 and drug 2 do not interact, so it is not a full group.
    {
        Graph g;
        g.addEdge(0, 1, 2, 10);
        g.addEdge(1, 2, 2, 11);
        std::vector<int> sel = {0, 1, 2};
        assert(findRiskGroups(g, sel).empty());
    }

    // ---------- Case 4: 4 drugs all connected -> ONE group of 4 ----------
    // (not four groups of 3)
    {
        Graph g;
        for (int a = 0; a < 4; a++)
            for (int b = a + 1; b < 4; b++)
                g.addEdge(a, b, 2, 100 + a * 10 + b);
        std::vector<int> sel = {0, 1, 2, 3};
        auto groups = findRiskGroups(g, sel);
        assert(groups.size() == 1);
        assert(groups[0].drugs.size() == 4);
        assert(groups[0].pairCount == 6);
        assert(groups[0].totalSeverity == 12);
    }

    // ---------- Case 5: two triangles sharing one drug ----------
    {
        Graph g;
        g.addEdge(0, 1, 1, 1);
        g.addEdge(1, 2, 1, 2);
        g.addEdge(0, 2, 1, 3);
        g.addEdge(2, 3, 1, 4);
        g.addEdge(3, 4, 1, 5);
        g.addEdge(2, 4, 1, 6);
        std::vector<int> sel = {0, 1, 2, 3, 4};
        auto groups = findRiskGroups(g, sel);
        assert(groups.size() == 2);
    }

    // ---------- Case 6: severities are added up ----------
    {
        Graph g;
        g.addEdge(0, 1, 1, 1);   // minor
        g.addEdge(1, 2, 2, 2);   // moderate
        g.addEdge(0, 2, 3, 3);   // major
        std::vector<int> sel = {0, 1, 2};
        auto groups = findRiskGroups(g, sel);
        assert(groups.size() == 1);
        assert(groups[0].totalSeverity == 6);
        assert(groups[0].maxSeverity == 3);
    }

    // ---------- Case 7: only the SELECTED drugs count ----------
    {
        Graph g;
        for (int a = 0; a < 4; a++)
            for (int b = a + 1; b < 4; b++)
                g.addEdge(a, b, 2, 1);
        std::vector<int> sel = {0, 1, 2};      // drug 3 is not selected
        auto groups = findRiskGroups(g, sel);
        assert(groups.size() == 1);
        assert(groups[0].drugs.size() == 3);
    }

    // ---------- Case 8: empty selection ----------
    {
        Graph g;
        g.addEdge(0, 1, 3, 1);
        std::vector<int> sel;
        assert(findRiskGroups(g, sel).empty());
    }

    // ---------- Case 9: minimum group size of 2 ----------
    {
        Graph g;
        g.addEdge(0, 1, 3, 1);
        std::vector<int> sel = {0, 1};
        auto groups = findRiskGroups(g, sel, 2);
        assert(groups.size() == 1);
        assert(groups[0].drugs.size() == 2);
    }

    std::cout << "RiskGroups (DFS): all tests passed\n";
    return 0;
}