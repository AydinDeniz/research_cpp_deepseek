#include <iostream>
#include <fstream>
#include <string>
#include <curl/curl.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

// -------------------- HTTP Client --------------------
class HttpClient {
public:
    HttpClient() : curl(curl_easy_init()) {
        if (!curl) throw std::runtime_error("Failed to initialize CURL");
    }

    ~HttpClient() {
        curl_easy_cleanup(curl);
    }

    json get(const std::string& url) {
        std::string response;
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "ConfigLoader/1.0");
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 5L);

        CURLcode res = curl_easy_perform(curl);
        if (res != CURLE_OK) {
            throw std::runtime_error("HTTP request failed: " + 
                std::string(curl_easy_strerror(res)));
        }

        return json::parse(response);
    }

private:
    CURL* curl;

    static size_t write_callback(void* contents, size_t size, 
                               size_t nmemb, void* userp) {
        ((std::string*)userp)->append((char*)contents, size * nmemb);
        return size * nmemb;
    }
};

// -------------------- Config Loader --------------------
class ConfigMerger {
public:
    enum MergeStrategy { 
        LOCAL_PRIORITY, 
        REMOTE_PRIORITY,
        DEEP_MERGE
    };

    json merge(const json& local, const json& remote, 
             MergeStrategy strategy = DEEP_MERGE) {
        switch(strategy) {
            case LOCAL_PRIORITY: return deep_merge(remote, local);
            case REMOTE_PRIORITY: return deep_merge(local, remote);
            case DEEP_MERGE: return deep_merge(local, remote);
            default: throw std::invalid_argument("Invalid merge strategy");
        }
    }

private:
    json deep_merge(json base, json overlay) {
        if (!base.is_object() || !overlay.is_object()) {
            return overlay;
        }

        for (auto& [key, value] : overlay.items()) {
            if (base.contains(key)) {
                if (base[key].is_object() && value.is_object()) {
                    base[key] = deep_merge(base[key], value);
                } else {
                    base[key] = value;
                }
            } else {
                base[key] = value;
            }
        }
        return base;
    }
};

// -------------------- File Loader --------------------
json load_local_config(const std::string& path) {
    std::ifstream f(path);
    if (!f.is_open()) {
        throw std::runtime_error("Failed to open local config: " + path);
    }
    return json::parse(f);
}

// -------------------- Main Application --------------------
int main() {
    try {
        // Load configurations
        json local = load_local_config("config.json");
        HttpClient http;
        json remote = http.get("https://api.example.com/config");
        
        // Merge configurations
        ConfigMerger merger;
        json merged = merger.merge(local, remote, ConfigMerger::DEEP_MERGE);
        
        // Output merged configuration
        std::cout << "Merged Configuration:\n" 
                  << merged.dump(2) << std::endl;
        
        // Example usage of configuration values
        std::cout << "\nDatabase Host: " 
                  << merged.value("database/host", "localhost") 
                  << std::endl;

    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}