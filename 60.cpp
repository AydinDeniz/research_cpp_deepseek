#include <iostream>
#include <fstream>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <vector>
#include <atomic>
#include <chrono>
#include <sstream>

class OrderedLogger {
public:
    OrderedLogger(const std::string& filename) 
        : log_file_(filename, std::ios::out | std::ios::app),
          writer_thread_(&OrderedLogger::write_loop, this) {}

    ~OrderedLogger() {
        stop();
        writer_thread_.join();
        log_file_.close();
    }

    void log(const std::string& message) {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        log_queue_.push({std::chrono::system_clock::now(), message});
        queue_cv_.notify_one();
    }

    void stop() {
        running_ = false;
        queue_cv_.notify_all();
    }

private:
    struct LogEntry {
        std::chrono::system_clock::time_point timestamp;
        std::string message;
    };

    std::ofstream log_file_;
    std::queue<LogEntry> log_queue_;
    std::mutex queue_mutex_;
    std::condition_variable queue_cv_;
    std::atomic<bool> running_{true};
    std::thread writer_thread_;

    void write_loop() {
        while (running_) {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            queue_cv_.wait(lock, [this] {
                return !log_queue_.empty() || !running_;
            });

            while (!log_queue_.empty()) {
                auto entry = log_queue_.front();
                log_queue_.pop();
                
                lock.unlock();  // Release lock during I/O
                write_entry(entry);
                lock.lock();
            }
        }
    }

    void write_entry(const LogEntry& entry) {
        auto now = std::chrono::system_clock::to_time_t(entry.timestamp);
        std::tm tm = *std::localtime(&now);
        char buf[20];
        std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tm);
        
        log_file_ << "[" << buf << "] " << entry.message << std::endl;
    }
};

// Example usage
void thread_task(OrderedLogger& logger, int thread_id) {
    for (int i = 0; i < 5; ++i) {
        std::ostringstream oss;
        oss << "Thread " << thread_id << " message " << i;
        logger.log(oss.str());
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

int main() {
    OrderedLogger logger("ordered_log.txt");
    
    std::vector<std::thread> threads;
    for (int i = 0; i < 4; ++i) {
        threads.emplace_back(thread_task, std::ref(logger), i);
    }

    for (auto& t : threads) {
        t.join();
    }

    return 0;
}