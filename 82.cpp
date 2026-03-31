#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <chrono>
#include <thread>
#include <nlohmann/json.hpp>
#include <curl/curl.h>
#include <sys/statvfs.h>
#include <unistd.h>

using json = nlohmann::json;
using namespace std::chrono_literals;

class SystemMonitor {
public:
    SystemMonitor(const std::string& server_url, int interval_seconds)
        : server_url_(server_url), interval_(interval_seconds) {
        curl_global_init(CURL_GLOBAL_DEFAULT);
        curl_ = curl_easy_init();
    }

    ~SystemMonitor() {
        if (curl_) curl_easy_cleanup(curl_);
        curl_global_cleanup();
    }

    void run() {
        while (true) {
            auto metrics = collect_metrics();
            send_metrics(metrics);
            std::this_thread::sleep_for(interval_);
        }
    }

private:
    CURL* curl_;
    std::string server_url_;
    std::chrono::seconds interval_;

    struct SystemMetrics {
        double cpu_usage;
        double memory_usage;
        double disk_usage;
    };

    SystemMetrics collect_metrics() {
        return {
            get_cpu_usage(),
            get_memory_usage(),
            get_disk_usage()
        };
    }

    double get_cpu_usage() {
        static uint64_t last_total = 0, last_idle = 0;
        
        std::ifstream file("/proc/stat");
        std::string line;
        std::getline(file, line);
        std::istringstream iss(line.substr(5));
        
        uint64_t user, nice, system, idle, iowait, irq, softirq;
        iss >> user >> nice >> system >> idle >> iowait >> irq >> softirq;
        
        uint64_t total = user + nice + system + idle + iowait + irq + softirq;
        uint64_t idle_time = idle + iowait;
        
        double delta_total = total - last_total;
        double delta_idle = idle_time - last_idle;
        
        last_total = total;
        last_idle = idle_time;
        
        return (1.0 - delta_idle / delta_total) * 100.0;
    }

    double get_memory_usage() {
        std::ifstream file("/proc/meminfo");
        std::string line;
        uint64_t total, free, available;

        while (file >> line) {
            if (line == "MemTotal:") file >> total;
            if (line == "MemFree:") file >> free;
            if (line == "MemAvailable:") file >> available;
            file.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        }

        return (1.0 - (double)available / total) * 100.0;
    }

    double get_disk_usage() {
        struct statvfs stats;
        statvfs(".", &stats);
        
        double total = stats.f_blocks * stats.f_frsize;
        double available = stats.f_bavail * stats.f_frsize;
        
        return (1.0 - available / total) * 100.0;
    }

    void send_metrics(const SystemMetrics& metrics) {
        json data = {
            {"timestamp", std::time(nullptr)},
            {"cpu", metrics.cpu_usage},
            {"memory", metrics.memory_usage},
            {"disk", metrics.disk_usage}
        };

        std::string payload = data.dump();
        
        if (curl_) {
            curl_easy_setopt(curl_, CURLOPT_URL, server_url_.c_str());
            curl_easy_setopt(curl_, CURLOPT_POSTFIELDS, payload.c_str());
            curl_easy_setopt(curl_, CURLOPT_POSTFIELDSIZE, payload.size());
            
            CURLcode res = curl_easy_perform(curl_);
            if (res != CURLE_OK) {
                std::cerr << "Failed to send metrics: " 
                        << curl_easy_strerror(res) << std::endl;
            }
        }
    }
};

int main() {
    SystemMonitor monitor("https://monitoring-server.example.com/api/metrics", 5);
    monitor.run();
    return 0;
}