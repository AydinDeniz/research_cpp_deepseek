#include <iostream>
#include <string>
#include <curl/curl.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

class RestClient {
public:
    RestClient() {
        curl_global_init(CURL_GLOBAL_DEFAULT);
        curl = curl_easy_init();
    }

    ~RestClient() {
        curl_easy_cleanup(curl);
        curl_global_cleanup();
    }

    json get(const std::string& url) {
        std::string response;
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
        
        CURLcode res = curl_easy_perform(curl);
        if(res != CURLE_OK) {
            throw std::runtime_error("GET request failed: " + 
                std::string(curl_easy_strerror(res)));
        }

        return json::parse(response);
    }

    json post(const std::string& url, const json& data) {
        std::string response;
        std::string post_data = data.dump();
        
        struct curl_slist *headers = nullptr;
        headers = curl_slist_append(headers, "Content-Type: application/json");

        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, post_data.c_str());
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);

        CURLcode res = curl_easy_perform(curl);
        curl_slist_free_all(headers);
        
        if(res != CURLE_OK) {
            throw std::runtime_error("POST request failed: " + 
                std::string(curl_easy_strerror(res)));
        }

        return json::parse(response);
    }

private:
    CURL *curl;

    static size_t write_callback(void *contents, size_t size, size_t nmemb, void *userp) {
        ((std::string*)userp)->append((char*)contents, size * nmemb);
        return size * nmemb;
    }
};

void print_formatted(const json& j) {
    std::cout << j.dump(4) << std::endl;
}

int main(int argc, char* argv[]) {
    if(argc < 2) {
        std::cerr << "Usage: " << argv[0] << " [get|post] [url] [post_data.json]\n";
        return 1;
    }

    try {
        RestClient client;
        std::string method = argv[1];
        std::string url = argv[2];

        if(method == "get") {
            json response = client.get(url);
            print_formatted(response);
        }
        else if(method == "post" && argc == 4) {
            std::ifstream file(argv[3]);
            json data = json::parse(file);
            json response = client.post(url, data);
            print_formatted(response);
        }
        else {
            std::cerr << "Invalid arguments\n";
            return 1;
        }
    }
    catch(const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}