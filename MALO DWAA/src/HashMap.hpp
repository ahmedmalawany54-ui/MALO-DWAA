#pragma once
#include <string>
#include <cstdint>
#include <cstddef>

// Hash map with chaining: key = string, value = any type V.
// Each bucket holds a linked list of nodes that share the same index.
template <typename V>
class HashMap {
    struct Node {
        std::string key;
        V value;
        Node* next;
        Node(const std::string& k, const V& v, Node* n)
            : key(k), value(v), next(n) {}
    };

    Node** buckets;   // array of list heads
    size_t cap;       // number of buckets
    size_t count;     // number of stored pairs

    // FNV-1a hash: works on raw bytes, so Arabic (UTF-8) works too.
    static uint64_t hashString(const std::string& s) {
        uint64_t h = 14695981039346656037ULL;
        for (unsigned char c : s) {
            h ^= c;
            h *= 1099511628211ULL;
        }
        return h;
    }

    size_t indexOf(const std::string& key) const {
        return hashString(key) % cap;
    }

    // Double the buckets and re-link every node (keeps lists short).
    void rehash() {
        size_t newCap = cap * 2;
        Node** nb = new Node*[newCap]();
        for (size_t i = 0; i < cap; i++) {
            Node* cur = buckets[i];
            while (cur) {
                Node* nxt = cur->next;
                size_t idx = hashString(cur->key) % newCap;
                cur->next = nb[idx];
                nb[idx] = cur;
                cur = nxt;
            }
        }
        delete[] buckets;
        buckets = nb;
        cap = newCap;
    }

public:
    explicit HashMap(size_t initialCap = 64) : cap(initialCap), count(0) {
        buckets = new Node*[cap]();  // () sets all to nullptr
    }

    ~HashMap() {
        for (size_t i = 0; i < cap; i++) {
            Node* cur = buckets[i];
            while (cur) { Node* nxt = cur->next; delete cur; cur = nxt; }
        }
        delete[] buckets;
    }

    // Copying is disabled to keep the code simple and safe.
    HashMap(const HashMap&) = delete;
    HashMap& operator=(const HashMap&) = delete;

    // Insert, or update if the key already exists.
    void put(const std::string& key, const V& value) {
        size_t idx = indexOf(key);
        for (Node* c = buckets[idx]; c; c = c->next) {
            if (c->key == key) { c->value = value; return; }
        }
        buckets[idx] = new Node(key, value, buckets[idx]);
        count++;
        if (count > cap * 3 / 4) rehash();  // load factor > 0.75
    }

    // Returns pointer to the value, or nullptr if not found.
    V* get(const std::string& key) const {
        for (Node* c = buckets[indexOf(key)]; c; c = c->next)
            if (c->key == key) return &c->value;
        return nullptr;
    }

    bool contains(const std::string& key) const { return get(key) != nullptr; }

    bool remove(const std::string& key) {
        size_t idx = indexOf(key);
        Node* prev = nullptr;
        for (Node* c = buckets[idx]; c; prev = c, c = c->next) {
            if (c->key == key) {
                if (prev) prev->next = c->next; else buckets[idx] = c->next;
                delete c;
                count--;
                return true;
            }
        }
        return false;
    }

    size_t size() const { return count; }
};