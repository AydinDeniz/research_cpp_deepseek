#include <iostream>
#include <fstream>
#include <string>
#include <chrono>
#include <iomanip>
#include <mutex>
#include <experimental/filesystem>

namespace fs = std::experimental::filesystem;

class Logger {
    std::ofstream logFile;
    std::string baseName;
    size_t maxSize;
    size_t maxFiles;
    std::mutex logMutex;

    std::string getCurrentTimestamp() {
        auto now = std::chrono::system_clock::now();
        auto in_time_t = std::chrono::system_clock::to_time_t(now);
        std::stringstream ss;
        ss << std::put_time(std::localtime(&in_time_t), "%Y-%m-%d %X");
        return ss.str();
    }

    void rotateLogs() {
        logFile.close();
        
        // Rotate existing files
        for (size_t i = maxFiles; i > 1; --i) {
            fs::path oldFile = baseName + "." + std::to_string(i-1);
            fs::path newFile = baseName + "." + std::to_string(i);
            if (fs::exists(oldFile)) {
                if (fs::exists(newFile)) fs::remove(newFile);
                fs::rename(oldFile, newFile);
            }
        }

        // Move current to .1
        fs::rename(baseName, baseName + ".1");
        
        // Open new log file
        logFile.open(baseName, std::ios::app);
    }

public:
    Logger(const std::string& filename, size_t maxSizeMB = 10, size_t maxFiles = 5)
        : baseName(filename), maxSize(maxSizeMB * 1024 * 1024), maxFiles(maxFiles) {
        logFile.open(baseName, std::ios::app);
    }

    ~Logger() {
        logFile.close();
    }

    bool log(const std::string& message) {
        std::lock_guard<std::mutex> lock(logMutex);
        if (!logFile.is_open()) return false;

        // Write log entry
        logFile << "[" << getCurrentTimestamp() << "] " << message << "\n";
        
        // Check file size and rotate if needed
        if (logFile.tellp() > maxSize && maxFiles > 0) {
            rotateLogs();
        }
        return true;
    }
};

// Example usage:
int main() {
    Logger logger("app.log", 5, 3);  // 5MB max size, keep 3 files
    
    logger.log("Application started");
    logger.log("Performing system check");
    // ... more logging ...
}