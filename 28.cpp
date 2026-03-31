#include <list>
#include <unordered_map>

template<typename Key, typename Value>
class LRUCache {
public:
    explicit LRUCache(size_t capacity) : capacity_(capacity) {}

    Value get(const Key& key) {
        auto it = cache_.find(key);
        if (it == cache_.end()) {
            return Value(); // Return default value or throw
        }
        
        // Move accessed key to front
        lru_list_.splice(lru_list_.begin(), lru_list_, it->second.second);
        return it->second.first;
    }

    void put(const Key& key, const Value& value) {
        auto it = cache_.find(key);
        if (it != cache_.end()) {
            // Update value and move to front
            it->second.first = value;
            lru_list_.splice(lru_list_.begin(), lru_list_, it->second.second);
            return;
        }

        // Evict if needed
        if (cache_.size() >= capacity_) {
            auto lru_key = lru_list_.back();
            cache_.erase(lru_key);
            lru_list_.pop_back();
        }

        // Insert new entry
        lru_list_.emplace_front(key);
        cache_[key] = {value, lru_list_.begin()};
    }

private:
    size_t capacity_;
    std::list<Key> lru_list_;
    std::unordered_map<Key, std::pair<Value, typename std::list<Key>::iterator>> cache_;
};
int main() {
    LRUCache<int, std::string> cache(2);
    
    cache.put(1, "one");    // Cache: {1:"one"}
    cache.put(2, "two");    // Cache: {2:"two", 1:"one"}
    cache.get(1);           // Returns "one", Cache: {1:"one", 2:"two"}
    cache.put(3, "three");  // Evicts 2, Cache: {3:"three", 1:"one"}
    
    return 0;
}