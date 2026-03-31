#include <iostream>
#include <vector>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <future>
#include <atomic>
#include <chrono>
#include <functional>
#include <unordered_map>

using namespace std;
using namespace chrono_literals;

class ThreadPool {
public:
    ThreadPool(size_t min_threads = 1, 
              size_t max_threads = thread::hardware_concurrency(),
              chrono::milliseconds max_idle_time = 5000ms)
        : min_threads_(min_threads),
          max_threads_(max_threads),
          max_idle_time_(max_idle_time),
          running_(true),
          current_threads_(0),
          idle_threads_(0) {
        for (size_t i = 0; i < min_threads_; ++i) {
            add_worker();
        }
        scaler_thread_ = thread(&ThreadPool::scaler_loop, this);
    }

    ~ThreadPool() {
        running_ = false;
        {
            unique_lock<mutex> lock(queue_mutex_);
            cv_.notify_all();
            scaler_cv_.notify_all();
        }
        scaler_thread_.join();
        for (auto& t : workers_) {
            if (t.joinable()) t.join();
        }
    }

    template<class F, class... Args, int Priority = 0>
    auto enqueue(F&& f, Args&&... args) -> future<invoke_result_t<F, Args...>> {
        using return_type = invoke_result_t<F, Args...>;
        
        auto task = make_shared<packaged_task<return_type()>>(
            bind(forward<F>(f), forward<Args>(args)...)
        );
        
        future<return_type> res = task->get_future();
        {
            unique_lock<mutex> lock(queue_mutex_);
            tasks_.emplace(Priority, [task](){ (*task)(); });
        }
        cv_.notify_one();
        return res;
    }

private:
    struct Task {
        int priority;
        function<void()> func;
        
        bool operator<(const Task& other) const {
            return priority < other.priority; // Higher priority first
        }
    };

    priority_queue<Task> tasks_;
    vector<thread> workers_;
    thread scaler_thread_;
    mutex queue_mutex_;
    condition_variable cv_;
    condition_variable scaler_cv_;
    
    atomic<bool> running_;
    atomic<size_t> current_threads_;
    atomic<size_t> idle_threads_;
    size_t min_threads_;
    size_t max_threads_;
    chrono::milliseconds max_idle_time_;

    void worker_loop() {
        while (running_) {
            function<void()> task;
            {
                unique_lock<mutex> lock(queue_mutex_);
                idle_threads_++;
                
                if (cv_.wait_for(lock, max_idle_time_, [this]{
                    return !tasks_.empty() || !running_;
                })) {
                    if (!running_) break;
                    task = move(tasks_.top().func);
                    tasks_.pop();
                    idle_threads_--;
                } else {
                    if (current_threads_ > min_threads_) {
                        current_threads_--;
                        idle_threads_--;
                        return;
                    }
                    continue;
                }
            }
            
            if (task) {
                try {
                    task();
                } catch (...) {
                    // Handle exceptions
                }
            }
        }
    }

    void add_worker() {
        workers_.emplace_back([this] {
            current_threads_++;
            worker_loop();
            current_threads_--;
        });
    }

    void scaler_loop() {
        while (running_) {
            this_thread::sleep_for(500ms);
            
            unique_lock<mutex> lock(queue_mutex_);
            size_t task_count = tasks_.size();
            size_t current = current_threads_.load();
            size_t idle = idle_threads_.load();

            // Scale up if needed
            if (task_count > 0 && idle == 0 && current < max_threads_) {
                add_worker();
            }
            // Scale down if possible
            else if (idle > min_threads_ && current > min_threads_) {
                cv_.notify_all();
            }
        }
    }
};

// Example usage
int main() {
    ThreadPool pool(2, 8); // Min 2, Max 8 threads

    vector<future<int>> results;

    // High priority tasks (priority 2)
    for (int i = 0; i < 5; ++i) {
        results.emplace_back(pool.enqueue<function<int()>, 2>([]{
            this_thread::sleep_for(100ms);
            cout << "High priority task executed by " 
                 << this_thread::get_id() << endl;
            return 0;
        }));
    }

    // Medium priority tasks (priority 1)
    for (int i = 0; i < 5; ++i) {
        results.emplace_back(pool.enqueue<function<int()>, 1>([]{
            this_thread::sleep_for(100ms);
            cout << "Medium priority task executed by " 
                 << this_thread::get_id() << endl;
            return 0;
        }));
    }

    // Low priority tasks (priority 0)
    for (int i = 0; i < 5; ++i) {
        results.emplace_back(pool.enqueue<function<int()>, 0>([]{
            this_thread::sleep_for(100ms);
            cout << "Low priority task executed by " 
                 << this_thread::get_id() << endl;
            return 0;
        }));
    }

    for (auto& result : results) {
        result.get();
    }

    return 0;
}