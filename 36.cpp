#include <iostream>
#include <cstring>
#include <chrono>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#endif

const int BUFFER_SIZE = 1024;
const int PORT = 8080;

void printSenderInfo(const struct sockaddr_in& clientAddr) {
    char clientIP[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &clientAddr.sin_addr, clientIP, INET_ADDRSTRLEN);
    std::cout << "Received from [" << clientIP << ":" << ntohs(clientAddr.sin_port) << "] ";
}

void handleClient(int serverSocket) {
    struct sockaddr_in clientAddr;
    socklen_t clientLen = sizeof(clientAddr);
    char buffer[BUFFER_SIZE];

    while(true) {
        memset(buffer, 0, BUFFER_SIZE);
        ssize_t bytesReceived = recvfrom(serverSocket, buffer, BUFFER_SIZE, 0,
                                       (struct sockaddr*)&clientAddr, &clientLen);
        
        if(bytesReceived > 0) {
            printSenderInfo(clientAddr);
            std::cout << "Message: " << buffer << std::endl;
        }
        else {
            std::cerr << "Error receiving data" << std::endl;
        }
    }
}

int main() {
#ifdef _WIN32
    WSADATA wsaData;
    if(WSAStartup(MAKEWORD(2,2), &wsaData) != 0) {
        std::cerr << "WSAStartup failed" << std::endl;
        return 1;
    }
#endif

    int serverSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if(serverSocket < 0) {
        std::cerr << "Socket creation failed" << std::endl;
        return 1;
    }

    struct sockaddr_in serverAddr;
    memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(PORT);

    if(bind(serverSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
        std::cerr << "Bind failed" << std::endl;
        close(serverSocket);
        return 1;
    }

    std::cout << "UDP Server listening on port " << PORT << std::endl;
    handleClient(serverSocket);

    close(serverSocket);
#ifdef _WIN32
    WSACleanup();
#endif
    return 0;
}
void startServer(int serverSocket) {
    while(true) {
        struct sockaddr_in clientAddr;
        socklen_t clientLen = sizeof(clientAddr);
        char buffer[BUFFER_SIZE];
        
        ssize_t bytesReceived = recvfrom(serverSocket, buffer, BUFFER_SIZE, 0,
                                        (struct sockaddr*)&clientAddr, &clientLen);
        
        if(bytesReceived > 0) {
            std::thread([buffer, clientAddr, bytesReceived]() {
                printSenderInfo(clientAddr);
                std::cout << "Message: " << buffer << std::endl;
            }).detach();
        }
    }
}