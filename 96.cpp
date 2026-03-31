#include <iostream>
#include <string>
#include <boost/beast/core.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/version.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/config.hpp>
#include <filesystem>

namespace beast = boost::beast;
namespace http = beast::http;
namespace net = boost::asio;
using tcp = boost::asio::ip::tcp;
namespace fs = std::filesystem;

class FileUploadServer {
public:
    FileUploadServer(const std::string& upload_dir, unsigned short port)
        : upload_dir_(upload_dir), port_(port) {
        fs::create_directories(upload_dir);
    }

    void start() {
        try {
            net::io_context ioc{1};
            tcp::acceptor acceptor{ioc, {tcp::v4(), port_}};
            
            while (true) {
                tcp::socket socket{ioc};
                acceptor.accept(socket);
                
                try {
                    beast::flat_buffer buffer;
                    http::request<http::dynamic_body> req;
                    http::read(socket, buffer, req);
                    
                    if (req.method() == http::verb::post) {
                        handle_post(req);
                    }
                    
                    http::response<http::empty_body> res{http::status::ok, req.version()};
                    res.set(http::field::server, "FileUploadServer");
                    res.set(http::field::content_type, "text/plain");
                    res.keep_alive(req.keep_alive());
                    res.prepare_payload();
                    http::write(socket, res);
                }
                catch (const std::exception& e) {
                    std::cerr << "Error: " << e.what() << "\n";
                }
            }
        }
        catch (const std::exception& e) {
            std::cerr << "Server error: " << e.what() << "\n";
        }
    }

private:
    std::string upload_dir_;
    unsigned short port_;

    void handle_post(const http::request<http::dynamic_body>& req) {
        auto content_type = req[http::field::content_type];
        if (content_type.find("multipart/form-data") == std::string::npos) {
            throw std::runtime_error("Unsupported content type");
        }

        std::string boundary = parse_boundary(content_type.to_string());
        std::string body = beast::buffers_to_string(req.body().data());
        
        size_t pos = 0;
        while ((pos = body.find("--" + boundary, pos)) != std::string::npos) {
            pos += boundary.length() + 2;
            size_t headers_end = body.find("\r\n\r\n", pos);
            if (headers_end == std::string::npos) break;
            
            std::string headers = body.substr(pos, headers_end - pos);
            pos = headers_end + 4;
            
            size_t data_end = body.find("\r\n--" + boundary, pos);
            if (data_end == std::string::npos) break;
            
            std::string content = body.substr(pos, data_end - pos);
            pos = data_end;
            
            save_file(parse_filename(headers), content);
        }
    }

    std::string parse_boundary(const std::string& content_type) {
        size_t boundary_pos = content_type.find("boundary=");
        if (boundary_pos == std::string::npos) {
            throw std::runtime_error("Missing boundary in content type");
        }
        return content_type.substr(boundary_pos + 9);
    }

    std::string parse_filename(const std::string& headers) {
        size_t name_pos = headers.find("filename=\"");
        if (name_pos == std::string::npos) return "unknown.dat";
        name_pos += 10;
        size_t end_quote = headers.find("\"", name_pos);
        return headers.substr(name_pos, end_quote - name_pos);
    }

    void save_file(const std::string& filename, const std::string& content) {
        fs::path file_path = fs::path(upload_dir_) / filename;
        std::ofstream file(file_path, std::ios::binary);
        if (!file) throw std::runtime_error("Failed to create file");
        file.write(content.data(), content.size());
        std::cout << "Saved file: " << file_path << " (" 
                  << content.size() << " bytes)\n";
    }
};

// Example usage:
int main() {
    FileUploadServer server("uploads", 8080);
    std::cout << "Starting server on port 8080...\n";
    server.start();
    return 0;
}