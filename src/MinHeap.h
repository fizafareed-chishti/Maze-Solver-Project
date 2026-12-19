#ifndef MIN_HEAP_H
#define MIN_HEAP_H

#include <cstddef>
#include <stdexcept>
#include <utility>
#include <vector>

// Custom Binary Min-Heap backed by std::vector.
// The smallest element (according to operator<) is always at index 0.
// Replaces std::priority_queue for Dijkstra's Algorithm and A*.
template <typename T>
class MinHeap {
public:
    // Inserts a new value and restores heap order upward. O(log n).
    void push(const T& value) {
        data_.push_back(value);
        siftUp(data_.size() - 1);
    }

    // Removes the smallest element and restores heap order downward. O(log n).
    void pop() {
        if (empty()) {
            throw std::out_of_range("MinHeap::pop() called on an empty heap");
        }
        if (data_.size() == 1) {
            data_.pop_back();
            return;
        }
        // Move the last element to the root, then sink it into its right spot.
        data_[0] = std::move(data_.back());
        data_.pop_back();
        siftDown(0);
    }

    // Returns a read-only reference to the smallest element. Throws if empty. O(1).
    const T& top() const {
        if (empty()) {
            throw std::out_of_range("MinHeap::top() called on an empty heap");
        }
        return data_[0];
    }

    // Returns true if the heap contains no elements. O(1).
    bool empty() const {
        return data_.empty();
    }

    // Returns the number of elements in the heap. O(1).
    std::size_t size() const {
        return data_.size();
    }

    // Removes all elements from the heap. O(n).
    void clear() {
        data_.clear();
    }

private:
    std::vector<T> data_;

    // Index of the parent node in a 0-indexed binary heap.
    static std::size_t parentIndex(std::size_t i) {
        return (i - 1) / 2;
    }

    // Index of the left child node.
    static std::size_t leftChild(std::size_t i) {
        return 2 * i + 1;
    }

    // Index of the right child node.
    static std::size_t rightChild(std::size_t i) {
        return 2 * i + 2;
    }

    // Moves node at index i up until its parent is smaller or equal.
    void siftUp(std::size_t i) {
        while (i > 0) {
            std::size_t parent = parentIndex(i);
            if (data_[i] < data_[parent]) {
                std::swap(data_[i], data_[parent]);
                i = parent;
            } else {
                break;
            }
        }
    }

    // Moves node at index i down until both children are larger or equal.
    void siftDown(std::size_t i) {
        std::size_t n = data_.size();
        while (true) {
            std::size_t left = leftChild(i);
            std::size_t right = rightChild(i);
            std::size_t smallest = i;

            if (left < n && data_[left] < data_[smallest]) {
                smallest = left;
            }
            if (right < n && data_[right] < data_[smallest]) {
                smallest = right;
            }

            if (smallest != i) {
                std::swap(data_[i], data_[smallest]);
                i = smallest;
            } else {
                break;
            }
        }
    }
};

#endif // MIN_HEAP_H
