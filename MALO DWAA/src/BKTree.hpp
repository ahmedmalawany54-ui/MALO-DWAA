#pragma once
#include <string>
#include <vector>
#include <algorithm>
#include <cstdint>

// Convert a UTF-8 string into code points, so one Arabic letter
// (2 bytes in UTF-8) counts as ONE character in the distance.
inline std::vector<uint32_t> utf8ToCodePoints(const std::string& s) {
    std::vector<uint32_t> out;
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        uint32_t cp;
        size_t len;
        if (c < 0x80)           { cp = c;        len = 1; }
        else if ((c >> 5) == 6) { cp = c & 0x1F; len = 2; }
        else if ((c >> 4) == 14){ cp = c & 0x0F; len = 3; }
        else                    { cp = c & 0x07; len = 4; }
        for (size_t k = 1; k < len && i + k < s.size(); k++)
            cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        out.push_back(cp);
        i += len;
    }
    return out;
}

// Levenshtein distance (dynamic programming, two rows only).
// = minimum number of insert / delete / replace steps to turn a into b.
inline int levenshtein(const std::string& a, const std::string& b) {
    std::vector<uint32_t> x = utf8ToCodePoints(a);
    std::vector<uint32_t> y = utf8ToCodePoints(b);
    size_t n = x.size(), m = y.size();

    std::vector<int> prev(m + 1), cur(m + 1);
    for (size_t j = 0; j <= m; j++) prev[j] = static_cast<int>(j);

    for (size_t i = 1; i <= n; i++) {
        cur[0] = static_cast<int>(i);
        for (size_t j = 1; j <= m; j++) {
            int cost = (x[i - 1] == y[j - 1]) ? 0 : 1;
            cur[j] = std::min({prev[j] + 1,          // delete
                               cur[j - 1] + 1,       // insert
                               prev[j - 1] + cost}); // replace / match
        }
        prev.swap(cur);
    }
    return prev[m];
}

// One search result.
struct Match {
    std::string word;
    int id;
    int dist;
};

// BK-Tree: a tree where each edge is labeled with the Levenshtein
// distance between a node and its parent. It lets us search for
// similar words without comparing against every word.
class BKTree {
    struct Node {
        std::string word;
        int id;
        int dist;            // distance to the parent node
        Node* firstChild;
        Node* nextSibling;
        Node(const std::string& w, int i, int d)
            : word(w), id(i), dist(d),
              firstChild(nullptr), nextSibling(nullptr) {}
    };

    Node* root;

    void searchNode(Node* node, const std::string& q, int maxDist,
                    std::vector<Match>& out) const {
        int d = levenshtein(q, node->word);
        if (d <= maxDist) out.push_back({node->word, node->id, d});
        // Triangle inequality: only children with edge in [d-maxDist, d+maxDist]
        // can contain a match, so we skip all the other branches.
        for (Node* c = node->firstChild; c; c = c->nextSibling)
            if (c->dist >= d - maxDist && c->dist <= d + maxDist)
                searchNode(c, q, maxDist, out);
    }

    void destroy(Node* n) {
        if (!n) return;
        destroy(n->firstChild);
        destroy(n->nextSibling);
        delete n;
    }

public:
    BKTree() : root(nullptr) {}
    ~BKTree() { destroy(root); }

    BKTree(const BKTree&) = delete;
    BKTree& operator=(const BKTree&) = delete;

    void insert(const std::string& word, int id) {
        if (!root) { root = new Node(word, id, 0); return; }
        Node* cur = root;
        while (true) {
            int d = levenshtein(word, cur->word);
            if (d == 0) { cur->id = id; return; }   // same word: update id
            Node* child = cur->firstChild;
            while (child && child->dist != d) child = child->nextSibling;
            if (child) {
                cur = child;                         // go down this branch
            } else {
                Node* n = new Node(word, id, d);     // new branch
                n->nextSibling = cur->firstChild;
                cur->firstChild = n;
                return;
            }
        }
    }

    // All words within 'maxDist' edits of 'query', closest first.
    std::vector<Match> search(const std::string& query, int maxDist) const {
        std::vector<Match> out;
        if (root) searchNode(root, query, maxDist, out);
        std::sort(out.begin(), out.end(),
                  [](const Match& a, const Match& b) { return a.dist < b.dist; });
        return out;
    }
};