#include <iostream>
#include <thread>
#include <mutex>
#include <vector>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <cstring>
#include <atomic>

class DistributedCounter {
public:
    DistributedCounter(int port) : port_(port), running_(true), counter_(0) {
        server_fd_ = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = INADDR_ANY;
        address.sin_port = htons(port_);

        bind(server_fd_, (struct sockaddr*)&address, sizeof(address));
        listen(server_fd_, 5);
    }

    void start() {
        std::cout << "Counter server running on port " << port_ << std::endl;
        while (running_) {
            sockaddr_in client_addr{};
            socklen_t client_len = sizeof(client_addr);
            int client_socket = accept(server_fd_, 
                (struct sockaddr*)&client_addr, &client_len);
            
            std::thread(&DistributedCounter::handle_client, this, client_socket).detach();
        }
    }

    void stop() {
        running_ = false;
        close(server_fd_);
    }

private:
    int port_;
    int server_fd_;
    std::atomic<bool> running_;
    std::atomic<int> counter_;
    std::mutex counter_mutex_;

    void handle_client(int client_socket) {
        char buffer[256];
        ssize_t bytes_read;

        while ((bytes_read = read(client_socket, buffer, sizeof(buffer))) > 0) {
            std::string command(buffer, bytes_read);
            
            if (command == "INCREMENT") {
                std::lock_guard<std::mutex> lock(counter_mutex_);
                ++counter_;
                write(client_socket, "OK", 2);
            }
            else if (command == "GET") {
                int current_value = counter_.load();
                std::string response = std::to_string(current_value);
                write(client_socket, response.c_str(), response.size());
            }
            else {
                write(client_socket, "ERROR", 5);
            }
        }
        close(client_socket);
    }
};

// Client example
void client_thread(const char* server_ip, int port, int increments) {
    for (int i = 0; i < increments; ++i) {
        int sock = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in serv_addr{};
        serv_addr.sin_family = AF_INET;
        serv_addr.sin_port = htons(port);
        
        inet_pton(AF_INET, server_ip, &serv_addr.sin_addr);
        connect(sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr));
        
        write(sock, "INCREMENT", 9);
        char response[32];
        read(sock, response, sizeof(response));
        close(sock);
    }
}

int main() {
    DistributedCounter server(8080);
    std::thread server_thread([&] { server.start(); });

    // Test with 10 clients making 100 increments each
    std::vector<std::thread> clients;
    for (int i = 0; i < 10; ++i) {
        clients.emplace_back(client_thread, "127.0.0.1", 8080, 100);
    }

    for (auto& t : clients) t.join();
    
    // Verify final count
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in serv_addr{};
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(8080);
    inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr);
    connect(sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr));
    
    write(sock, "GET", 3);
    char response[32];
    read(sock, response, sizeof(response));
    std::cout << "Final counter value: " << response << std::endl;
    
    server.stop();
    server_thread.join();
    return 0;
}