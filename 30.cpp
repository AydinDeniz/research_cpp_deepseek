#include <queue>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <memory>
#include <algorithm>
#include <atomic>
#include <vector>
#include <stdexcept>

template <typename T>
class ConcurrentPriorityQueue {
public:
    struct QueueItem {
        T data;
        int priority;
        std::chrono::system_clock::time_point timestamp;

        bool operator<(const QueueItem& other) const {
            // Higher priority first, then older items first
            if (priority != other.priority) 
                return priority < other.priority;
            return timestamp > other.timestamp;
        }
    };

    ConcurrentPriorityQueue(size_t max_size = 1000, 
                           size_t max_priority_levels = 10)
        : max_size(max_size),
          max_priority_levels(max_priority_levels),
          shutdown_flag(false) {}

    bool try_push(const T& item, int priority = 0, 
                 std::chrono::milliseconds timeout = std::chrono::milliseconds(0)) {
        return emplace(item, priority, timeout);
    }

    template <typename... Args>
    bool emplace(Args&&... args, int priority = 0,
                std::chrono::milliseconds timeout = std::chrono::milliseconds(0)) {
        std::unique_lock<std::mutex> lock(mutex);
        if (shutdown_flag) return false;

        auto pred = [this]() { 
            return queue.size() < max_size || shutdown_flag; 
        };

        if (timeout.count() > 0) {
            if (!cv_producer.wait_for(lock, timeout, pred)) {
                return false;
            }
        } else {
            cv_producer.wait(lock, pred);
        }

        if (shutdown_flag) return false;

        queue.push({
            T(std::forward<Args>(args)...), 
            std::clamp(priority, 0, static_cast<int>(max_priority_levels - 1)),
            std::chrono::system_clock::now()
        });

        lock.unlock();
        cv_consumer.notify_one();
        return true;
    }

    bool try_pop(T& value, std::chrono::milliseconds timeout = std::chrono::milliseconds(0)) {
        std::unique_lock<std::mutex> lock(mutex);
        if (shutdown_flag && queue.empty()) return false;

        auto pred = [this]() { return !queue.empty() || shutdown_flag; };

        if (timeout.count() > 0) {
            if (!cv_consumer.wait_for(lock, timeout, pred)) {
                return false;
            }
        } else {
            cv_consumer.wait(lock, pred);
        }

        if (queue.empty()) return false;

        value = std::move(queue.top().data);
        queue.pop();

        lock.unlock();
        cv_producer.notify_one();
        return true;
    }

    void shutdown() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            shutdown_flag = true;
        }
        cv_consumer.notify_all();
        cv_producer.notify_all();
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex);
        return queue.size();
    }

    size_t get_max_size() const { return max_size; }
    size_t get_priority_levels() const { return max_priority_levels; }

    // Advanced statistics
    struct QueueStats {
        size_t total_pushed = 0;
        size_t total_popped = 0;
        size_t current_size = 0;
        size_t max_observed_size = 0;
        size_t push_timeouts = 0;
        size_t pop_timeouts = 0;
    };

    QueueStats get_stats() const {
        std::lock_guard<std::mutex> lock(mutex);
        return stats;
    }

private:
    mutable std::mutex mutex;
    std::priority_queue<QueueItem> queue;
    std::condition_variable cv_producer;
    std::condition_variable cv_consumer;
    size_t max_size;
    size_t max_priority_levels;
    std::atomic<bool> shutdown_flag;
    QueueStats stats;

    void update_stats(bool is_push) {
        if (is_push) {
            stats.total_pushed++;
            stats.current_size++;
            stats.max_observed_size = std::max(stats.max_observed_size, stats.current_size);
        } else {
            stats.total_popped++;
            stats.current_size--;
        }
    }
};

// Example usage with worker threads
int main() {
    ConcurrentPriorityQueue<std::string> queue(100, 5);
    
    // Producer thread
    auto producer = [&queue]() {
        for (int i = 0; i < 100; ++i) {
            bool success = queue.try_push("Item " + std::to_string(i), 
                                         i % 5, 
                                         std::chrono::seconds(1));
            if (!success) {
                std::cerr << "Producer timeout!\n";
            }
        }
    };

    // Consumer thread
    auto consumer = [&queue]() {
        std::string item;
        while (queue.try_pop(item, std::chrono::seconds(1))) {
            std::cout << "Consumed: " << item << "\n";
        }
    };

    std::thread p1(producer);
    std::thread c1(consumer), c2(consumer);

    p1.join();
    queue.shutdown();
    c1.join();
    c2.join();

    auto stats = queue.get_stats();
    std::cout << "Queue Statistics:\n"
              << "Total pushed: " << stats.total_pushed << "\n"
              << "Total popped: " << stats.total_popped << "\n"
              << "Max size: " << stats.max_observed_size << "\n"
              << "Push timeouts: " << stats.push_timeouts << "\n"
              << "Pop timeouts: " << stats.pop_timeouts << "\n";

    return 0;
}