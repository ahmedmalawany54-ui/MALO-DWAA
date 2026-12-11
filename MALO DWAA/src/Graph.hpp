#pragma once
#include <cstddef>

// Undirected weighted graph stored as an adjacency list.
//   node  = a drug (its id is the node number: 0, 1, 2, ...)
//   edge  = an interaction between two drugs
//   weight = severity: 1 = minor, 2 = moderate, 3 = major
// Each node keeps a linked list of its edges.
class Graph {
public:
    struct Edge {
        int to;              // the other drug
        int severity;        // edge weight
        int interactionId;   // index of the interaction details (text) in the dataset
        Edge* next;          // next edge of the same node
    };

private:
    Edge** heads;   // heads[i] = first edge of node i
    int cap;        // size of the heads array
    int nodes;      // number of nodes (= highest used id + 1)
    int edges;      // number of undirected edges

    // Make sure node 'id' exists; grow the array if needed.
    void ensureNode(int id) {
        if (id >= cap) {
            int newCap = cap;
            while (newCap <= id) newCap *= 2;
            Edge** nh = new Edge*[newCap]();
            for (int i = 0; i < cap; i++) nh[i] = heads[i];
            delete[] heads;
            heads = nh;
            cap = newCap;
        }
        if (id >= nodes) nodes = id + 1;
    }

    // Find the edge from a to b (nullptr if none).
    Edge* findEdgeMutable(int a, int b) const {
        if (a < 0 || a >= nodes) return nullptr;
        for (Edge* e = heads[a]; e; e = e->next)
            if (e->to == b) return e;
        return nullptr;
    }

    // Add one directed edge a -> b at the head of a's list.
    void addDirected(int a, int b, int severity, int interactionId) {
        Edge* e = new Edge{b, severity, interactionId, heads[a]};
        heads[a] = e;
    }

public:
    Graph() : cap(16), nodes(0), edges(0) { heads = new Edge*[cap](); }

    ~Graph() {
        for (int i = 0; i < cap; i++) {
            Edge* e = heads[i];
            while (e) { Edge* nxt = e->next; delete e; e = nxt; }
        }
        delete[] heads;
    }

    Graph(const Graph&) = delete;
    Graph& operator=(const Graph&) = delete;

    // Add an interaction between drug a and drug b (both directions).
    // If it already exists, its severity and details are updated.
    void addEdge(int a, int b, int severity, int interactionId) {
        if (a < 0 || b < 0 || a == b) return;
        ensureNode(a);
        ensureNode(b);
        Edge* ab = findEdgeMutable(a, b);
        if (ab) {
            ab->severity = severity;
            ab->interactionId = interactionId;
            Edge* ba = findEdgeMutable(b, a);
            if (ba) { ba->severity = severity; ba->interactionId = interactionId; }
            return;
        }
        addDirected(a, b, severity, interactionId);
        addDirected(b, a, severity, interactionId);
        edges++;
    }

    // The edge between a and b, or nullptr if no interaction is known.
    const Edge* getEdge(int a, int b) const { return findEdgeMutable(a, b); }

    bool hasEdge(int a, int b) const { return getEdge(a, b) != nullptr; }

    // Severity between a and b (0 = no interaction found in the dataset).
    int getSeverity(int a, int b) const {
        const Edge* e = getEdge(a, b);
        return e ? e->severity : 0;
    }

    // First edge of a node, to loop over its neighbors:
    //   for (auto* e = g.firstEdge(x); e; e = e->next) ...
    const Edge* firstEdge(int node) const {
        if (node < 0 || node >= nodes) return nullptr;
        return heads[node];
    }

    // Number of interactions of one drug.
    int degree(int node) const {
        int d = 0;
        for (const Edge* e = firstEdge(node); e; e = e->next) d++;
        return d;
    }

    int nodeCount() const { return nodes; }
    int edgeCount() const { return edges; }
};