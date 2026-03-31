#include <iostream>
#include <queue>
#include <functional>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <atomic>
#include <utility>

using namespace std::chrono_literals;

class TaskScheduler {
public:
    TaskScheduler() : running_(true), scheduler_thread_(&TaskScheduler::run, this) {}
    
    ~TaskScheduler() {
        stop();
        scheduler_thread_.join();
    }

    template<typename Func>
    void schedule(std::chrono::milliseconds delay, Func&& func, 
                 std::chrono::milliseconds interval = 0ms) {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        auto exec_time = std::chrono::steady_clock::now() + delay;
        tasks_.emplace(exec_time, interval, std::forward<Func>(func));
        queue_cv_.notify_one();
    }

    void stop() {
        running_ = false;
        queue_cv_.notify_all();
    }

private:
    struct Task {
        std::chrono::steady_clock::time_point exec_time;
        std::chrono::milliseconds interval;
        std::function<void()> function;

        bool operator<(const Task& other) const {
            return exec_time > other.exec_time;
        }

        template<typename Func>
        Task(std::chrono::steady_clock::time_point time, 
            std::chrono::milliseconds interval, Func&& func)
            : exec_time(time), interval(interval), 
              function(std::forward<Func>(func)) {}
    };

    std::priority_queue<Task> tasks_;
    std::mutex queue_mutex_;
    std::condition_variable queue_cv_;
    std::atomic<bool> running_;
    std::thread scheduler_thread_;

    void run() {
        while (running_) {
            std::unique_lock<std::mutex> lock(queue_mutex_);
            
            if (tasks_.empty()) {
                queue_cv_.wait(lock, [this] { return !tasks_.empty() || !running_; });
                continue;
            }

            auto next_time = tasks_.top().exec_time;
            if (queue_cv_.wait_until(lock, next_time) == std::cv_status::timeout) {
                Task task = tasks_.top();
                tasks_.pop();
                
                lock.unlock();
                execute_task(task);
                lock.lock();
                
                if (task.interval > 0ms) {
                    reschedule_recurring_task(task);
                }
            }
        }
    }

    void execute_task(const Task& task) {
        try {
            task.function();
        } catch (const std::exception& e) {
            std::cerr << "Task failed: " << e.what() << std::endl;
        }
    }

    void reschedule_recurring_task(const Task& original_task) {
        auto new_time = std::chrono::steady_clock::now() + original_task.interval;
        tasks_.emplace(new_time, original_task.interval, original_task.function);
    }
};

// Usage example
int main() {
    TaskScheduler scheduler;

    // Schedule a one-time task
    scheduler.schedule(2000ms, [] {
        std::cout << "One-time task executed after 2 seconds\n";
    });

    // Schedule a recurring task
    scheduler.schedule(1000ms, [] {
        std::cout << "Recurring task every 1 second\n";
    }, 1000ms);

    // Keep main thread alive
    std::this_thread::sleep_for(5000ms);
    scheduler.stop();
    
    return 0;
}