#include <iostream>
#include <cassert>
#include "../src/Trie.hpp"

// Helper: is 'name' inside the autocomplete results?
bool hasName(const std::vector<std::pair<std::string, int>>& v,
             const std::string& name) {
    for (auto& p : v) if (p.first == name) return true;
    return false;
}

int main() {
    Trie t;
    t.insert("panadol", 1);
    t.insert("paracetamol", 1);
    t.insert("pantoloc", 2);
    t.insert("بنادول", 1);          // Arabic
    t.insert("بانتولوك", 2);        // Arabic

    // Exact search
    assert(t.getId("panadol") == 1);
    assert(t.getId("pantoloc") == 2);
    assert(t.getId("بنادول") == 1);
    assert(t.getId("pana") == -1);      // only a prefix, not a full name
    assert(t.getId("xyz") == -1);

    // Autocomplete in English
    auto r1 = t.autocomplete("pan");
    assert(r1.size() == 2);
    assert(hasName(r1, "panadol"));
    assert(hasName(r1, "pantoloc"));

    // Autocomplete in Arabic
    auto r2 = t.autocomplete("بن");
    assert(r2.size() == 1);
    assert(hasName(r2, "بنادول"));

    // Prefix that does not exist
    assert(t.autocomplete("zzz").empty());

    // Limit works
    auto r3 = t.autocomplete("pa", 2);
    assert(r3.size() == 2);

    // Empty prefix returns names (up to the limit)
    assert(t.autocomplete("", 3).size() == 3);

    std::cout << "Trie: all tests passed\n";
    return 0;
}