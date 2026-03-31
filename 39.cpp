// File Transfer Server (ft_server.cpp)
#include <iostream>
#include <fstream>
#include <thread>
#include <mutex>
#include <filesystem>

#ifdef _WIN32
#include <winsock2.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;
const int PORT = 2121;
const int BUFFER_SIZE = 4096;
std::mutex log_mutex;

void log(const std::string& message) {
    std::lock_guard<std::mutex> lock(log_mutex);
    std::cout << "[LOG] " << message << std::endl;
}

bool send_file(int sock, const std::string& filename) {
    std::ifstream file(filename, std::ios::binary | std::ios::ate);
    if (!file) return false;
    
    size_t file_size = file.tellg();
    file.seekg(0);
    
    // Send file size
    std::string header = std::to_string(file_size) + "\n";
    send(sock, header.c_str(), header.size(), 0);
    
    // Send file content
    char buffer[BUFFER_SIZE];
    while (!file.eof()) {
        file.read(buffer, BUFFER_SIZE);
        send(sock, buffer, file.gcount(), 0);
    }
    return true;
}

bool receive_file(int sock, const std::string& filename, size_t file_size) {
    std::ofstream file(filename, std::ios::binary);
    if (!file) return false;
    
    char buffer[BUFFER_SIZE];
    size_t remaining = file_size;
    
    while (remaining > 0) {
        size_t chunk = std::min(remaining, (size_t)BUFFER_SIZE);
        int received = recv(sock, buffer, chunk, 0);
        if (received <= 0) break;
        file.write(buffer, received);
        remaining -= received;
    }
    
    return remaining == 0;
}

void handle_client(int client_sock) {
    char command[256];
    int bytes = recv(client_sock, command, sizeof(command), 0);
    if (bytes <= 0) return;
    
    std::string cmd(command, bytes);
    size_t space = cmd.find(' ');
    std::string operation = cmd.substr(0, space);
    std::string filename = cmd.substr(space + 1);
    
    if (operation == "DOWNLOAD") {
        log("Download request: " + filename);
        if (!fs::exists(filename)) {
            send(client_sock, "ERROR\n", 6, 0);
            return;
        }
        send(client_sock, "OK\n", 3, 0);
        send_file(client_sock, filename);
        log("File sent: " + filename);
    }
    else if (operation == "UPLOAD") {
        log("Upload request: " + filename);
        char size_buf[32];
        int size_bytes = recv(client_sock, size_buf, sizeof(size_buf), 0);
        size_t file_size = std::stoul(size_buf);
        
        if (receive_file(client_sock, filename, file_size)) {
            send(client_sock, "OK\n", 3, 0);
            log("File received: " + filename);
        } else {
            send(client_sock, "ERROR\n", 6, 0);
        }
    }
    
#ifdef _WIN32
    closesocket(client_sock);
#else
    close(client_sock);
#endif
}

int main() {
#ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2,2), &wsaData);
#endif

    int server_fd = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(PORT);

    bind(server_fd, (sockaddr*)&server_addr, sizeof(server_addr));
    listen(server_fd, 5);
    log("Server started on port " + std::to_string(PORT));

    while (true) {
        sockaddr_in client_addr{};
        socklen_t client_len = sizeof(client_addr);
        int client_sock = accept(server_fd, (sockaddr*)&client_addr, &client_len);
        std::thread(handle_client, client_sock).detach();
    }

#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
// File Transfer Client (ft_client.cpp)
#include <iostream>
#include <fstream>
#include <string>

#ifdef _WIN32
#include <winsock2.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#endif

const int BUFFER_SIZE = 4096;

void send_file(int sock, const std::string& filename) {
    std::ifstream file(filename, std::ios::binary | std::ios::ate);
    if (!file) {
        std::cerr << "File not found" << std::endl;
        return;
    }
    
    size_t file_size = file.tellg();
    file.seekg(0);
    
    // Send file size
    std::string header = std::to_string(file_size) + "\n";
    send(sock, header.c_str(), header.size(), 0);
    
    // Send file content
    char buffer[BUFFER_SIZE];
    while (!file.eof()) {
        file.read(buffer, BUFFER_SIZE);
        send(sock, buffer, file.gcount(), 0);
    }
}

void receive_file(int sock, const std::string& filename) {
    char size_buf[32];
    recv(sock, size_buf, sizeof(size_buf), 0);
    size_t file_size = std::stoul(size_buf);
    
    std::ofstream file(filename, std::ios::binary);
    char buffer[BUFFER_SIZE];
    size_t remaining = file_size;
    
    while (remaining > 0) {
        size_t chunk = std::min(remaining, (size_t)BUFFER_SIZE);
        int received = recv(sock, buffer, chunk, 0);
        if (received <= 0) break;
        file.write(buffer, received);
        remaining -= received;
    }
}

int main(int argc, char* argv[]) {
    if (argc != 4) {
        std::cerr << "Usage: " << argv[0] << " <server_ip> <command> <filename>\n"
                  << "Commands:\n"
                  << "  UPLOAD <local_file>\n"
                  << "  DOWNLOAD <remote_file>\n";
        return 1;
    }

#ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2,2), &wsaData);
#endif

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(2121);
    inet_pton(AF_INET, argv[1], &server_addr.sin_addr);

    connect(sock, (sockaddr*)&server_addr, sizeof(server_addr));

    std::string command = std::string(argv[2]) + " " + argv[3];
    send(sock, command.c_str(), command.size(), 0);

    if (command.find("UPLOAD") == 0) {
        char response[32];
        recv(sock, response, sizeof(response), 0);
        if (std::string(response, 3) == "OK\n") {
            send_file(sock, argv[3]);
            std::cout << "Upload successful!" << std::endl;
        } else {
            std::cerr << "Upload failed" << std::endl;
        }
    }
    else if (command.find("DOWNLOAD") == 0) {
        char response[32];
        recv(sock, response, sizeof(response), 0);
        if (std::string(response, 3) == "OK\n") {
            receive_file(sock, argv[3]);
            std::cout << "Download successful!" << std::endl;
        } else {
            std::cerr << "Download failed" << std::endl;
        }
    }

#ifdef _WIN32
    closesocket(sock);
    WSACleanup();
#else
    close(sock);
#endif
    return 0;
}