#include <iostream>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>

const int BUFFER_SIZE = 10;
const int NUM_TO_PRODUCE = 20;

std::queue<int> buffer;
std::mutex mtx;
std::condition_variable cv_producer, cv_consumer;
std::atomic<bool> production_done(false);

void producer() {
    for (int i = 1; i <= NUM_TO_PRODUCE; ++i) {
        std::unique_lock<std::mutex> lock(mtx);
        
        // Wait if buffer is full
        cv_producer.wait(lock, []{ 
            return buffer.size() < BUFFER_SIZE; 
        });

        // Add item to buffer
        buffer.push(i);
        std::cout << "Produced: " << i << std::endl;

        lock.unlock();
        cv_consumer.notify_one();
    }
    production_done = true;
    cv_consumer.notify_all();
}

void consumer() {
    while (true) {
        std::unique_lock<std::mutex> lock(mtx);
        
        // Wait until there's data or production finished
        cv_consumer.wait(lock, []{ 
            return !buffer.empty() || production_done;
        });

        // Exit if production finished and buffer empty
        if (production_done && buffer.empty()) break;

        // Consume item
        int num = buffer.front();
        buffer.pop();
        std::cout << "Consumed: " << num << std::endl;

        lock.unlock();
        cv_producer.notify_one();
    }
}

int main() {
    std::thread producer_thread(producer);
    std::thread consumer_thread(consumer);

    producer_thread.join();
    consumer_thread.join();

    std::cout << "All items produced and consumed!" << std::endl;
    return 0;
}