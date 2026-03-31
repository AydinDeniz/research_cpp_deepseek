// TCP Server
#include <iostream>
#include <string>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>

const int PORT = 8080;
const int BUFFER_SIZE = 1024;

int main() {
    // Create server socket
    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        std::cerr << "Socket creation failed\n";
        return 1;
    }

    // Configure server address
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    // Bind and listen
    if (bind(server_fd, (sockaddr*)&address, sizeof(address)) < 0 ||
        listen(server_fd, 3) < 0) {
        std::cerr << "Bind/listen failed\n";
        close(server_fd);
        return 1;
    }

    std::cout << "Server listening on port " << PORT << "...\n";

    // Accept client connection
    sockaddr_in client_addr{};
    socklen_t addr_len = sizeof(client_addr);
    int client_sock = accept(server_fd, (sockaddr*)&client_addr, &addr_len);
    if (client_sock < 0) {
        std::cerr << "Accept failed\n";
        close(server_fd);
        return 1;
    }

    std::cout << "Client connected\n";

    // Communication loop
    char buffer[BUFFER_SIZE];
    while (true) {
        // Receive from client
        int bytes_received = recv(client_sock, buffer, BUFFER_SIZE, 0);
        if (bytes_received <= 0) break;
        buffer[bytes_received] = '\0';
        std::cout << "Client: " << buffer << "\n";

        // Send response
        std::cout << "Server: ";
        std::string response;
        std::getline(std::cin, response);
        send(client_sock, response.c_str(), response.size(), 0);
    }

    close(client_sock);
    close(server_fd);
    return 0;
}

// TCP Client
#include <iostream>
#include <string>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

const int PORT = 8080;
const int BUFFER_SIZE = 1024;

int main() {
    // Create client socket
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        std::cerr << "Socket creation failed\n";
        return 1;
    }

    // Configure server address
    sockaddr_in serv_addr{};
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);
    inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr);

    // Connect to server
    if (connect(sock, (sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
        std::cerr << "Connection failed\n";
        close(sock);
        return 1;
    }

    std::cout << "Connected to server\n";

    // Communication loop
    char buffer[BUFFER_SIZE];
    while (true) {
        // Send message
        std::cout << "Client: ";
        std::string message;
        std::getline(std::cin, message);
        send(sock, message.c_str(), message.size(), 0);

        // Receive response
        int bytes_received = recv(sock, buffer, BUFFER_SIZE, 0);
        if (bytes_received <= 0) break;
        buffer[bytes_received] = '\0';
        std::cout << "Server: " << buffer << "\n";
    }

    close(sock);
    return 0;
}