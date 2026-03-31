#include <iostream>
#include <string>
#include <cstring>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <netdb.h>
#endif

bool initializeNetwork() {
#ifdef _WIN32
    WSADATA wsaData;
    return WSAStartup(MAKEWORD(2,2), &wsaData) == 0;
#else
    return true;
#endif
}

void cleanupNetwork() {
#ifdef _WIN32
    WSACleanup();
#endif
}

int main() {
    if (!initializeNetwork()) {
        std::cerr << "Network initialization failed\n";
        return 1;
    }

    std::string serverIP;
    int port;
    std::cout << "Enter server IP/hostname: ";
    std::getline(std::cin, serverIP);
    std::cout << "Enter port: ";
    std::cin >> port;
    std::cin.ignore(); // Clear input buffer

    // Create socket
    int clientSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (clientSocket == -1) {
        std::cerr << "Socket creation failed\n";
        cleanupNetwork();
        return 1;
    }

    // Resolve server address
    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(port);
    
    if (inet_pton(AF_INET, serverIP.c_str(), &serverAddr.sin_addr) <= 0) {
        // Try DNS resolution if IP conversion failed
        hostent* host = gethostbyname(serverIP.c_str());
        if (host == nullptr) {
            std::cerr << "Failed to resolve server address\n";
            close(clientSocket);
            cleanupNetwork();
            return 1;
        }
        serverAddr.sin_addr = *((in_addr*)host->h_addr);
    }

    // Connect to server
    if (connect(clientSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
        std::cerr << "Connection failed\n";
        close(clientSocket);
        cleanupNetwork();
        return 1;
    }

    std::cout << "Connected to server. Type messages to send (enter 'exit' to quit):\n";
    
    while (true) {
        std::string message;
        std::cout << "> ";
        std::getline(std::cin, message);
        
        if (message == "exit") {
            break;
        }

        // Send message
        int bytesSent = send(clientSocket, message.c_str(), message.size(), 0);
        if (bytesSent < 0) {
            std::cerr << "Message send failed\n";
            break;
        }
        
        std::cout << "Sent " << bytesSent << " bytes\n";
    }

    // Cleanup
    close(clientSocket);
    cleanupNetwork();
    return 0;
}