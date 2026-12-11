#include <iostream>
#include <cassert>
#include <string>
#include "../src/MaxHeap.hpp"

// A simple warning object, like the ones we will rank in the app.
struct Warning {
    int severity;          // 3 = major, 2 = moderate, 1 = minor
    std::string text;
    Warning() : severity(0), text("") {}
    Warning(int s, const std::string& t) : severity(s), text(t) {}
    // "a < b" means a is less severe than b
    bool operator<(const Warning& other) const { return severity < other.severity; }
};

int main() {
    // ---------- Heap of ints ----------
    MaxHeap<int> h;
    assert(h.empty());
    assert(h.size() == 0);

    int values[] = {5, 1, 9, 3, 7, 9, 2};
    for (int v : values) h.push(v);
    assert(h.size() == 7);
    assert(h.top() == 9);

    // Popping must give the numbers from biggest to smallest
    int expected[] = {9, 9, 7, 5, 3, 2, 1};
    for (int e : expected) {
        assert(h.top() == e);
        h.pop();
    }
    assert(h.empty());
    h.pop();                         // pop on empty heap does nothing
    assert(h.size() == 0);

    // ---------- Growth: more elements than the starting capacity ----------
    MaxHeap<int> big(2);
    for (int i = 0; i < 1000; i++) big.push(i);
    assert(big.size() == 1000);
    for (int i = 999; i >= 0; i--) {
        assert(big.top() == i);
        big.pop();
    }

    // ---------- Heap of warnings (the real use) ----------
    MaxHeap<Warning> w;
    w.push(Warning(1, "minor: A + B"));
    w.push(Warning(3, "major: C + D"));
    w.push(Warning(2, "moderate: E + F"));
    w.push(Warning(3, "major: G + H"));

    assert(w.top().severity == 3);
    w.pop();
    assert(w.top().severity == 3);
    w.pop();
    assert(w.top().severity == 2);
    assert(w.top().text == "moderate: E + F");
    w.pop();
    assert(w.top().severity == 1);
    w.pop();
    assert(w.empty());

    std::cout << "MaxHeap: all tests passed\n";
    return 0;
}