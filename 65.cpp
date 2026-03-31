#include <iostream>
#include <string>
#include <unordered_map>
#include <list>
#include <chrono>
#include <ctime>
#include <sstream>
#include <memory>
#include <thread>
#include <mutex>
#include <boost/asio.hpp>

using namespace boost::asio;
using namespace boost::asio::ip;
namespace chrono = std::chrono;

class HttpCache {
public:
    struct CacheEntry {
        std::string response;
        std::time_t expiration;
        std::string etag;
    };

    HttpCache(size_t max_size = 100, size_t max_age = 3600)
        : max_size(max_size), default_max_age(max_age) {}

    bool has(const std::string& url) {
        std::lock_guard<std::mutex> lock(cache_mutex);
        return cache_map.find(url) != cache_map.end();
    }

    std::optional<CacheEntry> get(const std::string& url) {
        std::lock_guard<std::mutex> lock(cache_mutex);
        auto it = cache_map.find(url);
        if (it == cache_map.end()) return std::nullopt;

        // Move to front (LRU)
        lru_list.splice(lru_list.begin(), lru_list, it->second.second);
        return it->second.first;
    }

    void put(const std::string& url, CacheEntry entry) {
        std::lock_guard<std::mutex> lock(cache_mutex);
        
        // Evict if needed
        if (cache_map.size() >= max_size) {
            auto last = lru_list.end();
            last--;
            cache_map.erase(*last);
            lru_list.pop_back();
        }

        // Add new entry
        lru_list.push_front(url);
        cache_map[url] = {entry, lru_list.begin()};
    }

private:
    size_t max_size;
    size_t default_max_age;
    std::mutex cache_mutex;
    
    using ListType = std::list<std::string>;
    ListType lru_list;
    std::unordered_map<std::string, 
        std::pair<CacheEntry, ListType::iterator>> cache_map;
};

class ProxyServer {
public:
    ProxyServer(io_context& io, unsigned short port, HttpCache& cache)
        : acceptor(io, tcp::endpoint(tcp::v4(), port)), cache(cache) {
        start_accept();
    }

private:
    void start_accept() {
        auto socket = std::make_shared<tcp::socket>(acceptor.get_executor());
        acceptor.async_accept(*socket, [this, socket](boost::system::error_code ec) {
            if (!ec) {
                std::thread(&ProxyServer::handle_client, this, socket).detach();
            }
            start_accept();
        });
    }

    void handle_client(std::shared_ptr<tcp::socket> client_sock) {
        try {
            // Read client request
            streambuf request_buf;
            read_until(*client_sock, request_buf, "\r\n\r\n");
            std::istream request_stream(&request_buf);
            
            std::string request_line;
            std::getline(request_stream, request_line);
            
            // Parse request
            std::istringstream iss(request_line);
            std::string method, url, version;
            iss >> method >> url >> version;

            // Extract Host header
            std::string host;
            std::string header;
            while (std::getline(request_stream, header) && header != "\r") {
                if (header.find("Host:") == 0) {
                    host = header.substr(6, header.find("\r")-6);
                }
            }

            // Check cache
            bool cache_hit = false;
            std::string response;
            if (method == "GET" && cache.has(url)) {
                auto entry = cache.get(url);
                if (entry && entry->expiration > std::time(nullptr)) {
                    response = entry->response;
                    cache_hit = true;
                }
            }

            if (!cache_hit) {
                // Forward request to origin server
                tcp::resolver resolver(client_sock->get_executor());
                tcp::resolver::results_type endpoints = resolver.resolve(host, "http");
                
                tcp::socket server_sock(client_sock->get_executor());
                connect(server_sock, endpoints);
                
                // Send original request
                write(server_sock, request_buf);
                
                // Read response
                streambuf response_buf;
                read(server_sock, response_buf);
                
                // Process response headers
                std::istream response_stream(&response_buf);
                std::ostringstream response_oss;
                
                std::string header;
                size_t max_age = cache.default_max_age;
                std::string etag;
                bool cacheable = true;
                
                while (std::getline(response_stream, header) && header != "\r") {
                    response_oss << header << "\n";
                    
                    if (header.find("Cache-Control:") == 0) {
                        size_t max_age_pos = header.find("max-age=");
                        if (max_age_pos != std::string::npos) {
                            max_age = std::stoi(header.substr(max_age_pos + 8));
                        }
                    }
                    else if (header.find("ETag:") == 0) {
                        etag = header.substr(6);
                    }
                    else if (header.find("Pragma: no-cache") == 0) {
                        cacheable = false;
                    }
                }

                // Store in cache if cacheable
                if (cacheable && method == "GET") {
                    HttpCache::CacheEntry entry{
                        response_oss.str(),
                        std::time(nullptr) + max_age,
                        etag
                    };
                    cache.put(url, entry);
                }

                // Send response to client
                write(*client_sock, response_buf.data());
            } else {
                // Send cached response
                write(*client_sock, buffer(response));
            }
        } catch (std::exception& e) {
            std::cerr << "Error: " << e.what() << std::endl;
        }
    }

    tcp::acceptor acceptor;
    HttpCache& cache;
};

int main() {
    try {
        io_context io;
        HttpCache cache(100, 3600); // 100 entries max, 1h default TTL
        ProxyServer server(io, 8080, cache);
        io.run();
    } catch (std::exception& e) {
        std::cerr << "Exception: " << e.what() << "\n";
    }
    return 0;
}