#include <boost/asio.hpp>
#include <nlohmann/json.hpp>
#include <iostream>
#include <thread>
#include <vector>
#include <memory>
#include <fstream>

using json = nlohmann::json;
namespace asio = boost::asio;
using tcp = asio::ip::tcp;

class JSONCommandServer {
public:
    JSONCommandServer(asio::io_context& io_context, short port)
        : acceptor_(io_context, tcp::endpoint(tcp::v4(), port)) {
        startAccept();
    }

private:
    tcp::acceptor acceptor_;

    void startAccept() {
        auto socket = std::make_shared<tcp::socket>(acceptor_.get_executor());
        acceptor_.async_accept(*socket,
            [this, socket](boost::system::error_code ec) {
                if (!ec) {
                    std::thread(&JSONCommandServer::handleClient, this, socket).detach();
                }
                startAccept();
            });
    }

    void handleClient(std::shared_ptr<tcp::socket> socket) {
        try {
            asio::streambuf buf;
            asio::read_until(*socket, buf, "\0");
            std::string data(asio::buffers_begin(buf.data()), asio::buffers_end(buf.data()));
            
            json request = json::parse(data);
            json response = processCommand(request);

            std::string response_str = response.dump();
            asio::write(*socket, asio::buffer(response_str + "\0"));
        } catch (const std::exception& e) {
            std::cerr << "Client handling error: " << e.what() << std::endl;
        }
    }

    json processCommand(const json& cmd) {
        json response;
        std::string action = cmd.value("action", "");
        
        try {
            if (action == "execute") {
                std::string command = cmd["command"];
                response["output"] = executeSystemCommand(command);
            }
            else if (action == "read_file") {
                std::ifstream file(cmd["path"]);
                response["content"] = std::string(
                    (std::istreambuf_iterator<char>(file)),
                    std::istreambuf_iterator<char>());
            }
            else {
                response["error"] = "Unknown command";
            }
        } catch (const std::exception& e) {
            response["error"] = e.what();
        }

        response["status"] = response.contains("error") ? "error" : "success";
        return response;
    }

    std::string executeSystemCommand(const std::string& cmd) {
        std::array<char, 128> buffer;
        std::string result;
        std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(cmd.c_str(), "r"), pclose);
        
        if (!pipe) throw std::runtime_error("popen() failed!");
        while (fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
            result += buffer.data();
        }
        
        return result;
    }
};

int main() {
    try {
        asio::io_context io_context;
        JSONCommandServer server(io_context, 1234);
        std::cout << "Server listening on port 1234..." << std::endl;
        io_context.run();
    } catch (const std::exception& e) {
        std::cerr << "Server error: " << e.what() << std::endl;
    }
    return 0;
}