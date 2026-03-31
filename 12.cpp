#include <iostream>
#include <string>
#include <curl/curl.h>
#include <nlohmann/json.hpp>

// Callback function to write response data
size_t WriteCallback(void* contents, size_t size, size_t nmemb, std::string* output) {
    size_t total_size = size * nmemb;
    output->append(static_cast<char*>(contents), total_size);
    return total_size;
}

void fetchAndPrintJson(const std::string& url) {
    CURL* curl = curl_easy_init();
    if (!curl) {
        std::cerr << "Failed to initialize CURL" << std::endl;
        return;
    }

    std::string response_string;
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_string);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "C++ API Client/1.0");
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);

    CURLcode res = curl_easy_perform(curl);
    
    if (res != CURLE_OK) {
        std::cerr << "curl_easy_perform() failed: " << curl_easy_strerror(res) << std::endl;
    } else {
        try {
            auto json = nlohmann::json::parse(response_string);
            std::cout << "Formatted JSON response:\n" << json.dump(4) << std::endl;
        } catch (const std::exception& e) {
            std::cerr << "JSON parse error: " << e.what() << "\n";
            std::cout << "Raw response:\n" << response_string << std::endl;
        }
    }

    curl_easy_cleanup(curl);
}

int main() {
    // Example API endpoint (replace with your target API)
    const std::string api_url = "https://api.github.com/users/octocat";
    
    fetchAndPrintJson(api_url);
    return 0;
}