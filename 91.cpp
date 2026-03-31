#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <cstring>

class HTTPUploader {
public:
    HTTPUploader(const std::string& url, const std::string& file_path)
        : url(url), file_path(file_path) {}
    
    bool upload() {
        if (!parse_url() || !read_file()) return false;
        
        int sock = create_socket();
        if (sock < 0) return false;
        
        std::string request = build_request();
        bool success = send_request(sock, request) && read_response(sock);
        
        close(sock);
        return success;
    }

private:
    std::string url, file_path;
    std::string host, path;
    int port = 80;
    std::vector<char> file_content;

    bool parse_url() {
        size_t protocol_pos = url.find("://");
        if (protocol_pos == std::string::npos) {
            std::cerr << "Invalid URL format" << std::endl;
            return false;
        }
        
        std::string remaining = url.substr(protocol_pos + 3);
        size_t path_pos = remaining.find('/');
        if (path_pos != std::string::npos) {
            host = remaining.substr(0, path_pos);
            path = remaining.substr(path_pos);
        } else {
            host = remaining;
            path = "/";
        }

        size_t port_pos = host.find(':');
        if (port_pos != std::string::npos) {
            port = std::stoi(host.substr(port_pos + 1));
            host = host.substr(0, port_pos);
        }

        return true;
    }

    bool read_file() {
        std::ifstream file(file_path, std::ios::binary | std::ios::ate);
        if (!file) {
            std::cerr << "Failed to open file" << std::endl;
            return false;
        }
        
        std::streamsize size = file.tellg();
        file.seekg(0, std::ios::beg);
        file_content.resize(size);
        return file.read(file_content.data(), size);
    }

    int create_socket() {
        struct hostent* server = gethostbyname(host.c_str());
        if (!server) {
            std::cerr << "DNS lookup failed" << std::endl;
            return -1;
        }

        int sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock < 0) {
            std::cerr << "Socket creation failed" << std::endl;
            return -1;
        }

        struct sockaddr_in serv_addr{};
        serv_addr.sin_family = AF_INET;
        serv_addr.sin_port = htons(port);
        memcpy(&serv_addr.sin_addr.s_addr, server->h_addr, server->h_length);

        if (connect(sock, (struct sockaddr*)&serv_addr, sizeof(serv_addr)) < 0) {
            std::cerr << "Connection failed" << std::endl;
            close(sock);
            return -1;
        }

        return sock;
    }

    std::string build_request() {
        std::string request = "POST " + path + " HTTP/1.1\r\n";
        request += "Host: " + host + "\r\n";
        request += "Content-Type: application/octet-stream\r\n";
        request += "Content-Length: " + std::to_string(file_content.size()) + "\r\n";
        request += "Connection: close\r\n\r\n";
        request.append(file_content.data(), file_content.size());
        return request;
    }

    bool send_request(int sock, const std::string& request) {
        ssize_t sent = send(sock, request.c_str(), request.size(), 0);
        if (sent < 0) {
            std::cerr << "Send failed" << std::endl;
            return false;
        }
        return true;
    }

    bool read_response(int sock) {
        char buffer[4096];
        ssize_t bytes_read;
        std::string response;
        
        while ((bytes_read = recv(sock, buffer, sizeof(buffer), 0)) > 0) {
            response.append(buffer, bytes_read);
        }

        size_t header_end = response.find("\r\n\r\n");
        if (header_end == std::string::npos) {
            std::cerr << "Invalid response" << std::endl;
            return false;
        }

        std::string status_line = response.substr(0, response.find('\r'));
        std::cout << "Server response: " << status_line << std::endl;
        
        return status_line.find("200 OK") != std::string::npos ||
               status_line.find("201 Created") != std::string::npos;
    }
};

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <URL> <file_path>" << std::endl;
        return 1;
    }

    HTTPUploader uploader(argv[1], argv[2]);
    if (uploader.upload()) {
        std::cout << "File uploaded successfully" << std::endl;
        return 0;
    }
    
    std::cerr << "Upload failed" << std::endl;
    return 1;
}