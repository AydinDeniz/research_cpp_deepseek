#include <iostream>
#include <unordered_map>
#include <string>
#include <mutex>
#include <thread>
#include <chrono>
#include <fstream>
#include <nlohmann/json.hpp>

using json = nlohmann::json;
using namespace std::chrono_literals;

struct SessionData {
    std::string user_id;
    std::string data;
    std::chrono::system_clock::time_point last_accessed;
};

class SessionManager {
public:
    SessionManager(std::chrono::milliseconds backup_interval, 
                  const std::string& backup_file)
        : backup_interval_(backup_interval),
          backup_file_(backup_file),
          running_(true) {
        load_from_disk();
        backup_thread_ = std::thread(&SessionManager::backup_loop, this);
    }

    ~SessionManager() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            running_ = false;
        }
        backup_thread_.join();
        save_to_disk();
    }

    std::string create_session(const std::string& user_id) {
        std::lock_guard<std::mutex> lock(mutex_);
        std::string session_id = generate_uuid();
        sessions_[session_id] = {
            user_id, 
            "",
            std::chrono::system_clock::now()
        };
        return session_id;
    }

    bool update_session(const std::string& session_id, const std::string& data) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = sessions_.find(session_id);
        if (it == sessions_.end()) return false;
        
        it->second.data = data;
        it->second.last_accessed = std::chrono::system_clock::now();
        return true;
    }

    std::optional<SessionData> get_session(const std::string& session_id) {
        std::lock_guard<std::mutex> lock(mutex_);
        auto it = sessions_.find(session_id);
        if (it == sessions_.end()) return std::nullopt;
        
        it->second.last_accessed = std::chrono::system_clock::now();
        return it->second;
    }

    void remove_session(const std::string& session_id) {
        std::lock_guard<std::mutex> lock(mutex_);
        sessions_.erase(session_id);
    }

private:
    std::unordered_map<std::string, SessionData> sessions_;
    mutable std::mutex mutex_;
    std::chrono::milliseconds backup_interval_;
    std::string backup_file_;
    std::thread backup_thread_;
    bool running_;

    void backup_loop() {
        while (running_) {
            std::this_thread::sleep_for(backup_interval_);
            save_to_disk();
        }
    }

    void save_to_disk() {
        std::lock_guard<std::mutex> lock(mutex_);
        json sessions_json;
        
        for (const auto& [session_id, data] : sessions_) {
            json session_json;
            session_json["session_id"] = session_id;
            session_json["user_id"] = data.user_id;
            session_json["data"] = data.data;
            session_json["last_accessed"] = data.last_accessed.time_since_epoch().count();
            sessions_json.push_back(session_json);
        }

        std::ofstream file(backup_file_);
        if (file) {
            file << sessions_json.dump(4);
        }
    }

    void load_from_disk() {
        std::ifstream file(backup_file_);
        if (!file) return;

        try {
            json sessions_json;
            file >> sessions_json;

            std::lock_guard<std::mutex> lock(mutex_);
            for (const auto& session_json : sessions_json) {
                SessionData data;
                data.user_id = session_json["user_id"];
                data.data = session_json["data"];
                data.last_accessed = std::chrono::system_clock::time_point(
                    std::chrono::system_clock::duration(
                        session_json["last_accessed"].get<long>()
                    )
                );
                sessions_[session_json["session_id"]] = data;
            }
        } catch (const json::exception& e) {
            std::cerr << "Error loading sessions: " << e.what() << std::endl;
        }
    }

    static std::string generate_uuid() {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_int_distribution<> dis(0, 15);
        
        std::stringstream ss;
        ss << std::hex;
        for (int i = 0; i < 32; i++) {
            ss << dis(gen);
            if (i == 7 || i == 11 || i == 15 || i == 19) ss << "-";
        }
        return ss.str();
    }
};

// Usage example
int main() {
    // Create session manager with 5-second backup interval
    SessionManager manager(5s, "sessions_backup.json");
    
    // Create a new session
    std::string session_id = manager.create_session("user123");
    
    // Update session data
    manager.update_session(session_id, "preferences=dark_mode");
    
    // Retrieve session
    if (auto session = manager.get_session(session_id)) {
        std::cout << "Session data: " << session->data << std::endl;
    }
    
    // Let the backup system work in background
    std::this_thread::sleep_for(10s);
    
    return 0;
}