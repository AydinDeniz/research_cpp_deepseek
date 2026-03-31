#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <sstream>
#include <algorithm>
#include <memory>

class ConfigManager {
public:
    ConfigManager(const std::string& delimiter = ".") : m_delimiter(delimiter) {}

    void load(const std::string& filename) {
        std::ifstream file(filename);
        if (!file.is_open()) throw std::runtime_error("Could not open file: " + filename);

        std::string line, current_section;
        while (getline(file, line)) {
            line = trim(line);
            if (line.empty() || line[0] == ';') continue;

            if (line[0] == '[' && line.back() == ']') {
                current_section = line.substr(1, line.size() - 2);
            } else {
                size_t equals_pos = line.find('=');
                if (equals_pos != std::string::npos) {
                    std::string key = trim(line.substr(0, equals_pos));
                    std::string value = trim(line.substr(equals_pos + 1));
                    set(current_section, key, value);
                }
            }
        }
    }

    std::string get(const std::string& section_key, const std::string& fallback = "") const {
        size_t pos = section_key.find_last_of(m_delimiter);
        if (pos == std::string::npos) {
            auto it = m_root.values.find(section_key);
            return it != m_root.values.end() ? it->second : fallback;
        }

        const Section* current = &m_root;
        std::istringstream iss(section_key);
        std::string token;
        while (getline(iss, token, m_delimiter[0])) {
            auto it = current->subsections.find(token);
            if (it == current->subsections.end()) return fallback;
            current = &it->second;
        }
        
        auto it = current->values.find(token);
        return it != current->values.end() ? it->second : fallback;
    }

private:
    struct Section {
        std::map<std::string, std::string> values;
        std::map<std::string, Section> subsections;
    };

    Section m_root;
    std::string m_delimiter;

    void set(const std::string& section, const std::string& key, const std::string& value) {
        Section* current = &m_root;
        std::istringstream iss(section);
        std::string token;
        
        while (getline(iss, token, m_delimiter[0])) {
            auto& subsection = current->subsections[token];
            current = &subsection;
        }
        
        current->values[key] = value;
    }

    static std::string trim(const std::string& s) {
        size_t start = s.find_first_not_of(" \t");
        size_t end = s.find_last_not_of(" \t");
        if (start == std::string::npos) return "";
        return s.substr(start, end - start + 1);
    }
};

// Example usage:
// config.ini:
// [database]
; host = localhost
// [database.connection]
// timeout = 30
// [logging]
// level = debug

int main() {
    ConfigManager cfg;
    cfg.load("config.ini");
    
    std::cout << "Database Timeout: " 
              << cfg.get("database.connection.timeout", "10") << "\n";
    std::cout << "Log Level: " 
              << cfg.get("logging.level") << "\n";
}