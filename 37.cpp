#include <iostream>
#include <string>
#include <cstring>
#include <regex>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#else
#include <sys/socket.h>
#include <netdb.h>
#include <unistd.h>
#include <arpa/inet.h>
#endif

class HTTPClient {
public:
    HTTPClient() {
#ifdef _WIN32
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2,2), &wsaData);
#endif
    }

    ~HTTPClient() {
#ifdef _WIN32
        WSACleanup();
#endif
    }

    std::string get(const std::string& url) {
        std::string host, path;
        int port = 80;
        parse_url(url, host, path, port);

        int sock = create_socket(host, port);
        if(sock == -1) return "";

        std::string request = build_request(host, path);
        send(sock, request.c_str(), request.size(), 0);

        std::string response = receive_response(sock);
        close_socket(sock);

        return response;
    }

private:
    void parse_url(const std::string& url, 
                  std::string& host, 
                  std::string& path, 
                  int& port) {
        std::regex url_re(R"(^(?:http://)?([^/:]+)(?::(\d+))?(/.*)?$)");
        std::smatch match;
        
        if(std::regex_search(url, match, url_re)) {
            host = match[1];
            path = match[3].matched ? match[3] : "/";
            port = match[2].matched ? std::stoi(match[2]) : 80;
        }
    }

    int create_socket(const std::string& host, int port) {
        int sock = socket(AF_INET, SOCK_STREAM, 0);
        if(sock < 0) return -1;

        hostent* server = gethostbyname(host.c_str());
        if(!server) return -1;

        sockaddr_in serv_addr{};
        serv_addr.sin_family = AF_INET;
        serv_addr.sin_port = htons(port);
        memcpy(&serv_addr.sin_addr.s_addr, 
              server->h_addr, 
              server->h_length);

        if(connect(sock, (sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
            close_socket(sock);
            return -1;
        }

        return sock;
    }

    std::string build_request(const std::string& host, 
                             const std::string& path) {
        return "GET " + path + " HTTP/1.1\r\n"
             + "Host: " + host + "\r\n"
             + "Connection: close\r\n"
             + "User-Agent: SimpleSocketClient/1.0\r\n"
             + "\r\n";
    }

    std::string receive_response(int sock) {
        char buffer[4096];
        std::string response;
        
        while(true) {
            int bytes = recv(sock, buffer, sizeof(buffer), 0);
            if(bytes <= 0) break;
            response.append(buffer, bytes);
        }
        
        return response;
    }

    void close_socket(int sock) {
#ifdef _WIN32
        closesocket(sock);
#else
        close(sock);
#endif
    }
};

// Suggested additions
enum class Status { OK = 200, NotFound = 404 };

struct Response {
    int status_code;
    std::string headers;
    std::string body;
};

class HTTPClient {
    // Add methods for:
    - HTTPS support (OpenSSL)
    - Header parsing
    - Chunked transfer decoding
    - Automatic redirect following
    - Timeout handling
    - Cookie storage
    - Connection pooling
};

int main() {
    HTTPClient client;
    std::string response = client.get("http://example.com");
    std::cout << "HTTP Response:\n" << response << std::endl;
    return 0;
}