// Server Code (chat_server.cpp)
#include <iostream>
#include <vector>
#include <thread>
#include <mutex>
#include <cstring>
#include <algorithm>

#ifdef _WIN32
#include <winsock2.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#endif

const int PORT = 8080;
const int BUFFER_SIZE = 2048;

std::mutex clients_mutex;

struct ClientInfo {
    int socket;
    std::string username;
};

std::vector<ClientInfo> clients;

void broadcast(const std::string& message, int sender_socket = -1) {
    std::lock_guard<std::mutex> lock(clients_mutex);
    for (const auto& client : clients) {
        if (client.socket != sender_socket) {
            send(client.socket, message.c_str(), message.size(), 0);
        }
    }
}

void handle_client(int client_socket) {
    char buffer[BUFFER_SIZE];
    
    // Get username
    int bytes_received = recv(client_socket, buffer, BUFFER_SIZE, 0);
    if (bytes_received <= 0) {
        close(client_socket);
        return;
    }
    std::string username(buffer, bytes_received);
    
    {
        std::lock_guard<std::mutex> lock(clients_mutex);
        clients.push_back({client_socket, username});
    }
    
    std::string join_msg = username + " joined the chat!";
    broadcast(join_msg + "\n", client_socket);

    while (true) {
        bytes_received = recv(client_socket, buffer, BUFFER_SIZE, 0);
        if (bytes_received <= 0) {
            break;
        }
        
        std::string message(buffer, bytes_received);
        std::string full_msg = username + ": " + message;
        broadcast(full_msg + "\n", client_socket);
    }

    // Remove client
    {
        std::lock_guard<std::mutex> lock(clients_mutex);
        clients.erase(
            std::remove_if(clients.begin(), clients.end(),
                [client_socket](const ClientInfo& ci) { 
                    return ci.socket == client_socket; 
                }),
            clients.end()
        );
    }
    
    std::string leave_msg = username + " left the chat!";
    broadcast(leave_msg + "\n");
    close(client_socket);
}

int main() {
#ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2,2), &wsaData);
#endif

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        std::cerr << "Socket creation failed\n";
        return 1;
    }

    sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    if (bind(server_fd, (sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        std::cerr << "Bind failed\n";
        return 1;
    }

    if (listen(server_fd, 5) < 0) {
        std::cerr << "Listen failed\n";
        return 1;
    }

    std::cout << "Chat server running on port " << PORT << std::endl;

    while (true) {
        sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        
        int client_socket = accept(server_fd, 
                                 (sockaddr*)&client_addr, 
                                 &client_len);
        if (client_socket < 0) {
            std::cerr << "Accept failed\n";
            continue;
        }

        std::thread(handle_client, client_socket).detach();
    }

#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
// Client Code (chat_client.cpp)
#include <iostream>
#include <thread>
#include <cstring>

#ifdef _WIN32
#include <winsock2.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#endif

const int PORT = 8080;
const int BUFFER_SIZE = 2048;

void receive_messages(int sock) {
    char buffer[BUFFER_SIZE];
    while (true) {
        int bytes_received = recv(sock, buffer, BUFFER_SIZE, 0);
        if (bytes_received <= 0) {
            std::cout << "Connection closed" << std::endl;
            break;
        }
        std::cout << std::string(buffer, bytes_received);
    }
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <ip> <username>\n";
        return 1;
    }

#ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2,2), &wsaData);
#endif

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        std::cerr << "Socket creation failed\n";
        return 1;
    }

    sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    inet_pton(AF_INET, argv[1], &server_addr.sin_addr);

    if (connect(sock, (sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        std::cerr << "Connection failed\n";
        return 1;
    }

    // Send username first
    send(sock, argv[2], strlen(argv[2]), 0);

    std::thread receiver(receive_messages, sock);
    receiver.detach();

    std::string message;
    while (true) {
        std::getline(std::cin, message);
        if (message == "/exit") break;
        send(sock, message.c_str(), message.size(), 0);
    }

    close(sock);
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}