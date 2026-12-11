#pragma once
#include <cstddef>

// Max-Heap stored in a dynamic array.
// The biggest element is always at index 0 (the top).
// For a node at index i:
//   parent      = (i - 1) / 2
//   left child  = 2 * i + 1
//   right child = 2 * i + 2
// T must support the operator< (a < b means "a is less important than b").
template <typename T>
class MaxHeap {
    T* data;
    size_t cap;
    size_t count;

    // Double the array size when it is full.
    void grow() {
        size_t newCap = cap * 2;
        T* nd = new T[newCap];
        for (size_t i = 0; i < count; i++) nd[i] = data[i];
        delete[] data;
        data = nd;
        cap = newCap;
    }

    // Move an element UP until its parent is bigger.
    void siftUp(size_t i) {
        while (i > 0) {
            size_t p = (i - 1) / 2;
            if (!(data[p] < data[i])) break;   // parent is already bigger
            T tmp = data[p]; data[p] = data[i]; data[i] = tmp;
            i = p;
        }
    }

    // Move an element DOWN until both children are smaller.
    void siftDown(size_t i) {
        while (true) {
            size_t l = 2 * i + 1;
            size_t r = 2 * i + 2;
            size_t biggest = i;
            if (l < count && data[biggest] < data[l]) biggest = l;
            if (r < count && data[biggest] < data[r]) biggest = r;
            if (biggest == i) break;
            T tmp = data[i]; data[i] = data[biggest]; data[biggest] = tmp;
            i = biggest;
        }
    }

public:
    explicit MaxHeap(size_t initialCap = 16) : cap(initialCap), count(0) {
        data = new T[cap];
    }
    ~MaxHeap() { delete[] data; }

    MaxHeap(const MaxHeap&) = delete;
    MaxHeap& operator=(const MaxHeap&) = delete;

    // Add an element: put it at the end, then move it up.
    void push(const T& value) {
        if (count == cap) grow();
        data[count] = value;
        siftUp(count);
        count++;
    }

    // Look at the biggest element (the heap must not be empty).
    const T& top() const { return data[0]; }

    // Remove the biggest element: move the last one to the top, then move it down.
    void pop() {
        if (count == 0) return;
        data[0] = data[count - 1];
        count--;
        if (count > 0) siftDown(0);
    }

    bool empty() const { return count == 0; }
    size_t size() const { return count; }
};