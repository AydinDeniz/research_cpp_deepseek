#include <iostream>
#include <fstream>
#include <string>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <memory>

class ThreadSafeLogger {
public:
    ThreadSafeLogger(const std::string& filename, size_t max_queue_size = 1000)
        : max_queue_size_(max_queue_size), running_(true) {
        log_file_.open(filename, std::ios::out | std::ios::app);
        if (!log_file_.is_open()) {
            throw std::runtime_error("Failed to open log file");
        }
        worker_thread_ = std::thread(&ThreadSafeLogger::process_entries, this);
    }

    ~ThreadSafeLogger() {
        running_ = false;
        cv_.notify_all();
        if (worker_thread_.joinable()) {
            worker_thread_.join();
        }
        log_file_.close();
    }

    void log(const std::string& message, const std::string& level = "INFO") {
        std::unique_lock<std::mutex> lock(mutex_);
        cv_producer_.wait(lock, [this]() { 
            return queue_.size() < max_queue_size_ || !running_; 
        });
        
        if (!running_) return;
        
        queue_.push(LogEntry{current_datetime(), level, message});
        lock.unlock();
        cv_consumer_.notify_one();
    }

private:
    struct LogEntry {
        std::string timestamp;
        std::string level;
        std::string message;
    };

    std::ofstream log_file_;
    std::queue<LogEntry> queue_;
    const size_t max_queue_size_;
    std::mutex mutex_;
    std::condition_variable cv_consumer_;
    std::condition_variable cv_producer_;
    std::atomic<bool> running_;
    std::thread worker_thread_;

    std::string current_datetime() {
        auto now = std::chrono::system_clock::now();
        auto in_time_t = std::chrono::system_clock::to_time_t(now);
        std::tm tm_buf;
        localtime_r(&in_time_t, &tm_buf);
        
        std::stringstream ss;
        ss << std::put_time(&tm_buf, "%Y-%m-%d %H:%M:%S");
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;
        ss << '.' << std::setfill('0') << std::setw(3) << ms.count();
        return ss.str();
    }

    void process_entries() {
        while (running_ || !queue_.empty()) {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_consumer_.wait_for(lock, std::chrono::milliseconds(100),
                [this]() { return !queue_.empty() || !running_; });

            while (!queue_.empty()) {
                auto entry = queue_.front();
                queue_.pop();
                lock.unlock();
                cv_producer_.notify_one();

                log_file_ << "[" << entry.timestamp << "] "
                        << "[" << entry.level << "] "
                        << entry.message << std::endl;
                
                if (!log_file_) {
                    std::cerr << "Log file write error!" << std::endl;
                }

                lock.lock();
            }
        }
    }
};

// Example usage
int main() {
    try {
        ThreadSafeLogger logger("application.log");
        
        const int num_threads = 5;
        std::vector<std::thread> threads;
        
        for (int i = 0; i < num_threads; ++i) {
            threads.emplace_back([i, &logger]() {
                for (int j = 0; j < 100; ++j) {
                    std::string msg = "Thread " + std::to_string(i) + 
                                    " message " + std::to_string(j);
                    logger.log(msg, "INFO");
                }
            });
        }
        
        for (auto& t : threads) {
            t.join();
        }
    }
    catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    return 0;
}