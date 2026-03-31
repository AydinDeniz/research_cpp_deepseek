#include <iostream>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <cstring>

class MessageQueue {
public:
    void push(const std::string& message) {
        std::unique_lock<std::mutex> lock(mutex_);
        queue_.push(message);
        lock.unlock();
        cond_.notify_one();
    }

    std::string pop() {
        std::unique_lock<std::mutex> lock(mutex_);
        cond_.wait(lock, [this]{ return !queue_.empty(); });
        std::string message = queue_.front();
        queue_.pop();
        return message;
    }

private:
    std::queue<std::string> queue_;
    std::mutex mutex_;
    std::condition_variable cond_;
};

class QueueServer {
public:
    QueueServer(int port) : port_(port), running_(true) {
        server_fd_ = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = INADDR_ANY;
        address.sin_port = htons(port_);

        bind(server_fd_, (struct sockaddr*)&address, sizeof(address));
        listen(server_fd_, 5);
    }

    void run() {
        std::cout << "Server listening on port " << port_ << std::endl;
        while (running_) {
            sockaddr_in client_addr{};
            socklen_t client_len = sizeof(client_addr);
            int client_socket = accept(server_fd_, 
                (struct sockaddr*)&client_addr, &client_len);
            
            std::thread(&QueueServer::handle_client, this, client_socket).detach();
        }
    }

    void stop() {
        running_ = false;
        close(server_fd_);
    }

private:
    int port_;
    int server_fd_;
    bool running_;
    MessageQueue queue_;

    void handle_client(int client_socket) {
        char buffer[1024];
        ssize_t bytes_read = read(client_socket, buffer, sizeof(buffer));
        
        if (bytes_read > 0) {
            std::string role(buffer, bytes_read);
            if (role == "PRODUCER") {
                handle_producer(client_socket);
            } else if (role == "CONSUMER") {
                handle_consumer(client_socket);
            }
        }
        close(client_socket);
    }

    void handle_producer(int socket) {
        while (true) {
            char header[4];
            ssize_t bytes_read = read(socket, header, 4);
            if (bytes_read != 4) break;

            uint32_t msg_len;
            memcpy(&msg_len, header, 4);
            msg_len = ntohl(msg_len);

            std::string message(msg_len, '\0');
            bytes_read = read(socket, &message[0], msg_len);
            if (bytes_read != msg_len) break;

            queue_.push(message);
        }
    }

    void handle_consumer(int socket) {
        while (true) {
            std::string message = queue_.pop();
            uint32_t msg_len = htonl(message.size());
            
            write(socket, &msg_len, 4);
            write(socket, message.data(), message.size());
        }
    }
};

int main() {
    QueueServer server(8080);
    server.run();
    return 0;
}