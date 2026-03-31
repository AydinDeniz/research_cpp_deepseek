#include <iostream>
#include <string>
#include <unordered_map>
#include <functional>
#include <thread>
#include <mutex>
#include <nlohmann/json.hpp>
#include <arpa/inet.h>
#include <unistd.h>
#include <sys/socket.h>

using json = nlohmann::json;
using namespace std;

const int PORT = 8080;
const int BUFFER_SIZE = 4096;

class JSONRpcServer {
private:
    unordered_map<string, function<json(json)>> methods;
    mutex methods_mutex;

    string read_request(int client_sock) {
        string data;
        char buffer[BUFFER_SIZE];
        
        while (true) {
            ssize_t bytes_read = recv(client_sock, buffer, BUFFER_SIZE, 0);
            if (bytes_read <= 0) break;
            data.append(buffer, bytes_read);
            
            try {
                json::parse(data);
                break;
            } catch (...) {}
        }
        return data;
    }

    json process_request(const json& request) {
        json response = {
            {"jsonrpc", "2.0"},
            {"id", request.value("id", json())}
        };

        try {
            if (!request.contains("method") || !request["method"].is_string()) {
                throw json_rpc_exception(-32600, "Invalid Request");
            }

            string method = request["method"];
            json params = request.value("params", json());

            lock_guard<mutex> lock(methods_mutex);
            if (!methods.count(method)) {
                throw json_rpc_exception(-32601, "Method not found");
            }

            json result = methods[method](params);
            response["result"] = result;
        } catch (const json_rpc_exception& e) {
            response["error"] = {
                {"code", e.code},
                {"message", e.message}
            };
        }

        return response;
    }

    struct json_rpc_exception : public exception {
        int code;
        string message;
        
        json_rpc_exception(int c, const string& m) : code(c), message(m) {}
    };

public:
    void register_method(const string& name, function<json(json)> handler) {
        lock_guard<mutex> lock(methods_mutex);
        methods[name] = handler;
    }

    void handle_client(int client_sock) {
        try {
            string raw_data = read_request(client_sock);
            json request = json::parse(raw_data);
            
            json response = process_request(request);
            string response_str = response.dump() + "\n";
            
            send(client_sock, response_str.c_str(), response_str.size(), 0);
        } catch (const exception& e) {
            cerr << "Error: " << e.what() << endl;
        }
        close(client_sock);
    }

    void start() {
        int server_fd = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = INADDR_ANY;
        address.sin_port = htons(PORT);

        bind(server_fd, (sockaddr*)&address, sizeof(address));
        listen(server_fd, 5);

        cout << "JSON-RPC Server listening on port " << PORT << endl;

        while (true) {
            sockaddr_in client_addr{};
            socklen_t client_len = sizeof(client_addr);
            int client_sock = accept(server_fd, (sockaddr*)&client_addr, &client_len);
            
            thread([this, client_sock]() {
                handle_client(client_sock);
            }).detach();
        }
    }
};

int main() {
    JSONRpcServer server;

    // Register example methods
    server.register_method("add", [](json params) {
        return params[0].get<int>() + params[1].get<int>();
    });

    server.register_method("echo", [](json params) {
        return params;
    });

    server.start();
    return 0;
}