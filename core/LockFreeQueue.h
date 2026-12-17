#pragma once
#include <atomic>
#include <vector>
#include <cstddef>

namespace LoudLock {

template <typename T, size_t Capacity>
class LockFreeQueue {
public:
    static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be a power of 2 for fast masking.");

    LockFreeQueue() : head(0), tail(0) {
        buffer.resize(Capacity);
    }

    ~LockFreeQueue() = default;

    // Push an item into the queue. Only the Producer calls this.
    // Returns true on success, false if the queue is full.
    bool Push(const T& item) {
        const size_t current_tail = tail.load(std::memory_order_relaxed);
        const size_t current_head = head.load(std::memory_order_acquire);

        if ((current_tail - current_head) >= Capacity) {
            return false; // Queue is full
        }

        buffer[current_tail & Mask] = item;
        tail.store(current_tail + 1, std::memory_order_release);
        return true;
    }

    // Pop an item from the queue. Only the Consumer calls this.
    // Returns true on success, false if the queue is empty.
    bool Pop(T& item) {
        const size_t current_head = head.load(std::memory_order_relaxed);
        const size_t current_tail = tail.load(std::memory_order_acquire);

        if (current_head == current_tail) {
            return false; // Queue is empty
        }

        item = buffer[current_head & Mask];
        head.store(current_head + 1, std::memory_order_release);
        return true;
    }

    // Check if the queue is empty
    bool IsEmpty() const {
        return head.load(std::memory_order_acquire) == tail.load(std::memory_order_acquire);
    }

    // Get current size of the queue
    size_t Size() const {
        const size_t current_head = head.load(std::memory_order_acquire);
        const size_t current_tail = tail.load(std::memory_order_acquire);
        return (current_tail >= current_head) ? (current_tail - current_head) : 0;
    }

private:
    std::vector<T> buffer;
    static constexpr size_t Mask = Capacity - 1;

    alignas(64) std::atomic<size_t> head;
    alignas(64) std::atomic<size_t> tail;
};

} // namespace LoudLock
