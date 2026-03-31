#include <iostream>
#include <vector>
#include <thread>
#include <mutex>
#include <random>
#include <iomanip>

class BankAccount {
private:
    double balance;
    std::mutex mtx;
    std::mutex console_mtx;

public:
    BankAccount(double initial_balance = 0.0) : balance(initial_balance) {}

    void deposit(double amount) {
        std::lock_guard<std::mutex> lock(mtx);
        balance += amount;
        {
            std::lock_guard<std::mutex> console_lock(console_mtx);
            std::cout << "Deposited: $" << std::fixed << std::setprecision(2) << amount
                      << " | Thread: " << std::this_thread::get_id() << std::endl;
        }
    }

    bool withdraw(double amount) {
        std::lock_guard<std::mutex> lock(mtx);
        if (balance >= amount) {
            balance -= amount;
            {
                std::lock_guard<std::mutex> console_lock(console_mtx);
                std::cout << "Withdrew:  $" << std::fixed << std::setprecision(2) << amount
                          << " | Thread: " << std::this_thread::get_id() << std::endl;
            }
            return true;
        }
        {
            std::lock_guard<std::mutex> console_lock(console_mtx);
            std::cout << "Failed withdrawal: $" << std::fixed << std::setprecision(2) << amount
                      << " | Thread: " << std::this_thread::get_id() << std::endl;
        }
        return false;
    }

    double get_balance() {
        std::lock_guard<std::mutex> lock(mtx);
        return balance;
    }
};

void customer_operations(BankAccount& account, int operations) {
    thread_local std::mt19937 rng(std::random_device{}());
    std::uniform_real_distribution<double> amount_dist(10.0, 100.0);
    std::bernoulli_distribution action_dist(0.6); // 60% chance of deposit

    for (int i = 0; i < operations; ++i) {
        double amount = amount_dist(rng);
        if (action_dist(rng)) {
            account.deposit(amount);
        } else {
            account.withdraw(amount);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

int main() {
    BankAccount account(1000.0); // Initial balance $1000.00
    const int num_customers = 5;
    const int operations_per_customer = 10;

    std::vector<std::thread> customers;
    for (int i = 0; i < num_customers; ++i) {
        customers.emplace_back(customer_operations, std::ref(account), operations_per_customer);
    }

    for (auto& customer : customers) {
        customer.join();
    }

    std::cout << "\nFinal balance: $" << std::fixed << std::setprecision(2) 
              << account.get_balance() << std::endl;
    return 0;
}