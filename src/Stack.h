#ifndef STACK_H
#define STACK_H

#include <cstddef>
#include <stdexcept>
#include <vector>

// Custom LIFO (Last-In, First-Out) Stack built on top of std::vector.
// Replaces std::stack for DFS and recursive-backtracker maze generation.
template <typename T>
class Stack {
public:
    // Adds a new element to the top of the stack. O(1) amortized.
    void push(const T& value) {
        data_.push_back(value);
    }

    // Removes the top element from the stack. Throws if empty. O(1).
    void pop() {
        if (empty()) {
            throw std::out_of_range("Stack::pop() called on an empty stack");
        }
        data_.pop_back();
    }

    // Returns a read-only reference to the top element. Throws if empty. O(1).
    const T& top() const {
        if (empty()) {
            throw std::out_of_range("Stack::top() called on an empty stack");
        }
        return data_.back();
    }

    // Returns a modifiable reference to the top element. Throws if empty. O(1).
    T& top() {
        if (empty()) {
            throw std::out_of_range("Stack::top() called on an empty stack");
        }
        return data_.back();
    }

    // Returns true if the stack has no elements. O(1).
    bool empty() const {
        return data_.empty();
    }

    // Returns the number of elements currently in the stack. O(1).
    std::size_t size() const {
        return data_.size();
    }

    // Removes all elements from the stack. O(n).
    void clear() {
        data_.clear();
    }

private:
    std::vector<T> data_;
};

#endif // STACK_H
