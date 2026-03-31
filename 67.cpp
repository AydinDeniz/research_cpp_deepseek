#include <iostream>
#include <fstream>
#include <string>
#include <chrono>
#include <iomanip>
#include <filesystem>
#include <mutex>
#include <map>

namespace fs = std::filesystem;

class Logger {
public:
    enum class Level { DEBUG, INFO, WARNING, ERROR, CRITICAL };
    
    Logger(const std::string& base_name = "app", 
          size_t max_size = 1048576,  // 1MB
          int max_files = 5,
          Level min_level = Level::INFO)
        : base_name_(base_name),
          max_size_(max_size),
          max_files_(max_files),
          min_level_(min_level),
          current_size_(0) {
        rotate_if_needed();
        load_existing_logs();
    }

    void log(Level level, const std::string& message) {
        if (level < min_level_) return;

        std::lock_guard<std::mutex> lock(mutex_);
        std::ofstream logfile(current_path_, std::ios::app);
        
        if (!logfile.is_open()) {
            throw std::runtime_error("Failed to open log file: " + current_path_.string());
        }

        auto [timestamp, time_str] = get_timestamp();
        std::string level_str = level_to_string(level);
        
        std::string log_entry = format_entry(timestamp, level_str, message);
        current_size_ += log_entry.size();

        logfile << log_entry;
        std::cout << "\033[1;" << level_colors_[level] << "m" << log_entry << "\033[0m";
        
        rotate_if_needed();
    }

private:
    std::string base_name_;
    size_t max_size_;
    int max_files_;
    Level min_level_;
    fs::path current_path_;
    size_t current_size_;
    std::mutex mutex_;
    std::map<Level, int> level_colors_ = {
        {Level::DEBUG, 37},    // White
        {Level::INFO, 36},     // Cyan
        {Level::WARNING, 33},  // Yellow
        {Level::ERROR, 31},    // Red
        {Level::CRITICAL, 35}  // Magenta
    };

    struct TimestampResult {
        std::chrono::system_clock::time_point time;
        std::string formatted;
    };

    TimestampResult get_timestamp() {
        auto now = std::chrono::system_clock::now();
        std::time_t t = std::chrono::system_clock::to_time_t(now);
        std::tm tm = *std::localtime(&t);
        
        std::stringstream ss;
        ss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
        return {now, ss.str()};
    }

    std::string level_to_string(Level level) {
        static const std::map<Level, std::string> level_names = {
            {Level::DEBUG, "DEBUG"},
            {Level::INFO, "INFO"},
            {Level::WARNING, "WARNING"},
            {Level::ERROR, "ERROR"},
            {Level::CRITICAL, "CRITICAL"}
        };
        return level_names.at(level);
    }

    std::string format_entry(const TimestampResult& ts, const std::string& level, const std::string& message) {
        std::stringstream ss;
        ss << "[" << ts.formatted << "] "
           << "[" << level << "] "
           << message << "\n";
        return ss.str();
    }

    void rotate_if_needed() {
        if (current_path_.empty() || current_size_ >= max_size_) {
            std::string new_name = base_name_ + "_" + 
                std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) + ".log";
            current_path_ = fs::path(new_name);
            current_size_ = 0;
            manage_old_files();
        }
    }

    void load_existing_logs() {
        if (fs::exists(current_path_)) {
            current_size_ = fs::file_size(current_path_);
        }
    }

    void manage_old_files() {
        std::vector<fs::path> log_files;
        for (const auto& entry : fs::directory_iterator(".")) {
            if (entry.path().extension() == ".log" && 
                entry.path().string().find(base_name_) != std::string::npos) {
                log_files.push_back(entry.path());
            }
        }

        std::sort(log_files.begin(), log_files.end(),
            [](const fs::path& a, const fs::path& b) {
                return fs::last_write_time(a) < fs::last_write_time(b);
            });

        while (log_files.size() >= max_files_) {
            fs::remove(log_files.front());
            log_files.erase(log_files.begin());
        }
    }
};

int main() {
    Logger logger("myapp", 1024, 3);  // 1KB max size, 3 files max
    
    std::cout << "Logging system (type 'exit' to quit)\n";
    std::cout << "Available levels: debug, info, warn, error, critical\n";
    
    std::string input;
    while (true) {
        std::cout << "Enter log message (level:message): ";
        std::getline(std::cin, input);
        
        if (input == "exit") break;
        
        size_t colon_pos = input.find(':');
        if (colon_pos == std::string::npos) {
            std::cerr << "Invalid format. Use level:message\n";
            continue;
        }

        std::string level_str = input.substr(0, colon_pos);
        std::string message = input.substr(colon_pos + 1);
        
        std::map<std::string, Logger::Level> level_map = {
            {"debug", Logger::Level::DEBUG},
            {"info", Logger::Level::INFO},
            {"warn", Logger::Level::WARNING},
            {"error", Logger::Level::ERROR},
            {"critical", Logger::Level::CRITICAL}
        };

        try {
            Logger::Level level = level_map.at(level_str);
            logger.log(level, message);
        } catch (const std::out_of_range&) {
            std::cerr << "Invalid log level. Use: debug, info, warn, error, critical\n";
        }
    }
    
    return 0;
}