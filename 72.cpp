#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <sstream>

class ConfigManager {
private:
    struct Section {
        std::map<std::string, std::string> values;
        std::map<std::string, Section> sections;
    };

    Section root;
    std::string current_path;

    std::vector<std::string> split(const std::string& s, char delimiter) {
        std::vector<std::string> tokens;
        std::string token;
        std::istringstream tokenStream(s);
        while (std::getline(tokenStream, token, delimiter)) {
            if (!token.empty()) {
                tokens.push_back(token);
            }
        }
        return tokens;
    }

    std::string trim(const std::string& str) {
        size_t first = str.find_first_not_of(" \t");
        if (first == std::string::npos) return "";
        size_t last = str.find_last_not_of(" \t");
        return str.substr(first, (last - first + 1));
    }

    Section* get_section(const std::vector<std::string>& path) {
        Section* current = &root;
        for (const auto& part : path) {
            if (current->sections.find(part) == current->sections.end()) {
                return nullptr;
            }
            current = &current->sections[part];
        }
        return current;
    }

public:
    bool load(const std::string& filename) {
        std::ifstream file(filename);
        if (!file.is_open()) return false;

        std::string line;
        std::vector<std::string> current_section;

        while (std::getline(file, line)) {
            line = trim(line);
            if (line.empty() || line[0] == ';' || line[0] == '#') continue;

            if (line[0] == '[' && line.back() == ']') {
                std::string section_name = trim(line.substr(1, line.size() - 2));
                current_section = split(section_name, '.');
                continue;
            }

            size_t equals_pos = line.find('=');
            if (equals_pos != std::string::npos) {
                std::string key = trim(line.substr(0, equals_pos));
                std::string value = trim(line.substr(equals_pos + 1));

                Section* current = &root;
                for (const auto& part : current_section) {
                    if (current->sections.find(part) == current->sections.end()) {
                        current->sections[part] = Section();
                    }
                    current = &current->sections[part];
                }
                current->values[key] = value;
            }
        }
        return true;
    }

    std::string get_value(const std::string& section, const std::string& key) {
        std::vector<std::string> path = split(section, '.');
        Section* target_section = get_section(path);
        if (target_section && target_section->values.find(key) != target_section->values.end()) {
            return target_section->values[key];
        }
        return "";
    }

    void print_config(Section* section = nullptr, const std::string& indent = "") {
        if (!section) section = &root;
        
        for (const auto& [key, value] : section->values) {
            std::cout << indent << key << " = " << value << std::endl;
        }
        
        for (const auto& [name, subsection] : section->sections) {
            std::cout << indent << "[" << name << "]" << std::endl;
            print_config(&subsection, indent + "  ");
        }
    }
};

int main() {
    ConfigManager config;
    if (config.load("config.ini")) {
        std::cout << "Database host: " 
                  << config.get_value("Database", "host") << std::endl;
        std::cout << "Server timeout: " 
                  << config.get_value("Server.Network", "timeout") << std::endl;
        
        std::cout << "\nFull configuration:" << std::endl;
        config.print_config();
    } else {
        std::cerr << "Failed to load config file!" << std::endl;
    }
    return 0;
}