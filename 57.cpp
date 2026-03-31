#include <iostream>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <chrono>
#include <random>
#include <iomanip>

using namespace std;
using namespace chrono;
using namespace literals;

class ProducerConsumerSystem {
private:
    struct Statistics {
        atomic<long long> total_produced{0};
        atomic<long long> total_consumed{0};
        atomic<long long> max_buffer_size{0};
        steady_clock::time_point start_time;
    };

    queue<int> buffer;
    mutex buffer_mutex;
    condition_variable producer_cv, consumer_cv;
    Statistics stats;
    atomic<bool> running{false};
    const size_t max_buffer_size;
    thread stats_thread;

public:
    ProducerConsumerSystem(size_t buffer_capacity = 10)
        : max_buffer_size(buffer_capacity) {}

    void start(int producers = 2, int consumers = 2) {
        stats.start_time = steady_clock::now();
        running = true;
        
        vector<thread> producer_threads;
        vector<thread> consumer_threads;

        for (int i = 0; i < producers; ++i) {
            producer_threads.emplace_back(&ProducerConsumerSystem::producer, this, i);
        }

        for (int i = 0; i < consumers; ++i) {
            consumer_threads.emplace_back(&ProducerConsumerSystem::consumer, this, i);
        }

        stats_thread = thread(&ProducerConsumerSystem::monitor_stats, this);

        this_thread::sleep_for(10s);
        stop();

        for (auto& t : producer_threads) t.join();
        for (auto& t : consumer_threads) t.join();
        stats_thread.join();
    }

private:
    void producer(int id) {
        random_device rd;
        mt19937 gen(rd());
        uniform_int_distribution<> work_time(10, 100);

        while (running) {
            this_thread::sleep_for(work_time(gen) * 1ms);

            unique_lock<mutex> lock(buffer_mutex);
            producer_cv.wait(lock, [this] {
                return buffer.size() < max_buffer_size || !running;
            });

            if (!running) break;

            buffer.push(1);
            stats.total_produced++;
            stats.max_buffer_size = max<long long>(stats.max_buffer_size, buffer.size());

            lock.unlock();
            consumer_cv.notify_one();
        }
    }

    void consumer(int id) {
        random_device rd;
        mt19937 gen(rd());
        uniform_int_distribution<> work_time(10, 100);

        while (running) {
            this_thread::sleep_for(work_time(gen) * 1ms);

            unique_lock<mutex> lock(buffer_mutex);
            consumer_cv.wait(lock, [this] {
                return !buffer.empty() || !running;
            });

            if (!running) break;

            buffer.pop();
            stats.total_consumed++;

            lock.unlock();
            producer_cv.notify_one();
        }
    }

    void monitor_stats() {
        auto last_time = steady_clock::now();
        long long last_produced = 0;
        long long last_consumed = 0;

        while (running) {
            this_thread::sleep_for(1s);

            auto now = steady_clock::now();
            double elapsed = duration<double>(now - last_time).count();
            long long current_produced = stats.total_produced;
            long long current_consumed = stats.total_consumed;

            double produce_rate = (current_produced - last_produced) / elapsed;
            double consume_rate = (current_consumed - last_consumed) / elapsed;

            unique_lock<mutex> lock(buffer_mutex);
            size_t current_buffer_size = buffer.size();
            lock.unlock();

            double total_time = duration<double>(now - stats.start_time).count();

            cout << fixed << setprecision(2);
            cout << "Throughput:\n"
                 << "  Production: " << produce_rate << " items/s\n"
                 << "  Consumption: " << consume_rate << " items/s\n"
                 << "Buffer: " << current_buffer_size << "/" << max_buffer_size
                 << " (Max: " << stats.max_buffer_size << ")\n"
                 << "Totals:\n"
                 << "  Produced: " << current_produced << "\n"
                 << "  Consumed: " << current_consumed << "\n"
                 << "  Runtime: " << total_time << "s\n"
                 << string(40, '-') << endl;

            last_time = now;
            last_produced = current_produced;
            last_consumed = current_consumed;
        }
    }

    void stop() {
        running = false;
        producer_cv.notify_all();
        consumer_cv.notify_all();
    }
};

int main() {
    ProducerConsumerSystem system(15);
    system.start(3, 3); // 3 producers, 3 consumers
    return 0;
}