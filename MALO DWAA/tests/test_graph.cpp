#include <iostream>
#include <cassert>
#include "../src/Graph.hpp"

int main() {
    Graph g;

    // Empty graph
    assert(g.nodeCount() == 0);
    assert(g.edgeCount() == 0);
    assert(g.getSeverity(0, 1) == 0);      // no interaction found

    // Add interactions: (drug a, drug b, severity, interaction id)
    g.addEdge(0, 1, 3, 100);               // major
    g.addEdge(1, 2, 2, 101);               // moderate
    g.addEdge(0, 3, 1, 102);               // minor

    assert(g.nodeCount() == 4);
    assert(g.edgeCount() == 3);

    // Undirected: works in both directions
    assert(g.hasEdge(0, 1) && g.hasEdge(1, 0));
    assert(g.getSeverity(0, 1) == 3);
    assert(g.getSeverity(1, 0) == 3);
    assert(g.getEdge(1, 2)->interactionId == 101);

    // Missing pair
    assert(!g.hasEdge(2, 3));
    assert(g.getSeverity(2, 3) == 0);

    // Updating an existing edge does not create a new one
    g.addEdge(0, 1, 2, 200);
    assert(g.edgeCount() == 3);
    assert(g.getSeverity(1, 0) == 2);
    assert(g.getEdge(0, 1)->interactionId == 200);

    // Degree and neighbors
    assert(g.degree(0) == 2);              // 0 is linked to 1 and 3
    assert(g.degree(1) == 2);              // 1 is linked to 0 and 2
    int count = 0;
    for (const Graph::Edge* e = g.firstEdge(0); e; e = e->next) count++;
    assert(count == 2);

    // Invalid input is ignored
    g.addEdge(5, 5, 3, 1);                 // self-loop
    g.addEdge(-1, 2, 3, 1);                // negative id
    assert(g.edgeCount() == 3);
    assert(g.firstEdge(99) == nullptr);    // node that does not exist

    // Growth: a big id forces the array to grow
    g.addEdge(0, 500, 3, 7);
    assert(g.nodeCount() == 501);
    assert(g.getSeverity(500, 0) == 3);
    assert(g.edgeCount() == 4);

    std::cout << "Graph: all tests passed\n";
    return 0;
}