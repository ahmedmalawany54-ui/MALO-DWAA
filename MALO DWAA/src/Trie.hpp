#pragma once
#include <string>
#include <vector>
#include <utility>

// Trie (prefix tree) for autocomplete.
// It works on raw UTF-8 bytes, so Arabic and English both work.
// Children of a node are stored as a linked list (first child + next sibling),
// which keeps the code simple and uses little memory.
class Trie {
    struct Node {
        unsigned char ch;      // the byte stored in this node
        bool isEnd;            // true if a full name ends here
        int id;                // drug id for that name (-1 if none)
        Node* firstChild;
        Node* nextSibling;
        explicit Node(unsigned char c)
            : ch(c), isEnd(false), id(-1),
              firstChild(nullptr), nextSibling(nullptr) {}
    };

    Node* root;

    // Look for the child of 'parent' that holds byte 'c'.
    Node* findChild(Node* parent, unsigned char c) const {
        for (Node* n = parent->firstChild; n; n = n->nextSibling)
            if (n->ch == c) return n;
        return nullptr;
    }

    // Walk down the tree following string 's'. Returns nullptr if not found.
    Node* findNode(const std::string& s) const {
        Node* cur = root;
        for (unsigned char c : s) {
            cur = findChild(cur, c);
            if (!cur) return nullptr;
        }
        return cur;
    }

    // Collect up to 'limit' full names below 'node' (depth-first).
    void collect(Node* node, std::string& cur,
                 std::vector<std::pair<std::string, int>>& out,
                 size_t limit) const {
        if (out.size() >= limit) return;
        if (node->isEnd) out.push_back({cur, node->id});
        for (Node* c = node->firstChild; c && out.size() < limit; c = c->nextSibling) {
            cur.push_back(static_cast<char>(c->ch));
            collect(c, cur, out, limit);
            cur.pop_back();
        }
    }

    // Free the whole tree.
    void destroy(Node* n) {
        if (!n) return;
        destroy(n->firstChild);
        destroy(n->nextSibling);
        delete n;
    }

public:
    Trie() : root(new Node(0)) {}
    ~Trie() { destroy(root); }

    Trie(const Trie&) = delete;
    Trie& operator=(const Trie&) = delete;

    // Insert a name and link it to a drug id.
    void insert(const std::string& word, int id) {
        Node* cur = root;
        for (unsigned char c : word) {
            Node* child = findChild(cur, c);
            if (!child) {
                child = new Node(c);
                child->nextSibling = cur->firstChild;  // add at the head
                cur->firstChild = child;
            }
            cur = child;
        }
        cur->isEnd = true;
        cur->id = id;
    }

    // Exact search: returns the drug id, or -1 if the name does not exist.
    int getId(const std::string& word) const {
        Node* n = findNode(word);
        return (n && n->isEnd) ? n->id : -1;
    }

    // Autocomplete: up to 'limit' names that start with 'prefix'.
    std::vector<std::pair<std::string, int>>
    autocomplete(const std::string& prefix, size_t limit = 8) const {
        std::vector<std::pair<std::string, int>> out;
        Node* start = findNode(prefix);
        if (!start) return out;
        std::string cur = prefix;
        collect(start, cur, out, limit);
        return out;
    }
};