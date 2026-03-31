#include <iostream>
#include <string>
#include <unordered_map>
#include <mutex>
#include <thread>
#include <chrono>
#include <sstream>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>

using namespace std;

const int MAX_CACHE_SIZE = 100;
const int BUFFER_SIZE = 4096;
const int PORT = 8080;

class CacheEntry {
public:
    vector<char> data;
    time_t expiration;
    string contentType;
};

class ProxyCache {
private:
    mutex cache_mutex;
    unordered_map<string, CacheEntry> cache;
    list<string> lru;

public:
    bool get(const string& key, CacheEntry& entry) {
        lock_guard<mutex> lock(cache_mutex);
        auto it = cache.find(key);
        if (it == cache.end()) return false;
        
        if (time(nullptr) > it->second.expiration) {
            cache.erase(it);
            lru.remove(key);
            return false;
        }

        lru.remove(key);
        lru.push_front(key);
        entry = it->second;
        return true;
    }

    void put(const string& key, const CacheEntry& entry) {
        lock_guard<mutex> lock(cache_mutex);
        if (cache.size() >= MAX_CACHE_SIZE) {
            string last = lru.back();
            lru.pop_back();
            cache.erase(last);
        }
        
        cache[key] = entry;
        lru.push_front(key);
    }
};

ProxyCache global_cache;

void handle_client(int client_sock) {
    char buffer[BUFFER_SIZE];
    int bytes_read = recv(client_sock, buffer, BUFFER_SIZE, 0);
    if (bytes_read <= 0) {
        close(client_sock);
        return;
    }

    string request(buffer, bytes_read);
    istringstream iss(request);
    string method, url, version;
    iss >> method >> url >> version;

    // Extract host and path
    size_t host_start = request.find("Host: ") + 6;
    size_t host_end = request.find("\r\n", host_start);
    string host = request.substr(host_start, host_end - host_start);
    
    // Create cache key
    string cache_key = host + url;

    // Check cache
    CacheEntry cached;
    if (method == "GET" && global_cache.get(cache_key, cached)) {
        send(client_sock, cached.data.data(), cached.data.size(), 0);
        close(client_sock);
        return;
    }

    // Forward request to target server
    int server_sock = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(80);
    inet_pton(AF_INET, host.c_str(), &server_addr.sin_addr);

    if (connect(server_sock, (sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        close(client_sock);
        return;
    }

    send(server_sock, request.c_str(), request.size(), 0);

    vector<char> response;
    while ((bytes_read = recv(server_sock, buffer, BUFFER_SIZE, 0)) > 0) {
        response.insert(response.end(), buffer, buffer + bytes_read);
        send(client_sock, buffer, bytes_read, 0);
    }

    // Cache response if eligible
    if (method == "GET" && response.size() > 0) {
        string headers(response.begin(), response.begin() + response.find("\r\n\r\n") + 4);
        if (headers.find("200 OK") != string::npos) {
            CacheEntry entry;
            entry.data = response;
            entry.expiration = time(nullptr) + 3600; // Default 1 hour
            entry.contentType = "text/html";
            
            size_t cache_control = headers.find("Cache-Control:");
            if (cache_control != string::npos) {
                // Simplified cache control parsing
                if (headers.find("max-age=", cache_control) != string::npos) {
                    size_t start = headers.find("max-age=", cache_control) + 8;
                    size_t end = headers.find(",", start);
                    string max_age = headers.substr(start, end - start);
                    entry.expiration = time(nullptr) + stoi(max_age);
                }
            }
            
            global_cache.put(cache_key, entry);
        }
    }

    close(server_sock);
    close(client_sock);
}

int main() {
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    bind(server_fd, (sockaddr*)&address, sizeof(address));
    listen(server_fd, 10);
    cout << "Proxy server listening on port " << PORT << endl;

    while (true) {
        sockaddr_in client_addr{};
        socklen_t addr_len = sizeof(client_addr);
        int client_sock = accept(server_fd, (sockaddr*)&client_addr, &addr_len);
        
        thread(handle_client, client_sock).detach();
    }

    close(server_fd);
    return 0;
}