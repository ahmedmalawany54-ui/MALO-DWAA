#include <iostream>
#include <cassert>
#include "../src/HashMap.hpp"

int main() {
    HashMap<std::string> m;

    m.put("panadol", "paracetamol");
    m.put("بنادول", "paracetamol");          // Arabic key
    assert(*m.get("panadol") == "paracetamol");
    assert(*m.get("بنادول") == "paracetamol");
    assert(m.get("unknown") == nullptr);

    m.put("panadol", "acetaminophen");        // update existing key
    assert(*m.get("panadol") == "acetaminophen");
    assert(m.size() == 2);

    assert(m.remove("panadol") == true);      // remove
    assert(m.contains("panadol") == false);
    assert(m.remove("panadol") == false);

    // Stress test: forces several rehashes
    HashMap<int> big(4);
    for (int i = 0; i < 1000; i++) big.put("drug" + std::to_string(i), i);
    assert(big.size() == 1000);
    for (int i = 0; i < 1000; i++) assert(*big.get("drug" + std::to_string(i)) == i);

    std::cout << "HashMap: all tests passed\n";
    return 0;
}