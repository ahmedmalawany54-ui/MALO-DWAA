#include <iostream>
#include <cassert>
#include "../src/BKTree.hpp"

// Helper: is 'w' inside the results?
bool hasWord(const std::vector<Match>& v, const std::string& w) {
    for (auto& m : v) if (m.word == w) return true;
    return false;
}

int main() {
    // ---------- Levenshtein ----------
    assert(levenshtein("abc", "abc") == 0);
    assert(levenshtein("", "abc") == 3);
    assert(levenshtein("kitten", "sitting") == 3);
    // Arabic: one extra letter = distance 1 (letters counted, not bytes)
    assert(levenshtein("بنادول", "بانادول") == 1);
    assert(levenshtein("بنادول", "بنادوك") == 1);

    // ---------- BK-Tree ----------
    BKTree t;
    t.insert("panadol", 1);
    t.insert("paracetamol", 1);
    t.insert("pantoloc", 2);
    t.insert("brufen", 3);
    t.insert("cataflam", 4);
    t.insert("بنادول", 1);

    // Exact match
    auto r0 = t.search("panadol", 0);
    assert(r0.size() == 1);
    assert(r0[0].id == 1 && r0[0].dist == 0);

    // Typo / Franco spelling: "bnadol" -> "panadol"
    auto r1 = t.search("bnadol", 2);
    assert(!r1.empty());
    assert(r1[0].word == "panadol");
    assert(r1[0].dist == 2);

    // Missing letter
    auto r2 = t.search("panadl", 1);
    assert(hasWord(r2, "panadol"));

    // Arabic typo
    auto r3 = t.search("بنادل", 1);
    assert(hasWord(r3, "بنادول"));

    // Nothing close
    assert(t.search("xyzxyz", 1).empty());

    // ---------- Compare with brute force ----------
    // The BK-Tree must return exactly the same words as checking everything.
    BKTree big;
    std::vector<std::string> words;
    for (int i = 0; i < 200; i++) {
        std::string w = "drug" + std::to_string(i);
        words.push_back(w);
        big.insert(w, i);
    }
    const char* queries[] = {"drug12", "drug7", "drug199", "drgu50", "drug"};
    for (const char* q : queries) {
        for (int maxD = 0; maxD <= 2; maxD++) {
            size_t expected = 0;
            for (auto& w : words)
                if (levenshtein(q, w) <= maxD) expected++;
            assert(big.search(q, maxD).size() == expected);
        }
    }

    std::cout << "BKTree + Levenshtein: all tests passed\n";
    return 0;
}