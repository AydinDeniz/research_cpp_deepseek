#include <atomic>
#include <memory>
#include <vector>
#include <iostream>
#include <thread>
#include <cassert>

template <typename T, size_t Capacity>
class LockFreeCircularBuffer {
    static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be power of two");
    
    struct alignas(64) PaddedAtomic {
        std::atomic<size_t> value{0};
        char padding[64 - sizeof(std::atomic<size_t>)];
    };

public:
    LockFreeCircularBuffer() : buffer_(Capacity) {
        for (auto& w : written_) {
            w.store(false, std::memory_order_relaxed);
        }
    }

    bool push(const T& item) {
        size_t current_tail;
        size_t next_tail;
        const size_t mask = Capacity - 1;

        do {
            current_tail = tail_.value.load(std::memory_order_relaxed);
            next_tail = current_tail + 1;
            
            // Check if buffer is full
            if (next_tail - head_.value.load(std::memory_order_acquire) > Capacity) {
                return false;
            }
        } while (!tail_.value.compare_exchange_weak(
            current_tail, next_tail,
            std::memory_order_acq_rel,
            std::memory_order_relaxed));

        // Write data
        buffer_[current_tail & mask] = item;
        
        // Mark slot as written
        written_[current_tail & mask].store(true, std::memory_order_release);
        return true;
    }

    bool pop(T& item) {
        size_t current_head;
        size_t next_head;
        const size_t mask = Capacity - 1;

        do {
            current_head = head_.value.load(std::memory_order_relaxed);
            next_head = current_head + 1;
            
            // Check if buffer is empty
            if (current_head == tail_.value.load(std::memory_order_acquire)) {
                return false;
            }
            
            // Wait until the slot is written
            if (!written_[current_head & mask].load(std::memory_order_acquire)) {
                return false;
            }
        } while (!head_.value.compare_exchange_weak(
            current_head, next_head,
            std::memory_order_acq_rel,
            std::memory_order_relaxed));

        // Read data
        item = buffer_[current_head & mask];
        
        // Mark slot as free
        written_[current_head & mask].store(false, std::memory_order_release);
        return true;
    }

private:
    std::vector<T> buffer_;
    std::vector<std::atomic<bool>> written_{Capacity};
    PaddedAtomic head_;
    PaddedAtomic tail_;
};

// Example usage
int main() {
    constexpr size_t BufferSize = 1024;
    LockFreeCircularBuffer<int, BufferSize> buffer;

    // Producer thread
    auto producer = [&]() {
        for (int i = 0; i < 1000000; ++i) {
            while (!buffer.push(i)) {
                std::this_thread::yield();
            }
        }
    };

    // Consumer thread
    auto consumer = [&]() {
        int value;
        int count = 0;
        while (count < 1000000) {
            if (buffer.pop(value)) {
                ++count;
                // Process value
            } else {
                std::this_thread::yield();
            }
        }
    };

    std::thread p1(producer);
    std::thread p2(producer);
    std::thread c1(consumer);
    std::thread c2(consumer);

    p1.join();
    p2.join();
    c1.join();
    c2.join();

    std::cout << "All items processed successfully\n";
    return 0;
}