#include <iostream>
#include <vector>
#include <thread>
#include <mutex>
#include <chrono>
#include <algorithm>
#include <random>

class JobScheduler {
    struct Task {
        int id;
        std::function<void()> job;
    };

    struct Result {
        int task_id;
        std::chrono::milliseconds duration;
        std::chrono::milliseconds completion_time;
    };

    std::vector<Task> tasks;
    std::vector<Result> results;
    std::mutex results_mutex;
    int next_id = 0;

public:
    void addTask(std::function<void()> job) {
        tasks.push_back({next_id++, std::move(job)});
    }

    void run() {
        auto start_time = std::chrono::steady_clock::now();
        std::vector<std::thread> threads;

        // Create worker threads
        for (const auto& task : tasks) {
            threads.emplace_back([&, task, start_time]() {
                auto task_start = std::chrono::steady_clock::now();
                task.job();
                auto task_end = std::chrono::steady_clock::now();

                auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
                    task_end - task_start);
                auto completion_time = std::chrono::duration_cast<std::chrono::milliseconds>(
                    task_end - start_time);

                std::lock_guard<std::mutex> lock(results_mutex);
                results.push_back({task.id, duration, completion_time});
            });
        }

        // Wait for all threads to complete
        for (auto& thread : threads) {
            thread.join();
        }

        // Sort results by completion time
        std::sort(results.begin(), results.end(),
            [](const auto& a, const auto& b) {
                return a.completion_time < b.completion_time;
            });

        // Print results
        std::cout << "Task Execution Report:\n";
        std::cout << "ID | Duration (ms) | Completion Time (ms)\n";
        std::cout << "------------------------------------------\n";
        for (const auto& res : results) {
            std::cout << res.task_id << "  | "
                      << res.duration.count() << "          | "
                      << res.completion_time.count() << "\n";
        }
    }
};

int main() {
    JobScheduler scheduler;
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(100, 1000);

    // Add 5 sample tasks with random delays
    for (int i = 0; i < 5; ++i) {
        scheduler.addTask([i, &dis, &gen]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(dis(gen)));
        });
    }

    scheduler.run();
    return 0;
}