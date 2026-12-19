#ifndef QUEUE_H
#define QUEUE_H

#include <cstddef>
#include <stdexcept>
#include <vector>

// Custom FIFO (First-In, First-Out) Queue built on top of std::vector.
// Uses a moving head index so pop() avoids shifting every element.
// Replaces std::queue for Breadth-First Search (BFS).
template <typename T>
class Queue {
public:
    // Adds a new element to the back of the queue. O(1) amortized.
    void push(const T& value) {
        data_.push_back(value);
    }

    // Removes the front element from the queue. O(1) amortized.
    void pop() {
        if (empty()) {
            throw std::out_of_range("Queue::pop() called on an empty queue");
        }
        ++head_;

        // If all items were consumed, reset immediately to keep memory small.
        if (head_ == data_.size()) {
            data_.clear();
            head_ = 0;
        } else if (head_ >= 64 && head_ * 2 >= data_.size()) {
            // Compact unused front slots occasionally so vector doesn't grow forever.
            std::vector<T> remaining(data_.begin() + static_cast<std::ptrdiff_t>(head_),
                                     data_.end());
            data_.swap(remaining);
            head_ = 0;
        }
    }

    // Returns a read-only reference to the front element. Throws if empty. O(1).
    const T& front() const {
        if (empty()) {
            throw std::out_of_range("Queue::front() called on an empty queue");
        }
        return data_[head_];
    }

    // Returns a modifiable reference to the front element. Throws if empty. O(1).
    T& front() {
        if (empty()) {
            throw std::out_of_range("Queue::front() called on an empty queue");
        }
        return data_[head_];
    }

    // Returns true if the queue has no active elements. O(1).
    bool empty() const {
        return head_ >= data_.size();
    }

    // Returns the number of active elements in the queue. O(1).
    std::size_t size() const {
        return data_.size() - head_;
    }

    // Removes all elements and resets the front index. O(n).
    void clear() {
        data_.clear();
        head_ = 0;
    }

private:
    std::vector<T> data_;
    std::size_t head_ = 0;
};

#endif // QUEUE_H
