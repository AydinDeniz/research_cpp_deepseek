#include <unordered_map>
#include <mutex>
#include <chrono>
#include <thread>
#include <condition_variable>
#include <optional>
#include <functional>

template<typename Key, typename Value>
class ExpiringCache {
public:
    ExpiringCache(std::chrono::milliseconds default_ttl,
                  std::chrono::milliseconds cleanup_interval = std::chrono::seconds(1))
        : default_ttl_(default_ttl),
          cleanup_interval_(cleanup_interval),
          stop_(false) {
        cleaner_ = std::thread(&ExpiringCache::cleanup_loop, this);
    }

    ~ExpiringCache() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stop_ = true;
        }
        cv_.notify_all();
        if (cleaner_.joinable()) {
            cleaner_.join();
        }
    }

    void put(const Key& key, const Value& value,
             std::chrono::milliseconds ttl = std::chrono::milliseconds::zero()) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto now = std::chrono::system_clock::now();
        auto actual_ttl = ttl.count() > 0 ? ttl : default_ttl_;
        entries_[key] = {value, now + actual_ttl};
    }

    std::optional<Value> get(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = entries_.find(key);
        if (it == entries_.end()) return std::nullopt;

        auto now = std::chrono::system_clock::now();
        if (it->second.expiration <= now) {
            entries_.erase(it);
            return std::nullopt;
        }
        return it->second.value;
    }

    bool remove(const Key& key) {
        std::lock_guard<std::mutex> lock(mutex_);
        return entries_.erase(key) > 0;
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return entries_.size();
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        entries_.clear();
    }

private:
    struct Entry {
        Value value;
        std::chrono::system_clock::time_point expiration;
    };

    std::unordered_map<Key, Entry> entries_;
    mutable std::mutex mutex_;
    std::chrono::milliseconds default_ttl_;
    std::chrono::milliseconds cleanup_interval_;
    std::thread cleaner_;
    bool stop_;
    std::condition_variable cv_;

    void cleanup_loop() {
        while (true) {
            std::unique_lock<std::mutex> lock(mutex_);
            if (cv_.wait_for(lock, cleanup_interval_, 
                           [this] { return stop_; })) {
                break;
            }

            auto now = std::chrono::system_clock::now();
            for (auto it = entries_.begin(); it != entries_.end();) {
                if (it->second.expiration <= now) {
                    it = entries_.erase(it);
                } else {
                    ++it;
                }
            }
        }
    }
};
int main() {
    // Create cache with 1s default TTL and 500ms cleanup
    ExpiringCache<std::string, int> cache(
        std::chrono::seconds(1),
        std::chrono::milliseconds(500)
    );

    // Add entry with default TTL
    cache.put("temperature", 25);

    // Add entry with custom TTL
    cache.put("pressure", 1000, std::chrono::milliseconds(2000));

    // Retrieve values
    if (auto temp = cache.get("temperature")) {
        std::cout << "Temperature: " << *temp << "\n";
    }

    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    if (!cache.get("temperature")) {
        std::cout << "Temperature expired\n";
    }

    return 0;
}